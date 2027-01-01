#include "stone/bundle.hpp"
#include "stone/audio.hpp"
#include "stone/interpreter.hpp"
#include "stone/lua_bridge.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

#include "stone/apk.hpp"
#include "stone/crypto.hpp"
#include "stone/diagnostic.hpp"
#include "stone/lexer.hpp"
#include "stone/natives.hpp"
#include "stone/parser.hpp"
#include "stone/source.hpp"

#if defined(__APPLE__)
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdlib.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace stone {

namespace {

std::uint64_t get_le(const std::string& s, std::size_t at, int n) {
    std::uint64_t v = 0;
    for (int i = 0; i < n; ++i) v |= static_cast<std::uint64_t>(static_cast<unsigned char>(s[at + i])) << (8 * i);
    return v;
}

// mindstone-web.html: an HTML page with the web runtime's marker comment.
bool looks_like_web_runtime(const std::string& bytes) {
    std::string head = bytes.substr(0, 512);
    for (char& c : head) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return head.rfind("<!doctype html", 0) == 0 && head.find("mindstone-web-runtime-v1") != std::string::npos;
}

bool read_all(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

struct ScriptImport {
    std::string name;
    int line;
};

// Every `import X` and `new X` path in a script (they are always literal).
std::vector<ScriptImport> script_imports(const std::string& text) {
    Diagnostics diags("");
    SourceFile src = split_lines(text, diags);
    std::vector<ScriptImport> found;
    for (const auto& line : src.lines) {
        if (is_raw_statement(line.text)) continue;
        auto toks = lex_line(line.text);
        for (std::size_t i = 0; i + 1 < toks.size(); ++i) {
            if (toks[i].kind != Tok::Ident || (toks[i].text != "import" && toks[i].text != "new")) continue;
            std::size_t j = i + 1;
            if (toks[j].kind != Tok::Ident) continue;
            std::string path = toks[j].text;
            while (j + 2 < toks.size() && toks[j + 1].kind == Tok::Op && toks[j + 1].text == "/" &&
                   toks[j + 2].kind == Tok::Ident) {
                path += "/" + toks[j + 2].text;
                j += 2;
            }
            found.push_back({path, line.line()});
        }
    }
    return found;
}

// The line of a script that names `lua`, or 0. Names do not care about
// capitals. A word in a text counts too: Lua in a game without need only
// takes room, and a game without the Lua it needs breaks.
int lua_line(const std::string& text) {
    const std::string low = to_lower_ascii(text);
    const auto in_name = [&](std::size_t i) {
        return i < low.size() && (std::isalnum(static_cast<unsigned char>(low[i])) || low[i] == '_');
    };
    for (std::size_t at = low.find("lua"); at != std::string::npos; at = low.find("lua", at + 1)) {
        if ((at > 0 && in_name(at - 1)) || in_name(at + 3)) continue;
        const std::size_t line = at == 0 ? 0 : low.rfind('\n', at - 1) + 1;  // npos + 1 is 0
        if (low.compare(std::min(low.find_first_not_of(" \t", line), at), 2, "//") == 0) continue;
        return 1 + static_cast<int>(std::count(low.begin(), low.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
    }
    return 0;
}

// The code of a script: the same size and lines, with spaces in place of
// comments and, without `texts`, of what is in texts, prints and drawings.
std::string only_code(const std::string& text, bool lua, bool texts) {
    std::string out = text;
    const auto blank = [&](std::size_t from, std::size_t to) {
        for (std::size_t i = from; i < std::min(to, out.size()); ++i) {
            if (out[i] != '\n') out[i] = ' ';
        }
        return std::min(to, out.size());
    };
    const auto blank_text = [&](std::size_t from, std::size_t to) { return texts ? std::min(to, out.size()) : blank(from, to); };
    const auto after = [&](const char* what, std::size_t from) {
        const std::size_t at = text.find(what, from);
        return at == std::string::npos ? text.size() : at + std::strlen(what);
    };
    const auto line_end = [&](std::size_t from) { return std::min(text.find('\n', from), text.size()); };
    bool starts = true;  // only spaces so far in this line
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (text.compare(i, lua ? 4 : 2, lua ? "--[[" : "/*") == 0) {
            i = blank(i, after(lua ? "]]" : "*/", i + 2));
        } else if (text.compare(i, 2, lua ? "--" : "//") == 0) {
            i = blank(i, line_end(i));
        } else if (lua && text.compare(i, 2, "[[") == 0) {
            i = blank_text(i, after("]]", i));
        } else if (c == '"' || (lua && c == '\'')) {
            std::size_t end = i + 1;
            while (end < text.size() && text[end] != c && text[end] != '\n') end += lua && text[end] == '\\' ? 2 : 1;
            i = blank_text(i, end + 1);
            starts = false;
        } else if (!lua && c == '>' && starts) {
            const std::size_t end = line_end(i);  // only what is between two @ is code
            while (i < end) {
                const std::size_t open = std::min(text.find('@', i), end), close = std::min(text.find('@', open + 1), end);
                blank_text(i, close == end ? end : open + 1);
                i = close == end ? end : close + 1;
            }
        } else if (!lua && text.compare(i, 5, "ascii") == 0 && line_end(i) == i + 5) {
            i = blank_text(i, after("asciiend", i));
            starts = false;
        } else {
            starts = c == '\n' || (starts && (c == ' ' || c == '\t'));
            ++i;
        }
    }
    return out;
}

// The line that uses `http`, or 0: one of its functions, or itself given to
// something else. Names do not care about capitals.
int http_line(const std::string& text, bool lua) {
    const std::string all = to_lower_ascii(text), code = only_code(all, lua, false), said = only_code(all, lua, true);
    const auto in_name = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
    const auto line_of = [&](std::size_t at) { return 1 + static_cast<int>(std::count(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(at), '\n')); };
    for (std::size_t at = code.find("http"); at != std::string::npos; at = code.find("http", at + 1)) {
        if ((at > 0 && in_name(code[at - 1])) || (at + 4 < code.size() && in_name(code[at + 4]))) continue;
        std::size_t i = std::min(code.find_first_not_of(" \t", at + 4), code.size());
        if (i < code.size() && (code[i] == '.' || code[i] == ':')) {
            i = std::min(code.find_first_not_of(" \t", i + 1), code.size());
            for (const char* name : {"get", "post", "request", "download", "encode", "available"}) {
                if (code.compare(i, std::strlen(name), name) == 0) return line_of(at);
            }
            continue;
        }
        const std::size_t before = at == 0 ? std::string::npos : code.find_last_not_of(" \t", at - 1);
        const bool given = before != std::string::npos && (std::strchr("=(,[.", code[before]) || code.compare(before < 5 ? 0 : before - 5, 6, "return") == 0);
        if (given && (i == code.size() || std::strchr("\r\n),];", code[i]))) return line_of(at);
    }
    // Lua code in a text, and names worked out in Lua.
    for (const char* where : {"stone.http", "['http']", "[\"http\"]"}) {
        const std::size_t at = said.find(where);
        if (at != std::string::npos) return line_of(at);
    }
    return 0;
}

struct FileUse {
    std::string path;  // empty: worked out by the script, or the function kept to be called later
    int line;
};

// Every audio.Load(...) in a script, or in Lua code inside or outside one; or
// another object and method, in lower case.
std::vector<FileUse> file_uses(const std::string& text, bool lua, const std::string& key, const std::string& method) {
    const std::string low = to_lower_ascii(text);
    std::vector<FileUse> found;
    const auto skip_spaces = [&](std::size_t i) {
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
        return i;
    };
    for (std::size_t at = low.find(key); at != std::string::npos; at = low.find(key, at + 1)) {
        if (at > 0 && (std::isalnum(static_cast<unsigned char>(text[at - 1])) || text[at - 1] == '_')) continue;
        const std::size_t line_start = at == 0 ? 0 : text.rfind('\n', at - 1) + 1;  // npos + 1 is 0
        if (text.compare(skip_spaces(line_start), 2, lua ? "--" : "//") == 0) continue;
        // audio.Load, or Lua's audio:Load
        std::size_t i = skip_spaces(at + key.size());
        if (i >= text.size() || (text[i] != '.' && text[i] != ':')) continue;
        i = skip_spaces(i + 1);
        if (low.compare(i, method.size(), method) != 0) continue;
        i += method.size();
        if (i < text.size() && (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_')) continue;
        i = skip_spaces(i);
        const bool paren = i < text.size() && text[i] == '(';
        if (paren) i = skip_spaces(i + 1);
        const bool quoted = i < text.size() && (text[i] == '"' || text[i] == '\'');
        FileUse use{"", 1 + static_cast<int>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n'))};
        if (quoted) {
            const std::size_t end = text.find(text[i], i + 1);
            if (end != std::string::npos) {
                const std::size_t after = skip_spaces(end + 1);
                if (!paren || (after < text.size() && text[after] == ')')) use.path = text.substr(i + 1, end - i - 1);
            }
        }
        found.push_back(use);
    }
    return found;
}

std::string join(const std::string& dir, const std::string& name) {
    return dir.empty() ? name : dir + "/" + name;
}

} // namespace

// Kept in the binary even though nothing reads it, so builds can find it.
#if defined(__GNUC__)
__attribute__((used))
#endif
extern const char kBundleRuntimeTag[] = "mindstone-bundle-runtime-v1";

std::string app_bundle_game_path(const std::string& executable) {
    if (executable.empty()) return "";
    std::error_code ec;
    const fs::path dir = fs::path(executable).parent_path();
    if (dir.filename() != "MacOS" || dir.parent_path().filename() != "Contents") return "";
    const fs::path game = dir.parent_path() / "Resources" / "game.msb";
    return fs::is_regular_file(game, ec) ? game.string() : "";
}

std::string self_executable_path(const char* argv0) {
    std::error_code ec;
#if defined(__APPLE__)
    char buf[PATH_MAX];
    uint32_t len = sizeof(buf);
    if (_NSGetExecutablePath(buf, &len) == 0) {
        char real[PATH_MAX];
        if (realpath(buf, real)) return real;
        return buf;
    }
#elif defined(_WIN32)
    char buf[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return std::string(buf, n);
#else
    fs::path self = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) return self.string();
#endif
    if (argv0 && std::strchr(argv0, '/')) {
        fs::path p = fs::canonical(argv0, ec);
        if (!ec) return p.string();
    }
    return "";
}

std::string describe_executable(const std::string& b) {
    if (b.size() < 64) return "";
    auto u16 = [&](std::size_t at) { return static_cast<unsigned>(get_le(b, at, 2)); };
    auto u32 = [&](std::size_t at) { return static_cast<std::uint32_t>(get_le(b, at, 4)); };
    if (b.compare(0, 4, "\x7f" "ELF") == 0) {
        std::string arch;
        switch (u16(18)) {
            case 0x03: arch = "i386"; break;
            case 0x3e: arch = "x86-64"; break;
            case 0x28: arch = "armv7"; break;
            case 0xb7: arch = "arm64"; break;
            case 0xf3: arch = "riscv64"; break;
            case 0x15: arch = "ppc64"; break;
            case 0x16: arch = "s390x"; break;
            default: arch = "arquitetura " + std::to_string(u16(18));
        }
        return "Linux " + arch;
    }
    std::uint32_t magic = u32(0);
    if (magic == 0xfeedfacf || magic == 0xfeedface) {
        std::uint32_t cpu = u32(4);
        if (cpu == 0x0100000c) return "macOS arm64";
        if (cpu == 0x01000007) return "macOS x86-64";
        return "macOS";
    }
    if (magic == 0xbebafeca) return "macOS (universal)";
    if (b.compare(0, 2, "MZ") == 0) {
        std::uint32_t pe = u32(0x3c);
        if (pe + 6 <= b.size() && b.compare(pe, 4, std::string("PE\0\0", 4)) == 0) {
            unsigned machine = u16(pe + 4);
            if (machine == 0x8664) return "Windows x86-64";
            if (machine == 0xaa64) return "Windows arm64";
            if (machine == 0x14c) return "Windows i386";
        }
        return "Windows";
    }
    return "";
}

namespace {

std::string xml_escape(const std::string& text) {
    std::string out;
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
        }
    }
    return out;
}

bool write_file(const fs::path& path, const std::string& data, bool executable) {
    {
        std::ofstream o(path, std::ios::binary | std::ios::trunc);
        o << data;
        o.close();  // a full disk may only show when the last bytes go out
        if (!o) return false;
    }
    std::error_code ec;
    fs::permissions(path,
                    executable ? fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                                     fs::perms::others_read | fs::perms::others_exec
                               : fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read |
                                     fs::perms::others_read,
                    ec);
    return true;
}

// The "save.SCRIPT = NAME" lines the Android IDE writes in project.cfg when
// a script is renamed, for Interpreter::kSavesFile.
std::string renamed_saves(const fs::path& config) {
    std::ifstream in(config, std::ios::binary);
    std::string out;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t equal = line.find(" = ");
        if (line.rfind("save.", 0) == 0 && equal != std::string::npos) {
            out += line.substr(5, equal - 5) + "\t" + line.substr(equal + 3) + "\n";
        }
    }
    return out;
}

// A "key = value" line of project.cfg, read as the Android IDE does. False if there is none.
bool config_value(const fs::path& config, const std::string& key, std::string& value) {
    std::ifstream in(config, std::ios::binary);
    const auto trim = [](const std::string& s) {
        const std::size_t from = s.find_first_not_of(" \t\r");
        return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(" \t\r") - from + 1);
    };
    for (std::string line; std::getline(in, line);) {
        const std::size_t equal = line.find('=');
        if (equal == std::string::npos || trim(line.substr(0, equal)) != key) continue;
        value = trim(line.substr(equal + 1));
        return true;
    }
    return false;
}

// Nome.app/Contents/{Info.plist, MacOS/<program>, Resources/game.msb}. The
// program is the runtime unchanged, so its code signature stays valid; the
// game goes to Resources, where the runtime looks for it.
int write_mac_app(const Bundle& bundle, const std::string& runtime, const std::string& platform,
                  const BuildOptions& opts, const fs::path& main_dir, const fs::path& main_path, std::ostream& out,
                  std::ostream& err, BuildResult& result) {
    fs::path app = opts.output.empty() ? main_dir / main_path.stem() : fs::path(opts.output);
    if (app.extension() != ".app") app += ".app";
    const std::string id = bundle.storage_id();
    std::string program = app.stem().string();
    if (program.empty()) program = id;

    std::error_code ec;
    const fs::path tmp = app.string() + ".tmp";
    fs::remove_all(tmp, ec);
    const fs::path contents = tmp / "Contents";
    fs::create_directories(contents / "MacOS", ec);
    fs::create_directories(contents / "Resources", ec);
    const std::string plist =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
        "<plist version=\"1.0\">\n<dict>\n"
        "  <key>CFBundleDevelopmentRegion</key><string>pt-BR</string>\n"
        "  <key>CFBundleExecutable</key><string>" + xml_escape(program) + "</string>\n"
        "  <key>CFBundleIdentifier</key><string>io.github.mindstone.game." + xml_escape(id) + "</string>\n"
        "  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>\n"
        "  <key>CFBundleName</key><string>" + xml_escape(bundle.name) + "</string>\n"
        "  <key>CFBundleDisplayName</key><string>" + xml_escape(bundle.name) + "</string>\n"
        "  <key>CFBundlePackageType</key><string>APPL</string>\n"
        "  <key>CFBundleShortVersionString</key><string>1.0</string>\n"
        "  <key>CFBundleVersion</key><string>1</string>\n"
        "  <key>LSApplicationCategoryType</key><string>public.app-category.games</string>\n"
        "  <key>LSMinimumSystemVersion</key><string>11.0</string>\n"
        "  <key>NSHighResolutionCapable</key><true/>\n"
        "</dict>\n</plist>\n";
    if (ec || !write_file(contents / "Info.plist", plist, false) ||
        !write_file(contents / "MacOS" / program, runtime, true) ||
        !write_file(contents / "Resources" / "game.msb", encode_bundle(bundle), false) ||
        !write_file(contents / "PkgInfo", "APPL????", false)) {
        fs::remove_all(tmp, ec);
        err << "mindstone build: não foi possível escrever " << app.string() << "\n";
        return 1;
    }
    fs::remove_all(app, ec);
    fs::rename(tmp, app, ec);
    if (ec) {
        fs::remove_all(tmp, ec);
        err << "mindstone build: não foi possível escrever " << app.string() << "\n";
        return 1;
    }
    result.output = app.string();
    out << "App \"" << bundle.name << "\" para " << platform << ": " << app.string() << "\n";
    for (const auto& [name, data] : bundle.files) out << "  " << name << " (" << data.size() << " bytes)\n";
    return 0;
}

// The signing key: --key, or the default one, made on first use.
bool load_signing_key(const BuildOptions& opts, crypto::SigningKey& key, std::string& used, std::ostream& out,
                      std::ostream& err) {
    std::string error;
    used = opts.key.empty() ? opts.default_key : opts.key;
    if (used.empty()) {
        err << "mindstone build: sem pasta de dados para guardar a chave de assinatura; use --key\n";
        return false;
    }
    std::string text;
    std::error_code ec;
    if (!opts.key.empty() || fs::exists(used, ec)) {
        if (!read_all(used, text)) {
            err << "mindstone build: não foi possível ler a chave " << used << "\n";
            return false;
        }
        if (!crypto::signing_key_from_pem(text, key, error)) {
            err << "mindstone build: chave " << used << ": " << error << "\n";
            return false;
        }
        return true;
    }
    const auto now = std::chrono::duration_cast<std::chrono::seconds>(
                         std::chrono::system_clock::now().time_since_epoch())
                         .count();
    if (!crypto::generate_signing_key("mindstone", now, key, error)) {
        err << "mindstone build: " << error << "\n";
        return false;
    }
    fs::create_directories(fs::path(used).parent_path(), ec);
    const std::string tmp = used + ".tmp";
    {
        std::ofstream create(tmp, std::ios::binary | std::ios::trunc);
    }
    // Only the owner may read the private key.
    fs::permissions(tmp, fs::perms::owner_read | fs::perms::owner_write, ec);
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        o << crypto::signing_key_to_pem(key);
        o.close();  // see write_file: an empty key would stop every later build
        if (!o) {
            fs::remove(tmp, ec);
            err << "mindstone build: não foi possível salvar a chave em " << used << "\n";
            return false;
        }
    }
    fs::rename(tmp, used, ec);
    if (ec) {
        fs::remove(tmp, ec);
        err << "mindstone build: não foi possível salvar a chave em " << used << "\n";
        return false;
    }
    out << "Chave de assinatura nova: " << used << "\n"
        << "  Guarde uma cópia dela: as atualizações do jogo precisam da mesma chave,\n"
        << "  senão o Android só instala depois de desinstalar (e apagar os saves).\n";
    return true;
}

int write_android_apk(const Bundle& bundle, const std::string& runtime, const std::string& runtime_path,
                      const BuildOptions& opts, const fs::path& main_dir, const fs::path& main_path,
                      const fs::path& config, const std::string& lua, std::ostream& out, std::ostream& err,
                      BuildResult& result) {
    if (opts.app) {
        err << "mindstone build: --app é só para macOS; com um APK o resultado é um app Android\n";
        return 2;
    }
    if (!apk_can_run_games(runtime)) {
        err << "mindstone build: " << runtime_path
            << " não é um APK do mindstone que roda jogos empacotados.\n"
               "Use o mindstone.apk de um Release mais novo que o 0.1.0.\n";
        return 1;
    }
    const std::string package = opts.package.empty() ? default_android_package(bundle.name) : opts.package;
    if (!valid_android_package(package)) {
        err << "mindstone build: pacote inválido '" << package
            << "' (exemplo: com.seunome.jogo; letras, números e _, separados por pontos)\n";
        return 2;
    }
    if (opts.terminal) err << "aviso: " << (opts.text ? "--text" : "--terminal") << " não vale para Android; o jogo abre em tela cheia\n";

    ApkRequest req;
    req.runtime = runtime;
    req.game = encode_bundle(bundle);
    req.label = bundle.name;
    req.package = package;
    req.version_code = opts.version_code;
    req.version_name = opts.version_name;
    req.lua = lua;
    req.network = result.network;
    std::string error, processors;
    if (config_value(config, "processors", processors) && !processors_to_abis(processors, req.abis, error)) {
        err << "mindstone build: project.cfg: processors: " << error << "\n";
        return 1;
    }
    if (!opts.icon.empty() && !read_all(opts.icon, req.icon)) {
        err << "mindstone build: não foi possível abrir o ícone " << opts.icon << "\n";
        return 1;
    }
    if (!opts.icon.empty() && req.icon.empty()) {
        err << "mindstone build: o ícone " << opts.icon << " está vazio\n";
        return 1;
    }
    std::string key_path;
    if (!load_signing_key(opts, req.key, key_path, out, err)) return 1;
    ApkResult apk;
    if (!make_apk(req, apk, error)) {
        err << "mindstone build: " << runtime_path << ": " << error << "\n";
        return 1;
    }

    std::string output = opts.output;
    if (output.empty()) output = (main_dir / main_path.stem()).string() + ".apk";
    if (fs::path(output).extension().empty()) output += ".apk";
    std::error_code ec;
    if (fs::equivalent(output, runtime_path, ec)) {
        err << "mindstone build: a saída " << output << " é o próprio runtime; use -o\n";
        return 2;
    }
    const std::string tmp = output + ".tmp";
    bool written = write_file(tmp, apk.apk, false);
    if (written) fs::rename(tmp, output, ec);
    if (!written || ec) {
        fs::remove(tmp, ec);
        err << "mindstone build: não foi possível escrever " << output << "\n";
        return 1;
    }
    result.output = output;
    result.package = package;
    result.version_name = apk.version_name;
    result.version_code = apk.version_code;
    out << "App Android \"" << bundle.name << "\" (" << package << ", versão " << apk.version_name << ", código "
        << apk.version_code << ", " << apk.apk.size() << " bytes): " << output << "\n";
    out << "  motor: ";
    if (!apk.chosen) out << "completo, de um mindstone antigo";
    else if (lua.empty()) out << "sem Lua";
    else out << "com Lua (" << lua << ")";
    out << "; " << abis_to_processors(apk.abis) << "\n";
    if (!result.network.empty()) out << "  internet: pede permissão, por causa de " << result.network << "\n";
    for (const auto& [name, data] : bundle.files) out << "  " << name << " (" << data.size() << " bytes)\n";
    out << "  assinado com " << key_path << "\n";
    return 0;
}

// The web runtime (mindstone-web.html) with the game in its
// mindstone-game script tag, base64, and the game's name as the title.
int write_web_page(const Bundle& bundle, const std::string& runtime, const std::string& runtime_path,
                   const BuildOptions& opts, const fs::path& main_dir, const fs::path& main_path, std::ostream& out,
                   std::ostream& err, BuildResult& result) {
    if (opts.app) {
        err << "mindstone build: --app é só para macOS; com o runtime web o resultado é uma página\n";
        return 2;
    }
    if (opts.terminal) err << "aviso: " << (opts.text ? "--text" : "--terminal") << " não vale para a web; o jogo abre na página\n";
    if (!opts.icon.empty()) err << "aviso: --icon é só para Android\n";
    std::string page = runtime;
    const std::string open_tag = "<script id=\"mindstone-game\" type=\"application/octet-stream\">";
    const std::size_t start = page.find(open_tag);
    const std::size_t end = start == std::string::npos ? start : page.find("</script>", start);
    if (end == std::string::npos) {
        err << "mindstone build: " << runtime_path << " não tem o lugar do jogo (mindstone-game)\n";
        return 1;
    }
    page.replace(start + open_tag.size(), end - start - open_tag.size(), crypto::base64_encode(encode_bundle(bundle)));
    // The name shows in the tab and under the icon on a phone's home screen.
    const std::string name = xml_escape(bundle.name);
    auto replace_between = [&](const std::string& before, const std::string& after) {
        std::size_t a = page.find(before);
        if (a == std::string::npos) return;
        a += before.size();
        std::size_t b = page.find(after, a);
        if (b != std::string::npos) page.replace(a, b - a, name);
    };
    replace_between("<title>", "</title>");
    replace_between("<meta name=\"apple-mobile-web-app-title\" content=\"", "\"");

    std::string output = opts.output;
    if (output.empty()) output = (main_dir / main_path.stem()).string() + ".html";
    if (fs::path(output).extension().empty()) output += ".html";
    std::error_code ec;
    if (fs::equivalent(output, runtime_path, ec)) {
        err << "mindstone build: a saída " << output << " é o próprio runtime; use -o\n";
        return 2;
    }
    const std::string tmp = output + ".tmp";
    bool written = write_file(tmp, page, false);
    if (written) fs::rename(tmp, output, ec);
    if (!written || ec) {
        fs::remove(tmp, ec);
        err << "mindstone build: não foi possível escrever " << output << "\n";
        return 1;
    }
    result.output = output;
    out << "Página web \"" << bundle.name << "\": " << output << "\n";
    for (const auto& [file, data] : bundle.files) out << "  " << file << " (" << data.size() << " bytes)\n";
    return 0;
}

} // namespace

int build_game(const BuildOptions& opts, const char* argv0, std::ostream& out, std::ostream& err,
               BuildResult* wanted) {
    BuildResult unused;
    BuildResult& result = wanted ? *wanted : unused;
    result = BuildResult{};
    std::error_code ec;
    fs::path main_path = fs::absolute(opts.script, ec);
    std::string main_text;
    if (ec || !read_all(main_path.string(), main_text)) {
        err << "mindstone build: não foi possível abrir " << opts.script << "\n";
        return 1;
    }

    Bundle bundle;
    bundle.name = opts.name.empty() ? main_path.stem().string() : opts.name;
    bundle.mode = opts.text ? "text" : opts.terminal ? "terminal" : "window";
    const fs::path main_dir = main_path.parent_path();
    fs::path root = opts.root.empty() ? main_dir : fs::absolute(opts.root, ec).lexically_normal();
    if (!root.has_filename()) root = root.parent_path();  // "projeto/"
    const fs::path main_rel = main_path.lexically_normal().lexically_relative(root.lexically_normal());
    if (main_rel.empty() || *main_rel.begin() == "..") {
        err << "mindstone build: " << opts.script << " fica fora da pasta do projeto, " << root.string() << "\n";
        return 1;
    }
    bundle.main = main_rel.generic_string();

    // Walk the imports from the main script, resolving each name the way the
    // runtime does: the importing script's folder, the main folder, its
    // Stonescript subfolder, the project's folder, then -I folders. Inside
    // the bundle a file keeps its path relative to the project (or to the -I
    // folder it was found in), so the runtime's own search finds the same file.
    struct Pending {
        fs::path disk;
        std::string rel;
        bool lua = false;
        // For Lua files: the StoneScript file whose lua.Import led here.
        // The runtime searches from the running script's folder.
        fs::path origin_dir;
        std::string origin_rel_dir;
    };
    std::vector<Pending> todo{{main_path, bundle.main, false, {}, ""}};
    std::map<std::string, BuildProblem> missing, missing_lua;  // by name: the first place that asks for it
    bool failed = false;
    std::string lua;  // the first place that uses it
    bundle.files[bundle.main] = main_text;
    if (std::string saves = renamed_saves(root / "project.cfg"); !saves.empty()) bundle.files[Interpreter::kSavesFile] = saves;
    auto rel_dir_of = [](const std::string& rel) {
        return rel.find('/') == std::string::npos ? std::string() : rel.substr(0, rel.rfind('/'));
    };
    // Adds the first file found for `name`; false if there is none.
    auto add = [&](const std::vector<std::pair<fs::path, std::string>>& dirs, const std::vector<std::string>& files,
                   bool lua, const fs::path& origin_dir, const std::string& origin_rel_dir) -> int {
        for (const auto& [dir, rel_dir] : dirs) {
            for (const std::string& file : files) {
                fs::path cand = dir / file;
                if (!fs::is_regular_file(cand, ec)) continue;
                std::string rel = join(rel_dir, file);
                if (!bundle.files.count(rel)) {
                    std::string data;
                    if (!read_all(cand.string(), data)) {
                        err << "mindstone build: não foi possível ler " << cand.string() << "\n";
                        return -1;
                    }
                    bundle.files[rel] = std::move(data);
                    todo.push_back({cand, rel, lua, origin_dir, origin_rel_dir});
                }
                return 1;
            }
        }
        return 0;
    };
    const std::string main_rel_dir = rel_dir_of(bundle.main);
    // Texts for file.Read, from --add and project.cfg, each with where it was asked for.
    std::vector<std::pair<std::string, std::string>> wanted_texts;
    wanted_texts.reserve(opts.add.size());
    for (const std::string& name : opts.add) wanted_texts.emplace_back("--add ", name);
    if (std::string line; config_value(root / "project.cfg", "add", line)) {
        std::istringstream items(line);
        for (std::string name; std::getline(items, name, ',');) {
            const std::size_t from = name.find_first_not_of(" \t");
            if (from == std::string::npos) continue;
            wanted_texts.emplace_back("project.cfg: add: ", name.substr(from, name.find_last_not_of(" \t") - from + 1));
        }
    }
    while (!todo.empty()) {
        Pending cur = todo.back();
        todo.pop_back();
        const std::string text = bundle.files[cur.rel];
        const fs::path from_dir = cur.lua ? cur.origin_dir : cur.disk.parent_path();
        const std::string from_rel_dir = cur.lua ? cur.origin_rel_dir : rel_dir_of(cur.rel);
        std::vector<std::pair<fs::path, std::string>> dirs = {
            {from_dir, from_rel_dir},
            {main_dir, main_rel_dir},
            {main_dir / "Stonescript", join(main_rel_dir, "Stonescript")},
            {main_dir / "packages", join(main_rel_dir, "packages")},
            {root, ""},
            {root / "packages", "packages"},
        };
        for (const auto& p : opts.search_paths) dirs.emplace_back(fs::absolute(p, ec), "");
        if (const int line = result.network.empty() ? http_line(text, cur.lua) : 0) result.network = cur.rel + ":" + std::to_string(line);
        if (!cur.lua) {
            if (const int line = lua.empty() ? lua_line(text) : 0) lua = cur.rel + ":" + std::to_string(line);
            Diagnostics d(cur.disk.string());
            parse(split_lines(text, d), d);
            if (d.has_errors()) {
                d.print(err);
                for (const auto& item : d.items()) {
                    result.problems.push_back({cur.rel, item.loc.line, item.loc.col, item.message, false});
                }
                failed = true;
                continue;
            }
            for (const auto& [name, line] : script_imports(text)) {
                int r = add(dirs, import_candidates(name), false, {}, "");
                if (r < 0) return 1;
                if (r == 0) missing.insert({name, {cur.rel, line, 0, "não encontrei '" + name + "', que o script importa", true}});
            }
        }
        if (cur.lua) {
            std::istringstream errors(lua_syntax_errors(text));  // "line\tcolumn\tmessage"
            bool bad = false;
            for (std::string item; std::getline(errors, item);) {
                const std::size_t a = item.find('\t'), b = item.find('\t', a + 1);
                if (a == std::string::npos || b == std::string::npos) continue;
                const int line = std::atoi(item.c_str());
                const std::string message = item.substr(b + 1);
                err << cur.disk.string() << ':' << line << ": error: " << message << "\n";
                result.problems.push_back({cur.rel, line, 0, message, false});
                bad = true;
            }
            if (bad) {
                failed = true;
                continue;
            }
        }
        for (const FileUse& use : file_uses(text, cur.lua, "audio", "load")) {
            std::string why;
            if (use.path.empty()) {
                why = "o som de audio.Load só é conhecido com o jogo rodando e não vai junto; escreva o caminho entre aspas";
            } else if (!audio_path_ok(use.path)) {
                why = "o som '" + use.path + "' está fora do projeto e não vai junto";
            } else {
                why = "o som '" + use.path + "' não foi encontrado";
                for (const auto& [dir, rel_dir] : dirs) {
                    const std::string file = audio_file_in(dir.string(), use.path);
                    if (file.empty()) continue;
                    std::string& data = bundle.files[join(rel_dir, use.path)];
                    if (data.empty() && !read_all(file, data)) {
                        err << "mindstone build: não foi possível ler " << file << "\n";
                        return 1;
                    }
                    why.clear();
                    break;
                }
            }
            if (why.empty()) continue;
            err << "aviso: " << cur.rel << ':' << use.line << ": " << why << "\n";
            result.problems.push_back({cur.rel, use.line, 0, why, true});
        }
        for (const char* method : {"read", "exists"}) {
            for (const FileUse& use : file_uses(text, cur.lua, "file", method)) {
                std::string file;
                for (const auto& [dir, rel_dir] : dirs) {
                    if (use.path.empty() || !is_script_relative_path(use.path)) break;
                    file = audio_file_in(dir.string(), use.path);
                    if (file.empty()) continue;
                    std::string data;
                    if (!read_all(file, data)) {
                        err << "mindstone build: não foi possível ler " << file << "\n";
                        return 1;
                    }
                    bundle.files.emplace(join(rel_dir, use.path), std::move(data));
                    break;
                }
                // Asking if a file exists is no promise that it does.
                if (!file.empty() || method[0] == 'e' || (use.path.empty() && !wanted_texts.empty())) continue;
                const std::string why =
                    use.path.empty() ? "o arquivo de file.Read só é conhecido com o jogo rodando e não vai junto; ponha a "
                                       "linha \"add = PASTA\" no project.cfg ou use --add PASTA"
                                     : "o arquivo '" + use.path + "' não foi encontrado no projeto";
                err << "aviso: " << cur.rel << ':' << use.line << ": " << why << "\n";
                result.problems.push_back({cur.rel, use.line, 0, why, true});
            }
        }
        for (const std::string& name : lua_imports(text, cur.lua)) {
            int r = add(dirs, lua_module_candidates(name), true, from_dir, from_rel_dir);
            if (r < 0) return 1;
            if (r == 0) missing_lua.insert({name, {cur.rel, 0, 0, "não encontrei o módulo Lua '" + name + "'", true}});
        }
    }
    if (failed) return 1;

    // Looked for where file.Read looks, and kept under the name given here.
    for (auto [asked, name] : wanted_texts) {
        while (!name.empty() && name.back() == '/') name.pop_back();
        if (!is_script_relative_path(name)) {
            err << "mindstone build: " << asked << name << ": use um caminho relativo à pasta do jogo ou de um -I\n";
            return 2;
        }
        std::vector<std::pair<fs::path, std::string>> dirs = {
            {main_dir, main_rel_dir},
            {main_dir / "Stonescript", join(main_rel_dir, "Stonescript")},
            {main_dir / "packages", join(main_rel_dir, "packages")},
            {root, ""},
            {root / "packages", "packages"},
        };
        for (const auto& p : opts.search_paths) dirs.emplace_back(fs::absolute(p, ec), "");
        bool found = false;
        for (const auto& [dir, rel_dir] : dirs) {
            const fs::path at = dir / name;
            std::vector<std::pair<std::string, fs::path>> files;
            if (fs::is_regular_file(at, ec)) {
                files.emplace_back(name, at);
            } else if (fs::is_directory(at, ec)) {
                for (fs::recursive_directory_iterator it(at, ec), end; !ec && it != end; it.increment(ec)) {
                    if (it->path().filename().string().rfind('.', 0) == 0) {  // .git, .DS_Store
                        if (it->is_directory()) it.disable_recursion_pending();
                        continue;
                    }
                    if (it->is_regular_file()) {
                        files.emplace_back(name + "/" + it->path().lexically_relative(at).generic_string(), it->path());
                    }
                }
            } else {
                continue;
            }
            for (const auto& [rel, disk] : files) {
                if (audio_file_in(dir.string(), rel).empty()) continue;  // a link to outside
                std::string data;
                if (!read_all(disk.string(), data)) {
                    err << "mindstone build: não foi possível ler " << disk.string() << "\n";
                    return 1;
                }
                bundle.files.emplace(join(rel_dir, rel), std::move(data));
            }
            found = true;
            break;
        }
        if (!found) {
            err << "mindstone build: " << asked << name << ": não encontrado na pasta do jogo nem nas pastas de -I\n";
            return 1;
        }
    }
    for (const auto& [name, problem] : missing) {
        result.problems.push_back(problem);
        err << "aviso: o script importa '" << name << "', mas " << name
            << ".ss/.txt/.stone não foi encontrado; o jogo vai dar erro se chegar nessa linha\n";
    }
    for (const auto& [name, problem] : missing_lua) {
        result.problems.push_back(problem);
        // Lua's own modules (string, table...) are not files.
        err << "aviso: o módulo Lua '" << name << "' não foi encontrado nas pastas do jogo; se não for um módulo "
            << "embutido do Lua, o jogo vai dar erro ao carregá-lo\n";
    }

    std::string runtime_path = opts.runtime.empty() ? self_executable_path(argv0) : opts.runtime;
    std::string runtime;
    if (runtime_path.empty() || !read_all(runtime_path, runtime)) {
        err << "mindstone build: não foi possível ler o runtime "
            << (runtime_path.empty() ? "(este executável)" : runtime_path) << "\n";
        return 1;
    }
    if (looks_like_web_runtime(runtime)) return write_web_page(bundle, runtime, runtime_path, opts, main_dir, main_path, out, err, result);
    if (looks_like_apk(runtime)) return write_android_apk(bundle, runtime, runtime_path, opts, main_dir, main_path, root / "project.cfg", lua, out, err, result);
    runtime = strip_bundle(runtime);
    std::string platform = describe_executable(runtime);
    if (platform.empty()) {
        err << "mindstone build: " << runtime_path << " não parece um executável do mindstone\n";
        return 1;
    }
    if (!opts.terminal) {
        // Spelled backwards here, so this file does not put the tag into every binary.
        std::string window_tag = "1v-emitnur-wodniw-enotsdnim";
        std::reverse(window_tag.begin(), window_tag.end());
        if (runtime.find(window_tag) == std::string::npos) {
            err << "aviso: " << runtime_path << " foi compilado sem a janela; o jogo vai abrir no terminal\n";
        }
    }
    if (runtime.find(kBundleRuntimeTag) == std::string::npos) {
        err << "mindstone build: " << runtime_path
            << " é um mindstone antigo, que não roda jogos empacotados.\n"
               "Use um mindstone mais novo que o 0.1.0 para "
            << platform << ".\n";
        return 1;
    }

    // A macOS game that opens a window becomes an app: Finder opens it with
    // a double click, with no terminal.
    if (opts.app || (platform.rfind("macOS", 0) == 0 && !opts.terminal)) return write_mac_app(bundle, runtime, platform, opts, main_dir, main_path, out, err, result);

    const bool windows = platform.rfind("Windows", 0) == 0;
    std::string output = opts.output;
    if (output.empty()) {
        output = (main_dir / main_path.stem()).string();
        if (fs::equivalent(output + (windows ? ".exe" : ""), runtime_path, ec)) output += "-jogo";
    }
    // Windows only runs files named .exe.
    if (windows && fs::path(output).extension().empty()) output += ".exe";
    std::string tmp = output + ".tmp";
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        o << runtime << encode_bundle(bundle);
        if (!o) {
            err << "mindstone build: não foi possível escrever " << output << "\n";
            return 1;
        }
    }
    fs::rename(tmp, output, ec);
    if (ec) {
        fs::remove(tmp, ec);
        err << "mindstone build: não foi possível escrever " << output << "\n";
        return 1;
    }
    fs::permissions(output, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                                fs::perms::others_read | fs::perms::others_exec,
                    ec);

    result.output = output;
    out << "Jogo \"" << bundle.name << "\" para " << platform << " (" << (opts.text ? "texto" : opts.terminal ? "terminal" : "janela")
        << "): " << output << "\n";
    for (const auto& [name, data] : bundle.files) out << "  " << name << " (" << data.size() << " bytes)\n";
    return 0;
}

} // namespace stone
