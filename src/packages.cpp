#include "stone/packages.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

#include "stone/crypto.hpp"
#include "stone/zip.hpp"

namespace fs = std::filesystem;

namespace stone::pkg {

const char kDefaultIndex[] =
    "https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/registry/index.txt";
const char kProjectFile[] = "packages.cfg";

namespace {

constexpr const char* kInfoFile = ".package";
constexpr std::size_t kMaxDownload = 64u << 20;

std::string trim(const std::string& s) {
    std::size_t b = s.find_first_not_of(" \t\r\n"), e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ' ' || c == '\t' || c == ',') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool is_hex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

std::string hex(const std::string& bytes) {
    static const char* d = "0123456789abcdef";
    std::string out;
    for (unsigned char c : bytes) {
        out += d[c >> 4];
        out += d[c & 15];
    }
    return out;
}

std::string sha256_hex(const std::string& data) {
    auto digest = crypto::sha256(data);
    return hex(std::string(digest.begin(), digest.end()));
}

// A relative path inside a package: plain names joined by '/', no "..".
bool valid_rel_path(const std::string& p) {
    if (p.empty() || p.size() > 200 || p.front() == '/' || p.back() == '/') return false;
    std::size_t start = 0;
    while (start <= p.size()) {
        std::size_t end = p.find('/', start);
        if (end == std::string::npos) end = p.size();
        std::string seg = p.substr(start, end - start);
        if (seg.empty() || seg == "." || seg == ".." || seg == kInfoFile) return false;
        for (char c : seg) {
            if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '_' || c == '-' || c == ' ')) {
                return false;
            }
        }
        start = end + 1;
    }
    return true;
}

// A name in a ZIP that cannot point out of the folder it is extracted to.
bool stays_inside(const std::string& p) {
    if (p.empty() || p[0] == '/' || p.find('\\') != std::string::npos || p.find(':') != std::string::npos) return false;
    std::size_t start = 0;
    while (start <= p.size()) {
        std::size_t end = p.find('/', start);
        if (end == std::string::npos) end = p.size();
        if (p.compare(start, end - start, "..") == 0 && end - start == 2) return false;
        start = end + 1;
    }
    return true;
}

bool read_file(const fs::path& p, std::string& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

bool write_file(const fs::path& p, const std::string& data) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << data;
    return static_cast<bool>(out);
}

bool parse_info(const std::string& text, Installed& out) {
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (key == "name") out.name = value;
        else if (key == "version") out.version = value;
        else if (key == "depends") out.depends = words(value);
    }
    return valid_name(out.name) && valid_version(out.version);
}

std::string join(const std::vector<std::string>& v, const char* sep) {
    std::string out;
    for (const auto& s : v) out += (out.empty() ? "" : sep) + s;
    return out;
}

} // namespace

// ------------------------------------------------------------------ names

bool valid_name(const std::string& name) {
    if (name.empty() || name.size() > 40 || !std::islower(static_cast<unsigned char>(name[0]))) return false;
    for (char c : name) {
        if (!(std::islower(static_cast<unsigned char>(c)) || std::isdigit(static_cast<unsigned char>(c)) || c == '_' ||
              c == '-')) {
            return false;
        }
    }
    return true;
}

bool valid_version(const std::string& v) {
    if (v.empty() || v.size() > 32 || !std::isdigit(static_cast<unsigned char>(v[0]))) return false;
    for (char c : v) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-')) return false;
    }
    return true;
}

int compare_versions(const std::string& a, const std::string& b) {
    auto split = [](const std::string& v, std::string& pre) {
        std::size_t dash = v.find('-');
        pre = dash == std::string::npos ? "" : v.substr(dash + 1);
        std::vector<long> parts;
        std::string core = v.substr(0, dash);
        std::size_t start = 0;
        while (start <= core.size()) {
            std::size_t dot = core.find('.', start);
            if (dot == std::string::npos) dot = core.size();
            long n = 0;
            for (std::size_t i = start; i < dot && std::isdigit(static_cast<unsigned char>(core[i])); ++i) {
                n = n * 10 + (core[i] - '0');
                if (n > 1000000000) break;
            }
            parts.push_back(n);
            start = dot + 1;
        }
        return parts;
    };
    std::string pa, pb;
    auto x = split(a, pa), y = split(b, pb);
    for (std::size_t i = 0; i < std::max(x.size(), y.size()); ++i) {
        long u = i < x.size() ? x[i] : 0, w = i < y.size() ? y[i] : 0;
        if (u != w) return u < w ? -1 : 1;
    }
    if (pa == pb) return 0;
    if (pa.empty()) return 1;  // a release is newer than its pre-releases
    if (pb.empty()) return -1;
    return pa < pb ? -1 : 1;
}

bool parse_spec(const std::string& spec, std::string& name, std::string& version) {
    std::size_t at = spec.find('@');
    name = lower(spec.substr(0, at));
    version = at == std::string::npos ? "" : spec.substr(at + 1);
    return valid_name(name) && (version.empty() || valid_version(version));
}

std::string resolve_url(const std::string& base, const std::string& ref) {
    if (ref.find("://") != std::string::npos) return ref;
    if (!ref.empty() && (ref[0] == '/' || ref[0] == '\\' || (ref.size() > 1 && ref[1] == ':'))) return ref;
    std::size_t slash = base.find_last_of("/\\");
    return slash == std::string::npos ? ref : base.substr(0, slash + 1) + ref;
}

// ------------------------------------------------------------------ index

const Release* Index::find(const std::string& name, const std::string& version) const {
    const Release* best = nullptr;
    for (const auto& r : releases) {
        if (r.name != name) continue;
        if (!version.empty()) {
            if (r.version == version) return &r;
            continue;
        }
        // The newest stable version; a pre-release only if there is nothing else.
        bool pre = r.version.find('-') != std::string::npos;
        bool best_pre = best && best->version.find('-') != std::string::npos;
        if (!best || (best_pre && !pre) || (pre == best_pre && compare_versions(r.version, best->version) > 0)) {
            best = &r;
        }
    }
    return best;
}

std::vector<const Release*> Index::versions(const std::string& name) const {
    std::vector<const Release*> out;
    for (const auto& r : releases) {
        if (r.name == name) out.push_back(&r);
    }
    std::sort(out.begin(), out.end(),
              [](const Release* a, const Release* b) { return compare_versions(a->version, b->version) < 0; });
    return out;
}

bool parse_index(const std::string& text, const std::string& url, Index& out, std::string& error) {
    out.url = url;
    out.releases.clear();
    std::istringstream in(text);
    std::string raw;
    int n = 0;
    Release* cur = nullptr;
    std::set<std::string> seen;
    auto fail = [&](const std::string& msg) {
        error = "índice de pacotes, linha " + std::to_string(n) + ": " + msg;
        return false;
    };
    auto finish = [&]() {
        if (!cur) return true;
        if (cur->files.empty() == cur->archive.empty()) {
            n = cur->line;
            return fail(cur->name + " " + cur->version + " precisa de linhas file = ou de uma linha archive =");
        }
        return true;
    };
    while (std::getline(in, raw)) {
        ++n;
        std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') {
            if (!finish()) return false;
            if (line.back() != ']') return fail("cabeçalho sem ]");
            auto parts = words(line.substr(1, line.size() - 2));
            if (parts.size() != 2 || !valid_name(parts[0]) || !valid_version(parts[1])) {
                return fail("cabeçalho deve ser [nome versão], com nome em minúsculas");
            }
            if (!seen.insert(parts[0] + "@" + parts[1]).second) return fail(parts[0] + " " + parts[1] + " repetido");
            out.releases.push_back(Release{});
            cur = &out.releases.back();
            cur->name = parts[0];
            cur->version = parts[1];
            cur->line = n;
            continue;
        }
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) return fail("esperava chave = valor");
        std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        if (!cur) {
            if (key == "format") {
                if (value != "1") return fail("formato " + value + " não suportado; atualize o mindstone");
                continue;
            }
            return fail("'" + key + "' fora de um [pacote versão]");
        }
        if (key == "description") cur->description = value;
        else if (key == "license") cur->license = value;
        else if (key == "author") cur->author = value;
        else if (key == "homepage") cur->homepage = value;
        else if (key == "depends") {
            for (const auto& d : words(value)) {
                std::string dn, dv;
                if (!parse_spec(d, dn, dv)) return fail("dependência inválida: " + d);
                cur->depends.push_back(d);
            }
        } else if (key == "file") {
            auto parts = words(value);
            if (parts.size() != 3) return fail("file = CAMINHO URL SHA256");
            if (!valid_rel_path(parts[0])) return fail("caminho inválido: " + parts[0]);
            if (!is_hex64(parts[2])) return fail("SHA-256 inválido para " + parts[0]);
            cur->files.push_back(FileRef{parts[0], parts[1], lower(parts[2])});
        } else if (key == "archive") {
            auto parts = words(value);
            if (parts.size() != 2 || !is_hex64(parts[1])) return fail("archive = URL SHA256");
            cur->archive = parts[0];
            cur->archive_sha256 = lower(parts[1]);
        } else if (key == "path") {
            if (!valid_rel_path(value)) return fail("path inválido: " + value);
            cur->archive_path = value;
        }
        // Other keys are ignored, so newer indexes still load.
    }
    return finish();
}

// ------------------------------------------------------------------ manager

Manager::Manager(Options options) : opt_(std::move(options)) {}

std::string Manager::packages_dir() const {
    if (!opt_.packages_dir.empty()) return opt_.packages_dir;
    return (fs::path(opt_.project_dir.empty() ? "." : opt_.project_dir) / "packages").string();
}

bool Manager::get(const std::string& url, std::string& body, std::string& error) const {
    std::string path;
    if (url.rfind("file://", 0) == 0) path = url.substr(7);
    else if (url.find("://") == std::string::npos) path = url;
    if (!path.empty()) {
        if (!read_file(path, body)) {
            error = "não foi possível ler " + path;
            return false;
        }
        return true;
    }
    if (url.rfind("https://", 0) != 0) {
        error = "só endereços https:// são aceitos: " + url;
        return false;
    }
    if (!opt_.fetch) {
        error = "sem acesso à rede para baixar " + url;
        return false;
    }
    if (!opt_.fetch(url, body, error)) return false;
    if (body.size() > kMaxDownload) {
        error = url + " passa de 64 MB";
        return false;
    }
    return true;
}

bool Manager::load_index(std::ostream& err) {
    if (index_loaded_) return true;
    std::string text, error;
    if (!get(opt_.index_url, text, error) || !parse_index(text, opt_.index_url, index_, error)) {
        err << "mindstone pkg: " << error << "\n";
        return false;
    }
    index_loaded_ = true;
    return true;
}

std::map<std::string, Installed> Manager::installed() const {
    std::map<std::string, Installed> out;
    std::error_code ec;
    for (fs::directory_iterator it(packages_dir(), ec), end; !ec && it != end; it.increment(ec)) {
        std::string text;
        Installed p;
        if (read_file(it->path() / kInfoFile, text) && parse_info(text, p) && p.name == it->path().filename().string()) {
            out[p.name] = p;
        }
    }
    return out;
}

std::vector<std::string> Manager::project_specs() const {
    std::vector<std::string> out;
    std::string text;
    if (opt_.packages_dir.empty() && read_file(fs::path(opt_.project_dir.empty() ? "." : opt_.project_dir) / kProjectFile, text)) {
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            line = trim(line.substr(0, line.find('#')));
            if (!line.empty()) out.push_back(line);
        }
    }
    return out;
}

void Manager::record(const std::map<std::string, std::string>& add, const std::vector<std::string>& drop) const {
    if (!opt_.record || !opt_.packages_dir.empty()) return;
    std::map<std::string, std::string> specs;
    for (const auto& s : project_specs()) {
        std::string n, v;
        if (parse_spec(s, n, v)) specs[n] = v;
    }
    for (const auto& [n, v] : add) specs[n] = v;
    for (const auto& n : drop) specs.erase(n);
    std::string text = "# Pacotes deste projeto. \"mindstone pkg install\" instala todos.\n";
    for (const auto& [n, v] : specs) text += v.empty() ? n + "\n" : n + "@" + v + "\n";
    write_file(fs::path(opt_.project_dir.empty() ? "." : opt_.project_dir) / kProjectFile, text);
}

bool Manager::install_release(const Release& r, std::ostream& out, std::ostream& err) {
    std::map<std::string, std::string> files;  // relative path -> content
    std::string error;
    auto fail = [&](const std::string& msg) {
        err << "mindstone pkg: " << r.name << " " << r.version << ": " << msg << "\n";
        return false;
    };
    if (!r.archive.empty()) {
        std::string url = resolve_url(index_.url, r.archive), data;
        if (!get(url, data, error)) return fail(error);
        if (sha256_hex(data) != r.archive_sha256) return fail("o SHA-256 de " + url + " não confere com o índice");
        std::vector<zip::ZipEntry> entries;
        if (!zip::read_zip(data, entries, error)) return fail(error);
        for (const auto& e : entries) {
            std::string name = e.name;
            if (!name.empty() && name.back() == '/') name.pop_back();
            if (!name.empty() && !stays_inside(name)) return fail("arquivo com nome não aceito no ZIP: " + e.name);
        }
        // GitHub archives put everything in one folder (repo-tag/): drop it.
        std::string top;
        bool one_top = !entries.empty();
        for (const auto& e : entries) {
            std::size_t slash = e.name.find('/');
            std::string first = slash == std::string::npos ? "" : e.name.substr(0, slash + 1);
            if (first.empty() || (!top.empty() && first != top)) one_top = false;
            if (top.empty()) top = first;
        }
        std::string prefix = (one_top ? top : "") + (r.archive_path.empty() ? "" : r.archive_path + "/");
        std::size_t total = 0;
        for (const auto& e : entries) {
            if (e.name.empty() || e.name.back() == '/' || e.name.rfind(prefix, 0) != 0) continue;
            std::string rel = e.name.substr(prefix.size());
            if (!valid_rel_path(rel)) return fail("arquivo com nome não aceito no ZIP: " + e.name);
            std::string content;
            if (!zip::extract(e, content, error)) return fail(error);
            total += content.size();
            if (total > kMaxDownload) return fail("o conteúdo passa de 64 MB");
            files[rel] = std::move(content);
        }
        if (files.empty()) return fail("nenhum arquivo em " + (r.archive_path.empty() ? "o ZIP" : r.archive_path));
    } else {
        for (const auto& f : r.files) {
            std::string url = resolve_url(index_.url, f.url), data;
            if (!get(url, data, error)) return fail(error);
            if (sha256_hex(data) != f.sha256) return fail("o SHA-256 de " + f.path + " não confere com o índice");
            files[f.path] = std::move(data);
        }
    }

    // Written beside the old version, then swapped in.
    fs::path dir = fs::path(packages_dir()) / r.name, tmp = fs::path(packages_dir()) / ("." + r.name + ".novo");
    std::error_code ec;
    fs::remove_all(tmp, ec);
    for (const auto& [rel, content] : files) {
        if (!write_file(tmp / rel, content)) return fail("não foi possível gravar em " + tmp.string());
    }
    std::string info = "name = " + r.name + "\nversion = " + r.version + "\ndepends = " + join(r.depends, ", ") + "\n";
    if (!write_file(tmp / kInfoFile, info)) return fail("não foi possível gravar em " + tmp.string());
    fs::remove_all(dir, ec);
    fs::rename(tmp, dir, ec);
    if (ec) return fail("não foi possível mover para " + dir.string() + ": " + ec.message());
    out << "instalado " << r.name << " " << r.version << " (" << files.size()
        << (files.size() == 1 ? " arquivo)\n" : " arquivos)\n");
    return true;
}

bool Manager::install(const std::vector<std::string>& specs, bool upgrade, std::ostream& out, std::ostream& err) {
    if (!load_index(err)) return false;
    auto have = installed();
    std::map<std::string, const Release*> plan;  // what will be installed
    std::set<std::string> visited;
    std::map<std::string, std::string> top;      // for packages.cfg
    bool ok = true;

    // Depth first; a package asked for by name is checked before its dependencies.
    std::function<void(const std::string&, bool, const std::string&)> visit =
        [&](const std::string& spec, bool explicit_spec, const std::string& by) {
            std::string name, version;
            if (!parse_spec(spec, name, version)) {
                err << "mindstone pkg: nome de pacote inválido: " << spec << "\n";
                ok = false;
                return;
            }
            if (!visited.insert(name).second) {
                auto it = plan.find(name);
                if (!version.empty() && it != plan.end() && it->second->version != version) {
                    err << "mindstone pkg: conflito: " << name << " " << it->second->version << " já foi escolhido, mas "
                        << (by.empty() ? "você pediu " : by + " pede ") << version << "\n";
                    ok = false;
                }
                return;
            }
            auto inst = have.find(name);
            bool keep = inst != have.end() && (version.empty() || inst->second.version == version) &&
                        !(upgrade && explicit_spec);
            const Release* r = nullptr;
            if (!keep || upgrade) {
                r = index_.find(name, version);
                if (!r) {
                    err << "mindstone pkg: " << name << (version.empty() ? "" : " " + version)
                        << " não está no índice" << (by.empty() ? "" : " (dependência de " + by + ")") << "\n";
                    ok = false;
                    return;
                }
                if (inst != have.end() && inst->second.version == r->version) keep = true;
            }
            if (keep) {
                if (explicit_spec) {
                    top[name] = inst->second.version;
                    if (!upgrade) out << name << " " << inst->second.version << " já está instalado\n";
                }
                for (const auto& d : inst->second.depends) visit(d, false, name);
                return;
            }
            plan[name] = r;
            if (explicit_spec) top[name] = r->version;
            for (const auto& d : r->depends) visit(d, false, name);
        };
    for (const auto& s : specs) visit(s, true, "");
    if (!ok) return false;

    for (const auto& [name, r] : plan) {
        if (!install_release(*r, out, err)) return false;
    }
    if (plan.empty() && upgrade) out << "tudo atualizado\n";
    record(top, {});
    return true;
}

bool Manager::remove(const std::vector<std::string>& names, std::ostream& out, std::ostream& err) {
    auto have = installed();
    bool ok = true;
    std::vector<std::string> dropped;
    for (const auto& n : names) {
        if (!have.count(n)) {
            err << "mindstone pkg: " << n << " não está instalado\n";
            ok = false;
            continue;
        }
        std::error_code ec;
        fs::remove_all(fs::path(packages_dir()) / n, ec);
        if (ec) {
            err << "mindstone pkg: não foi possível apagar " << n << ": " << ec.message() << "\n";
            ok = false;
            continue;
        }
        out << "removido " << n << "\n";
        dropped.push_back(n);
        have.erase(n);
    }
    for (const auto& [name, p] : have) {
        for (const auto& d : p.depends) {
            std::string dn, dv;
            parse_spec(d, dn, dv);
            if (std::find(dropped.begin(), dropped.end(), dn) != dropped.end()) {
                err << "aviso: " << name << " depende de " << dn << "\n";
            }
        }
    }
    record({}, dropped);
    return ok;
}

// ------------------------------------------------------------------ commands

namespace {

void print_help(std::ostream& out) {
    out << "uso: mindstone pkg COMANDO\n"
           "\n"
           "  search [TERMO]          procura no índice (sem termo, lista tudo)\n"
           "  info NOME               versões, dependências e arquivos de um pacote\n"
           "  install [NOME[@VER]...] instala com as dependências; sem nomes, instala\n"
           "                          o que está em packages.cfg\n"
           "  update [NOME...]        atualiza para a versão mais nova\n"
           "  remove NOME...          apaga pacotes instalados\n"
           "  list                    mostra os pacotes instalados\n"
           "\n"
           "opções: -g (pasta global de pacotes), --index URL (outro índice)\n"
           "\n"
           "Os pacotes vão para packages/ na pasta atual, e o script usa com\n"
           "  import nome          (carrega packages/nome/main.ss)\n"
           "  import nome/arquivo  (carrega packages/nome/arquivo.ss)\n";
}

} // namespace

int run_command(const std::vector<std::string>& args_in, const Options& options_in, std::ostream& out,
                std::ostream& err) {
    Options options = options_in;
    std::vector<std::string> args;
    bool upgrade = false;
    for (std::size_t i = 0; i < args_in.size(); ++i) {
        const std::string& a = args_in[i];
        if (a == "--index" && i + 1 < args_in.size()) options.index_url = args_in[++i];
        else if (a == "-U" || a == "--upgrade") upgrade = true;
        else if (!a.empty() && a[0] == '-' && a != "-h" && a != "--help") {
            err << "mindstone pkg: opção desconhecida '" << a << "'\n";
            return 2;
        } else args.push_back(a);
    }
    if (args.empty() || args[0] == "help" || args[0] == "-h" || args[0] == "--help") {
        print_help(args.empty() ? err : out);
        return args.empty() ? 2 : 0;
    }
    Manager m(options);
    const std::string cmd = args[0];
    std::vector<std::string> rest(args.begin() + 1, args.end());

    if (cmd == "search") {
        if (!m.load_index(err)) return 1;
        std::string term = lower(join(rest, " "));
        std::set<std::string> names;
        for (const auto& r : m.index().releases) names.insert(r.name);
        int shown = 0;
        for (const auto& n : names) {
            const Release* r = m.index().find(n);
            if (!term.empty() && lower(r->name + " " + r->description).find(term) == std::string::npos) continue;
            out << r->name << " " << r->version << (r->description.empty() ? "" : "  " + r->description) << "\n";
            ++shown;
        }
        if (!shown) out << (term.empty() ? "o índice está vazio\n" : "nenhum pacote encontrado\n");
        return 0;
    }
    if (cmd == "info") {
        if (rest.size() != 1) {
            err << "uso: mindstone pkg info NOME\n";
            return 2;
        }
        if (!m.load_index(err)) return 1;
        std::string name, version;
        parse_spec(rest[0], name, version);
        const Release* r = m.index().find(name, version);
        if (!r) {
            err << "mindstone pkg: " << rest[0] << " não está no índice\n";
            return 1;
        }
        out << r->name << " " << r->version << "\n";
        if (!r->description.empty()) out << "  " << r->description << "\n";
        if (!r->author.empty()) out << "  autor: " << r->author << "\n";
        if (!r->license.empty()) out << "  licença: " << r->license << "\n";
        if (!r->homepage.empty()) out << "  página: " << r->homepage << "\n";
        std::vector<std::string> vs;
        for (const auto* v : m.index().versions(name)) vs.push_back(v->version);
        out << "  versões: " << join(vs, ", ") << "\n";
        out << "  depende de: " << (r->depends.empty() ? "nada" : join(r->depends, ", ")) << "\n";
        if (!r->files.empty()) {
            out << "  arquivos:";
            for (const auto& f : r->files) out << " " << f.path;
            out << "\n";
        }
        auto have = m.installed();
        if (auto it = have.find(name); it != have.end()) out << "  instalado: " << it->second.version << "\n";
        return 0;
    }
    if (cmd == "install" || cmd == "add") {
        std::vector<std::string> specs = rest;
        if (specs.empty()) specs = m.project_specs();
        if (specs.empty()) {
            err << "nada para instalar: diga o nome do pacote (veja mindstone pkg search) ou crie " << kProjectFile
                << "\n";
            return 2;
        }
        return m.install(specs, upgrade, out, err) ? 0 : 1;
    }
    if (cmd == "update" || cmd == "upgrade") {
        std::vector<std::string> names = rest;
        if (names.empty()) {
            for (const auto& [n, p] : m.installed()) names.push_back(n);
        }
        if (names.empty()) {
            out << "nenhum pacote instalado\n";
            return 0;
        }
        return m.install(names, true, out, err) ? 0 : 1;
    }
    if (cmd == "remove" || cmd == "uninstall" || cmd == "rm") {
        if (rest.empty()) {
            err << "uso: mindstone pkg remove NOME...\n";
            return 2;
        }
        return m.remove(rest, out, err) ? 0 : 1;
    }
    if (cmd == "list" || cmd == "ls") {
        auto have = m.installed();
        if (have.empty()) out << "nenhum pacote em " << m.packages_dir() << "\n";
        for (const auto& [n, p] : have) {
            out << n << " " << p.version << (p.depends.empty() ? "" : "  (depende de " + join(p.depends, ", ") + ")")
                << "\n";
        }
        return 0;
    }
    err << "mindstone pkg: comando desconhecido '" << cmd << "'\n";
    print_help(err);
    return 2;
}

} // namespace stone::pkg
