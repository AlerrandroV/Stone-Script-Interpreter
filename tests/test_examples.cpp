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
    double num(const std::string& name) {
        Value v;
        rt->main().get_member(rt->interpreter(), name, v, SourceLoc{});
        return std::stod(rt->interpreter().to_text(v));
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

}  // namespace

int main() {
    test_cripta_aims_with_the_fire_button();
    if (g_failures == 0) std::cout << "examples: all tests passed\n";
    return g_failures == 0 ? 0 : 1;
}
