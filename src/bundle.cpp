#include "stone/bundle.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

#include "stone/diagnostic.hpp"
#include "stone/lexer.hpp"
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

constexpr char kMagic[] = "MSBUNDL1";  // 8 bytes, the last thing in the file
constexpr std::size_t kTrailer = 16;    // u64 size + magic
constexpr std::uint32_t kVersion = 1;
constexpr const char* kManifest = ".mindstone";  // entry with name= and main=
constexpr std::uint64_t kMaxPayload = 256ull << 20;

void put_u32(std::string& s, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
}

void put_u64(std::string& s, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) s += static_cast<char>((v >> (8 * i)) & 0xff);
}

std::uint64_t get_le(const std::string& s, std::size_t at, int n) {
    std::uint64_t v = 0;
    for (int i = 0; i < n; ++i) v |= static_cast<std::uint64_t>(static_cast<unsigned char>(s[at + i])) << (8 * i);
    return v;
}

// Payload size from the trailer at the end of `tail`, or 0 if there is none.
std::uint64_t payload_size(const std::string& tail) {
    if (tail.size() < kTrailer) return 0;
    if (tail.compare(tail.size() - 8, 8, kMagic, 8) != 0) return 0;
    return get_le(tail, tail.size() - kTrailer, 8);
}

bool decode_payload(const std::string& p, Bundle& out, std::string& error) {
    auto bad = [&](const char* why) {
        error = std::string("pacote do jogo corrompido: ") + why;
        return false;
    };
    if (p.size() < 12 || p.compare(0, 4, "MSPK") != 0) return bad("cabeçalho inválido");
    if (get_le(p, 4, 4) != kVersion) return bad("versão desconhecida (gerado por outra versão do mindstone?)");
    std::uint64_t count = get_le(p, 8, 4);
    std::size_t at = 12;
    out = Bundle{};
    for (std::uint64_t i = 0; i < count; ++i) {
        std::string parts[2];
        for (auto& part : parts) {
            if (at + 4 > p.size()) return bad("fim inesperado");
            std::uint64_t n = get_le(p, at, 4);
            at += 4;
            if (n > p.size() - at) return bad("fim inesperado");
            part = p.substr(at, n);
            at += n;
        }
        if (parts[0] == kManifest) {
            std::size_t pos = 0;
            while (pos < parts[1].size()) {
                std::size_t nl = parts[1].find('\n', pos);
                if (nl == std::string::npos) nl = parts[1].size();
                std::string line = parts[1].substr(pos, nl - pos);
                pos = nl + 1;
                std::size_t eq = line.find('=');
                if (eq == std::string::npos) continue;
                std::string key = line.substr(0, eq), val = line.substr(eq + 1);
                if (key == "name") out.name = val;
                if (key == "main") out.main = val;
                if (key == "mode") out.mode = val;
            }
        } else {
            out.files[parts[0]] = std::move(parts[1]);
        }
    }
    if (out.main.empty() || !out.files.count(out.main)) return bad("sem script principal");
    return true;
}

bool read_all(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

// Every `import X` and `new X` path in a script (they are always literal).
std::vector<std::string> script_imports(const std::string& text) {
    Diagnostics diags("");
    SourceFile src = split_lines(text, diags);
    std::vector<std::string> found;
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
            found.push_back(path);
        }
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

std::string Bundle::storage_id() const {
    std::string id;
    for (char c : name) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                  c == '_' || c == '.';
        id += ok ? c : '_';
    }
    if (id.empty() || id == "." || id == "..") id = "jogo";
    return id;
}

std::string encode_bundle(const Bundle& b) {
    std::string p = "MSPK";
    put_u32(p, kVersion);
    put_u32(p, static_cast<std::uint32_t>(b.files.size() + 1));
    auto entry = [&](const std::string& name, const std::string& data) {
        put_u32(p, static_cast<std::uint32_t>(name.size()));
        p += name;
        put_u32(p, static_cast<std::uint32_t>(data.size()));
        p += data;
    };
    entry(kManifest, "name=" + b.name + "\nmain=" + b.main + "\nmode=" + b.mode + "\n");
    for (const auto& [name, data] : b.files) entry(name, data);
    std::uint64_t size = p.size();
    put_u64(p, size);
    p.append(kMagic, 8);
    return p;
}

bool decode_bundle(const std::string& bytes, Bundle& out, std::string& error) {
    std::uint64_t size = payload_size(bytes);
    if (size == 0) return false;
    if (size > bytes.size() - kTrailer) {
        error = "pacote do jogo corrompido: tamanho inválido";
        return false;
    }
    return decode_payload(bytes.substr(bytes.size() - kTrailer - size, size), out, error);
}

bool read_bundle_from_file(const std::string& path, Bundle& out, std::string& error) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    std::streamoff file_size = in.tellg();
    if (file_size < static_cast<std::streamoff>(kTrailer)) return false;
    std::string tail(kTrailer, '\0');
    in.seekg(file_size - static_cast<std::streamoff>(kTrailer));
    if (!in.read(&tail[0], kTrailer)) return false;
    std::uint64_t size = payload_size(tail);
    if (size == 0) return false;
    if (size > kMaxPayload || size > static_cast<std::uint64_t>(file_size) - kTrailer) {
        error = "pacote do jogo corrompido: tamanho inválido";
        return false;
    }
    std::string payload(size, '\0');
    in.seekg(file_size - static_cast<std::streamoff>(kTrailer + size));
    if (!in.read(&payload[0], static_cast<std::streamsize>(size))) {
        error = "não foi possível ler o pacote do jogo";
        return false;
    }
    return decode_payload(payload, out, error);
}

std::string app_bundle_game_path(const std::string& executable) {
    if (executable.empty()) return "";
    std::error_code ec;
    const fs::path dir = fs::path(executable).parent_path();
    if (dir.filename() != "MacOS" || dir.parent_path().filename() != "Contents") return "";
    const fs::path game = dir.parent_path() / "Resources" / "game.msb";
    return fs::is_regular_file(game, ec) ? game.string() : "";
}

std::string strip_bundle(const std::string& bytes) {
    std::uint64_t size = payload_size(bytes);
    if (size == 0 || size > bytes.size() - kTrailer) return bytes;
    return bytes.substr(0, bytes.size() - kTrailer - size);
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

// Nome.app/Contents/{Info.plist, MacOS/<program>, Resources/game.msb}. The
// program is the runtime unchanged, so its code signature stays valid; the
// game goes to Resources, where the runtime looks for it.
int write_mac_app(const Bundle& bundle, const std::string& runtime, const std::string& platform,
                  const BuildOptions& opts, const fs::path& main_dir, const fs::path& main_path, std::ostream& out,
                  std::ostream& err) {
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
    out << "App \"" << bundle.name << "\" para " << platform << ": " << app.string() << "\n";
    for (const auto& [name, data] : bundle.files) out << "  " << name << " (" << data.size() << " bytes)\n";
    return 0;
}

} // namespace

int build_game(const BuildOptions& opts, const char* argv0, std::ostream& out, std::ostream& err) {
    std::error_code ec;
    fs::path main_path = fs::absolute(opts.script, ec);
    std::string main_text;
    if (ec || !read_all(main_path.string(), main_text)) {
        err << "mindstone build: não foi possível abrir " << opts.script << "\n";
        return 1;
    }

    Bundle bundle;
    bundle.name = opts.name.empty() ? main_path.stem().string() : opts.name;
    bundle.main = main_path.filename().string();
    bundle.mode = opts.terminal ? "terminal" : "window";
    const fs::path main_dir = main_path.parent_path();

    // Walk the imports from the main script, resolving each name the way the
    // runtime does: the importing script's folder, the main folder, its
    // Stonescript subfolder, then -I folders. Inside the bundle a file keeps
    // its path relative to the folder it was found in, so the runtime's own
    // search finds the same file.
    struct Pending {
        fs::path disk;
        std::string rel;
    };
    std::vector<Pending> todo{{main_path, bundle.main}};
    std::set<std::string> missing;
    bool failed = false;
    bundle.files[bundle.main] = main_text;
    while (!todo.empty()) {
        Pending cur = todo.back();
        todo.pop_back();
        const std::string& text = bundle.files[cur.rel];
        Diagnostics d(cur.disk.string());
        parse(split_lines(text, d), d);
        if (d.has_errors()) {
            d.print(err);
            failed = true;
            continue;
        }
        std::string cur_rel_dir = cur.rel.find('/') == std::string::npos ? "" : cur.rel.substr(0, cur.rel.rfind('/'));
        std::vector<std::pair<fs::path, std::string>> dirs = {
            {cur.disk.parent_path(), cur_rel_dir},
            {main_dir, ""},
            {main_dir / "Stonescript", "Stonescript"},
        };
        for (const auto& p : opts.search_paths) dirs.emplace_back(fs::absolute(p, ec), "");
        for (const std::string& name : script_imports(text)) {
            bool found = false;
            for (const auto& [dir, rel_dir] : dirs) {
                for (const char* ext : {".ss", ".txt", ".stone"}) {
                    fs::path cand = dir / (name + ext);
                    if (!fs::is_regular_file(cand, ec)) continue;
                    std::string rel = join(rel_dir, name + ext);
                    found = true;
                    if (!bundle.files.count(rel)) {
                        std::string data;
                        if (!read_all(cand.string(), data)) {
                            err << "mindstone build: não foi possível ler " << cand.string() << "\n";
                            return 1;
                        }
                        bundle.files[rel] = std::move(data);
                        todo.push_back({cand, rel});
                    }
                    break;
                }
                if (found) break;
            }
            if (!found) missing.insert(name);
        }
    }
    if (failed) return 1;
    for (const auto& name : missing) {
        err << "aviso: o script importa '" << name << "', mas " << name
            << ".ss/.txt/.stone não foi encontrado; o jogo vai dar erro se chegar nessa linha\n";
    }

    std::string runtime_path = opts.runtime.empty() ? self_executable_path(argv0) : opts.runtime;
    std::string runtime;
    if (runtime_path.empty() || !read_all(runtime_path, runtime)) {
        err << "mindstone build: não foi possível ler o runtime "
            << (runtime_path.empty() ? "(este executável)" : runtime_path) << "\n";
        return 1;
    }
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
    if (opts.app || (platform.rfind("macOS", 0) == 0 && !opts.terminal)) return write_mac_app(bundle, runtime, platform, opts, main_dir, main_path, out, err);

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

    out << "Jogo \"" << bundle.name << "\" para " << platform << " (" << (opts.terminal ? "terminal" : "janela")
        << "): " << output << "\n";
    for (const auto& [name, data] : bundle.files) out << "  " << name << " (" << data.size() << " bytes)\n";
    return 0;
}

} // namespace stone
