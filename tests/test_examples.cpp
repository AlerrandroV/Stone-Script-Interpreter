// Games of examples/ played with fingers, as on a phone.
#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>

#include "check.hpp"
#include "stone/runtime.hpp"

using namespace stone;

namespace {

struct Game {
    std::unique_ptr<Runtime> rt;

    explicit Game(const std::string& name) {
        const std::string path = std::string(MINDSTONE_SOURCE_DIR) + "/examples/" + name + ".ss";
        std::ifstream in(path, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), {});
        Runtime::Options o;
        o.seed = 3;
        rt = std::make_unique<Runtime>(o);
        rt->set_clipboard(true);
        Diagnostics d(name);
        CHECK(!text.empty() && rt->load_text(path, text, d));
        step();
    }
    void step(int n = 1) {
        for (int i = 0; i < n; ++i) rt->step();
        CHECK_EQ(rt->last_error(), "");
    }
    void down(int slot, int x, int y) { rt->touch_event(Runtime::kTouchDown, slot, x, y); step(); }
    void move(int slot, int x, int y) { rt->touch_event(Runtime::kTouchMove, slot, x, y); step(); }
    void up(int slot, int x, int y) { rt->touch_event(Runtime::kTouchUp, slot, x, y); step(); }
    std::string text(const std::string& name) {
        Value v;
        rt->main().get_member(rt->interpreter(), name, v, SourceLoc{});
        return rt->interpreter().to_text(v);
    }
    double num(const std::string& name) { return std::stod(text(name)); }
    void key(const std::string& name, int frames) {  // held for that long
        rt->key_event(name, true);
        step(frames);
        rt->key_event(name, false);
        step();
    }
};

// The fire button (98,21 19x9) also aims: hold it and drag, even out of it.
void test_cripta_aims_with_the_fire_button() {
    Game g("cripta");
    g.down(0, 60, 15);  // starts the game
    g.up(0, 60, 15);
    g.step(3);
    const double before = g.num("ang"), ammo = g.num("carga");
    g.down(0, 107, 25);
    CHECK_EQ(g.num("ang"), before);  // a tap alone does not turn
    CHECK_EQ(g.num("carga"), ammo - 1);
    g.move(0, 103, 25);
    const double left = g.num("ang");
    CHECK(left < before);
    g.move(0, 80, 25);  // out of the button: still aiming and firing
    CHECK(g.num("ang") < left);
    const double there = g.num("ang"), fired = g.num("carga");
    g.step(40);
    CHECK_EQ(g.num("ang"), there);  // the finger rests
    CHECK(g.num("carga") < fired);
    g.up(0, 80, 25);
    const double kept = g.num("carga");
    g.step(40);
    CHECK_EQ(g.num("carga"), kept);

    // Finer than the free side, to hit what is already in sight.
    const double a = g.num("ang");
    g.down(1, 60, 15);
    g.move(1, 64, 15);
    g.up(1, 64, 15);
    const double free_turn = g.num("ang") - a, b = g.num("ang");
    g.down(1, 107, 25);
    g.move(1, 111, 25);
    g.up(1, 111, 25);
    const double fire_turn = g.num("ang") - b;
    CHECK(fire_turn > 0 && fire_turn < free_turn);

    // The other finger walks meanwhile; the buttons above do not aim.
    const double x = g.num("px") + g.num("py");
    g.down(0, 20, 20);
    g.move(0, 20, 14);
    g.down(1, 107, 25);
    g.move(1, 109, 25);
    g.step(5);
    CHECK(std::abs(g.num("px") + g.num("py") - x) > 0.01);
    g.up(0, 20, 14);
    g.up(1, 109, 25);
    const double c = g.num("ang");
    g.down(2, 78, 2);
    g.move(2, 84, 2);
    CHECK_EQ(g.num("ang"), c);
}

// Runs a script on its own and gives a variable of it.
std::string ran(const std::string& source, const std::string& name) {
    Runtime rt(Runtime::Options{});
    Diagnostics d("copiado.ss");
    CHECK(rt.load_text("copiado.ss", source, d));
    rt.step();
    CHECK_EQ(rt.last_error(), "");
    Value v;
    rt.main().get_member(rt.interpreter(), name, v, SourceLoc{});
    return rt.interpreter().to_text(v);
}

// A tap shorter than a frame is a note all the same.
void test_piano_hears_quick_taps() {
    Game g("piano");
    std::string code;
    g.key("space", 1);
    g.rt->key_event("z", true);
    g.rt->key_event("z", false);
    g.step(19);
    g.rt->touch_event(Runtime::kTouchDown, 0, 11, 20);
    g.rt->touch_event(Runtime::kTouchUp, 0, 11, 20);
    g.step(19);
    g.key("space", 1);
    g.key("p", 1);
    CHECK(g.rt->take_copied(code));
    CHECK(code.find("[\"C4\", 0, 0, \"E4\"]") != std::string::npos);
}

void test_piano_records_and_copies_code() {
    Game g("piano");
    std::string code;
    g.key("p", 1);  // nothing yet
    CHECK(!g.rt->take_copied(code));

    // The rhythm is 0.1 s, 6 frames: C4 for 4 steps, a rest of 2, then a chord.
    g.key("space", 1);
    g.step(30);  // waiting for the first note does not count
    g.key("z", 23);
    g.step(12);
    g.rt->touch_event(Runtime::kTouchDown, 0, 11, 20);  // E4 and G4, with two fingers
    g.rt->touch_event(Runtime::kTouchDown, 1, 19, 20);
    g.step(12);
    g.rt->touch_event(Runtime::kTouchUp, 0, 11, 20);
    g.rt->touch_event(Runtime::kTouchUp, 1, 19, 20);
    g.step();
    g.key("space", 1);
    g.key("p", 1);
    CHECK(g.rt->take_copied(code));
    CHECK_EQ(code, "// Feita no Piano do mindstone\nvar musica = audio.Notes([\"C4\", \"-\", 0, [\"E4\", \"G4\"]], 0.2, \"chip\")\n"
                   "?loc.begin\n  musica.Play()\n");

    // What is copied runs, and is what the piano plays.
    CHECK_EQ(ran(code + "var pontos = musica.Samples()\n", "pontos"),
             ran("var pontos = audio.Notes([\"C4\", \"-\", 0, [\"E4\", \"G4\"]], 0.2).Samples()\n", "pontos"));
    g.key("enter", 1);
    CHECK(g.num("ouvindo") > 0);
    g.step(70);
    CHECK_EQ(g.text("ouvindo"), "-1");

    // Another timbre and rhythm change the code, not the recording.
    g.key("up", 1);
    g.key("p", 1);
    CHECK(g.rt->take_copied(code) && code.find("0.2, \"lead\")") != std::string::npos);
    g.key("down", 1);  // 0.15 s
    g.key("p", 1);
    CHECK(g.rt->take_copied(code) && code.find("\"C4\"") != std::string::npos);

    // A long recording breaks its line and stops by itself after a minute.
    g.key("space", 1);
    for (int i = 0; i < 150; ++i) g.key(i % 3 ? "s" : "i", 9 + i % 7);
    for (int i = 0; i < 1900; ++i) g.step();
    CHECK_EQ(g.text("gravando"), "false");
    g.key("p", 1);
    CHECK(g.rt->take_copied(code));
    CHECK(code.find("\n^ ") != std::string::npos && code.find("C#4") != std::string::npos && code.find("C6") != std::string::npos);
    CHECK(std::stod(ran(code + "var tamanho = musica.length\n", "tamanho")) <= 60);
    g.key("enter", 1);
    g.step(60);

    g.key("l", 1);
    g.key("p", 1);
    CHECK(!g.rt->take_copied(code));
}

// Sliding a finger plays the keys it passes, and letting go stops the note.
void test_piano_slides() {
    Game g("piano");
    g.step(30);
    g.down(0, 3, 20);  // C
    CHECK(g.text("agora").find("true") != std::string::npos);
    const auto playing = [&](int t) {
        Value v;
        g.rt->main().get_member(g.rt->interpreter(), "agora", v, SourceLoc{});
        return g.rt->interpreter().to_text(v).find("true") != std::string::npos && g.num("tecla") == t;
    };
    CHECK(playing(0));
    g.move(0, 7, 20);  // D
    CHECK(playing(2));
    g.move(0, 5, 10);  // C#, the black key between them
    CHECK(playing(1));
    g.up(0, 5, 10);
    CHECK(g.text("agora").find("true") == std::string::npos);
    g.key("left", 1);
    CHECK_EQ(g.num("oitava"), 3);
    for (int i = 0; i < 12; ++i) g.key("left", 1);
    g.key("z", 3);  // the lowest and the highest notes exist
    for (int i = 0; i < 12; ++i) g.key("right", 1);
    g.key("i", 3);
}

}  // namespace

int main() {
    test_piano_hears_quick_taps();
    test_piano_records_and_copies_code();
    test_piano_slides();
    test_cripta_aims_with_the_fire_button();
    if (g_failures == 0) std::cout << "examples: all tests passed\n";
    return g_failures == 0 ? 0 : 1;
}
