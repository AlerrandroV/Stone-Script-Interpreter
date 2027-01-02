#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "check.hpp"
#include "stone/runtime.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

struct Game {
    std::unique_ptr<Runtime> rt;
    std::string out, err;
    int code = 0;
};

Game play(const std::string& src, long frames, std::vector<Runtime::Press> presses = {}) {
    fs::path dir = make_temp_dir("mindstone-rt");
    fs::path file = dir / "game.ss";
    std::ofstream(file) << src;
    Runtime::Options o;
    o.seed = 7;
    Game g;
    g.rt = std::make_unique<Runtime>(o);
    Diagnostics d(file.string());
    if (!g.rt->load_file(file.string(), d)) {
        g.err = "syntax: " + d.items().front().message;
        g.code = -1;
    } else {
        std::ostringstream out, err;
        g.code = g.rt->run_headless(frames, presses, out, err);
        g.out = out.str();
        g.err = err.str();
    }
    fs::remove_all(dir);
    return g;
}

std::string glyph(const Screen& s, int x, int y) {
    std::string out;
    if (s.inside(x, y)) utf8_append(out, s.at(x, y).ch);
    return out;
}

void config_and_size() {
    Game g = play("config.width = 20\nconfig.height = 5\nconfig.fps = 60\nconfig.orientation = Vertical\n"
                  ">`0,0,@config.width@x@config.height@ @config.fps@ @config.orientation@ @screen.w@",
                  1);
    CHECK_EQ(g.rt->screen().width(), 20);
    CHECK_EQ(g.rt->screen().height(), 5);
    CHECK_EQ(g.out, std::string("20x5 60 vertical 20\n"));
    CHECK_EQ(g.rt->config().fps, 60);

    g = play("config.fps = 0", 1);
    CHECK(g.code == 1 && g.err.find("config.fps must be between 1 and 240") != std::string::npos);
    g = play("config.orientation = diagonal", 1);
    CHECK(g.err.find("\"horizontal\" or \"vertical\"") != std::string::npos);
    g = play("config.background = notacolor", 1);
    CHECK(g.err.find("is not a color") != std::string::npos);
    g = play("config = 3", 1);
    CHECK(g.err.find("read-only") != std::string::npos);
}

void prints() {
    Game g = play("config.width = 20\nconfig.height = 10\n>one\n>two\\nthree\n>`5,1,#red,ab\n>c0,0,C\n>o1,0,O\n"
                  ">`0,8,#rainFF,rain\n>`10,1,x#y",
                  1);
    const Screen& s = g.rt->screen();
    // Plain messages stack from the top-left; "\n" breaks lines.
    CHECK_EQ(glyph(s, 0, 0), std::string("o"));
    CHECK_EQ(glyph(s, 0, 1), std::string("t"));
    CHECK_EQ(glyph(s, 0, 2), std::string("t"));
    CHECK_EQ(glyph(s, 1, 2), std::string("h"));
    // Screen-relative print with a color.
    CHECK_EQ(glyph(s, 5, 1), std::string("a"));
    CHECK(s.at(5, 1).fg == (Rgb{255, 0, 0}));
    // Center and player-relative prints anchor at the screen center.
    CHECK_EQ(glyph(s, 10, 5), std::string("C"));
    CHECK_EQ(glyph(s, 11, 5), std::string("O"));
    // As far as a coordinate goes, and past it, is only off the screen.
    CHECK_EQ(play("config.width = 20\nconfig.height = 10\n>`2147483647,2147483647,ab\\ncd\n>c2147483647,2147483647,ab\n>ok", 1).rt->screen().text(), std::string("ok\n"));
    CHECK_EQ(play("config.width = 20\nconfig.height = 10\n>`2147483648,0,x\n>c-99999999999999999999,1,x\n>ok", 1).rt->screen().text(), std::string("ok\n"));
    // A long number in an ordinary message is text, whatever its first letter.
    CHECK_EQ(play("config.width = 30\nconfig.height = 10\n>o 5511987654321 ligou", 1).rt->screen().text(), std::string("o 5511987654321 ligou\n"));
    // Rainbow is not plain white.
    CHECK(s.at(0, 8).fg != (Rgb{255, 255, 255}));
    // '#' is transparent: the cell under it keeps what was there.
    CHECK_EQ(glyph(s, 10, 1), std::string("x"));
    CHECK_EQ(glyph(s, 11, 1), std::string(" "));
    CHECK_EQ(glyph(s, 12, 1), std::string("y"));
    // A '>h' that is not followed by coordinates is a plain message.
    g = play(">hello", 1);
    CHECK_EQ(g.out, std::string("hello\n"));
}

void ascii_and_draw() {
    Game g = play("config.width = 12\nconfig.height = 6\ndraw.Box(0, 0, 6, 4, #333333, 1)\ndraw.Bg(8, 0, #0000ff, 2, 2)\n"
                  ">`1,1,ascii\n#.\n(#)\nasciiend\n",
                  1);
    const Screen& s = g.rt->screen();
    CHECK_EQ(glyph(s, 0, 0), std::string("┌"));
    CHECK_EQ(glyph(s, 5, 3), std::string("┘"));
    CHECK_EQ(glyph(s, 2, 1), std::string("."));
    CHECK_EQ(glyph(s, 1, 2), std::string("("));
    CHECK_EQ(glyph(s, 2, 2), std::string(" "));  // inside of the box, kept by '#'
    CHECK(s.at(9, 1).has_bg && s.at(9, 1).bg == (Rgb{0, 0, 255}));
    CHECK(!s.at(10, 1).has_bg);

    // Negative styles leave the center transparent; GetSymbol reads the last frame.
    g = play("config.width = 10\nconfig.height = 5\n>`2,1,Z\ndraw.Box(0, 0, 6, 3, #ffffff, -2)\n"
             "var seen = \"\"\n?time = 1\n  seen = draw.GetSymbol(2, 1)\n>`7,0,@seen@",
             2);
    CHECK_EQ(glyph(g.rt->screen(), 0, 0), std::string("╔"));
    CHECK_EQ(glyph(g.rt->screen(), 2, 1), std::string("Z"));
    CHECK_EQ(glyph(g.rt->screen(), 7, 0), std::string("Z"));

    g = play("draw.Clear()\n>`0,0,a\ndraw.Clear()\n>`0,0,b", 1);
    CHECK_EQ(g.out, std::string("b\n"));
}

void frames_keys_and_loc() {
    Game g = play(">`0,0,@time@ @loc.begin@", 3);
    CHECK_EQ(g.out, std::string("2 false\n"));
    g = play("var b = 0\n?loc.begin\n  b++\n>`0,0,@b@", 3);
    CHECK_EQ(g.out, std::string("1\n"));

    // A press is "leftBegin" on its frame and "leftEnd" on the next one.
    g = play("var log = \"\"\nlog = log + \"[\" + key + \"]\"\n>`0,0,@log@", 3, {{1, 0}});
    CHECK_EQ(g.out, std::string("[][leftBegin][leftEnd]\n"));
    g = play("var n = 0\n?key = primaryBegin\n  n++\n?key = begin\n  n = n + 10\n>`0,0,@n@", 2, {{0, 4}});
    CHECK_EQ(g.out, std::string("11\n"));

    // loc.Leave() ends the program.
    g = play("?time = 2\n  loc.Leave()\n>`0,0,@time@", 50);
    CHECK_EQ(g.rt->frame(), 3L);
    CHECK_EQ(g.out, std::string("2\n"));
}

void errors_are_reported_once() {
    Game g = play("var n = 0\nn++\n>`0,0,@n@\n?n > 1\n  Boom()\n>`0,1,after", 4);
    CHECK_EQ(g.code, 1);
    CHECK_EQ(g.rt->errors().size(), std::size_t(1));  // same error each frame, listed once
    CHECK(g.err.find("game.ss:5:3: unknown function 'Boom'") != std::string::npos);
    CHECK_EQ(g.out, std::string("4\n"));  // what ran before the error is still drawn
}

void key_timing() {
    // Terminals without release events (SPEC: custom input).
    Keys k;
    k.press(0, 0.00, false);
    CHECK_EQ(k.text(), std::string("leftBegin"));
    k.end_frame();
    k.update(0.05);
    CHECK_EQ(k.text(), std::string("left"));
    // A second press 100 ms later is a new tap, not auto-repeat.
    k.press(0, 0.10, false);
    CHECK_EQ(k.text(), std::string("leftBegin leftEnd"));
    k.end_frame();
    // Holding: auto-repeat starts later and arrives every ~40 ms.
    k.press(0, 0.45, false);
    k.press(0, 0.49, false);
    k.press(0, 0.53, false);
    k.update(0.60);
    CHECK_EQ(k.text(), std::string("left"));
    // Once the repeats stop, the key is released.
    k.update(0.70);
    CHECK_EQ(k.text(), std::string("leftEnd"));
    k.end_frame();
    CHECK_EQ(k.text(), std::string(""));
    // With real release events (kitty protocol) there is no guessing.
    Keys p;
    p.press(1, 0.0, false);
    p.end_frame();
    p.release(1);
    CHECK_EQ(p.text(), std::string("rightEnd"));
    p.end_frame();
    p.press(1, 5.0, false);
    p.end_frame();
    p.update(9.0);  // held for seconds: still held
    CHECK_EQ(p.text(), std::string("right"));
    // Touch and gamepads: precise from the very first press.
    Keys t;
    t.set_precise(true);
    t.press(4, 0.0, false);
    t.end_frame();
    t.update(5.0);
    CHECK_EQ(t.text(), std::string("primary"));
    t.release(4);
    CHECK_EQ(t.text(), std::string("primaryEnd"));
}

// First row of the screen after one more frame.
std::string row0(Runtime& rt) {
    rt.step();
    std::string t = rt.screen().text();
    return t.substr(0, t.find('\n'));
}

void keyboard_and_gamepad() {
    fs::path dir = make_temp_dir("mindstone-input");
    fs::path file = dir / "input.ss";
    std::ofstream(file) <<
        "var log = \"\"\n"
        "log = \"\"\n"
        "?keyboard.Pressed(\"Space\")\n  log = log + \"P\"\n"
        "?keyboard.Down(\" \")\n  log = log + \"D\"\n"
        "?keyboard.Released(\"space\")\n  log = log + \"R\"\n"
        "log = log + \"[\" + keyboard.text + \"]\"\n"
        "?gamepad.Pressed(\"cross\")\n  log = log + \"x\"\n"
        "?gamepad.Down(\"a\")\n  log = log + \"d\"\n"
        "?gamepad.lx > 0.5\n  log = log + \">\"\n"
        "log = log + gamepad.count\n"
        ">`0,0,@log@\n";
    Runtime rt(Runtime::Options{});
    Diagnostics d(file.string());
    CHECK(rt.load_file(file.string(), d));

    CHECK_EQ(row0(rt), std::string("[]0"));
    rt.key_event("space", true);
    rt.text_event(" ");
    CHECK_EQ(row0(rt), std::string("PD[ ]0"));   // pressed this frame, and down
    CHECK_EQ(row0(rt), std::string("D[]0"));     // still held; text is per frame
    rt.key_event("SPACE", false);
    CHECK_EQ(row0(rt), std::string("R[]0"));     // released this frame
    CHECK_EQ(row0(rt), std::string("[]0"));
    rt.gamepad_connected(0, true, "Wireless Controller");
    rt.gamepad_button(0, "Cross", true);
    CHECK_EQ(row0(rt), std::string("[]xd1"));
    rt.gamepad_axis(0, Gamepad::LX, 0.9f);
    CHECK_EQ(row0(rt), std::string("[]d>1"));
    rt.gamepad_connected(0, false, "");          // unplugged: everything released
    CHECK_EQ(row0(rt), std::string("[]0"));

    fs::remove_all(dir);

    CHECK_EQ(normalize_key_name("-"), std::string("minus"));
    CHECK_EQ(normalize_key_name("Esc"), std::string("escape"));
    CHECK_EQ(normalize_key_name("ArrowUp"), std::string("up"));
    CHECK_EQ(normalize_button_name("Triangle"), std::string("y"));
    CHECK_EQ(normalize_button_name("options"), std::string("start"));
    CHECK_EQ(normalize_button_name("PS"), std::string("home"));
    CHECK_EQ(axis_index("R2"), int(Gamepad::R2));
    CHECK_EQ(axis_index("zz"), -1);
}

void input_api_errors_and_queries() {
    Game g = play("?gamepad.Axis(zz)\n  >x", 1);
    CHECK(g.err.find("unknown axis 'zz'") != std::string::npos);
    g = play(">`0,0,@gamepad.Down(a, 9)@", 1);
    CHECK(g.err.find("gamepad index must be 0 to 3") != std::string::npos);
    g = play(">`0,0,@keyboard.Held()@ @gamepad.connected@ @gamepad.IsConnected(2)@ [@gamepad.name@] @gamepad.r2@", 1);
    CHECK_EQ(g.out, std::string("[] false false [] 0\n"));
}

// A tap shorter than a frame still shows up as Pressed and Released.
void same_frame_tap() {
    fs::path dir = make_temp_dir("mindstone-tap");
    fs::path file = dir / "tap.ss";
    std::ofstream(file) << ">`0,0,@keyboard.Pressed(k)@ @keyboard.Released(k)@ @keyboard.Down(k)@ @keyboard.Held()@\n";
    Runtime rt(Runtime::Options{});
    Diagnostics d(file.string());
    CHECK(rt.load_file(file.string(), d));
    rt.key_event("k", true);
    rt.key_event("x", true);
    rt.key_event("k", false);
    CHECK_EQ(row0(rt), std::string("true true false [x]"));
    CHECK_EQ(row0(rt), std::string("false false false [x]"));
    fs::remove_all(dir);
}

} // namespace

void touch_screen() {
    fs::path dir = make_temp_dir("mindstone-touch");
    fs::path file = dir / "touch.ss";
    std::ofstream(file) <<
        "var log = \"\"\n"
        "log = \"\" + touch.count + \":\" + input.x + \",\" + input.y + \":\" + touch.x + \",\" + touch.y\n"
        "?touch.Pressed()\n  log = log + \" P\"\n"
        "?touch.Down()\n  log = log + \" D\"\n"
        "?touch.Released()\n  log = log + \" R\"\n"
        "?touch.Down(1)\n  log = log + \" d1@\" + touch.X(1) + \",\" + touch.Y(1) + \"<\" + touch.StartX(1) + \",\" + touch.StartY(1)\n"
        "?touch.In(0, 0, 10, 5)\n  log = log + \" in\"\n"
        "?touch.PressedIn(20, 10, 5, 5)\n  log = log + \" btn\"\n"
        "log = log + \" \" + sys.isMobile + \" \" + sys.os\n"
        ">`0,0,@log@\n";
    Runtime::Options o;
    o.os = "Android";
    o.mobile = true;
    Runtime rt(o);
    Diagnostics d(file.string());
    CHECK(rt.load_file(file.string(), d));

    CHECK_EQ(row0(rt), std::string("0:-1,-1:-1,-1 true Android"));
    rt.touch_event(Runtime::kTouchDown, 0, 3, 2);
    CHECK_EQ(row0(rt), std::string("1:3,2:3,2 P D in true Android"));
    rt.touch_event(Runtime::kTouchDown, 1, 21, 12);
    rt.touch_event(Runtime::kTouchMove, 1, 30, 14);
    CHECK_EQ(row0(rt), std::string("2:30,14:3,2 P D d1@30,14<21,12 in btn true Android"));
    rt.touch_event(Runtime::kTouchUp, 0, 4, 2);
    CHECK_EQ(row0(rt), std::string("1:4,2:30,14 D R d1@30,14<21,12 true Android"));
    rt.touch_event(Runtime::kTouchCancel, 0, 0, 0);
    CHECK_EQ(row0(rt), std::string("0:4,2:4,2 R true Android"));
    // A tap shorter than a frame is still seen, and moves without a touch
    // first are ignored.
    rt.touch_event(Runtime::kTouchMove, 5, 9, 9);
    rt.touch_event(Runtime::kTouchDown, 2, 6, 3);
    rt.touch_event(Runtime::kTouchUp, 2, 6, 3);
    CHECK_EQ(row0(rt), std::string("0:6,3:6,3 P R true Android"));

    fs::remove_all(dir);
}

void mouse() {
    fs::path dir = make_temp_dir("mindstone-mouse");
    fs::path file = dir / "mouse.ss";
    std::ofstream(file) <<
        "var log = \"\"\n"
        "log = \"\" + mouse.present + \" \" + mouse.x + \",\" + mouse.y + \" \" + input.x + \",\" + input.y + \" w\" + mouse.wheel\n"
        "?mouse.Pressed()\n  log = log + \" P\"\n"
        "?mouse.Down(\"Right\")\n  log = log + \" R\"\n"
        "?mouse.Released(\"left\")\n  log = log + \" L\"\n"
        "?mouse.In(10, 5, 3, 2)\n  log = log + \" in\"\n"
        ">`0,0,@log@\n";
    Runtime rt(Runtime::Options{});
    Diagnostics d(file.string());
    CHECK(rt.load_file(file.string(), d));

    CHECK_EQ(row0(rt), std::string("false -1,-1 -1,-1 w0"));
    rt.mouse_move(11, 6);
    rt.mouse_button("left", true);
    rt.mouse_wheel(1);
    rt.mouse_wheel(1);
    CHECK_EQ(row0(rt), std::string("true 11,6 11,6 w2 P in"));
    rt.mouse_button("left", false);
    rt.mouse_button("right", true);
    rt.mouse_move(2, 3);
    CHECK_EQ(row0(rt), std::string("true 2,3 2,3 w0 R L"));
    rt.touch_event(Runtime::kTouchDown, 0, 7, 8);  // input follows the last pointer
    CHECK_EQ(row0(rt), std::string("true 2,3 7,8 w0 R"));

    fs::remove_all(dir);
}

// What a variable, an argument or an array keeps of `time` and `key` is their
// value at that frame, not the live object.
// A function kept in a variable points back to its script: closing the runtime
// must still free both (the sanitizers report it if not).
void scripts_are_freed() {
    std::weak_ptr<Object> alive;
    {
        Runtime rt{Runtime::Options{}};
        Diagnostics d("t.ss");
        CHECK(rt.load_text("t.ss", "func F()\n  return 1\nvar f = F\nvar b\n?loc.begin\n  b = ui.AddButton()\n  b.SetPressed(F)\n", d));
        rt.step();
        CHECK_EQ(rt.last_error(), "");
        Value f;
        CHECK(rt.main().get_member(rt.interpreter(), "f", f, {}));
        CHECK(f.is_object());
        alive = f.as_object();
        CHECK(!alive.expired());
    }
    CHECK(alive.expired());
}

void time_is_kept_by_value() {
    Runtime rt{Runtime::Options{}};
    Diagnostics d("t.ss");
    CHECK(rt.load_text("t.ss",
                       "var start = time\nvar list = [time]\nvar arg\nvar k = key\n"
                       "var item = [7, 7]\nfunc Keep(t)\n  arg = t\n  item[0] = t\n  var v = 7\n  v = t\n  item[1] = v\nfunc Now()\n  return time\n"
                       "?loc.begin\n  Keep(time)\n"
                       ">`0,0,@time - start@ @time - list[0]@ @time - arg@ @time - item[0]@ @time - item[1]@ @Type(start)@ @Type(k)@ @Now()@ @time.year > 2000@",
                       d));
    for (int i = 0; i < 4; ++i) rt.step();
    CHECK_EQ(rt.last_error(), std::string());
    CHECK_EQ(rt.screen().text(), std::string("3 3 3 3 3 int string 3 true\n"));
}

int main() {
    time_is_kept_by_value();
    scripts_are_freed();
    key_timing();
    keyboard_and_gamepad();
    touch_screen();
    mouse();
    input_api_errors_and_queries();
    same_frame_tap();
    config_and_size();
    prints();
    ascii_and_draw();
    frames_keys_and_loc();
    errors_are_reported_once();
    return finish("runtime");
}
