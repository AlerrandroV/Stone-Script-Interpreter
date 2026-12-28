// The functions of `math` beyond the game's own (SPEC 14.2). Vectors and
// matrices are plain arrays; results are always new arrays.
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "stone/interpreter.hpp"
#include "stone/lua_bridge.hpp"
#include "stone/natives.hpp"

// See MINDSTONE_EXACT_MATH in CMakeLists.txt.
#ifdef _MSC_VER
#pragma fp_contract(off)
#endif

namespace stone {

const ArrayObject& arg_array(Interpreter& in, const Value& value, const char* name, SourceLoc loc) {
    const auto* array = value.is_object() ? dynamic_cast<const ArrayObject*>(value.as_object().get()) : nullptr;
    static const ArrayObject empty;
    if (!array && is_empty_lua_table(value)) return empty;
    if (!array) in.fail(loc, std::string(name) + " expects an array, got " + in.type_of(value));
    return *array;
}

namespace {

using Args = std::vector<Value>;
using V = std::vector<double>;

// Everything goes through a few functions that take plain pointers: with
// templates or std::string names, each function adds 1 to 4 KB per processor.
void add(HostObject& m, const char* name, Value (*f)(Interpreter&, Args&, SourceLoc)) { m.method(name, f); }

[[noreturn]] void refuse(Interpreter& in, SourceLoc loc, const char* name, const std::string& why) {
    in.fail(loc, std::string(name) + why);
}

constexpr double kPi = 3.14159265358979323846;

// Unlike arg_int, takes only whole numbers that fit in 32 bits.
std::int32_t whole(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    const Value p = in.primitive_of(v);
    if (!p.is_number()) refuse(in, loc, name, " expects an integer, got " + in.type_of(v));
    const double d = p.as_double();
    if (!(d >= -2147483648.0 && d <= 2147483647.0) || d != std::floor(d)) refuse(in, loc, name, " expects an integer of 32 bits");
    return static_cast<std::int32_t>(d);
}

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

// Adds a function of `count` numbers (up to 5). Names are "math.Name".
void add(HostObject& m, const char* name, std::size_t count, double (*f)(const double*)) {
    m.method(name + 5, [name, count, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, count, count, name, loc);
        double v[5];
        for (std::size_t i = 0; i < count; ++i) v[i] = arg_number(in, a[i], name, loc);
        return Value::number(f(v));
    });
}

void add_numbers(HostObject& m) {
    add(m, "math.Sinh", 1, [](const double* v) { return std::sinh(v[0]); });
    add(m, "math.Cosh", 1, [](const double* v) { return std::cosh(v[0]); });
    add(m, "math.Tanh", 1, [](const double* v) { return std::tanh(v[0]); });
    add(m, "math.Asinh", 1, [](const double* v) { return std::asinh(v[0]); });
    add(m, "math.Acosh", 1, [](const double* v) { return std::acosh(v[0]); });
    add(m, "math.Atanh", 1, [](const double* v) { return std::atanh(v[0]); });
    add(m, "math.Fract", 1, [](const double* v) { return v[0] - std::floor(v[0]); });
    add(m, "math.Hypot", 2, [](const double* v) { return std::hypot(v[0], v[1]); });
    add(m, "Mod", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Mod", loc);
        const double x = arg_number(in, a[0], "math.Mod", loc), y = arg_number(in, a[1], "math.Mod", loc);
        if (y == 0) in.fail(loc, "math.Mod: division by zero");
        return number_like(floor_mod(x, y), all_int(in, a));
    });
    add(m, "math.InverseLerp", 3, [](const double* v) { return inverse_lerp(v[0], v[1], v[2]); });
    add(m, "math.Remap", 5, [](const double* v) { return v[3] + (v[4] - v[3]) * inverse_lerp(v[1], v[2], v[0]); });
    add(m, "math.MoveTowards", 3, [](const double* v) {
        const double way = v[1] - v[0];
        if (v[2] <= 0) return v[0];  // a speed that fell below zero: it stays
        return std::fabs(way) <= v[2] ? v[1] : v[0] + std::copysign(v[2], way);
    });
    add(m, "math.DeltaAngle", 2, [](const double* v) { return delta_angle(v[0], v[1]); });
    add(m, "math.LerpAngle", 3, [](const double* v) { return v[0] + delta_angle(v[0], v[1]) * v[2]; });
}

// ---------------------------------------------------- vectors and matrices

struct Numbers {
    V v;
    bool ints = true;  // all of them
};

Numbers numbers(Interpreter& in, const Value& value, const char* name, SourceLoc loc) {
    const ArrayObject& array = arg_array(in, value, name, loc);
    Numbers out;
    out.v.reserve(array.items.size());
    for (const Value& item : array.items) {
        const Value p = in.primitive_of(item);
        if (!p.is_number()) refuse(in, loc, name, " expects an array of numbers, got one with " + in.type_of(item));
        out.v.push_back(p.as_double());
        out.ints = out.ints && p.is_int();
    }
    return out;
}

Value array_of(std::vector<Value> items) {
    auto a = std::make_shared<ArrayObject>();
    a->items = std::move(items);
    return Value::object(a);
}

Value to_array(const V& v, bool ints) {
    std::vector<Value> items;
    items.reserve(v.size());
    for (const double d : v) items.push_back(number_like(d, ints));
    return array_of(std::move(items));
}

struct Matrix {
    std::size_t rows = 0, cols = 0;
    V v;  // row by row
    bool ints = true;

    Matrix(std::size_t r, std::size_t c) : rows(r), cols(c), v(r * c) {}
    double& at(std::size_t r, std::size_t c) { return v[r * cols + c]; }
    double at(std::size_t r, std::size_t c) const { return v[r * cols + c]; }
};

Matrix matrix(Interpreter& in, const Value& value, const char* name, SourceLoc loc) {
    const ArrayObject& array = arg_array(in, value, name, loc);
    Matrix m(0, 0);
    for (const Value& item : array.items) {
        const Numbers row = numbers(in, item, name, loc);
        if (m.rows++ == 0) m.cols = row.v.size();
        if (row.v.size() != m.cols) refuse(in, loc, name, " expects rows of the same size");
        m.v.insert(m.v.end(), row.v.begin(), row.v.end());
        m.ints = m.ints && row.ints;
    }
    if (m.v.empty()) refuse(in, loc, name, ": the matrix is empty");
    return m;
}

Value to_value(const Matrix& m) {
    std::vector<Value> rows;
    for (std::size_t r = 0; r < m.rows; ++r) {
        const auto start = m.v.begin() + static_cast<std::ptrdiff_t>(r * m.cols);
        rows.push_back(to_array({start, start + static_cast<std::ptrdiff_t>(m.cols)}, m.ints));
    }
    return array_of(std::move(rows));
}

double dot(const V& a, const V& b) {
    double sum = 0;
    for (std::size_t i = 0; i < a.size(); ++i) sum += a[i] * b[i];
    return sum;
}

double length(const V& v) { return std::sqrt(dot(v, v)); }

// Turns `m` into the identity, doing the same to `other`. False when there is
// no inverse; `det` alone cannot tell, it may be too small for a double.
bool eliminate(Matrix& m, Matrix& other, double& det) {
    double biggest = 0;
    det = 1;
    for (const double d : m.v) biggest = std::max(biggest, std::fabs(d));
    for (std::size_t c = 0; c < m.cols; ++c) {
        std::size_t best = c;
        for (std::size_t r = c + 1; r < m.rows; ++r) {
            if (std::fabs(m.at(r, c)) > std::fabs(m.at(best, c))) best = r;
        }
        const double pivot = m.at(best, c);
        if (!(std::fabs(pivot) > biggest * 1e-12)) {
            det = 0;
            return false;
        }
        det *= best == c ? pivot : -pivot;
        for (Matrix* x : {&m, &other}) {
            for (std::size_t i = 0; i < x->cols; ++i) {
                std::swap(x->at(best, i), x->at(c, i));
                x->at(c, i) /= pivot;
            }
        }
        for (std::size_t r = 0; r < m.rows; ++r) {
            const double times = m.at(r, c);
            if (r == c || times == 0) continue;
            for (Matrix* x : {&m, &other}) {
                for (std::size_t i = 0; i < x->cols; ++i) x->at(r, i) -= times * x->at(c, i);
            }
        }
    }
    return true;
}

Matrix identity(std::size_t n) {
    Matrix m(n, n);
    for (std::size_t i = 0; i < n; ++i) m.at(i, i) = 1;
    return m;
}

// Vectors of the same size.
void check_sizes(Interpreter& in, const Numbers& a, const Numbers& b, const char* name, SourceLoc loc) {
    if (a.v.size() == b.v.size()) return;
    refuse(in, loc, name, " expects arrays of the same size, got " + std::to_string(a.v.size()) + " and " + std::to_string(b.v.size()));
}

// Adds a function of two vectors of the same size.
void add_pair(HostObject& m, const char* name, Value (*f)(Interpreter&, V& a, const V& b, bool ints, SourceLoc)) {
    m.method(name + 5, [name, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, name, loc);
        Numbers x = numbers(in, a[0], name, loc);
        const Numbers y = numbers(in, a[1], name, loc);
        check_sizes(in, x, y, name, loc);
        return f(in, x.v, y.v, x.ints && y.ints, loc);
    });
}

// Adds a function of one vector.
void add_vector(HostObject& m, const char* name, Value (*f)(Numbers&)) {
    m.method(name + 5, [name, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, name, loc);
        Numbers x = numbers(in, a[0], name, loc);
        return f(x);
    });
}

// Adds a function of one matrix.
void add_matrix(HostObject& m, const char* name, bool square, Value (*f)(Matrix&)) {
    m.method(name + 5, [name, square, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, name, loc);
        Matrix x = matrix(in, a[0], name, loc);
        if (square && x.rows != x.cols) refuse(in, loc, name, " expects a square matrix");
        return f(x);
    });
}

void add_vectors(HostObject& m) {
    add_pair(m, "math.Add", [](Interpreter&, V& a, const V& b, bool ints, SourceLoc) {
        for (std::size_t i = 0; i < a.size(); ++i) a[i] += b[i];
        return to_array(a, ints);
    });
    add_pair(m, "math.Sub", [](Interpreter&, V& a, const V& b, bool ints, SourceLoc) {
        for (std::size_t i = 0; i < a.size(); ++i) a[i] -= b[i];
        return to_array(a, ints);
    });
    add(m, "Scale", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Scale", loc);
        Numbers x = numbers(in, a[0], "math.Scale", loc);
        const double k = arg_number(in, a[1], "math.Scale", loc);
        for (double& d : x.v) d *= k;
        return to_array(x.v, x.ints && all_int(in, {a[1]}));
    });
    add_pair(m, "math.Dot", [](Interpreter&, V& a, const V& b, bool ints, SourceLoc) { return number_like(dot(a, b), ints); });
    add_pair(m, "math.Cross", [](Interpreter& in, V& a, const V& b, bool ints, SourceLoc loc) {
        if (a.size() == 2) return number_like(a[0] * b[1] - a[1] * b[0], ints);
        if (a.size() != 3) in.fail(loc, "math.Cross expects arrays of 2 or 3 numbers");
        return to_array({a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}, ints);
    });
    add_pair(m, "math.Angle", [](Interpreter&, V& a, const V& b, bool, SourceLoc) {
        const double size = length(a) * length(b);
        return Value::number(size == 0 ? 0 : std::acos(std::min(std::max(dot(a, b) / size, -1.0), 1.0)));
    });
    add_vector(m, "math.Length", [](Numbers& x) { return Value::number(length(x.v)); });
    add_vector(m, "math.Normalize", [](Numbers& x) {
        const double size = length(x.v);
        if (size != 0) {
            for (double& d : x.v) d /= size;
        }
        return to_array(x.v, false);
    });
    add(m, "Distance", [](Interpreter& in, Args& a, SourceLoc loc) {
        const char* name = "math.Distance";
        if (a.size() == 4) {
            double v[4];
            for (std::size_t i = 0; i < 4; ++i) v[i] = arg_number(in, a[i], name, loc);
            return Value::number(std::hypot(v[2] - v[0], v[3] - v[1]));
        }
        if (a.size() != 2) in.fail(loc, "math.Distance expects 2 or 4 argument(s), got " + std::to_string(a.size()));
        Numbers x = numbers(in, a[0], name, loc);
        const Numbers y = numbers(in, a[1], name, loc);
        check_sizes(in, x, y, name, loc);
        for (std::size_t i = 0; i < x.v.size(); ++i) x.v[i] -= y.v[i];
        return Value::number(length(x.v));
    });
    add(m, "Rotate", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Rotate", loc);
        const V v = numbers(in, a[0], "math.Rotate", loc).v;
        const double angle = arg_number(in, a[1], "math.Rotate", loc);
        if (v.size() != 2) in.fail(loc, "math.Rotate expects an array of 2 numbers, got " + std::to_string(v.size()));
        const double c = std::cos(angle), s = std::sin(angle);
        return to_array({v[0] * c - v[1] * s, v[0] * s + v[1] * c}, false);
    });
}

void add_matrices(HostObject& m) {
    add(m, "Identity", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.Identity", loc);
        const std::int32_t n = whole(in, a[0], "math.Identity", loc);
        if (n < 1 || n > 256) in.fail(loc, "math.Identity expects a size from 1 to 256");
        return to_value(identity(static_cast<std::size_t>(n)));
    });
    add_matrix(m, "math.Transpose", false, [](Matrix& x) {
        Matrix out(x.cols, x.rows);
        out.ints = x.ints;
        for (std::size_t r = 0; r < x.rows; ++r) {
            for (std::size_t c = 0; c < x.cols; ++c) out.at(c, r) = x.at(r, c);
        }
        return to_value(out);
    });
    add(m, "MatMul", [](Interpreter& in, Args& a, SourceLoc loc) {
        const char* name = "math.MatMul";
        check_arity(in, a, 2, 2, name, loc);
        const Matrix x = matrix(in, a[0], name, loc);
        const ArrayObject& second = arg_array(in, a[1], name, loc);
        // A plain vector is a column, and so is the result.
        const bool vector = !second.items.empty() && in.primitive_of(second.items[0]).is_number();
        Matrix y(0, 0);
        if (vector) {
            Numbers column = numbers(in, a[1], name, loc);
            y.rows = column.v.size();
            y.cols = 1;
            y.v = std::move(column.v);
            y.ints = column.ints;
        } else {
            y = matrix(in, a[1], name, loc);
        }
        if (x.cols != y.rows) {
            refuse(in, loc, name, ": the first matrix has " + std::to_string(x.cols) + " columns and the second one " +
                             std::to_string(y.rows) + " rows");
        }
        Matrix out(x.rows, y.cols);
        out.ints = x.ints && y.ints;
        for (std::size_t r = 0; r < x.rows; ++r) {
            for (std::size_t c = 0; c < y.cols; ++c) {
                for (std::size_t i = 0; i < x.cols; ++i) out.at(r, c) += x.at(r, i) * y.at(i, c);
            }
        }
        return vector ? to_array(out.v, out.ints) : to_value(out);
    });
    add_matrix(m, "math.Det", true, [](Matrix& x) {
        Matrix nothing(x.rows, 0);
        const bool ints = x.ints;
        double det;
        eliminate(x, nothing, det);
        return number_like(ints ? std::nearbyint(det) : det, ints);
    });
    add_matrix(m, "math.Inverse", true, [](Matrix& x) {
        Matrix out = identity(x.rows);
        out.ints = false;
        double det;
        return eliminate(x, out, det) ? to_value(out) : Value::null();
    });
}

// ----------------------------------------------------------------- noise

std::uint32_t mix(std::uint32_t x, std::uint32_t y, std::uint32_t z) {
    std::uint32_t h = (x * 0x8da6b343u) ^ (y * 0xd8163841u) ^ (z * 0xcb1ab31fu);
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return h ^ (h >> 16);
}

// The slope at a corner of the grid, times the way from there.
double slope(std::uint32_t h, const double* d, std::size_t dims) {
    if (dims == 1) return (h / 2147483647.5 - 1) * 2 * d[0];
    if (dims == 2) {  // 8 directions; sqrt(2) makes the result reach 1
        constexpr double k = 1.41421356237309504880;
        const double x = h & 1 ? d[0] : -d[0], y = h & 2 ? d[1] : -d[1];
        return h & 4 ? x + y : k * (h & 1 ? y : x);
    }
    const double a = h % 3 == 0 ? d[1] : d[0], b = h % 3 == 2 ? d[1] : d[2];  // the 12 edges of a cube
    return (h & 0x100 ? a : -a) + (h & 0x200 ? b : -b);
}

// Gradient noise in 1 to 3 dimensions: 0 on whole coordinates, from -1 to 1,
// and the same on every system.
double noise(const double* at, std::size_t dims) {
    std::uint32_t cell[3] = {0, 0, 0};
    double part[3] = {0, 0, 0}, fade[3] = {0, 0, 0};
    for (std::size_t i = 0; i < dims; ++i) {
        if (!std::isfinite(at[i])) return 0;
        const double v = std::fmod(at[i], 2147483648.0), whole = std::floor(v);
        cell[i] = static_cast<std::uint32_t>(static_cast<std::int64_t>(whole));
        const double t = part[i] = v - whole;
        fade[i] = t * t * t * (t * (t * 6 - 15) + 10);
    }
    double sum = 0;
    for (unsigned corner = 0; corner < (1u << dims); ++corner) {
        std::uint32_t c[3] = {cell[0], cell[1], cell[2]};
        double d[3] = {0, 0, 0}, weight = 1;
        for (std::size_t i = 0; i < dims; ++i) {
            const bool far = corner >> i & 1;
            c[i] += far;
            d[i] = part[i] - far;
            weight *= far ? fade[i] : 1 - fade[i];
        }
        sum += weight * slope(mix(c[0], c[1], c[2]), d, dims);
    }
    return std::min(std::max(sum, -1.0), 1.0);
}

void add_noise(HostObject& m) {
    add(m, "Noise", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 3, "math.Noise", loc);
        const std::size_t dims = std::min<std::size_t>(a.size(), 3);
        double at[3] = {0, 0, 0};
        for (std::size_t i = 0; i < dims; ++i) at[i] = arg_number(in, a[i], "math.Noise", loc);
        return Value::number(noise(at, dims));
    });
    add(m, "Fractal", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 3, 3, "math.Fractal", loc);
        double at[2] = {arg_number(in, a[0], "math.Fractal", loc), arg_number(in, a[1], "math.Fractal", loc)};
        const std::int32_t octaves = whole(in, a[2], "math.Fractal", loc);
        if (octaves < 1 || octaves > 16) in.fail(loc, "math.Fractal expects 1 to 16 octaves");
        double sum = 0, all = 0, size = 1;
        for (std::int32_t i = 0; i < octaves; ++i) {
            sum += noise(at, 2) * size;
            all += size;
            size /= 2;
            at[0] *= 2;
            at[1] *= 2;
        }
        return Value::number(sum / all);
    });
}

// ---------------------------------------------------------------- curves

double clamp01(double t) { return t > 0 ? std::min(t, 1.0) : 0; }

double in_quad(double t) { return t * t; }
double in_cubic(double t) { return t * t * t; }
double in_sine(double t) { return 1 - std::cos(t * kPi / 2); }
double in_expo(double t) { return std::pow(2, 10 * (t - 1)); }
double in_back(double t) { return t * t * (2.70158 * t - 1.70158); }
double in_elastic(double t) { return -std::pow(2, 10 * (t - 1)) * std::sin((9.25 - 10 * t) * 2 * kPi / 3); }
double in_bounce(double t) {
    t = 1 - t;
    double height = 0;  // of each bounce, after the first fall
    if (t >= 2.5 / 2.75) t -= 2.625 / 2.75, height = 0.984375;
    else if (t >= 2 / 2.75) t -= 2.25 / 2.75, height = 0.9375;
    else if (t >= 1 / 2.75) t -= 1.5 / 2.75, height = 0.75;
    return 1 - (7.5625 * t * t + height);
}

using Curve = double (*)(double);

Curve find_curve(const std::string& name) {
    static const std::pair<const char*, Curve> curves[] = {{"quad", in_quad},       {"cubic", in_cubic}, {"sine", in_sine},
                                                           {"expo", in_expo},       {"back", in_back},   {"elastic", in_elastic},
                                                           {"bounce", in_bounce}};
    for (const auto& c : curves) {
        if (name == c.first) return c.second;
    }
    return nullptr;
}

double ease(Interpreter& in, const std::string& name, double t, SourceLoc loc) {
    const std::string low = to_lower_ascii(name);
    const bool linear = low == "linear", both = low.rfind("inout", 0) == 0, out = low.rfind("out", 0) == 0;
    const bool starts = both || out || low.rfind("in", 0) == 0;
    const Curve f = !linear && starts ? find_curve(low.substr(both ? 5 : out ? 3 : 2)) : nullptr;
    if (!linear && !f) in.fail(loc, "math.Ease does not know the curve '" + name + "'");
    t = clamp01(t);
    if (linear || t == 0 || t == 1) return t;
    if (both) return t < 0.5 ? f(2 * t) / 2 : 1 - f(2 - 2 * t) / 2;
    return out ? 1 - f(1 - t) : f(t);
}

// The points of a curve: numbers, or vectors of the same size.
struct Points {
    std::vector<V> v;
    bool plain = true;  // numbers

    Value value(const V& p) const { return plain ? Value::number(p[0]) : to_array(p, false); }
};

Points points(Interpreter& in, const Value& value, const char* name, SourceLoc loc) {
    const ArrayObject& array = arg_array(in, value, name, loc);
    if (array.items.empty()) refuse(in, loc, name, ": the array is empty");
    Points out;
    out.plain = in.primitive_of(array.items[0]).is_number();
    for (const Value& item : array.items) {
        if (in.primitive_of(item).is_number() != out.plain) refuse(in, loc, name, " expects all numbers or all arrays");
        out.v.push_back(out.plain ? V{arg_number(in, item, name, loc)} : numbers(in, item, name, loc).v);
        if (out.v.back().size() != out.v[0].size()) refuse(in, loc, name, " expects points of the same size");
    }
    return out;
}

void add_curves(HostObject& m) {
    add(m, "Ease", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Ease", loc);
        return Value::number(ease(in, arg_text(in, a[0]), arg_number(in, a[1], "math.Ease", loc), loc));
    });
    add(m, "math.SmoothStep", 3, [](const double* v) {
        const double t = v[0] == v[1] ? (v[2] >= v[0] ? 1 : 0) : clamp01(inverse_lerp(v[0], v[1], v[2]));
        return t * t * (3 - 2 * t);
    });
    add(m, "Bezier", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Bezier", loc);
        Points p = points(in, a[0], "math.Bezier", loc);
        const double t = clamp01(arg_number(in, a[1], "math.Bezier", loc));
        for (std::size_t n = p.v.size() - 1; n > 0; --n) {
            for (std::size_t i = 0; i < n; ++i) {
                for (std::size_t k = 0; k < p.v[i].size(); ++k) p.v[i][k] += (p.v[i + 1][k] - p.v[i][k]) * t;
            }
        }
        return p.value(p.v[0]);
    });
    add(m, "Spline", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Spline", loc);
        const Points p = points(in, a[0], "math.Spline", loc);
        const std::size_t last = p.v.size() - 1;
        const double at = clamp01(arg_number(in, a[1], "math.Spline", loc)) * static_cast<double>(last);
        const std::size_t i = static_cast<std::size_t>(at);
        if (i == last) return p.value(p.v[last]);
        const double t = at - static_cast<double>(i);
        const auto &p0 = p.v[i == 0 ? 0 : i - 1], &p1 = p.v[i], &p2 = p.v[i + 1], &p3 = p.v[std::min(i + 2, last)];
        V out(p1.size());
        for (std::size_t k = 0; k < out.size(); ++k) {
            out[k] = p1[k] + t / 2 * (p2[k] - p0[k] + t * (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k] +
                                                          t * (3 * (p1[k] - p2[k]) + p3[k] - p0[k])));
        }
        return p.value(out);
    });
}

// --------------------------------------------------- statistics, integers

Numbers not_empty(Interpreter& in, const Value& value, const char* name, SourceLoc loc) {
    Numbers x = numbers(in, value, name, loc);
    if (x.v.empty()) refuse(in, loc, name, ": the array is empty");
    return x;
}

double sum(const V& v) {
    double all = 0;
    for (const double d : v) all += d;
    return all;
}

double mean(const V& v) { return sum(v) / static_cast<double>(v.size()); }

double median(const V& list) {
    V v = list;
    // With its own comparison: the plain sort of doubles would bring 50 KB of the
    // NDK's C++ library, with the sorts of every type.
    std::sort(v.begin(), v.end(), [](double x, double y) { return x < y; });
    const std::size_t half = v.size() / 2;
    return v.size() % 2 ? v[half] : (v[half - 1] + v[half]) / 2;
}

// Of the whole population.
double variance(const V& v) {
    const double middle = mean(v);
    double all = 0;
    for (const double d : v) all += (d - middle) * (d - middle);
    return all / static_cast<double>(v.size());
}

void add_statistic(HostObject& m, const char* name, double (*f)(const V&)) {
    m.method(name + 5, [name, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, name, loc);
        return Value::number(f(not_empty(in, a[0], name, loc).v));
    });
}

void add_statistics(HostObject& m) {
    add_vector(m, "math.Sum", [](Numbers& x) { return number_like(sum(x.v), x.ints); });
    add_statistic(m, "math.Mean", mean);
    add_statistic(m, "math.Median", median);
    add_statistic(m, "math.Variance", variance);
    add_statistic(m, "math.StdDev", [](const V& v) { return std::sqrt(variance(v)); });
}

std::int64_t gcd(std::int64_t a, std::int64_t b) {
    while (b) a = std::exchange(b, a % b);
    return a < 0 ? -a : a;
}

void add_integers(HostObject& m) {
    add(m, "Gcd", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Gcd", loc);
        const std::int64_t x = whole(in, a[0], "math.Gcd", loc), y = whole(in, a[1], "math.Gcd", loc);
        return number_like(static_cast<double>(gcd(x, y)), true);
    });
    add(m, "Lcm", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Lcm", loc);
        const std::int64_t x = whole(in, a[0], "math.Lcm", loc), y = whole(in, a[1], "math.Lcm", loc);
        const std::int64_t lcm = x == 0 || y == 0 ? 0 : x / gcd(x, y) * y;
        return number_like(std::fabs(static_cast<double>(lcm)), true);
    });
    add(m, "IsPrime", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.IsPrime", loc);
        const std::int64_t n = whole(in, a[0], "math.IsPrime", loc);
        if (n < 4) return Value::boolean(n > 1);
        if (n % 2 == 0) return Value::boolean(false);
        for (std::int64_t d = 3; d * d <= n; d += 2) {
            if (n % d == 0) return Value::boolean(false);
        }
        return Value::boolean(true);
    });
}

} // namespace

Value extreme_of(Interpreter& in, const Value& list, bool biggest, const char* name, SourceLoc loc) {
    if (in.primitive_of(list).is_number()) in.fail(loc, std::string(name) + " expects an array or two numbers");
    const Numbers x = not_empty(in, list, name, loc);
    return number_like(biggest ? *std::max_element(x.v.begin(), x.v.end()) : *std::min_element(x.v.begin(), x.v.end()), x.ints);
}

void add_advanced_math(HostObject& math) {
    add_numbers(math);
    add_vectors(math);
    add_matrices(math);
    add_noise(math);
    add_curves(math);
    add_statistics(math);
    add_integers(math);
}

} // namespace stone
