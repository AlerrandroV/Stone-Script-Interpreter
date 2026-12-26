// Keeps docs/manual true to the code: every native function, ui member and
// command line option is there, and every link leads somewhere.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

#include "check.hpp"
#include "stone/runtime.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

const fs::path kRoot = fs::u8path(MINDSTONE_SOURCE_DIR);

std::string read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::string s((std::istreambuf_iterator<char>(in)), {});
    std::string out;
    for (char c : s) {
        if (c != '\r') out += c;
    }
    return out;
}

void missing(const std::string& what) {
    std::cerr << "docs/manual: " << what << "\n";
    ++g_failures;
}

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// `name` in the text, not as a piece of a longer name.
bool mentions(const std::string& text, const std::string& name) {
    for (std::size_t at = text.find(name); at != std::string::npos; at = text.find(name, at + 1)) {
        const std::size_t end = at + name.size();
        if ((at == 0 || !word_char(text[at - 1])) && (end >= text.size() || !word_char(text[end]))) return true;
    }
    return false;
}

// The anchor GitHub gives a heading.
std::string anchor(const std::string& heading) {
    static const std::map<std::string, std::string> lower = {{"Á", "á"}, {"À", "à"}, {"Â", "â"}, {"Ã", "ã"},
                                                             {"É", "é"}, {"Ê", "ê"}, {"Í", "í"}, {"Ó", "ó"},
                                                             {"Ô", "ô"}, {"Õ", "õ"}, {"Ú", "ú"}, {"Ç", "ç"}};
    std::string out;
    const std::string s = to_lower_ascii(heading);
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 0x80) {
            std::size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
            const std::string g = s.substr(i, n);
            i += n - 1;
            if (n > 2) continue;  // dashes, arrows
            auto it = lower.find(g);
            out += it == lower.end() ? g : it->second;
        } else if (c == ' ') {
            out += '-';
        } else if (word_char(s[i]) || c == '-') {
            out += s[i];
        }
    }
    return out;
}

struct Page {
    std::set<std::string> anchors;
    std::vector<std::string> links;
};

Page scan(const std::string& text) {
    Page p;
    bool code = false;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        if (line.rfind("```", 0) == 0) code = !code;
        if (code) continue;
        if (line.rfind("#", 0) == 0) p.anchors.insert(anchor(line.substr(std::min(line.find(' ') + 1, line.size()))));
        for (std::size_t i = line.find("]("); i != std::string::npos; i = line.find("](", i + 1)) {
            const std::size_t close = line.find(')', i);
            // `a](b` inside code is not a link.
            if (close == std::string::npos || std::count(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(i), '`') % 2) continue;
            p.links.push_back(line.substr(i + 2, close - i - 2));
        }
    }
    return p;
}

void check_links(const std::map<std::string, std::string>& pages) {
    std::map<std::string, Page> scanned;
    for (const auto& [name, text] : pages) scanned[name] = scan(text);
    std::set<std::string> listed;
    for (const auto& [name, page] : scanned) {
        for (const std::string& link : page.links) {
            if (link.rfind("http", 0) == 0 || link.rfind("mailto:", 0) == 0) continue;
            const std::size_t hash = link.find('#');
            const std::string file = hash == 0 ? name : link.substr(0, hash);
            if (name == "README.md") listed.insert(file);
            auto it = scanned.find(file);
            if (it == scanned.end()) {
                missing(name + ": o link " + link + " não existe (fora do manual, use o endereço completo)");
            } else if (hash != std::string::npos && !it->second.anchors.count(link.substr(hash + 1))) {
                missing(name + ": a seção de " + link + " não existe");
            }
        }
    }
    for (const auto& [name, text] : pages) {
        if (name != "README.md" && !listed.count(name)) missing(name + " não está no sumário (README.md)");
        // <!-- arte: x --> needs its script.
        const std::string mark = "<!-- arte: ";
        for (std::size_t i = text.find("\n" + mark); i != std::string::npos; i = text.find("\n" + mark, i + 1)) {
            const std::size_t from = i + 1 + mark.size();
            const std::string art = text.substr(from, text.find(' ', from) - from);
            if (!fs::exists(kRoot / "site" / "arte" / (art + ".ss"))) missing(name + ": falta site/arte/" + art + ".ss");
        }
    }
}

void check_names(const std::string& all) {
    const std::string low = to_lower_ascii(all);
    Runtime rt{Runtime::Options{}};
    Interpreter& in = rt.interpreter();
    for (const std::string& name : in.global_names()) {
        if (name == "ui") continue;  // below, with the components
        Value v;
        in.find_global(name, v);
        auto host = v.is_object() ? std::dynamic_pointer_cast<HostObject>(v.as_object()) : nullptr;
        if (!host) {
            if (!mentions(low, name)) missing("falta " + name);
            continue;
        }
        for (const auto& kv : host->getters) {
            if (!mentions(low, name + "." + kv.first)) missing("falta " + name + "." + kv.first);
        }
        for (const auto& kv : host->methods) {
            if (!mentions(low, name + "." + kv.first)) missing("falta " + name + "." + kv.first);
        }
    }
    for (const std::string& name : Ui::api_names()) {
        if (!mentions(all, name)) missing("falta " + name);
    }
}

// Every StoneScript example parses, and those marked `rodar` (which the site
// runs under the text) work: ```stonescript rodar 40x8
void check_examples(const std::map<std::string, std::string>& pages) {
    int ran = 0;
    for (const auto& [name, text] : pages) {
        const std::string fence = "\n```stonescript";
        for (std::size_t i = text.find(fence); i != std::string::npos; i = text.find(fence, i + 1)) {
            const std::size_t body = text.find('\n', i + 1) + 1;
            const std::string options = text.substr(i + fence.size(), body - 1 - i - fence.size());
            const std::string code = text.substr(body, text.find("\n```", body) + 1 - body);
            const std::string where =
                name + ":" + std::to_string(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(body), '\n') + 1);
            Runtime::Options o;
            o.files = std::make_shared<const std::map<std::string, std::string>>();
            int w = 0, h = 0;
            if (options.rfind(" rodar ", 0) == 0) {
                if (std::sscanf(options.c_str(), " rodar %dx%d", &w, &h) != 2) missing(where + ": use rodar LARGURAxALTURA");
                // The site gives an example its size; config only asks.
                o.config.width = w;
                o.config.height = h;
            } else if (!options.empty() && options != " trecho") {
                missing(where + ": opção desconhecida:" + options);
            }
            Runtime rt(o);
            Diagnostics d(where);
            if (!rt.load_text("exemplo.ss", code, d)) {
                missing(where + ": " + d.items().front().message);
                continue;
            }
            if (!w) continue;
            ++ran;
            for (int f = 0; f < 90 && rt.last_error().empty(); ++f) rt.step();
            // One example is there to show an error.
            if (!rt.last_error().empty() && code.find("lista[7]") == std::string::npos) missing(where + ": " + rt.last_error());
        }
    }
    CHECK(ran > 30);
}

// The site shows every page without errors, in a screen this wide.
void check_site(const std::map<std::string, std::string>& pages, int columns) {
    std::map<std::string, std::string> files{
        {"main.ss", read(kRoot / "site" / "main.ss")},
        {"packages/markdown/main.ss", read(kRoot / "registry" / "markdown" / "1.0.0" / "main.ss")},
        {"snake.ss", read(kRoot / "examples" / "snake.ss")},
        {"hello.ss", read(kRoot / "examples" / "hello.ss")},
        {"ilha.ss", read(kRoot / "examples" / "ilha.ss")}};
    for (const auto& [name, text] : pages) files["manual/" + name] = text;
    for (const auto& e : fs::directory_iterator(kRoot / "site" / "arte")) {
        files["arte/" + e.path().filename().string()] = read(e.path());
    }
    Runtime::Options o;
    o.files = std::make_shared<const std::map<std::string, std::string>>(files);
    o.web = true;
    Runtime rt(o);
    Diagnostics d("site/main.ss");
    if (!rt.load_text("bundle:/main.ss", files["main.ss"], d)) return missing("site/main.ss: " + d.items().front().message);
    rt.set_view(columns, 50);
    for (int f = 0; f < 4; ++f) rt.step();
    for (const auto& [name, text] : pages) {
        const std::string page = name == "README.md" ? "" : name.substr(0, name.size() - 3);
        rt.set_web_path("/" + page);
        for (int f = 0; f < 12; ++f) rt.step();
        const std::string where = "site, " + std::to_string(columns) + " colunas, " + name + ": ";
        if (!rt.last_error().empty()) return missing(where + rt.last_error());
        const std::string title = page.empty() ? "" : text.substr(2, text.find('\n') - 2);
        if (rt.screen().text().find(title) == std::string::npos) missing(where + "a página não apareceu");
    }
}

// Every animation runs without errors in a screen this wide.
void check_art(int columns) {
    for (const auto& e : fs::directory_iterator(kRoot / "site" / "arte")) {
        const std::string art = e.path().filename().string();
        Runtime::Options o;
        o.config.width = columns;
        o.config.height = 7;
        Runtime rt(o);
        Diagnostics d(art);
        if (!rt.load_text(art, read(e.path()), d)) return missing(art + ": " + d.items().front().message);
        for (int f = 0; f < 300 && rt.last_error().empty(); ++f) rt.step();
        if (!rt.last_error().empty()) missing("site/arte: " + rt.last_error());
    }
}

// Options as the help text of mindstone lists them.
void check_options(const std::string& all) {
    const std::string src = read(kRoot / "src" / "mindstone.cpp");
    std::set<std::string> options;
    for (std::size_t i = src.find("\"  -"); i != std::string::npos; i = src.find("\"  -", i + 1)) {
        std::size_t end = i + 3;
        while (end < src.size() && (word_char(src[end]) || src[end] == '-')) ++end;
        options.insert(src.substr(i + 3, end - i - 3));
    }
    CHECK(options.size() > 15);
    for (const auto& o : options) {
        if (all.find(o) == std::string::npos) missing("falta a opção " + o);
    }
}

} // namespace

// No argument: the manual. A number: the site, that wide. "arte" and a number:
// the animations.
int main(int argc, char** argv) {
    const std::string part = argc > 1 ? argv[1] : "";
    if (part == "arte" && argc > 2) {
        check_art(std::stoi(argv[2]));
        return finish("arte");
    }
    std::map<std::string, std::string> pages;
    std::string all;
    for (const auto& e : fs::directory_iterator(kRoot / "docs" / "manual")) {
        if (e.path().extension() != ".md") continue;
        const std::string text = read(e.path());
        pages[e.path().filename().string()] = text;
        all += text + "\n";
    }
    CHECK(pages.count("README.md"));
    if (!part.empty()) {
        check_site(pages, std::stoi(part));
        return finish("site");
    }
    check_links(pages);
    check_names(all);
    check_options(all);
    check_examples(pages);
    return finish("docs");
}
