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
    CHECK_EQ(show("math.MoveTowards(0, 10, -3)"), "0");  // a speed that fell below zero does not shake the thing
    CHECK_EQ(show("math.MoveTowards(3, 3, -1)"), "3");
}

// From 350 to 10 degrees there are 20, not -340.
void angles() {
    CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.DeltaAngle(math.ToRad(350), math.ToRad(10))))"), "20");
    CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.DeltaAngle(math.ToRad(10), math.ToRad(350))))"), "-20");
    CHECK_EQ(show("math.RoundToInt(math.ToDeg(math.LerpAngle(math.ToRad(350), math.ToRad(10), 0.5)))"), "360");
    CHECK(near(num("math.DeltaAngle(0, math.pi)"), 3.14159265358979323846));
}

void vectors() {
    CHECK_EQ(show("math.Add([1, 2], [3, 4])"), "[4, 6]");
    CHECK_EQ(show("math.Sub([1, 2], [3, 4])"), "[-2, -2]");
    CHECK_EQ(show("math.Scale([1, 2], 3)"), "[3, 6]");
    CHECK_EQ(show("math.Scale([1, 2], 0.5)"), "[0.5, 1]");
    CHECK_EQ(show("math.Dot([1, 2, 3], [4, 5, 6])"), "32");
    CHECK_EQ(show("Type(math.Dot([1, 2], [3, 4]))"), "int");
    CHECK_EQ(show("math.Dot([2147483647, 1], [2, 0]) > 4000000000.0"), "true");
    CHECK_EQ(show("math.Cross([1, 0], [0, 1])"), "1");
    CHECK_EQ(show("math.Cross([1, 0, 0], [0, 1, 0])"), "[0, 0, 1]");
    CHECK_EQ(show("math.Length([3, 4])"), "5");
    CHECK_EQ(show("math.Distance([1, 1], [4, 5])"), "5");
    CHECK_EQ(show("math.Distance(1, 1, 4, 5)"), "5");
    CHECK_EQ(show("math.Normalize([3, 4])"), "[0.6, 0.8]");
    CHECK_EQ(show("math.Normalize([0, 0])"), "[0, 0]");
    CHECK(near(num("math.Angle([1, 0], [0, 2])"), 1.5707963267948966));
    CHECK_EQ(show("math.Angle([0, 0], [1, 0])"), "0");
    CHECK(near(num("math.Rotate([1, 0], math.pi / 2)[1]"), 1));
}

void vectors_refuse_what_makes_no_sense() {
    CHECK(refuses("math.Dot([1, \"a\"], [1, 2])", "string"));
    CHECK(refuses("math.Add([1], [1, 2])", "1 and 2"));
    CHECK(refuses("math.Dot(1, 2)", "array"));
    CHECK(refuses("math.Cross([1], [2])", "2 or 3"));
    CHECK(refuses("math.Add([null], [1])", "null"));
    CHECK(refuses("math.Rotate([1, 2, 3], 1)", "2"));
    CHECK(refuses("math.Distance(1, 1, 4)", "argument"));
    CHECK(refuses("math.Length([[1]])", "array"));
}

void arguments_stay_the_same() {
    CHECK_EQ(run("var a = [3, 4]\nvar b = math.Normalize(a)\nb = math.Scale(a, 2)\nb = math.Add(a, a)\nb.Add(1)\n>@a@"),
             "[3, 4]");
    CHECK_EQ(run("var m = [[2, 0], [0, 4]]\nvar t = math.Transpose(m)\nt[0].Add(9)\nt = math.Inverse(m)\nt = math.Det(m)\n>@m@"),
             "[[2, 0], [0, 4]]");
}

void matrices() {
    CHECK_EQ(show("math.Identity(2)"), "[[1, 0], [0, 1]]");
    CHECK_EQ(show("math.Transpose([[1, 2, 3], [4, 5, 6]])"), "[[1, 4], [2, 5], [3, 6]]");
    CHECK_EQ(show("math.MatMul([[1, 2], [3, 4]], [[5, 6], [7, 8]])"), "[[19, 22], [43, 50]]");
    CHECK_EQ(show("math.MatMul([[1, 2], [3, 4]], [5, 6])"), "[17, 39]");
    CHECK_EQ(show("math.Det([[1, 2], [3, 4]])"), "-2");
    CHECK_EQ(show("Type(math.Det([[1, 2], [3, 4]]))"), "int");
    CHECK_EQ(show("math.Det([[0, 1], [1, 0]])"), "-1");
    CHECK_EQ(show("math.Det([[1, 2], [2, 4]])"), "0");
    CHECK_EQ(show("math.Det([[0.001, 0], [0, 0.001]]) > 0"), "true");
    CHECK_EQ(show("math.Inverse([[2, 0], [0, 4]])"), "[[0.5, 0], [0, 0.25]]");
    CHECK_EQ(show("math.MatMul(math.Inverse([[0, 2], [4, 0]]), [[0, 2], [4, 0]])"), "[[1, 0], [0, 1]]");
    CHECK_EQ(show("math.Inverse([[1, 2], [2, 4]])"), "null");
    CHECK_EQ(show("math.Inverse([[0, 0], [0, 0]])"), "null");
    // The determinant is too small for a number, but the inverse exists.
    CHECK_EQ(run("var m = math.Identity(200)\nfor i = 0..199\n  m[i].Emplace(i, 0.001)\nvar inv = math.Inverse(m)\n>@inv[199][199]@"),
             "1000");
    CHECK(refuses("math.Transpose([[1, 2], [3]])", "same size"));
    CHECK(refuses("math.Transpose([1, 2])", "array"));
    CHECK(refuses("math.Transpose([])", "empty"));
    CHECK(refuses("math.Transpose([[]])", "empty"));
    CHECK(refuses("math.Det([[1, 2, 3], [4, 5, 6]])", "square"));
    CHECK(refuses("math.Inverse([[1, 2, 3], [4, 5, 6]])", "square"));
    CHECK(refuses("math.MatMul([[1, 2]], [[1, 2]])", "2 columns"));
    CHECK(refuses("math.MatMul([[1, 2]], [1, 2, 3])", "2 columns"));
    CHECK(refuses("math.Identity(0)", "1 to 256"));
    CHECK(refuses("math.Identity(257)", "1 to 256"));
}

void noise() {
    CHECK_EQ(show("math.Noise(3)"), "0");
    CHECK_EQ(show("math.Noise(3, -2)"), "0");
    CHECK_EQ(show("math.Noise(3, -2, 5)"), "0");
    for (const std::string call : {"math.Noise(x)", "math.Noise(x, y)", "math.Noise(x, y, 0.4)", "math.Fractal(x, y, 5)"}) {
        const std::string loop = "var lo = 9.0\nvar hi = -9.0\nvar same = true\nvar x = 0\nvar y = 0\nvar n = 0\nfor i = 0..270\n  for j = 0..36\n"
                                 "    x = i * 0.37 - 50\n    y = j * 2.71 - 50\n    n = " + call + "\n"
                                 "    lo = math.Min(lo, n)\n    hi = math.Max(hi, n)\n    ?n ! " + call + "\n      same = false\n";
        CHECK_EQ(run(loop + ">@lo >= -1 & lo < -0.3 & hi <= 1 & hi > 0.3 & same@"), "true");
    }
    // A map made on one system is the same on all of them, to the last bit.
    CHECK(num("math.Noise(0.3)") == -0.58943323839709749);
    CHECK(num("math.Noise(12.7, -3.2)") == 0.47533465499775585);
    CHECK(num("math.Noise(-1.4, 2.6, 0.9)") == 0.081532556938444967);
    CHECK(std::fabs(num("math.Noise(-0.001, 0.5) - math.Noise(0.001, 0.5)")) < 0.01);  // no jump at zero
    CHECK_EQ(show("math.Noise(math.Pow(10, 30))"), "0");
    CHECK_EQ(show("math.Noise(math.Sqrt(-1), 0.5)"), "0");
    CHECK(refuses("math.Noise()", "argument"));
    CHECK(refuses("math.Noise(1, 2, 3, 4)", "argument"));
    CHECK(refuses("math.Fractal(1, 1, 0)", "1 to 16"));
    CHECK(refuses("math.Fractal(1, 1, 17)", "1 to 16"));
}

void curves() {
    CHECK_EQ(show("math.Ease(\"linear\", 0.3)"), "0.3");
    CHECK_EQ(show("math.Ease(\"inQuad\", 0.5)"), "0.25");
    CHECK_EQ(show("math.Ease(\"outQuad\", 0.5)"), "0.75");
    CHECK_EQ(show("math.Ease(\"inOutCubic\", 0.25)"), "0.0625");
    CHECK(near(num("math.Ease(\"inSine\", 0.5)"), 0.2928932188134524));
    CHECK_EQ(show("math.Ease(\"outExpo\", 0.5)"), "0.96875");
    CHECK(near(num("math.Ease(\"inBack\", 0.5)"), -0.0876975));
    CHECK(near(num("math.Ease(\"outElastic\", 0.1)"), 1.25));
    CHECK_EQ(show("math.Ease(\"OUTBOUNCE\", 0.5)"), "0.765625");
    std::vector<std::string> names{"linear"};
    for (const std::string family : {"Quad", "Cubic", "Sine", "Expo", "Back", "Elastic", "Bounce"}) {
        for (const std::string kind : {"in", "out", "inOut"}) names.push_back(kind + family);
    }
    for (const std::string& name : names) {
        const std::string call = "math.Ease(\"" + name + "\", ";
        CHECK_EQ(show("[" + call + "-1), " + call + "0), " + call + "1), " + call + "2)]"), "[0, 0, 1, 1]");
    }
    CHECK(refuses("math.Ease(\"pulo\", 0)", "pulo"));
    CHECK(refuses("math.Ease(\"in\", 0)", "in"));

    CHECK_EQ(show("math.SmoothStep(0, 10, 5)"), "0.5");
    CHECK_EQ(show("math.SmoothStep(0, 10, 20)"), "1");
    CHECK_EQ(show("math.SmoothStep(3, 3, 5)"), "1");
    CHECK_EQ(show("math.SmoothStep(3, 3, 1)"), "0");
    CHECK_EQ(show("math.Bezier([0, 10], 0.5)"), "5");
    CHECK_EQ(show("math.Bezier([[0, 0], [10, 20], [20, 0]], 0.5)"), "[10, 10]");
    CHECK_EQ(show("math.Bezier([7], 0.5)"), "7");
    CHECK_EQ(show("math.Spline([0, 5, 3], 0.5)"), "5");
    CHECK_EQ(show("math.Spline([0, 10, 20, 30], 0.5)"), "15");
    CHECK_EQ(show("math.Spline([[0, 0], [4, 2]], 1)"), "[4, 2]");
    CHECK_EQ(show("math.Spline([0, 5, 3], 9)"), "3");
    CHECK_EQ(show("math.Spline([7], 0.5)"), "7");
    CHECK(refuses("math.Bezier([], 0)", "empty"));
    CHECK(refuses("math.Spline([1, [2, 3]], 0)", "all numbers or all arrays"));
    CHECK(refuses("math.Spline([[1], [2, 3]], 0)", "same size"));
}

void statistics() {
    CHECK_EQ(show("math.Sum([1, 2, 3])"), "6");
    CHECK_EQ(show("math.Sum([])"), "0");
    CHECK_EQ(show("math.Sum([2147483647, 1]) > 2147483647.0"), "true");
    CHECK_EQ(show("math.Mean([1, 2])"), "1.5");
    CHECK_EQ(show("math.Median([3, 1, 2])"), "2");
    CHECK_EQ(show("math.Median([3, 1, 2, 10])"), "2.5");
    CHECK_EQ(show("math.Variance([2, 4, 4, 4, 5, 5, 7, 9])"), "4");
    CHECK_EQ(show("math.StdDev([2, 4, 4, 4, 5, 5, 7, 9])"), "2");
    CHECK_EQ(show("math.Max([3, 9, 4])"), "9");
    CHECK_EQ(show("math.Min([3, 9, 4])"), "3");
    CHECK_EQ(show("Type(math.Max([3, 9, 4]))"), "int");
    CHECK_EQ(show("math.Min([3, 0.5])"), "0.5");
    CHECK_EQ(show("math.Max(3, 10)"), "10");
    for (const std::string name : {"Mean", "Median", "Variance", "StdDev", "Min", "Max"}) CHECK(refuses("math." + name + "([])", "empty"));
    CHECK(refuses("math.Max(3)", "array or two numbers"));
    CHECK(refuses("math.Min(3)", "array or two numbers"));
    CHECK(refuses("math.Max([\"a\"])", "string"));
    CHECK_EQ(run("var a = [3, 1, 2]\nvar m = math.Median(a)\n>@a@"), "[3, 1, 2]");
}

void integers() {
    CHECK_EQ(show("math.Gcd(12, 18)"), "6");
    CHECK_EQ(show("math.Gcd(-12, 18)"), "6");
    CHECK_EQ(show("math.Gcd(0, 0)"), "0");
    CHECK_EQ(show("math.Gcd(-2147483647 - 1, 0) > 2147483647.0"), "true");
    CHECK_EQ(show("math.Lcm(4, 6)"), "12");
    CHECK_EQ(show("math.Lcm(0, 5)"), "0");
    CHECK_EQ(show("math.Lcm(2147483647, 2147483646) > 4600000000000000000.0"), "true");
    for (const std::string n : {"2", "97", "2147483647", "7.0"}) CHECK_EQ(show("math.IsPrime(" + n + ")"), "true");
    for (const std::string n : {"-7", "0", "1", "91", "2147483646"}) CHECK_EQ(show("math.IsPrime(" + n + ")"), "false");
    CHECK(refuses("math.IsPrime(7.5)", "integer"));
    CHECK(refuses("math.IsPrime(\"7\")", "integer"));
    CHECK(refuses("math.Gcd(math.Pow(10, 20), 2)", "integer"));
    CHECK(refuses("math.Gcd(math.Sqrt(-1), 2)", "integer"));
    CHECK(refuses("math.Identity(math.Pow(10, 20))", "integer"));
    CHECK(refuses("math.Fractal(1, 1, math.Pow(10, 20))", "integer"));
}

} // namespace

int main() {
    numbers();
    angles();
    vectors();
    vectors_refuse_what_makes_no_sense();
    arguments_stay_the_same();
    matrices();
    noise();
    curves();
    statistics();
    integers();
    return finish("math");
}
