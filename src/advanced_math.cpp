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

// ---------------------------------------------------- vectors and matrices

struct Numbers {
    std::vector<double> v;
    bool ints = true;  // all of them
};

const ArrayObject& arg_array(Interpreter& in, const Value& value, const std::string& name, SourceLoc loc) {
    const auto* array = value.is_object() ? dynamic_cast<const ArrayObject*>(value.as_object().get()) : nullptr;
    if (!array) in.fail(loc, name + " expects an array, got " + in.type_of(value));
    return *array;
}

Numbers numbers(Interpreter& in, const Value& value, const std::string& name, SourceLoc loc) {
    const ArrayObject& array = arg_array(in, value, name, loc);
    Numbers out;
    out.v.reserve(array.items.size());
    for (const Value& item : array.items) {
        const Value p = in.primitive_of(item);
        if (!p.is_number()) in.fail(loc, name + " expects an array of numbers, got one with " + in.type_of(item));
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

Value to_array(const std::vector<double>& v, bool ints) {
    std::vector<Value> items;
    items.reserve(v.size());
    for (const double d : v) items.push_back(number_like(d, ints));
    return array_of(std::move(items));
}

struct Matrix {
    std::size_t rows = 0, cols = 0;
    std::vector<double> v;  // row by row
    bool ints = true;

    Matrix(std::size_t r, std::size_t c) : rows(r), cols(c), v(r * c) {}
    double& at(std::size_t r, std::size_t c) { return v[r * cols + c]; }
    double at(std::size_t r, std::size_t c) const { return v[r * cols + c]; }
};

Matrix matrix(Interpreter& in, const Value& value, const std::string& name, SourceLoc loc) {
    const ArrayObject& array = arg_array(in, value, name, loc);
    Matrix m(0, 0);
    for (const Value& item : array.items) {
        const Numbers row = numbers(in, item, name, loc);
        if (m.rows++ == 0) m.cols = row.v.size();
        if (row.v.size() != m.cols) in.fail(loc, name + " expects rows of the same size");
        m.v.insert(m.v.end(), row.v.begin(), row.v.end());
        m.ints = m.ints && row.ints;
    }
    if (m.v.empty()) in.fail(loc, name + ": the matrix is empty");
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

double dot(const std::vector<double>& a, const std::vector<double>& b) {
    double sum = 0;
    for (std::size_t i = 0; i < a.size(); ++i) sum += a[i] * b[i];
    return sum;
}

double length(const std::vector<double>& v) { return std::sqrt(dot(v, v)); }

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

// Adds math.NAME, a function of two vectors of the same size.
template <typename F>
void add_pair(HostObject& m, const std::string& name, F f) {
    const std::string full = "math." + name;
    m.method(name, [full, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, full.c_str(), loc);
        const Numbers x = numbers(in, a[0], full, loc), y = numbers(in, a[1], full, loc);
        if (x.v.size() != y.v.size()) {
            in.fail(loc, full + " expects arrays of the same size, got " + std::to_string(x.v.size()) + " and " +
                             std::to_string(y.v.size()));
        }
        return f(in, x.v, y.v, x.ints && y.ints, loc);
    });
}

// Adds math.NAME, a function of one vector.
template <typename F>
void add_vector(HostObject& m, const std::string& name, F f) {
    const std::string full = "math." + name;
    m.method(name, [full, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, full.c_str(), loc);
        return f(numbers(in, a[0], full, loc));
    });
}

// Adds math.NAME, a function of one matrix.
template <typename F>
void add_matrix(HostObject& m, const std::string& name, bool square, F f) {
    const std::string full = "math." + name;
    m.method(name, [full, square, f](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, full.c_str(), loc);
        Matrix x = matrix(in, a[0], full, loc);
        if (square && x.rows != x.cols) in.fail(loc, full + " expects a square matrix");
        return f(x);
    });
}

void add_vectors(HostObject& m) {
    using V = std::vector<double>;
    add_pair(m, "Add", [](Interpreter&, V a, const V& b, bool ints, SourceLoc) {
        for (std::size_t i = 0; i < a.size(); ++i) a[i] += b[i];
        return to_array(a, ints);
    });
    add_pair(m, "Sub", [](Interpreter&, V a, const V& b, bool ints, SourceLoc) {
        for (std::size_t i = 0; i < a.size(); ++i) a[i] -= b[i];
        return to_array(a, ints);
    });
    m.method("Scale", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Scale", loc);
        Numbers x = numbers(in, a[0], "math.Scale", loc);
        const double k = arg_number(in, a[1], "math.Scale", loc);
        for (double& d : x.v) d *= k;
        return to_array(x.v, x.ints && all_int(in, {a[1]}));
    });
    add_pair(m, "Dot", [](Interpreter&, const V& a, const V& b, bool ints, SourceLoc) { return number_like(dot(a, b), ints); });
    add_pair(m, "Cross", [](Interpreter& in, const V& a, const V& b, bool ints, SourceLoc loc) {
        if (a.size() == 2) return number_like(a[0] * b[1] - a[1] * b[0], ints);
        if (a.size() != 3) in.fail(loc, "math.Cross expects arrays of 2 or 3 numbers");
        return to_array({a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}, ints);
    });
    add_pair(m, "Angle", [](Interpreter&, const V& a, const V& b, bool, SourceLoc) {
        const double size = length(a) * length(b);
        return Value::number(size == 0 ? 0 : std::acos(std::min(std::max(dot(a, b) / size, -1.0), 1.0)));
    });
    add_vector(m, "Length", [](const Numbers& x) { return Value::number(length(x.v)); });
    add_vector(m, "Normalize", [](Numbers x) {
        const double size = length(x.v);
        if (size != 0) {
            for (double& d : x.v) d /= size;
        }
        return to_array(x.v, false);
    });
    m.method("Distance", [](Interpreter& in, Args& a, SourceLoc loc) {
        const char* name = "math.Distance";
        if (a.size() == 4) {
            double v[4];
            for (std::size_t i = 0; i < 4; ++i) v[i] = arg_number(in, a[i], name, loc);
            return Value::number(std::hypot(v[2] - v[0], v[3] - v[1]));
        }
        if (a.size() != 2) in.fail(loc, "math.Distance expects 2 or 4 argument(s), got " + std::to_string(a.size()));
        Numbers x = numbers(in, a[0], name, loc);
        const Numbers y = numbers(in, a[1], name, loc);
        if (x.v.size() != y.v.size()) {
            in.fail(loc, "math.Distance expects arrays of the same size, got " + std::to_string(x.v.size()) + " and " +
                             std::to_string(y.v.size()));
        }
        for (std::size_t i = 0; i < x.v.size(); ++i) x.v[i] -= y.v[i];
        return Value::number(length(x.v));
    });
    m.method("Rotate", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Rotate", loc);
        const V v = numbers(in, a[0], "math.Rotate", loc).v;
        const double angle = arg_number(in, a[1], "math.Rotate", loc);
        if (v.size() != 2) in.fail(loc, "math.Rotate expects an array of 2 numbers, got " + std::to_string(v.size()));
        const double c = std::cos(angle), s = std::sin(angle);
        return to_array({v[0] * c - v[1] * s, v[0] * s + v[1] * c}, false);
    });
}

void add_matrices(HostObject& m) {
    m.method("Identity", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.Identity", loc);
        const std::int32_t n = arg_int(in, a[0], "math.Identity", loc);
        if (n < 1 || n > 256) in.fail(loc, "math.Identity expects a size from 1 to 256");
        return to_value(identity(static_cast<std::size_t>(n)));
    });
    add_matrix(m, "Transpose", false, [](const Matrix& x) {
        Matrix out(x.cols, x.rows);
        out.ints = x.ints;
        for (std::size_t r = 0; r < x.rows; ++r) {
            for (std::size_t c = 0; c < x.cols; ++c) out.at(c, r) = x.at(r, c);
        }
        return to_value(out);
    });
    m.method("MatMul", [](Interpreter& in, Args& a, SourceLoc loc) {
        const std::string name = "math.MatMul";
        check_arity(in, a, 2, 2, name.c_str(), loc);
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
            in.fail(loc, name + ": the first matrix has " + std::to_string(x.cols) + " columns and the second one " +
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
    add_matrix(m, "Det", true, [](Matrix& x) {
        Matrix nothing(x.rows, 0);
        const bool ints = x.ints;
        double det;
        eliminate(x, nothing, det);
        return number_like(ints ? std::nearbyint(det) : det, ints);
    });
    add_matrix(m, "Inverse", true, [](Matrix& x) {
        Matrix out = identity(x.rows);
        out.ints = false;
        double det;
        return eliminate(x, out, det) ? to_value(out) : Value::null();
    });
}

} // namespace

void add_advanced_math(HostObject& math) {
    add_numbers(math);
    add_vectors(math);
    add_matrices(math);
}

} // namespace stone
