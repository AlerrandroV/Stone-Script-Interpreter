// Keeps docs/manual true to the code: every native function, ui member and
// command line option is there, and every link leads somewhere. The same goes
// for its translations, which also have to match it page by page.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>

#include "check.hpp"
#include "stone/runtime.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

const fs::path kRoot = fs::u8path(MINDSTONE_SOURCE_DIR);

using Pages = std::map<std::string, std::string>;
// The manual itself is in Portuguese, in docs/manual; the others are folders.
const std::vector<std::string> kLanguages = {"pt", "en", "es", "ru"};

std::string read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::string s((std::istreambuf_iterator<char>(in)), {});
    std::string out;
    for (char c : s) {
        if (c != '\r') out += c;
    }
    return out;
}

std::string g_language;  // named in the messages

void missing(const std::string& what) {
    std::cerr << "docs/manual" << (g_language == "pt" ? "" : "/" + g_language) << ": " << what << "\n";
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
    std::string out;
    const std::string s = to_lower_ascii(heading);
    for (std::size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 0x80) {
            const std::size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
            const std::string g = s.substr(i, n);
            i += n - 1;
            if (n > 2 || c == 0xC2) continue;  // dashes, arrows, quotes
            unsigned code = (c & 0x1Fu) << 6 | (static_cast<unsigned char>(g[1]) & 0x3Fu);
            if ((code >= 0xC0 && code <= 0xDE) || (code >= 0x410 && code <= 0x42F)) code += 0x20;  // À, А
            if (code == 0x401) code = 0x451;                                                       // Ё
            out += static_cast<char>(0xC0 | code >> 6);
            out += static_cast<char>(0x80 | (code & 0x3F));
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
    std::vector<std::string> shape;  // headings, blocks of code, tables, comments
};

Page scan(const std::string& text) {
    Page p;
    bool code = false;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        if (line.rfind("```", 0) == 0) {
            code = !code;
            if (code) p.shape.push_back(line);
        }
        if (code) continue;
        if (line.rfind("#", 0) == 0) p.shape.push_back(line.substr(0, line.find(' ')));
        if (line.rfind("|", 0) == 0) p.shape.push_back("table row");
        if (line.rfind("<!-- ", 0) == 0 || line.rfind("> [!", 0) == 0) p.shape.push_back(line);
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

void check_links(const Pages& pages) {
    std::map<std::string, Page> scanned;
    for (const auto& [name, text] : pages) scanned[name] = scan(text);
    std::set<std::string> listed;
    for (const auto& [name, page] : scanned) {
        for (const std::string& link : page.links) {
            if (link.rfind("http", 0) == 0 || link.rfind("mailto:", 0) == 0) continue;
            if (name == "README.md" && link.find("README.md") != std::string::npos) {  // another language
                const fs::path dir = g_language == "pt" ? kRoot / "docs/manual" : kRoot / "docs/manual" / g_language;
                if (!fs::exists(dir / link)) missing(name + ": o link " + link + " não existe");
                continue;
            }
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

// A translation has the pages of the manual, and each page the same parts: a
// change made only in one language shows here.
void check_translation(const Pages& original, const Pages& pages) {
    for (const auto& [name, text] : original) {
        auto it = pages.find(name);
        if (it == pages.end()) {
            missing("falta a página " + name);
            continue;
        }
        const Page a = scan(text), b = scan(it->second);
        for (std::size_t i = 0; i < std::max(a.shape.size(), b.shape.size()); ++i) {
            const std::string was = i < a.shape.size() ? a.shape[i] : "(fim)", is = i < b.shape.size() ? b.shape[i] : "(fim)";
            if (was == is) continue;
            missing(name + ": a parte " + std::to_string(i + 1) + " é \"" + is + "\", e em português é \"" + was + "\"");
            break;
        }
        // The order of the words may change the order of the links.
        const auto targets = [](const Page& p) {
            std::multiset<std::string> out;
            for (const std::string& l : p.links) {
                if (l.find("README.md") == std::string::npos) out.insert(l.rfind("http", 0) == 0 ? l : l.substr(0, l.find('#')));
            }
            return out;
        };
        const auto want = targets(a), have = targets(b);
        std::vector<std::string> lost, extra;
        std::set_difference(want.begin(), want.end(), have.begin(), have.end(), std::back_inserter(lost));
        std::set_difference(have.begin(), have.end(), want.begin(), want.end(), std::back_inserter(extra));
        for (const auto& l : lost) missing(name + ": falta um link para " + l);
        for (const auto& l : extra) missing(name + ": o link para " + l + " não está na página em português");
    }
    for (const auto& kv : pages) {
        if (!original.count(kv.first)) missing(kv.first + " não existe em português");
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
void check_examples(const Pages& pages) {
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
            if (!rt.last_error().empty() && code.find("[7]") == std::string::npos) missing(where + ": " + rt.last_error());
        }
    }
    if (ran <= 30) missing("poucos exemplos rodaram");
}

Pages load_pages(const std::string& language) {
    Pages pages;
    const fs::path dir = language == "pt" ? kRoot / "docs" / "manual" : kRoot / "docs" / "manual" / language;
    if (!fs::exists(dir)) return pages;
    for (const auto& e : fs::directory_iterator(dir)) {
        if (e.path().extension() == ".md") pages[e.path().filename().string()] = read(e.path());
    }
    return pages;
}

// The site, as the page runs it.
struct Site {
    std::unique_ptr<Runtime> rt;
    std::string address;

    Site(int columns, const std::string& browser, const std::string& path = "") {
        static const Pages files = [] {
            Pages f{{"packages/markdown/main.ss", read(kRoot / "registry" / "markdown" / "1.1.0" / "main.ss")}};
            for (const char* game : {"snake.ss", "hello.ss", "ilha.ss"}) f[game] = read(kRoot / "examples" / game);
            for (const std::string& l : kLanguages) {
                for (const auto& [name, text] : load_pages(l)) f["manual/" + (l == "pt" ? "" : l + "/") + name] = text;
            }
            for (const auto& e : fs::directory_iterator(kRoot / "site")) {
                if (e.path().extension() == ".ss") f[e.path().filename().string()] = read(e.path());
            }
            for (const auto& e : fs::directory_iterator(kRoot / "site" / "arte")) {
                f["arte/" + e.path().filename().string()] = read(e.path());
            }
            return f;
        }();
        Runtime::Options o;
        o.files = std::make_shared<const Pages>(files);
        o.web = true;
        rt = std::make_unique<Runtime>(o);
        rt->set_web_language(browser);
        rt->set_web_path(address = path);
        Diagnostics d("site/main.ss");
        if (rt->load_text("bundle:/main.ss", files.at("main.ss"), d)) {
            rt->set_view(columns, 50);
            run(16);  // past the curtain
        } else {
            missing("site/main.ss: " + d.items().front().message);
        }
    }
    void run(int frames) {
        for (int f = 0; f < frames; ++f) rt->step();
    }
    void go(const std::string& path) {
        rt->take_requests();  // what it asked for before no longer counts
        rt->set_web_path(address = path);
        run(12);
    }
    bool shows(const std::string& text) const { return rt->screen().text().find(text) != std::string::npos; }
    // Clicks where `text` is written.
    void click(const std::string& text) {
        const std::string all = rt->screen().text();
        const std::size_t at = all.find(text);
        if (at == std::string::npos) return missing("site: falta \"" + text + "\" na tela");
        const std::size_t line = all.rfind('\n', at) + 1;  // npos + 1 is 0
        int x = 0;
        for (std::size_t i = line; i < at; ++i) x += (all[i] & 0xC0) != 0x80;
        const int y = static_cast<int>(std::count(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
        rt->touch_event(Runtime::kTouchDown, 0, x, y);
        rt->step();
        rt->touch_event(Runtime::kTouchUp, 0, x, y);
        run(12);
        if (!rt->last_error().empty()) missing("site, " + text + ": " + rt->last_error());
    }
    // The address the browser shows now.
    std::string path() {
        for (const auto& [kind, text] : rt->take_requests()) {
            if (kind == "path") address = text;
        }
        return address;
    }
};

// The site shows every page without errors, in a screen this wide.
void check_site(const Pages& pages, int columns) {
    Site site(columns, "");
    const std::string prefix = g_language == "pt" ? "/" : "/" + g_language + "/";
    for (const auto& [name, text] : pages) {
        const std::string page = name == "README.md" ? "" : name.substr(0, name.size() - 3);
        site.go(prefix + page);
        const std::string where = "site, " + std::to_string(columns) + " colunas, " + name + ": ";
        if (!site.rt->last_error().empty()) return missing(where + site.rt->last_error());
        const std::string title = page.empty() ? "MINDSTONE" : text.substr(2, text.find('\n') - 2);
        if (!site.shows(title)) missing(where + "a página não apareceu");
    }
}

// Which language the site opens in, and how the reader changes it.
void check_languages() {
    const std::string words[] = {"Buscar", "Search", "Buscar", "Поиск"}, home[] = {"Baixar", "Download", "Descargar", "Скачать"};
    // The address wins, then the browser. Without a translation, English.
    const struct {
        const char* browser;
        const char* path;
        int language;
    } cases[] = {{"pt-BR", "", 0}, {"en-US", "", 1}, {"es-MX", "", 2}, {"ru", "", 3},    {"fr-FR", "", 1}, {"", "", 0},
                 {"en-US", "/es/", 2}, {"ru-RU", "/en", 1}, {"es", "/pt/", 0}};
    for (const auto& c : cases) {
        Site site(160, c.browser, c.path);
        const auto l = static_cast<std::size_t>(c.language);
        if (!site.shows(home[l]) || !site.shows(words[l])) missing(std::string("site: ") + c.browser + " " + c.path + " não abriu no idioma certo");
    }
    {   // An old link opens in the reader's language.
        Site site(160, "ru-RU", "/lacos");
        CHECK(site.shows("Циклы"));
        site.click("Функции");  // in the menu
        CHECK_EQ(site.path(), "/ru/funcoes");
    }
    for (int columns : {160, 48}) {
        Site site(columns, "pt-BR", "/lacos");
        CHECK(site.shows("Contar"));
        site.click(columns == 160 ? "Português ▼" : " PT");
        site.click("Русский");
        CHECK_EQ(site.path(), "/ru/lacos");
        CHECK(site.shows("Циклы"));
        CHECK_EQ(site.rt->last_error(), "");
        // The choice is kept, also for addresses without a language.
        site.go("/funcoes");
        CHECK(site.shows("Функции"));
        site.click(columns == 160 ? "Русский ▼" : " RU");
        site.click("Português");
        CHECK_EQ(site.path(), "/funcoes");
        CHECK(site.shows("Funções"));
    }
    {   // The search finds words of the language, without accents or capitals.
        Site site(160, "ru-RU", "/ru/");
        site.run(120);
        site.rt->text_event("/");
        site.run(2);
        site.rt->text_event("ЦИКЛЫ");
        site.run(3);
        site.rt->key_event("enter", true);
        site.run(12);
        CHECK_EQ(site.path(), "/ru/lacos");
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

// No argument: the manual and its translations. A number and a language: the
// site, that wide. "arte" and a number: the animations. "idiomas": how the site
// chooses the language.
int main(int argc, char** argv) {
    const std::string part = argc > 1 ? argv[1] : "", second = argc > 2 ? argv[2] : "";
    g_language = "pt";
    if (part == "arte") {
        check_art(std::stoi(second));
        return finish("arte");
    }
    if (part == "idiomas") {
        check_languages();
        return finish("idiomas");
    }
    const Pages original = load_pages("pt");
    CHECK(original.count("README.md"));
    if (!part.empty()) {
        g_language = second;
        const Pages pages = load_pages(second);
        CHECK(pages.size() == original.size());
        check_site(pages, std::stoi(part));
        return finish("site");
    }
    for (const std::string& l : kLanguages) {
        g_language = l;
        const Pages pages = load_pages(l);
        std::string all;
        for (const auto& kv : pages) all += kv.second + "\n";
        if (l != "pt") check_translation(original, pages);
        check_links(pages);
        check_names(all);
        check_options(all);
        check_examples(pages);
    }
    return finish("docs");
}
