// The ui namespace (SPEC 15.13), file and web, driven like a host does.
#include <fstream>
#include <map>
#include <memory>

#include "check.hpp"
#include "stone/runtime.hpp"

using namespace stone;

namespace {

struct Game {
    std::unique_ptr<Runtime> rt;

    explicit Game(const std::string& src, std::map<std::string, std::string> files = {}, bool web = false) {
        files["main.ss"] = "config.width = 40\nconfig.height = 12\n" + src;
        Runtime::Options o;
        o.config.width = 40;
        o.config.height = 12;
        o.web = web;
        o.files = std::make_shared<const std::map<std::string, std::string>>(files);
        rt = std::make_unique<Runtime>(o);
        Diagnostics d("main.ss");
        if (!rt->load_text("bundle:/main.ss", files["main.ss"], d)) {
            std::cerr << "syntax: " << d.items().front().loc.line << ": " << d.items().front().message << "\n";
            ++g_failures;
            throw std::runtime_error("syntax");
        }
        step();
    }
    void step(int n = 1) {
        for (int i = 0; i < n; ++i) rt->step();
    }
    std::string row(int y) const {
        std::string s;
        for (int x = 0; x < rt->screen().width(); ++x) utf8_append(s, rt->screen().at(x, y).ch);
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
    }
    void tap(int x, int y) {
        rt->touch_event(Runtime::kTouchDown, 0, x, y);
        step();
        rt->touch_event(Runtime::kTouchUp, 0, x, y);
        step();
    }
    std::string var(const std::string& name) {
        Value v;
        rt->main().get_member(rt->interpreter(), name, v, SourceLoc{});
        return rt->interpreter().to_text(v);
    }
    std::string error() const { return rt->last_error(); }
};

const char* const kCorner = "  c.anchor = top_left\n  c.dock = top_left\n";

void test_layout() {
    Game g("var c\n?loc.begin\n  c = ui.AddPanel()\n  c.w = 10\n  c.h = 3\n" + std::string(kCorner) +
           "  c.x = 2\n  c.y = 1\n  var t = ui.AddText(\"oi\")\n  t.anchor = top_left\n  t.dock = top_left\n"
           "  t.x = 1\n  t.y = 1\n  c.Add(t)\nvar ax = 0\nax = c.children[0].absoluteX\n");
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.row(1), "  ┌────────┐");
    CHECK_EQ(g.row(2), "  │oi      │");
    CHECK_EQ(g.row(3), "  └────────┘");
    CHECK_EQ(g.var("ax"), "3");
}

void test_centered_by_default() {
    Game g("?loc.begin\n  var c = ui.AddPanel()\n  c.w = 10\n  c.h = 4\n");
    CHECK_EQ(g.row(4), "               ┌────────┐");  // (40 - 10) / 2, (12 - 4) / 2
    Game right("?loc.begin\n  var c = ui.AddPanel()\n  c.w = 10\n  c.h = 3\n  c.anchor = bottom_right\n"
               "  c.dock = bottom_right\n");
    CHECK_EQ(right.row(11), std::string(30, ' ') + "└────────┘");
}

void test_text_markup() {
    Game g("var c\nvar went = \"\"\nfunc Go(t, d)\n  went = d\n?loc.begin\n"
           "  c = ui.AddText(\"a [color=#red]b[/color] [link=x/y]ir[/link] a[0] [raw=12][color=#red] #1\")\n" +
           std::string(kCorner) + "  c.SetLinked(Go)\n");
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.row(0), "a b ir a[0] [color=#red] #1");
    CHECK(g.rt->screen().at(2, 0).fg == (Rgb{255, 0, 0}));
    CHECK(g.rt->ui().clickable_at(4, 0));
    CHECK(!g.rt->ui().clickable_at(0, 0));
    g.tap(5, 0);
    CHECK_EQ(g.var("went"), "x/y");
}

void test_wrap_and_lines() {
    Game g("var n = 0\nvar l = \"\"\n?loc.begin\n  var c = ui.AddText(\"um dois tres abcdefghijkl\")\n  c.w = 8\n" +
           std::string(kCorner) + "  n = c.Fit()\n  l = string.Join(\"|\", c.lines)\n");
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.var("l"), "um dois|tres|abcdefgh|ijkl");
    CHECK_EQ(g.var("n"), "4");
}

void test_button() {
    Game g("var log = \"\"\nvar c\nfunc Down()\n  log = log + \"d\"\nfunc Up(b)\n  log = log + \"u\"\n"
           "func Pressed(b)\n  ?b = c\n    log = log + \"p\"\n?loc.begin\n  c = ui.AddButton()\n  c.text = Ok\n  c.h = 3\n" +
           std::string(kCorner) + "  c.SetDown(Down)\n  c.SetUp(Up)\n  c.SetPressed(Pressed)\n");
    CHECK_EQ(g.row(1), "│    Ok    │");
    g.tap(3, 1);
    CHECK_EQ(g.var("log"), "dup");
    g.tap(30, 5);  // outside
    CHECK_EQ(g.var("log"), "dup");
    // Lifted away from the button: not a click.
    g.rt->touch_event(Runtime::kTouchDown, 0, 3, 1);
    g.step();
    g.rt->touch_event(Runtime::kTouchMove, 0, 30, 5);
    g.rt->touch_event(Runtime::kTouchUp, 0, 30, 5);
    g.step();
    CHECK_EQ(g.var("log"), "dupd");
}

void test_removed_in_its_callback() {
    Game g("var c\nvar n = 0\nfunc Gone(b)\n  ui.Clear()\n  c = null\n  n++\n?loc.begin\n  c = ui.AddButton()\n" +
           std::string(kCorner) + "  c.SetPressed(Gone)\n");
    g.tap(2, 2);
    g.step(2);
    CHECK_EQ(g.var("n"), "1");
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.rt->screen().text(), "");
}

void test_panel_covers_what_is_behind() {
    Game g("var n = 0\nfunc P()\n  n++\n?loc.begin\n  var c = ui.AddButton()\n" + std::string(kCorner) +
           "  c.SetPressed(P)\n  var top = ui.AddPanel()\n  top.anchor = top_left\n  top.dock = top_left\n");
    g.tap(3, 2);
    CHECK_EQ(g.var("n"), "0");
}

void test_scroll() {
    std::string src = "var c\nvar hits = 0\nvar b\nfunc P()\n  hits++\n?loc.begin\n  c = ui.AddScroll()\n  c.w = 20\n  c.h = 4\n" +
                      std::string(kCorner) +
                      "  for i = 0..9\n    b = ui.AddButton()\n    b.h = 1\n    b.y = i\n    b.text = \"linha\" + i\n"
                      "    b.anchor = top_left\n    b.dock = top_left\n    b.SetPressed(P)\n    c.Add(b)\n"
                      "var y = 0\nvar m = 0\ny = c.scrollY\nm = c.maxScroll\n";
    Game g(src);
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.var("m"), "6");
    CHECK(g.row(0).find("linha0") != std::string::npos);
    CHECK_EQ(g.row(4), "");
    g.rt->mouse_move(3, 2);
    g.rt->mouse_wheel(-1);
    g.step();
    CHECK_EQ(g.var("y"), "3");
    CHECK(g.row(0).find("linha3") != std::string::npos);
    g.rt->mouse_wheel(-9);
    g.step();
    CHECK_EQ(g.var("y"), "6");
    g.rt->mouse_wheel(9);
    g.step();
    // Dragging scrolls and does not press the button under the finger.
    g.rt->touch_event(Runtime::kTouchDown, 0, 3, 3);
    g.step();
    g.rt->touch_event(Runtime::kTouchMove, 0, 3, 1);
    g.step();
    CHECK_EQ(g.var("y"), "2");
    g.rt->touch_event(Runtime::kTouchUp, 0, 3, 1);
    g.step();
    CHECK_EQ(g.var("hits"), "0");
}

void test_input() {
    Game g("var c\nvar sent = \"\"\nvar typing = false\nfunc Sent(i, t)\n  sent = t\n?loc.begin\n  c = ui.AddInput()\n" +
           std::string(kCorner) + "  c.placeholder = \"buscar\"\n  c.SetSubmitted(Sent)\ntyping = ui.typing\n");
    CHECK_EQ(g.row(1), "│buscar            │");
    CHECK(g.rt->ui().input_at(3, 1));
    g.tap(3, 1);
    g.rt->text_event("olá");
    g.step();
    CHECK_EQ(g.var("typing"), "true");
    g.rt->key_event("backspace", true);
    g.step();
    g.rt->key_event("backspace", false);
    g.rt->key_event("enter", true);
    g.step();
    CHECK_EQ(g.var("sent"), "ol");
    g.rt->key_event("enter", false);
    g.rt->key_event("escape", true);
    g.step();
    CHECK_EQ(g.var("typing"), "false");
}

void test_list_tabs_table() {
    Game g("var c\nvar t\nvar at = \"\"\nfunc Ch(l, i)\n  at = at + i\n?loc.begin\n  c = ui.AddList()\n" + std::string(kCorner) +
           "  c.h = 2\n  c.items = [um, dois, tres]\n  c.SetChanged(Ch)\n  t = ui.AddTabs()\n  t.items = [A, B]\n"
           "  t.anchor = top_left\n  t.dock = top_left\n  t.y = 3\n  t.SetChanged(Ch)\n  var b = ui.AddTable()\n"
           "  b.rows = [[x, valor], [1, dois]]\n  b.anchor = top_left\n  b.dock = top_left\n  b.y = 5\n");
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.row(1), " dois");
    g.tap(2, 1);
    g.tap(5, 3);
    CHECK_EQ(g.var("at"), "11");
    CHECK_EQ(g.row(3), " A   B");
    CHECK_EQ(g.row(5), "┌───┬───────┐");
    CHECK_EQ(g.row(6), "│ x │ valor │");
    CHECK_EQ(g.row(7), "├───┼───────┤");
    CHECK_EQ(g.row(8), "│ 1 │ dois  │");
}

void test_anim_canvas_style() {
    Game g("var c\n?loc.begin\n  c = ui.AddAnim(ascii\nA\n%%\nB\nasciiend)\n  c.duration = 4\n  c.loop = true\n  c.Play()\n" +
           std::string(kCorner) +
           "  var v = ui.AddCanvas()\n  v.anchor = top_right\n  v.dock = top_right\n  v.w = 2\n  v.h = 1\n"
           "  for x = 0..v.w\n    v.Set(x, 0, #red, #0000ff, X)\n  var p = ui.AddPanel()\n  p.w = 3\n  p.h = 3\n"
           "  p.style = ui.AddStyle(\"\n^123\n^456\n^789\")\n  ?p.style ! 9 | ui.AddStyle(\"123456789\") ! 9\n    ui.Clear()\n");
    CHECK_EQ(g.error(), "");
    CHECK_EQ(g.row(0).substr(0, 1), "A");
    CHECK(g.rt->screen().at(39, 0).ch == U'X');
    CHECK(g.rt->screen().at(39, 0).bg == (Rgb{0, 0, 255}));
    CHECK_EQ(g.row(4), std::string(18, ' ') + "123");
    g.step();
    CHECK_EQ(g.row(0).substr(0, 1), "B");
    g.step(2);
    CHECK_EQ(g.row(0).substr(0, 1), "A");
}

void test_stage() {
    Game g("var c\n?loc.begin\n  c = ui.AddStage(file.Read(\"demo.ss\"))\n  c.w = 20\n  c.h = 5\n" + std::string(kCorner) +
               "var err = \"\"\nerr = c.error\n",
           {{"demo.ss", "var u = import util\nvar n = 0\nvar k = 0\nn++\n?key = leftBegin\n  k++\n>`0,0,@u.Oi()@ @k@\n"},
            {"util.ss", "func Oi()\n  return \"oi\"\n"}});
    g.step(3);
    CHECK_EQ(g.var("err"), "");
    CHECK_EQ(g.row(0), "oi 0");
    g.rt->keys().press(0, 0, false);
    g.step();
    CHECK_EQ(g.row(0), "oi 0");  // no focus, no keys
    g.rt->keys().release(0);
    g.step();
    g.tap(1, 1);
    CHECK(g.rt->ui().typing());
    g.rt->keys().press(0, 0, false);
    g.step();
    CHECK_EQ(g.row(0), "oi 1");
}

// A stage can be smaller than the smallest screen of a game (10x5).
void test_small_stage() {
    Game g(std::string("var c\n?loc.begin\n  c = ui.AddStage(file.Read(\"demo.ss\"))\n  c.w = 6\n  c.h = 2\n") + kCorner,
           {{"demo.ss", ">`0,0,@screen.w@x@screen.h@\n>`0,1,down\n"}});
    g.step(3);
    CHECK_EQ(g.row(0), "6x2");
    CHECK_EQ(g.row(1), "down");
}

void test_stage_errors_stay_inside() {
    Game g("var c\n?loc.begin\n  c = ui.AddStage(\"var x = 1 / 0\")\n  c.w = 30\n  c.h = 3\n" + std::string(kCorner));
    g.step(3);
    CHECK_EQ(g.error(), "");
    CHECK(g.row(2).find("division by zero") != std::string::npos);
    Game bad("?loc.begin\n  var c = ui.AddStage(\"?(\")\n  c.w = 30\n  c.h = 3\n" + std::string(kCorner));
    CHECK_EQ(bad.error(), "");
    CHECK(!bad.row(2).empty());
    // A stage that makes stages of itself stops at the third.
    Game deep("?loc.begin\n  var c = ui.AddStage(file.Read(\"main.ss\"))\n  c.w = 40\n  c.h = 12\n");
    deep.step(6);
    CHECK_EQ(deep.error(), "");
}

void test_errors() {
    CHECK(Game("?loc.begin\n  var p = ui.AddPanel()\n  p.Add(p)\n").error().find("inside itself") != std::string::npos);
    CHECK(Game("?loc.begin\n  ui.AddPanel().anchor = meio\n").error().empty() == false);
    CHECK(Game("?loc.begin\n  var b = ui.AddButton()\n  b.SetPressed(NaoExiste)\n").error().find("expects a function") !=
          std::string::npos);
}

void test_file() {
    Game g("var t = file.Read(\"docs/a.md\")\nvar no = file.Exists(\"docs/b.md\")\n", {{"docs/a.md", "um\r\ndois"}});
    CHECK_EQ(g.var("t"), "um\ndois");
    CHECK_EQ(g.var("no"), "false");
    for (const char* bad : {"../x", "/etc/passwd", "a/../../b", "C:x", "a\\\\b"}) {
        CHECK(Game("var t = file.Read(\"" + std::string(bad) + "\")\n").error().find("not a path inside") != std::string::npos);
    }
}

void test_web() {
    const std::string src = "var ok = false\n?time = 1\n  ok = web.Open(\"https://exemplo.com\")\n  web.path = \"/guia\"\n"
                            "var p = \"\"\np = web.path\n";
    Game page(src, {}, true);
    page.step();
    CHECK_EQ(page.var("ok"), "true");
    auto r = page.rt->take_requests();
    CHECK_EQ(r.size(), 2u);
    CHECK_EQ(r[0].first + " " + r[0].second, "open https://exemplo.com");
    CHECK_EQ(r[1].first + " " + r[1].second, "path /guia");
    page.rt->set_web_path("/outra");  // the back button
    page.step();
    CHECK_EQ(page.var("p"), "/outra");
    CHECK(page.rt->take_requests().empty());
    Game pc(src);
    pc.step();
    CHECK_EQ(pc.var("ok"), "false");
    CHECK_EQ(pc.var("p"), "/guia");
    CHECK(pc.rt->take_requests().empty());
    // The reader's language, for scripts with more than one.
    const std::string lang = "var l = web.language\n?time > 0\n  l = web.language\n";
    Game reader(lang, {}, true);
    CHECK_EQ(reader.var("l"), "");
    reader.rt->set_web_language("ru-RU");
    reader.step();
    CHECK_EQ(reader.var("l"), "ru-RU");
    CHECK(Game("web.language = \"en\"\n").error().empty() == false);
    CHECK(Game("web.Open(\"javascript:alert(1)\")\n").error().find("only opens") != std::string::npos);
}

void test_fit() {
    std::map<std::string, std::string> files{{"main.ss", "config.fit = true\n>`0,0,@screen.w@x@screen.h@\n"}};
    Runtime::Options o;
    o.files = std::make_shared<const std::map<std::string, std::string>>(files);
    Runtime rt(o);
    Diagnostics d("main.ss");
    CHECK(rt.load_text("bundle:/main.ss", files["main.ss"], d));
    rt.set_view(64, 20);
    rt.step();
    rt.step();
    CHECK_EQ(rt.screen().text(), "64x20\n");
    rt.set_view(3, 1000);  // kept within the limits of config
    rt.step();
    CHECK_EQ(rt.screen().text(), "10x200\n");
}

// sys.Copy: the clipboard of whatever runs the game, if it has one.
void test_copy() {
    for (const bool clipboard : {true, false}) {
        Runtime rt(Runtime::Options{});
        rt.set_clipboard(clipboard);
        Diagnostics d("main.ss");
        CHECK(rt.load_text("main.ss", "var ok = sys.Copy(\"olá \" + 1)\n>`0,0,@ok@\n", d));
        rt.step();
        CHECK_EQ(rt.last_error(), "");
        std::string text;
        CHECK_EQ(rt.take_copied(text), clipboard);
        CHECK_EQ(text, std::string(clipboard ? "olá 1" : ""));
        CHECK(!rt.take_copied(text));
        CHECK(rt.screen().at(0, 0).ch == (clipboard ? U't' : U'f'));
    }
}

} // namespace

int main() {
    test_copy();
    test_layout();
    test_centered_by_default();
    test_text_markup();
    test_wrap_and_lines();
    test_button();
    test_removed_in_its_callback();
    test_panel_covers_what_is_behind();
    test_scroll();
    test_input();
    test_list_tabs_table();
    test_anim_canvas_style();
    test_stage();
    test_small_stage();
    test_stage_errors_stay_inside();
    test_errors();
    test_file();
    test_web();
    test_fit();
    return finish("ui");
}
