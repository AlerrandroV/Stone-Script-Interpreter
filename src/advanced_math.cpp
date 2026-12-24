// The functions of `math` beyond the game's own (SPEC 14.2). Vectors and
// matrices are plain arrays; results are always new arrays.
#include <algorithm>
#include <cmath>
#include <memory>

#include "stone/interpreter.hpp"
#include "stone/natives.hpp"

namespace stone {

namespace {

using Args = std::vector<Value>;

constexpr double kPi = 3.14159265358979323846;

double floor_mod(double a, double b) {
    double r = std::fmod(a, b);
    if (r != 0 && (r < 0) != (b < 0)) r += b;
    return r == b ? 0 : r;  // a tiny negative rounds up to b
}

// The short way from a to b, in (-pi, pi].
double delta_angle(double a, double b) {
    const double d = floor_mod(b - a, 2 * kPi);
    return d > kPi ? d - 2 * kPi : d;
}

double inverse_lerp(double a, double b, double v) { return a == b ? 0 : (v - a) / (b - a); }

// Adds math.NAME, a function of N numbers.
template <std::size_t N, typename F>
void add(HostObject& m, const std::string& name, F f) {
    const std::string full = "math." + name;
    m.method(name, [full, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, N, N, full.c_str(), loc);
        double v[N];
        for (std::size_t i = 0; i < N; ++i) v[i] = arg_number(in, a[i], full.c_str(), loc);
        return Value::number(f(v));
    });
}

void add_numbers(HostObject& m) {
    add<1>(m, "Sinh", [](const double* v) { return std::sinh(v[0]); });
    add<1>(m, "Cosh", [](const double* v) { return std::cosh(v[0]); });
    add<1>(m, "Tanh", [](const double* v) { return std::tanh(v[0]); });
    add<1>(m, "Asinh", [](const double* v) { return std::asinh(v[0]); });
    add<1>(m, "Acosh", [](const double* v) { return std::acosh(v[0]); });
    add<1>(m, "Atanh", [](const double* v) { return std::atanh(v[0]); });
    add<1>(m, "Fract", [](const double* v) { return v[0] - std::floor(v[0]); });
    add<2>(m, "Hypot", [](const double* v) { return std::hypot(v[0], v[1]); });
    m.method("Mod", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Mod", loc);
        const double x = arg_number(in, a[0], "math.Mod", loc), y = arg_number(in, a[1], "math.Mod", loc);
        if (y == 0) in.fail(loc, "math.Mod: division by zero");
        return number_like(floor_mod(x, y), all_int(in, a));
    });
    add<3>(m, "InverseLerp", [](const double* v) { return inverse_lerp(v[0], v[1], v[2]); });
    add<5>(m, "Remap", [](const double* v) { return v[3] + (v[4] - v[3]) * inverse_lerp(v[1], v[2], v[0]); });
    add<3>(m, "MoveTowards", [](const double* v) {
        const double way = v[1] - v[0];
        return std::fabs(way) <= v[2] ? v[1] : v[0] + std::copysign(v[2], way);
    });
    add<2>(m, "DeltaAngle", [](const double* v) { return delta_angle(v[0], v[1]); });
    add<3>(m, "LerpAngle", [](const double* v) { return v[0] + delta_angle(v[0], v[1]) * v[2]; });
}

} // namespace

void add_advanced_math(HostObject& math) {
    add_numbers(math);
}

} // namespace stone
