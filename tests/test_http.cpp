// `http` (SPEC 14.6), with a host that answers what each test wants.
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include "check.hpp"
#include "stone/http.hpp"
#include "stone/runtime.hpp"
#include "stone/audio.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path = fs::temp_directory_path() / ("mindstone-http-" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
    TempDir() { fs::create_directories(path); }
    ~TempDir() { fs::remove_all(path); }
};

struct Game {
    std::unique_ptr<Runtime> rt;

    explicit Game(const std::string& src, bool network = true, Runtime::Options options = {}, const std::string& file = "x.ss") {
        rt = std::make_unique<Runtime>(options);
        rt->set_network(network);
        Diagnostics d(file);
        CHECK(rt->load_text(file, src, d));
        for (const auto& item : d.items()) std::cerr << item.message << "\n";
        rt->step();
    }
    std::string error() const { return rt->last_error(); }
    std::string var(const std::string& name) {
        Value v;
        return rt->main().get_member(rt->interpreter(), name, v, SourceLoc{}) ? rt->interpreter().to_text(v) : "(none)";
    }
    HttpRequest taken() {
        HttpRequest q;
        CHECK(rt->http()->take(q));
        return q;
    }
    void answer(int status, const std::string& body, Headers headers = {}) {
        rt->http()->finish(taken().id, {status, std::move(headers), body, ""});
        rt->step();
    }
};

const char* const kGet = "var r = http.Get(\"https://a.example/x?y=1\")\nvar s\ns = \"\" + r.done + r.ok + r.status + r.text + r.error\n";

void answers() {
    Game g(kGet);
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.var("s"), "falsefalse0");
    const HttpRequest q = g.taken();
    CHECK_EQ(q.method + " " + q.url + q.body, "GET https://a.example/x?y=1");
    CHECK(q.headers.empty());
    HttpRequest none;
    CHECK(!g.rt->http()->take(none));  // asked once, not in every frame
    g.rt->http()->finish(q.id, {200, {}, "oi", ""});
    CHECK_EQ(g.var("s"), "falsefalse0");
    g.rt->step();
    CHECK_EQ(g.var("s"), "truetrue200oi");

    for (const auto& [status, ok] : {std::pair{199, "false"}, {200, "true"}, {299, "true"}, {301, "false"}, {404, "false"}}) {
        Game h("var r = http.Get(\"https://a.example\")\nvar s\ns = \"\" + r.ok + r.error");
        h.answer(status, "x");
        CHECK_EQ(h.var("s"), ok);
    }
    Game f(kGet);
    f.rt->http()->finish(f.taken().id, {200, {}, "x", "sem conexão"});
    f.rt->step();
    CHECK_EQ(f.var("s"), "truefalse0sem conexão");

    Game big("var r = http.Get(\"https://a.example\")\nvar s\ns = \"\" + r.ok + string.Size(r.text) + r.error");
    big.answer(200, std::string(HttpClient::kMaxBody + 1, 'x'));
    CHECK(big.var("s").find("false0") == 0 && big.var("s").find("16 MB") != std::string::npos);
}

void headers_and_json() {
    Game g("var r = http.Get(\"https://a.example\", [\"Accept\", \"text/plain\", \"X-Empty\", \"\"])\nvar s\n"
           "s = \"\" + r.Header(\"content-TYPE\") + r.Header(\"x\") + r.Header(\"no\")\nvar d\nd = r.Json()\nvar n\n?r.done\n  n = d.n");
    const HttpRequest q = g.taken();
    CHECK(q.headers == (Headers{{"Accept", "text/plain"}, {"X-Empty", ""}}));
    CHECK_EQ(g.var("d"), "null");
    g.rt->http()->finish(q.id, {200, {{"Content-Type", "a/b"}, {"x", "1"}, {"X", "2"}}, "{\"n\":5}", ""});
    g.rt->step();
    CHECK_EQ(g.var("s"), "a/b1, 2null");
    CHECK_EQ(g.var("n"), "5");

    // Wi-Fi pages answer 200 with HTML: the game goes on.
    Game h("var r = http.Get(\"https://a.example\")\nvar s\ns = \"\" + r.Json() + r.error");
    h.answer(200, "<html>");
    CHECK_EQ(h.error(), "");
    CHECK(h.var("s").find("null") == 0 && h.var("s").find("JSON") != std::string::npos);

    Game o("var h = json.Object()\nh.Set(\"X-A\", 1)\nhttp.Get(\"https://a.example\", h)");
    CHECK(o.taken().headers == (Headers{{"X-A", "1"}}));
}

HttpRequest sent(const std::string& call) {
    Game g("var r = " + call);
    CHECK_EQ(g.error(), "");
    return g.taken();
}

void sends() {
    HttpRequest q = sent("http.Post(\"https://a.example\", \"é\")");
    CHECK_EQ(q.method + q.body, "POSTé");
    CHECK(q.headers == (Headers{{"Content-Type", "text/plain; charset=utf-8"}}));
    q = sent("http.Post(\"https://a.example\", [1, true])");
    CHECK_EQ(q.body, "[1,true]");
    CHECK(q.headers == (Headers{{"Content-Type", "application/json"}}));
    q = sent("http.Post(\"https://a.example\", 7, [\"content-type\", \"x/y\"])");
    CHECK(q.headers == (Headers{{"content-type", "x/y"}}));
    q = sent("http.Request(\"delete\", \"https://a.example\")");
    CHECK_EQ(q.method + q.body, "DELETE");
    CHECK(q.headers.empty());
    CHECK_EQ(sent("http.Request(\"PATCH\", \"https://a.example\", \"x\")").body, "x");
    CHECK_EQ(sent("http.Request(\"HEAD\", \"https://a.example\", null, [\"A\", \"b\"])").headers.size(), std::size_t{1});
    CHECK_EQ(sent("lua.Eval(\"stone.http.Post('https://a.example', { n = 1 }, { Accept = 'x' })\")").body, "{\"n\":1}");
    Game e("var r = http.Encode(\"a b&é-_.~/\")");
    CHECK_EQ(e.var("r"), "a%20b%26%C3%A9-_.~%2F");
}

void queue() {
    Game g("var a = []\nfor i = 0..9\n  ?a.Count() < 10\n    a.Add(http.Get(\"https://a.example/\" + i))\n"
           "var r = a[0]\nvar s\ns = \"\" + r.done + r.error\n?key = primaryBegin\n  r.Cancel()\n  a[9].Cancel()");
    int ids[8];
    for (int& id : ids) id = g.taken().id;
    HttpRequest q;
    CHECK(!g.rt->http()->take(q));  // the 9th waits
    g.rt->http()->finish(ids[3], {200, {}, "", ""});
    CHECK_EQ(g.taken().url, "https://a.example/8");
    CHECK(!g.rt->http()->take(q));

    g.rt->keys().press(4, 0, false);
    g.rt->step();
    g.rt->step();
    CHECK_EQ(g.var("s"), "truecancelado");
    CHECK(g.rt->http()->take_cancelled() == std::vector<int>{ids[0]});  // the 10th had not left
    CHECK(g.rt->http()->take_cancelled().empty());
    CHECK(!g.rt->http()->take(q));
    g.rt->http()->finish(ids[0], {200, {}, "late", ""});
    g.rt->step();
    CHECK_EQ(g.var("s"), "truecancelado");
    CHECK(Game(kGet).taken().id > ids[7]);
}

void refuses() {
    const std::string long_url = "https://a.example/" + std::string(2000, 'x');
    for (const std::string& url : {std::string("http://a.example"), std::string("ftp://a"), std::string("a.example"), std::string(""),
                                   std::string("https://"), std::string("https:///x"), std::string("https://a.example/a b"),
                                   std::string("https://a.example/é"), std::string("https://u:p@a.example/"), long_url}) {
        CHECK(!http_url_ok(url));
        CHECK(Game("var r = http.Get(\"" + url + "\")").error().find("http.Get") != std::string::npos);
    }
    for (const char* url : {"https://a\"b", "https://a\\b", "https://a\nb", "https://?x", "https://#x", "https://:443"}) CHECK(!http_url_ok(url));
    for (const char* url : {"https://a.example", "HTTPS://a.example/", "https://a.example:8443/x?e=a@b#c", "https://[::1]/"}) CHECK(http_url_ok(url));

    const auto bad = [](const std::string& call) {
        const Game g("var n = \"a\" + string.Break(\"b c\", 1)[0]\nvar r = " + call);
        HttpRequest q;
        CHECK(!g.rt->http()->take(q));
        if (g.error().find("http.") == std::string::npos) std::cerr << "accepted: " << call << " " << g.error() << "\n";
        CHECK(g.error().find("http.") != std::string::npos);
    };
    const std::string get = "http.Get(\"https://a.example\", ";
    bad(get + "[\"A\"])");
    bad(get + "[\"A b\", \"x\"])");
    bad(get + "[\"\", \"x\"])");
    bad(get + "[\"A\", \"é\"])");
    bad(get + "\"A: b\")");
    bad(get + "[\"Host\", \"b\"])");
    bad(get + "[\"content-length\", \"1\"])");
    bad("lua.Eval(\"stone.http.Get('https://a.example', { 'A', 'b' .. string.char(10) .. 'C: d' })\")");
    bad("http.Request(\"TRACE\", \"https://a.example\")");
    bad("http.Request(\"GET\", \"https://a.example\", \"body\")");
    bad("http.Post(\"https://a.example\", math)");
}

void without_network() {
    const std::string src = std::string("var n = \"\" + http.available\n") + kGet;
    Game g(src, false);
    CHECK_EQ(g.var("n"), "false");
    g.rt->step();
    CHECK(g.var("s").find("truefalse0") == 0 && g.var("s").size() > 12);
    HttpRequest q;
    CHECK(!g.rt->http()->take(q));
    CHECK_EQ(Game(src).var("n"), "true");
    // The samples of a page do not reach the network of the page.
    Game stage("?loc.begin\n  var p = ui.AddStage(ascii\n>`0,0,@http.available@\nasciiend)\n  p.w = 30\n  p.h = 4\n");
    for (int i = 0; i < 3; ++i) stage.rt->step();
    CHECK(stage.rt->screen().text().find("false") != std::string::npos);
}

std::string download(const std::string& name) {
    return "var r = http.Download(\"https://a.example/f\", \"" + name + "\")\nvar s\ns = \"\" + r.done + r.ok + r.error + r.text\nvar t = \"\"\n"
           "?file.Exists(\"" + name + "\")\n  t = file.Read(\"" + name + "\")\n";
}

void downloads() {
    const TempDir dir;
    Runtime::Options options;
    options.storage_dir = (dir.path / "data").string();
    fs::create_directories(dir.path / "a");
    fs::create_directories(dir.path / "b");
    const std::string a = (dir.path / "a/x.ss").string(), b = (dir.path / "b/x.ss").string();
    {
        Game g(download("fase.txt"), true, options, a);
        CHECK_EQ(g.var("t"), "");
        g.answer(200, "um\r\n");
        CHECK_EQ(g.var("s"), "truetrue");
        CHECK_EQ(g.var("t"), "um\n");
    }
    {   // an answer that is not the file keeps the old one
        Game g(download("fase.txt"), true, options, a);
        CHECK_EQ(g.var("t"), "um\n");
        g.answer(404, "nada");
        CHECK_EQ(g.var("s"), "truefalsenada");
        CHECK_EQ(g.var("t"), "um\n");
        Game f(download("fase.txt"), true, options, a);
        f.rt->http()->finish(f.taken().id, {200, {}, "meio", "caiu"});
        f.rt->step();
        CHECK_EQ(f.var("t"), "um\n");
    }
    CHECK_EQ(Game(download("fase.txt"), true, options, b).var("t"), "");  // the other game does not see it
    std::ofstream(dir.path / "a/fase.txt") << "do jogo";
    CHECK_EQ(Game(download("fase.txt"), true, options, a).var("t"), "do jogo");

    // A packaged game, and a sound that changes.
    Runtime::Options packed = options;
    packed.files = std::make_shared<const std::map<std::string, std::string>>();
    Game w("var s = null\nvar len = 0\nvar r = http.Download(\"https://a.example/f\", \"a.wav\")\nvar n = 1\n?r.done\n  s = audio.Load(\"a.wav\")\n"
           "  len = s.length\n  ?n = 1\n    n = 2\n    r = http.Download(\"https://a.example/f\", \"a.wav\")\n", true, packed);
    const auto wav = [](int frames) {
        Sound s;
        s.channels = 1;
        s.data.assign(static_cast<std::size_t>(frames), 0.0f);
        return write_wav(s);
    };
    w.answer(200, wav(44100));
    CHECK_EQ(w.error(), "");
    CHECK_EQ(w.var("len"), "1");
    w.answer(200, wav(88200));
    CHECK_EQ(w.var("len"), "2");
    CHECK(fs::exists(dir.path / "data/downloads/a.wav"));

    for (const char* name : {"", ".x", "../x", "a/b", "a\\b", "C:x", "/x"}) {
        CHECK(Game(std::string("var r = http.Download(\"https://a.example\", \"") + name + "\")", true, options).error().find("http.Download") !=
              std::string::npos);
    }
    Game none(download("fase.txt"));  // no folder for data
    none.answer(200, "x");
    CHECK(none.var("s").find("truefalse") == 0 && none.var("s").size() > 12);
}

}  // namespace

int main() {
    answers();
    headers_and_json();
    sends();
    queue();
    refuses();
    without_network();
    downloads();
    return finish("http");
}
