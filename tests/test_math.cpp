// The advanced functions of `math` (SPEC 14.2).
#include <cmath>
#include <limits>

#include "check.hpp"
#include "stone/interpreter.hpp"
#include "stone/natives.hpp"

using namespace stone;

namespace {

struct TestHost : Host {
    std::string out;
    void print(Interpreter&, const std::string& text, SourceLoc) override { out += (out.empty() ? "" : "|") + text; }
    void command(Interpreter&, const std::string&, const std::string&, SourceLoc) override {}
};

// What the script prints, or "ERROR: …". keep(x) leaves x in `kept`.
std::string run(const std::string& src, double* kept = nullptr) {
    TestHost host;
    Interpreter in(host, {});
    register_stdlib(in);
    in.set_global("keep", Value::object(std::make_shared<NativeFunction>("keep", [&](Interpreter& in, std::vector<Value>& a, SourceLoc loc) {
        const double d = arg_number(in, a.at(0), "keep", loc);
        if (kept) *kept = d;
        return Value::null();
    })));
    Diagnostics d("t.ss");
    auto inst = in.load_main("t.ss", src, d);
    if (!inst) return "ERROR: syntax: " + d.items().front().message;
    try {
        in.run_frame(*inst);
    } catch (const RuntimeError& e) {
        return std::string("ERROR: ") + e.what();
    }
    return host.out;
}

std::string show(const std::string& expr) { return run(">@" + expr + "@"); }

double num(const std::string& expr) {
    double d = std::numeric_limits<double>::quiet_NaN();
    const std::string out = run("keep(" + expr + ")", &d);
    if (!out.empty()) std::cerr << "  " << expr << ": " << out << '\n';
    return d;
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

// The expression is an error that names the function and says `why`.
bool refuses(const std::string& expr, const std::string& why) {
    const std::string got = show(expr);
    if (got.rfind("ERROR: ", 0) == 0 && got.find(expr.substr(0, expr.find('('))) != std::string::npos &&
        got.find(why) != std::string::npos) {
        return true;
    }
    std::cerr << "  " << expr << " gave: " << got << '\n';
    return false;
}

void numbers() {
    CHECK(near(num("math.Sinh(1)"), 1.1752011936438014));
    CHECK(near(num("math.Cosh(1)"), 1.5430806348152437));
    CHECK(near(num("math.Tanh(1)"), 0.7615941559557649));
    CHECK(near(num("math.Asinh(1)"), 0.881373587019543));
    CHECK(near(num("math.Acosh(2)"), 1.3169578969248166));
    CHECK(near(num("math.Atanh(0.5)"), 0.5493061443340548));
    CHECK_EQ(show("math.Hypot(3, 4)"), "5");
    CHECK_EQ(show("math.Mod(-1, 10)"), "9");
    CHECK_EQ(show("math.Mod(1, -10)"), "-9");
    CHECK_EQ(show("math.Mod(-0.5, 2)"), "1.5");
    CHECK_EQ(show("math.Mod(0.0 - 1 / math.Pow(10, 30), 360)"), "0");  // rounds to 360, which is 0
    CHECK_EQ(show("Type(math.Mod(7, 3))"), "int");
    CHECK(refuses("math.Mod(1, 0)", "zero"));
    CHECK_EQ(show("math.Fract(-0.25)"), "0.75");
    CHECK_EQ(show("math.InverseLerp(10, 20, 15)"), "0.5");
    CHECK_EQ(show("math.InverseLerp(5, 5, 7)"), "0");
    CHECK_EQ(show("math.Remap(5, 0, 10, 100, 200)"), "150");
    CHECK_EQ(show("math.Remap(5, 3, 3, 100, 200)"), "100");
    CHECK_EQ(show("math.MoveTowards(0, 10, 3)"), "3");
    CHECK_EQ(show("math.MoveTowards(9, 10, 3)"), "10");
    CHECK_EQ(show("math.MoveTowards(0, -10, 3)"), "-3");
}

// From 350 to 10 degrees there are 20, not -340.
void angles() {
    CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.DeltaAngle(math.ToRad(350), math.ToRad(10))))"), "20");
    CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.DeltaAngle(math.ToRad(10), math.ToRad(350))))"), "-20");
    CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.LerpAngle(math.ToRad(350), math.ToRad(10), 0.5)))"), "360");
    CHECK(near(num("math.DeltaAngle(0, math.pi)"), 3.14159265358979323846));
}

} // namespace

int main() {
    numbers();
    angles();
    return finish("math");
}
