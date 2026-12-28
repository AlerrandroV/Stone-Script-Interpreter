// The Android side of `mindstone build`: hashing, RSA, keys and the APK.
#ifndef _WIN32
#include <sys/resource.h>
#endif
#include <csignal>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>

#include "check.hpp"
#include "stone/apk.hpp"
#include "stone/bundle.hpp"
#include "stone/crypto.hpp"
#include "stone/interpreter.hpp"
#include "stone/natives.hpp"
#include "stone/zip.hpp"

using namespace stone;

namespace {

using stone::crypto::base64_decode;

std::string hex(const std::string& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (unsigned char c : bytes) {
        out += digits[c >> 4];
        out += digits[c & 15];
    }
    return out;
}

std::string read(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

std::uint32_t le32(const std::string& s, std::size_t at) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= std::uint32_t(static_cast<unsigned char>(s[at + i])) << (8 * i);
    return v;
}

struct Built {
    int code = -1;
    BuildResult result;
    Bundle bundle;
    std::string err;
};

// Builds a web page (any runtime carries the same bundle) and reads the game back out of it.
Built build(const std::string& root, const std::string& script, const std::vector<std::string>& search = {}) {
    const auto dir = make_temp_dir("mindstone-build");
    BuildOptions o;
    o.root = root;
    o.script = script;
    o.runtime = MINDSTONE_TEST_WEB_STUB;
    o.output = (dir / "jogo.html").string();
    o.search_paths = search;
    Built b;
    std::ostringstream out, err;
    b.code = build_game(o, "", out, err, &b.result);
    b.err = err.str();
    if (b.code == 0) {
        const std::string page = read(b.result.output);
        const std::string open = "<script id=\"mindstone-game\" type=\"application/octet-stream\">";
        const std::size_t at = page.find(open) + open.size();
        std::string bytes, error;
        CHECK(base64_decode(page.substr(at, page.find("</script>", at) - at), bytes));
        CHECK(decode_bundle(bytes, b.bundle, error));
    }
    std::filesystem::remove_all(dir);
    return b;
}

struct TextHost : Host {
    std::string out;
    void print(Interpreter&, const std::string& text, SourceLoc) override { out += text; }
    void command(Interpreter&, const std::string&, const std::string&, SourceLoc) override {}
};

// One frame of a packed game: what it printed, or its error.
std::string play(const Bundle& b) {
    TextHost host;
    Interpreter::Options opts;
    opts.files = std::make_shared<const std::map<std::string, std::string>>(b.files);
    Interpreter in(host, opts);
    register_stdlib(in);
    Diagnostics d(b.main);
    auto inst = in.load_main(Interpreter::kBundlePrefix + b.main, b.files.at(b.main), d);
    if (!inst) return "syntax error";
    try {
        in.run_frame(*inst);
    } catch (const RuntimeError& e) {
        return std::string("error: ") + e.what();
    }
    return host.out;
}

void write(const std::filesystem::path& p, const std::string& text) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

void test_projects() {
    const std::string base = MINDSTONE_TEST_PROJECT, project = base + "/projeto";
    {  // the main script in a folder, a module in the project's folder and packages of both kinds
        const Built b = build(project, project + "/jogo/main.ss", {base + "/global"});
        CHECK_EQ(b.code, 0);
        CHECK_EQ(b.bundle.main, std::string("jogo/main.ss"));
        CHECK(b.bundle.files.count("util.ss") == 1);
        CHECK(b.result.problems.empty());
        CHECK_EQ(play(b.bundle), std::string("`0,0,42 global do projeto"));
    }
    {  // without the global folder the package is missing: a warning, at the line that asks for it
        const Built b = build(project, project + "/jogo/main.ss");
        CHECK_EQ(b.code, 0);
        CHECK_EQ(b.result.problems.size(), std::size_t(1));
        const BuildProblem& p = b.result.problems.at(0);
        CHECK(p.warning);
        CHECK_EQ(p.file, std::string("jogo/main.ss"));
        CHECK_EQ(p.line, 2);
        CHECK(p.message.find("caixa") != std::string::npos);
    }
    const auto tmp = make_temp_dir("mindstone-project");
    {  // errors name the file and the line, in Lua too
        write(tmp / "main.ss", "var util = import util\nvar m = lua.Import(\"mapa\")\n");
        write(tmp / "util.ss", "var a = 1\n?a < 2 < 3\n  >oi\n");
        write(tmp / "mapa.lua", "local M = {}\n\nretur M\n");
        const Built b = build(tmp.string(), (tmp / "main.ss").string());
        CHECK_EQ(b.code, 1);
        CHECK_EQ(b.result.problems.size(), std::size_t(2));
        bool stone = false, lua = false;
        for (const BuildProblem& p : b.result.problems) {
            CHECK(!p.warning && !p.message.empty());
            stone = stone || (p.file == "util.ss" && p.line == 2);
            lua = lua || (p.file == "mapa.lua" && p.line == 3);
        }
        CHECK(stone && lua);
    }
    {  // a script outside the project
        write(tmp / "a/main.ss", ">oi\n");
        std::filesystem::create_directories(tmp / "b");
        CHECK_EQ(build((tmp / "b").string(), (tmp / "a/main.ss").string()).code, 1);
    }
    std::filesystem::remove_all(tmp);
}

struct Attribute {
    std::string element, name, text;
    std::uint32_t data = 0;
};

// The attributes in a compiled manifest, in order, and its elements as attributes with no name.
std::vector<Attribute> attributes(const std::string& xml) {
    auto u16 = [&](std::size_t at) { return le32(xml + std::string(4, '\0'), at) & 0xffff; };
    const std::size_t pool = 8;
    const std::uint32_t count = le32(xml, pool + 8), start = le32(xml, pool + 20);
    auto text = [&](std::uint32_t i) {
        std::string out;
        if (i >= count) return out;
        const std::size_t at = pool + start + le32(xml, pool + 28 + 4 * i);
        for (std::uint32_t k = 0; k < u16(at); ++k) out += static_cast<char>(u16(at + 2 + 2 * k));
        return out;
    };
    std::vector<Attribute> all;
    int depth = 0;
    std::size_t at = pool + le32(xml, pool + 4);
    for (; at + 8 <= xml.size(); at += le32(xml, at + 4)) {
        if (u16(at) == 0x0103) --depth;
        if (u16(at) != 0x0102) continue;
        ++depth;
        const std::size_t ext = at + 16;
        const std::string element = text(le32(xml, ext + 4));
        all.push_back({element, "", "", 0});
        for (std::uint32_t i = 0; i < u16(ext + 12); ++i) {
            const std::size_t attr = ext + 20 + 20 * i;
            all.push_back({element, text(le32(xml, attr + 4)), text(le32(xml, attr + 8)), le32(xml, attr + 16)});
        }
    }
    CHECK_EQ(at, xml.size());
    CHECK_EQ(depth, 0);  // every element that opens also closes
    return all;
}

struct Game {
    bool made = false;
    std::string error;
    std::map<std::string, std::string> files;
    std::vector<Attribute> manifest;
    std::set<std::string> stored;  // not compressed

    bool has(const std::string& element, const std::string& text) const {
        for (const auto& a : manifest) {
            if (a.element == element && a.text == text) return true;
        }
        return false;
    }
    std::uint32_t app(const std::string& name) const {
        for (const auto& a : manifest) {
            if (a.element == "application" && a.name == name) return a.data;
        }
        return 0;
    }
};

ApkRequest request(const std::string& runtime) {
    static const stone::crypto::SigningKey key = [] {
        stone::crypto::SigningKey k;
        std::string error;
        CHECK(stone::crypto::generate_signing_key("teste", 1798000000, k, error));
        return k;
    }();
    ApkRequest req;
    req.runtime = runtime;
    req.game = "jogo";
    req.label = "Teste";
    req.package = "com.exemplo.teste";
    req.key = key;
    return req;
}

Game made(const ApkRequest& req) {
    ApkResult out;
    Game g;
    g.made = make_apk(req, out, g.error);
    if (!g.made) return g;
    std::vector<zip::ZipEntry> entries;
    CHECK(zip::read_zip(out.apk, entries, g.error));
    for (const auto& e : entries) {
        std::string data = e.data;
        if (e.method == 8) CHECK(zip::inflate(e.data, e.usize, e.crc, data));
        g.files[e.name] = data;
        if (e.method == 0) g.stored.insert(e.name);
    }
    g.manifest = attributes(g.files["AndroidManifest.xml"]);
    return g;
}

Game make_game(const std::string& icon, const std::string& runtime, const std::string& lua = "",
               const std::vector<std::string>& abis = {}) {
    ApkRequest req = request(runtime);
    req.icon = icon;
    req.lua = lua;
    req.abis = abis;
    return made(req);
}

const char kIconFile[] = "res/drawable-nodpi-v4/game_icon.webp";

// With an APK from before games had an app of their own.
void test_old_runtime() {
    const std::string png = "\x89PNG\r\n\x1a\n and the picture", runtime = read(MINDSTONE_TEST_RUNTIME_59_APK);
    const Game plain = make_game("", runtime, "main.ss:1");
    CHECK(plain.made);
    // Nothing of the IDE: what it may do, its examples and the base of web pages.
    CHECK(!plain.has("uses-permission", "android.permission.INTERNET"));
    CHECK(!plain.has("uses-permission", "android.permission.REQUEST_INSTALL_PACKAGES"));
    CHECK(plain.has("uses-permission", "com.exemplo.teste.DYNAMIC_RECEIVER_NOT_EXPORTED_PERMISSION"));
    CHECK(!plain.has("queries", ""));
    CHECK(plain.has("activity", "io.github.alerrandrov.mindstone.MainActivity"));
    CHECK_EQ(plain.files.count("assets/examples/hello.ss"), std::size_t(0));
    CHECK_EQ(plain.files.count("assets/mindstone-web.html"), std::size_t(0));
    CHECK_EQ(plain.files.count("assets/mindstone-runtime.txt"), std::size_t(1));
    // Nor the library of the projects' history, with its license.
    CHECK_EQ(plain.files.count("lib/x86_64/libmindstone_git.so"), std::size_t(0));
    CHECK_EQ(plain.files.count("assets/licenses/libgit2.txt"), std::size_t(0));
    CHECK_EQ(plain.files.count("lib/x86_64/libmindstone_jni.so"), std::size_t(1));
    CHECK_EQ(plain.files.count("assets/mindstone-engine.txt"), std::size_t(0));  // nothing was chosen

    // The game's own icon: the manifest points to its place and the picture is there.
    std::uint32_t slot = 0;
    for (std::size_t i = 0; i + 1 < plain.manifest.size(); ++i) {
        if (plain.manifest[i].text == "mindstone.game_icon") slot = plain.manifest[i + 1].data;
    }
    CHECK(slot != 0);
    CHECK(plain.app("icon") != slot);
    CHECK(plain.files.at(kIconFile).find("mindstone-game-icon-v1") != std::string::npos);
    const Game own = make_game(png, runtime);
    CHECK_EQ(own.error, std::string());
    CHECK_EQ(own.app("icon"), slot);
    CHECK_EQ(own.app("roundIcon"), slot);
    CHECK_EQ(own.files.at(kIconFile), png);

    const Game jpeg = make_game("\xff\xd8\xff\xe0 a photo", runtime);
    CHECK(!jpeg.made && jpeg.error.find("PNG") != std::string::npos);
    // A runtime from before icons: fine without one, explained with one.
    const std::string old = read(MINDSTONE_TEST_OLD_RUNTIME_APK);
    CHECK(make_game("", old).made);
    const Game refused = make_game(png, old);
    CHECK(!refused.made && refused.error.find("ícone") != std::string::npos);
}

// The app of the games, which comes inside the IDE's.
void test_game_base() {
    const std::string runtime = read(MINDSTONE_TEST_RUNTIME_APK), png = "\x89PNG\r\n\x1a\n and the picture";
    const Game plain = make_game("", runtime);
    CHECK_EQ(plain.error, std::string());
    if (!plain.made) return;
    std::vector<std::string> names;
    std::string icon;
    for (const auto& [name, data] : plain.files) {
        if (name.rfind("res/", 0) == 0) icon = name;
        else names.push_back(name);
    }
    CHECK(names == (std::vector<std::string>{"AndroidManifest.xml", "assets/game.msb", "assets/mindstone-engine.txt",
                                             "assets/mindstone-runtime.txt", "classes.dex",
                                             "lib/arm64-v8a/libmindstone_jni.so",
                                             "lib/armeabi-v7a/libmindstone_jni.so", "resources.arsc"}));
    const auto starts = [](const Game& g, const std::string& file, const std::string& text) {
        const auto it = g.files.find(file);
        return it != g.files.end() && it->second.rfind(text, 0) == 0;
    };
    CHECK(starts(plain, "classes.dex", "dex do jogo"));
    CHECK(starts(plain, "lib/arm64-v8a/libmindstone_jni.so", "arm64 sem Lua"));
    CHECK(starts(plain, "lib/armeabi-v7a/libmindstone_jni.so", "arm sem Lua"));
    CHECK(plain.stored.count("lib/arm64-v8a/libmindstone_jni.so") == 0);  // still compressed
    CHECK_EQ(plain.files.at("assets/mindstone-engine.txt"), std::string("lua =\nprocessors = arm64, arm\n"));
    CHECK_EQ(plain.files.at("assets/game.msb"), std::string("jogo"));
    // What Android keeps of an installed game: how it opens.
    CHECK(plain.has("activity-alias", "io.github.alerrandrov.mindstone.MainActivity"));
    CHECK(plain.has("manifest", "com.exemplo.teste"));
    CHECK(!plain.has("uses-permission", ""));

    const Game lua = make_game(png, runtime, "mapas/mapa.ss:3", {"arm64-v8a"});
    CHECK(starts(lua, "lib/arm64-v8a/libmindstone_jni.so", "arm64 com Lua"));
    CHECK_EQ(lua.files.count("lib/arm64-v8a/libmindstone_lua.so"), std::size_t(0));
    CHECK_EQ(lua.files.count("lib/armeabi-v7a/libmindstone_jni.so"), std::size_t(0));
    CHECK_EQ(lua.files.at("assets/mindstone-engine.txt"),
             std::string("lua = mapas/mapa.ss:3\nprocessors = arm64\n"));
    CHECK_EQ(lua.files.at(icon), png);

    const Game missing = make_game("", runtime, "", {"arm64-v8a", "x86_64"});
    CHECK(!missing.made);
    CHECK_EQ(missing.error, std::string("não há motor para x86_64; este mindstone tem: arm64, arm"));
}

// A game cannot become another: it may be without Lua or a processor.
void test_a_game_is_not_a_runtime() {
    BuildOptions o;
    const auto dir = make_temp_dir("mindstone-test-twice");
    write(dir / "main.ss", ">oi\n");
    o.script = (dir / "main.ss").string();
    o.runtime = MINDSTONE_TEST_RUNTIME_APK;
    o.output = (dir / "um.apk").string();
    o.default_key = (dir / "key.pem").string();
    std::ostringstream out, err;
    CHECK_EQ(build_game(o, "", out, err), 0);
    o.runtime = o.output;
    o.output = (dir / "dois.apk").string();
    CHECK(build_game(o, "", out, err) != 0);
    CHECK(err.str().find("um jogo já gerado") != std::string::npos);
    std::filesystem::remove_all(dir);
}

// What a game made from these files says of its engine, or the build's error.
std::string engine_of(const std::map<std::string, std::string>& files, const std::string& more = "") {
    const auto dir = make_temp_dir("mindstone-test-engine");
    for (const auto& [name, text] : files) write(dir / name, text);
    static const struct Keys {  // one key for all: making it is slow
        std::filesystem::path dir = make_temp_dir("mindstone-test-keys");
        ~Keys() { std::filesystem::remove_all(dir); }
    } keys;
    BuildOptions o;
    o.script = (dir / "main.ss").string();
    o.runtime = MINDSTONE_TEST_RUNTIME_APK;
    o.output = (dir / "jogo.apk").string();
    o.default_key = (keys.dir / "key.pem").string();
    std::ostringstream out, err;
    std::string text;
    if (build_game(o, "", out, err) != 0) {
        text = err.str();
    } else {
        std::vector<zip::ZipEntry> entries;
        std::string error;
        CHECK(zip::read_zip(read(o.output), entries, error));
        for (const auto& e : entries) {
            if (e.name == "assets/mindstone-engine.txt") text += e.data;
            Bundle b;
            if (e.name == "assets/game.msb" && !more.empty()) {
                CHECK(decode_bundle(e.data, b, error));
                CHECK_EQ(b.files.count(more), std::size_t(1));
            }
        }
    }
    std::filesystem::remove_all(dir);
    return text;
}

void test_uses_lua() {
    const std::string both = "\nprocessors = arm64, arm\n";
    const std::string none = "lua =" + both;
    CHECK_EQ(engine_of({{"main.ss", ">oi\nvar a = lua.Eval(\"1\")\n"}}), "lua = main.ss:2" + both);
    // Names do not care about capitals, and the module goes along.
    CHECK_EQ(engine_of({{"main.ss", "var m = Lua.Import(\"m\")\n"}, {"m.lua", "return {}\n"}}, "m.lua"),
             "lua = main.ss:1" + both);
    CHECK_EQ(engine_of({{"main.ss", "var m = import mapas/mapa\n"},
                        {"mapas/mapa.ss", "\n\nvar a = LUA.import(\"m\")\n"},
                        {"m.lua", "return {}\n"}}, "m.lua"),
             "lua = mapas/mapa.ss:3" + both);
    CHECK_EQ(engine_of({{"main.ss", ">@lua.x@\n"}}), "lua = main.ss:1" + both);
    CHECK_EQ(engine_of({{"main.ss", "// usa lua\n  // lua.Import(\"m\")\nvar lualine = 1\nvar x_lua = 1\n>luar\n"}}), none);
    CHECK_EQ(engine_of({{"main.ss", ">oi\n"}}), none);
}

// Where a game uses the network, "" if it does not; from one script, or one Lua file it imports.
std::string network_of(const std::string& text, bool in_lua = false) {
    const std::string info = in_lua ? engine_of({{"main.ss", "var m = lua.Import(\"m\")\n"}, {"m.lua", text}}) : engine_of({{"main.ss", text}});
    const std::size_t at = info.find("\nnetwork = ");
    return at == std::string::npos ? "" : info.substr(at + 11, info.find('\n', at + 11) - at - 11);
}

void test_uses_network() {
    for (const char* text : {"http.Get(\"https://a.example\")\n", "var r = HTTP . post(\"https://a.example\", 1)\n", ">@http.available@\n",
                             ">`0,0,oi @http.available@\n", "var h = http\n", "Pede(1, http)\n", "var s = \"//\" + http.Encode(\"a\")\n",
                             "var a = lua.Eval(\"stone.http.Get('https://a.example')\")\n",
                             "var a = lua.Run(ascii\nlocal h = stone.http\nasciiend)\n"}) {
        if (network_of(text).rfind("main.ss:", 0) != 0) std::cerr << "not found: " << text;
        CHECK_EQ(network_of(text).substr(0, 8), "main.ss:");
    }
    CHECK_EQ(network_of("/* http.Get */\n>oi\nvar r = http.Get(\"https://a.example\")\n"), "main.ss:3");
    for (const char* text : {"// http.Get(1)\n", "var a = 1 // http.Get(1)\n", "/*\nhttp.Get(1)\n*/\n", "var s = \"http.Get(1)\"\n", ">veja http.Get\n",
                             ">`0,0,http.available\n", "var http2 = 1\nvar meuhttp = http2\n", "var s = \"http\"\n",
                             "var t = ascii\nhttp.Get()\nasciiend\n", "web.Open(\"http://a.example\")\n", ">oi\n"}) {
        CHECK_EQ(network_of(text), "");
    }
    CHECK_EQ(network_of("local a = 1\nreturn stone.http.Get('https://a.example')\n", true), "m.lua:2");
    CHECK_EQ(network_of("local s = stone\nreturn s.http:Get('https://a.example')\n", true), "m.lua:2");
    CHECK_EQ(network_of("return stone['http']\n", true), "m.lua:1");
    for (const char* text : {"-- stone.http.Get()\nreturn 1\n", "--[[\nstone.http.Get()\n]]\nreturn 1\n", "return 'http.Get'\n", "return [[http.Get]]\n",
                             "local http = 1\nreturn 1\n"}) {
        CHECK_EQ(network_of(text, true), "");
    }

    const std::string runtime = read(MINDSTONE_TEST_RUNTIME_APK);
    const auto asks = [&](const std::string& where) {
        ApkRequest req = request(runtime);
        req.network = where;
        const Game g = made(req);
        CHECK(g.made);
        CHECK(!g.has("uses-permission", "android.permission.REQUEST_INSTALL_PACKAGES"));
        return g.has("uses-permission", "android.permission.INTERNET");
    };
    CHECK(asks("main.ss:1"));
    CHECK(!asks(""));
}

void test_processors() {
    using List = std::vector<std::string>;
    const auto parsed = [](const std::string& text) {
        List abis;
        std::string error;
        CHECK(processors_to_abis(text, abis, error));
        CHECK_EQ(error, std::string());
        return abis;
    };
    CHECK(parsed("arm64") == List{"arm64-v8a"});
    CHECK(parsed(" ARM64 , arm") == (List{"arm64-v8a", "armeabi-v7a"}));
    CHECK(parsed("arm arm") == List{"armeabi-v7a"});
    CHECK(parsed("x86_64") == List{"x86_64"});
    for (const char* bad : {"", " , ", "mips"}) {
        List abis;
        std::string error;
        CHECK(!processors_to_abis(bad, abis, error) && !error.empty());
    }

    const auto with = [](const std::string& config) { return engine_of({{"main.ss", ">oi\n"}, {"project.cfg", config}}); };
    CHECK_EQ(with("name = Oi\r\nprocessors=arm64\r\n"), std::string("lua =\nprocessors = arm64\n"));
    CHECK_EQ(with("  processors  =  arm  \n"), std::string("lua =\nprocessors = arm\n"));
    CHECK_EQ(with("save.processors = arm\n"), std::string("lua =\nprocessors = arm64, arm\n"));
    CHECK_EQ(with("processors = mips\n"),
             std::string("mindstone build: project.cfg: processors: não conheço 'mips'; use arm64, arm ou os dois, "
                         "separados por vírgula\n"));
    CHECK(with("processors =\n").find("processors: está vazio") != std::string::npos);
    CHECK(with("processors = x86_64\n").find("não há motor para x86_64") != std::string::npos);
}

// Scripts that were renamed after the game was out keep the storage they had.
void test_renamed_scripts_keep_their_storage() {
    Interpreter::Options opts;
    opts.files = std::make_shared<const std::map<std::string, std::string>>(std::map<std::string, std::string>{
        {"novo.ss", ""}, {"main.ss", ""}, {"outro.ss", ""}, {Interpreter::kSavesFile, "novo.ss\tmain.ss\n"}});
    TextHost host;
    Interpreter in(host, opts);
    CHECK_EQ(in.storage_key("bundle:/novo.ss"), std::string("bundle:/main.ss"));
    // A new script with the old name must not mix its data with the other's.
    CHECK_EQ(in.storage_key("bundle:/main.ss"), std::string("bundle:/main.ss~"));
    CHECK_EQ(in.storage_key("bundle:/outro.ss"), std::string("bundle:/outro.ss"));

    // The build takes the names from project.cfg.
    const auto dir = make_temp_dir("mindstone-test-saves");
    std::filesystem::remove_all(dir);
    write(dir / "novo.ss", "");
    write(dir / "project.cfg", "main = novo.ss\nsave.novo.ss = main.ss\n");
    const Built b = build(dir.string(), (dir / "novo.ss").string(), {});
    CHECK_EQ(b.code, 0);
    CHECK(b.bundle.files.count(Interpreter::kSavesFile) == 1);
    if (b.bundle.files.count(Interpreter::kSavesFile)) {
        CHECK_EQ(b.bundle.files.at(Interpreter::kSavesFile), std::string("novo.ss\tmain.ss\n"));
    }
    std::filesystem::remove_all(dir);
}

// What file.Read needs goes along by itself, also without the terminal's --add.
void test_texts_for_file_read() {
    const auto dir = make_temp_dir("mindstone-test-texts");
    std::filesystem::remove_all(dir);
    const auto p = dir / "jogo";
    write(p / "main.ss", "var util = import lib/util\n"
                         ">`0,0,@file.Read(\"creditos.txt\")@ @util.Le()@ @file.Exists(\"falta.txt\")@\n"
                         "// file.Read(\"comentario.txt\")\n");
    write(p / "lib/util.ss", "func Le()\n  return file.Read(\"dados/a.txt\")\n");
    write(p / "creditos.txt", "eu");
    write(p / "lib/dados/a.txt", "um");
    write(p / "comentario.txt", "x");
    write(p / "fases/1.txt", "fase 1");
    write(p / "fases/sub/2.txt", "fase 2");
    write(p / "fases/.git/config", "x");
    write(dir / "segredo.txt", "x");
    const std::string main = (p / "main.ss").string();
    Built b = build(p.string(), main);
    CHECK_EQ(b.code, 0);
    CHECK(b.result.problems.empty());
    CHECK_EQ(play(b.bundle), std::string("`0,0,eu um false"));
    CHECK_EQ(b.bundle.files.count("comentario.txt") + b.bundle.files.count("fases/1.txt"), std::size_t(0));

    // Missing, or known only when the game runs: a warning at the line.
    write(p / "main.ss", "var n = 1\nvar a = file.Read(\"nada.txt\")\nvar f = file.Read(\"fases/\" + n + \".txt\")\n>`0,0,@f@\n");
    b = build(p.string(), main);
    CHECK_EQ(b.code, 0);
    CHECK_EQ(b.result.problems.size(), std::size_t(2));
    if (b.result.problems.size() == 2) {
        CHECK(b.result.problems[0].line == 2 && b.result.problems[0].message.find("nada.txt") != std::string::npos);
        CHECK(b.result.problems[1].line == 3 && b.result.problems[1].message.find("add = ") != std::string::npos);
        CHECK(b.result.problems[0].warning && b.result.problems[1].warning);
    }

    // project.cfg says what to take, for the phone and the PC alike.
    write(p / "main.ss", "var n = 1\n>`0,0,@file.Read(\"fases/\" + n + \".txt\")@\n");
    write(p / "project.cfg", "add = fases , creditos.txt\n");
    b = build(p.string(), main);
    CHECK_EQ(b.code, 0);
    CHECK(b.result.problems.empty());
    CHECK_EQ(play(b.bundle), std::string("`0,0,fase 1"));
    CHECK_EQ(b.bundle.files.count("fases/sub/2.txt") + b.bundle.files.count("creditos.txt"), std::size_t(2));
    CHECK_EQ(b.bundle.files.count("fases/.git/config"), std::size_t(0));

    // With the main script in a folder, both its folder and the project's count.
    write(p / "src/main.ss", ">`0,0,@file.Read(\"creditos.txt\")@ @file.Read(\"perto.txt\")@ @file.Read(\"fases/1.txt\")@\n");
    write(p / "src/perto.txt", "aqui");
    b = build(p.string(), (p / "src/main.ss").string());
    CHECK_EQ(play(b.bundle), std::string("`0,0,eu aqui fase 1"));

    for (const std::string bad : {"../segredo.txt", "nao-existe"}) {
        write(p / "project.cfg", "add = " + bad + "\n");
        b = build(p.string(), main);
        CHECK(b.code != 0);
        CHECK(b.err.find("project.cfg: add: " + bad) != std::string::npos);
    }

    // A link must not take a file from outside the project, like a key.
    std::error_code ec;
    std::filesystem::create_symlink(dir / "segredo.txt", p / "fases/link.txt", ec);
    if (!ec) {
        write(p / "main.ss", "var a = file.Read(\"fases/link.txt\")\n");
        write(p / "project.cfg", "add = fases\n");
        b = build(p.string(), main);
        CHECK_EQ(b.bundle.files.count("fases/link.txt"), std::size_t(0));
    }
    std::filesystem::remove_all(dir);
}

#ifndef _WIN32
// Without room on the disk nothing half written may pass for good.
void test_full_disk() {
    const auto dir = make_temp_dir("mindstone-test-full");
    std::filesystem::remove_all(dir);
    write(dir / "main.ss", "");
    BuildOptions o;
    o.script = (dir / "main.ss").string();
    o.runtime = MINDSTONE_TEST_RUNTIME_APK;
    o.output = (dir / "jogo.apk").string();
    o.default_key = (dir / "keys/key.pem").string();
    struct rlimit before {};
    getrlimit(RLIMIT_FSIZE, &before);
    auto old = std::signal(SIGXFSZ, SIG_IGN);
    for (rlim_t room : {0, 1000, 3000}) {  // nothing, half a key, a key but not the game
        struct rlimit now = before;
        now.rlim_cur = room;
        setrlimit(RLIMIT_FSIZE, &now);
        std::ostringstream out, err;
        const int code = build_game(o, "", out, err);
        setrlimit(RLIMIT_FSIZE, &before);
        CHECK(code != 0);
        CHECK(!std::filesystem::exists(o.output));
        CHECK_EQ(std::filesystem::exists(o.default_key), room == 3000);
        CHECK(!std::filesystem::exists(o.default_key + ".tmp"));
    }
    std::signal(SIGXFSZ, old);
    std::ostringstream out, err;
    CHECK_EQ(build_game(o, "", out, err), 0);  // after making room
    std::filesystem::remove_all(dir);
}
#endif

} // namespace

int main() {
    test_projects();
    test_renamed_scripts_keep_their_storage();
    test_texts_for_file_read();
#ifndef _WIN32
    test_full_disk();
#endif
    test_old_runtime();
    test_game_base();
    test_a_game_is_not_a_runtime();
    test_uses_lua();
    test_uses_network();
    test_processors();
    using namespace stone::crypto;
    {  // SHA-256 test vectors (FIPS 180-2)
        CHECK_EQ(hex(sha256("")), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
        CHECK_EQ(hex(sha256("abc")), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        CHECK_EQ(hex(sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")),
                 std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
        Sha256 h;  // in pieces that cross the 64-byte blocks
        std::string million(1000000, 'a');
        for (std::size_t at = 0; at < million.size(); at += 999) h.update(million.substr(at, 999));
        CHECK_EQ(hex(h.finish()), std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
    }
    {  // CRC-32 and base64
        CHECK_EQ(crc32("123456789"), std::uint32_t(0xcbf43926));
        CHECK_EQ(base64_encode("mindstone"), std::string("bWluZHN0b25l"));
        CHECK_EQ(base64_encode("ab"), std::string("YWI="));
        std::string back;
        CHECK(base64_decode("bWlu\nZHN0\r\nb25l", back));
        CHECK_EQ(back, std::string("mindstone"));
        CHECK(!base64_decode("b*", back));
    }
    {  // RSA signatures, and a key that survives a trip through PEM
        SigningKey key;
        std::string error;
        CHECK(generate_signing_key("teste", 1798000000, key, error));
        CHECK_EQ(key.key.n.size(), std::size_t(256));
        std::string sig = rsa_sign_sha256(key.key, "mensagem");
        CHECK(rsa_verify_sha256(key.key.n, key.key.e, "mensagem", sig));
        CHECK(!rsa_verify_sha256(key.key.n, key.key.e, "mensagen", sig));
        sig[10] = static_cast<char>(sig[10] ^ 1);
        CHECK(!rsa_verify_sha256(key.key.n, key.key.e, "mensagem", sig));

        std::string pem = signing_key_to_pem(key);
        SigningKey back;
        CHECK(signing_key_from_pem("Bag Attributes\n  friendlyName: x\n" + pem, back, error));
        CHECK(back.key.n == key.key.n && back.key.d == key.key.d && back.certificate == key.certificate);
        CHECK(!signing_key_from_pem(pem.substr(0, pem.find("-----BEGIN CERTIFICATE")), back, error));
        CHECK(!signing_key_from_pem("-----BEGIN ENCRYPTED PRIVATE KEY-----\nAA==\n-----END ENCRYPTED PRIVATE KEY-----\n",
                                    back, error));
        CHECK(error.find("senha") != std::string::npos);
    }
    {  // package names
        CHECK_EQ(default_android_package("Cobrinha Ação"), std::string("io.github.mindstone.game.cobrinha_acao"));
        CHECK_EQ(default_android_package("2048!"), std::string("io.github.mindstone.game.jogo_2048"));
        CHECK_EQ(default_android_package("日本"), std::string("io.github.mindstone.game.jogo"));
        CHECK(valid_android_package("com.exemplo.jogo_1"));
        CHECK(!valid_android_package("jogo"));
        CHECK(!valid_android_package("com.1jogo"));
        CHECK(!valid_android_package("com..jogo"));
        CHECK(!valid_android_package("com.jo-go"));
    }
    {  // an APK from the stand-in runtime
        const std::string runtime = read(MINDSTONE_TEST_RUNTIME_59_APK);
        CHECK(looks_like_apk(runtime));
        CHECK(apk_can_run_games(runtime));
        CHECK(!looks_like_apk("PK\x03\x04 not really"));

        Bundle b;
        b.name = "Teste";
        b.main = "main.ss";
        b.files["main.ss"] = ">oi\n";
        ApkRequest req;
        req.runtime = runtime;
        req.game = encode_bundle(b);
        req.label = "Teste Ação";
        req.package = "com.exemplo.teste";
        req.version_code = 42;
        req.version_name = "2.0";
        std::string error;
        CHECK(generate_signing_key("teste", 1798000000, req.key, error));
        ApkResult out;
        CHECK(make_apk(req, out, error));
        CHECK_EQ(error, std::string());
        CHECK_EQ(out.version_code, 42L);
        CHECK_EQ(out.version_name, std::string("2.0"));
        CHECK_EQ(out.min_sdk, 24);
        CHECK(looks_like_apk(out.apk));
        CHECK(apk_can_run_games(out.apk));
        // The old v1 signature is gone, the v2 block sits right before the
        // central directory and the game is inside, stored as is.
        CHECK(out.apk.find("META-INF/CERT.RSA") == std::string::npos);
        CHECK(out.apk.find("assets/game.msb") != std::string::npos);
        CHECK(out.apk.find(req.game) != std::string::npos);
        const std::size_t eocd = out.apk.size() - 22;
        CHECK_EQ(le32(out.apk, eocd), std::uint32_t(0x06054b50));
        const std::size_t cd = le32(out.apk, eocd + 16);
        CHECK_EQ(out.apk.substr(cd - 16, 16), std::string("APK Sig Block 42"));
        std::string package16;  // the manifest's strings are UTF-16
        for (char c : req.package) package16 += std::string(1, c) + '\0';
        CHECK(out.apk.find(package16) != std::string::npos);
        // A library is stored aligned to 16 KiB, so Android can map it.
        const std::size_t lib = out.apk.find("lib/x86_64/libfake.so");
        CHECK(lib != std::string::npos);
        const std::size_t local = lib - 30;
        const std::size_t data = local + 30 + 21 + (static_cast<unsigned char>(out.apk[local + 28]) |
                                                    (static_cast<unsigned char>(out.apk[local + 29]) << 8));
        CHECK_EQ(data % 16384, std::size_t(0));

        // Something that is not a mindstone APK.
        req.runtime = "not a zip";
        CHECK(!make_apk(req, out, error));
    }
    return g_failures == 0 ? 0 : 1;
}
