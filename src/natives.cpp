#include "stone/natives.hpp"

#include "stone/json.hpp"
#include "stone/lua_bridge.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

#include "stone/color.hpp"
#include "stone/interpreter.hpp"
#include "stone/storage.hpp"

namespace stone {

void check_arity(Interpreter& in, const std::vector<Value>& args, std::size_t min, std::size_t max,
                 const char* name, SourceLoc loc) {
    if (args.size() >= min && args.size() <= max) return;
    std::string expect = min == max ? std::to_string(min) : std::to_string(min) + " to " + std::to_string(max);
    in.fail(loc, std::string(name) + " expects " + expect + " argument(s), got " + std::to_string(args.size()));
}

double arg_number(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    Value p = in.primitive_of(v);
    if (!p.is_number()) in.fail(loc, std::string(name) + " expects a number, got " + in.type_of(v));
    return p.as_double();
}

std::int32_t arg_int(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    Value p = in.primitive_of(v);
    if (p.is_int()) return p.as_int();
    if (p.is_float()) return static_cast<std::int32_t>(std::floor(p.as_float()));
    in.fail(loc, std::string(name) + " expects an integer, got " + in.type_of(v));
}

std::string arg_text(Interpreter& in, const Value& v) { return in.to_text(v); }

Value number_like(double d, bool keep_int) {
    if (keep_int && d >= -2147483648.0 && d <= 2147483647.0) return Value::integer(static_cast<std::int32_t>(d));
    return Value::number(d);
}

bool all_int(Interpreter& in, const std::vector<Value>& args) {
    for (const auto& a : args) {
        if (!in.primitive_of(a).is_int()) return false;
    }
    return true;
}

namespace {

using Args = std::vector<Value>;

// M_PI and M_E are not standard C++ and are hidden in strict modes on some
// platforms.
constexpr double kPi = 3.14159265358979323846;
constexpr double kE = 2.71828182845904523536;

std::shared_ptr<HostObject> ns(const std::string& name) { return std::make_shared<HostObject>(name); }

std::shared_ptr<ArrayObject> make_array(std::vector<Value> items) {
    auto a = std::make_shared<ArrayObject>();
    a->items = std::move(items);
    return a;
}

std::string upper_ascii(std::string s) {
    for (char& c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return s;
}

// ------------------------------------------------------------------ math

void register_math(Interpreter& in) {
    auto m = ns("math");
    auto unary = [](const char* name, double (*f)(double)) {
        return [name, f](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, name, loc);
            return Value::number(f(arg_number(in, a[0], name, loc)));
        };
    };
    m->value("pi", Value::number(kPi)).value("e", Value::number(kE));
    m->method("Abs", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.Abs", loc);
        return number_like(std::fabs(arg_number(in, a[0], "math.Abs", loc)), all_int(in, a));
    });
    m->method("Acos", unary("math.Acos", [](double x) { return std::acos(x); }));
    m->method("Asin", unary("math.Asin", [](double x) { return std::asin(x); }));
    m->method("Atan", unary("math.Atan", [](double x) { return std::atan(x); }));
    m->method("Atan2", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Atan2", loc);
        return Value::number(std::atan2(arg_number(in, a[0], "math.Atan2", loc), arg_number(in, a[1], "math.Atan2", loc)));
    });
    m->method("Ceil", unary("math.Ceil", [](double x) { return std::ceil(x); }));
    m->method("CeilToInt", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.CeilToInt", loc);
        return Value::integer(static_cast<std::int32_t>(std::ceil(arg_number(in, a[0], "math.CeilToInt", loc))));
    });
    m->method("Clamp", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 3, 3, "math.Clamp", loc);
        double v = arg_number(in, a[0], "math.Clamp", loc);
        double lo = arg_number(in, a[1], "math.Clamp", loc);
        double hi = arg_number(in, a[2], "math.Clamp", loc);
        return number_like(std::min(std::max(v, lo), hi), all_int(in, a));
    });
    m->method("Cos", unary("math.Cos", [](double x) { return std::cos(x); }));
    m->method("Exp", unary("math.Exp", [](double x) { return std::exp(x); }));
    m->method("Floor", unary("math.Floor", [](double x) { return std::floor(x); }));
    m->method("FloorToInt", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.FloorToInt", loc);
        return Value::integer(static_cast<std::int32_t>(std::floor(arg_number(in, a[0], "math.FloorToInt", loc))));
    });
    m->method("Lerp", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 3, 3, "math.Lerp", loc);
        double x = arg_number(in, a[0], "math.Lerp", loc), y = arg_number(in, a[1], "math.Lerp", loc);
        double t = arg_number(in, a[2], "math.Lerp", loc);
        return Value::number(x + (y - x) * t);
    });
    m->method("Log", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Log", loc);
        return Value::number(std::log(arg_number(in, a[0], "math.Log", loc)) / std::log(arg_number(in, a[1], "math.Log", loc)));
    });
    m->method("Max", [](Interpreter& in, Args& a, SourceLoc loc) {
        if (a.size() == 1) return extreme_of(in, a[0], true, "math.Max", loc);
        check_arity(in, a, 2, 2, "math.Max", loc);
        return number_like(std::max(arg_number(in, a[0], "math.Max", loc), arg_number(in, a[1], "math.Max", loc)), all_int(in, a));
    });
    m->method("Min", [](Interpreter& in, Args& a, SourceLoc loc) {
        if (a.size() == 1) return extreme_of(in, a[0], false, "math.Min", loc);
        check_arity(in, a, 2, 2, "math.Min", loc);
        return number_like(std::min(arg_number(in, a[0], "math.Min", loc), arg_number(in, a[1], "math.Min", loc)), all_int(in, a));
    });
    m->method("Pow", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "math.Pow", loc);
        return Value::number(std::pow(arg_number(in, a[0], "math.Pow", loc), arg_number(in, a[1], "math.Pow", loc)));
    });
    // Halves round to the even neighbour, like the game engine's rounding.
    m->method("Round", unary("math.Round", [](double x) { return std::nearbyint(x); }));
    m->method("RoundToInt", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.RoundToInt", loc);
        return Value::integer(static_cast<std::int32_t>(std::nearbyint(arg_number(in, a[0], "math.RoundToInt", loc))));
    });
    m->method("Sign", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "math.Sign", loc);
        double s = arg_number(in, a[0], "math.Sign", loc) < 0 ? -1 : 1;
        return number_like(s, all_int(in, a));
    });
    m->method("Sin", unary("math.Sin", [](double x) { return std::sin(x); }));
    m->method("Sqrt", unary("math.Sqrt", [](double x) { return std::sqrt(x); }));
    m->method("Tan", unary("math.Tan", [](double x) { return std::tan(x); }));
    m->method("ToDeg", unary("math.ToDeg", [](double x) { return x * 180.0 / kPi; }));
    m->method("ToRad", unary("math.ToRad", [](double x) { return x * kPi / 180.0; }));
    add_advanced_math(*m);
    in.set_global("math", Value::object(m));
}

// ---------------------------------------------------------------- string

std::string sub_glyphs(const std::string& s, std::size_t start, std::size_t count) {
    const std::size_t from = utf8_offset(s, start);
    return s.substr(from, count == std::string::npos ? count : utf8_offset(s, count, from) - from);
}

std::vector<std::string> split_by(const std::string& s, const std::vector<std::string>& seps, bool drop_empty) {
    std::vector<std::string> out;
    std::string cur;
    for (std::size_t i = 0; i < s.size();) {
        bool matched = false;
        for (const auto& sep : seps) {
            if (!sep.empty() && s.compare(i, sep.size(), sep) == 0) {
                if (!(drop_empty && cur.empty())) out.push_back(cur);
                cur.clear();
                i += sep.size();
                matched = true;
                break;
            }
        }
        if (!matched) cur += s[i++];
    }
    if (!(drop_empty && cur.empty())) out.push_back(cur);
    return out;
}

std::vector<std::string> word_wrap(const std::string& s, std::size_t width) {
    std::vector<std::string> lines;
    if (width == 0) width = 1;
    std::string line;
    for (const auto& word : split_by(s, {" "}, true)) {
        std::string w = word;
        while (utf8_length(w) > width) {  // a word longer than a line is cut
            if (!line.empty()) {
                lines.push_back(line);
                line.clear();
            }
            lines.push_back(sub_glyphs(w, 0, width));
            w = sub_glyphs(w, width, std::string::npos);
        }
        if (w.empty()) continue;
        if (line.empty()) line = w;
        else if (utf8_length(line) + 1 + utf8_length(w) <= width) line += " " + w;
        else {
            lines.push_back(line);
            line = w;
        }
    }
    if (!line.empty() || lines.empty()) lines.push_back(line);
    return lines;
}

void register_string(Interpreter& in) {
    auto s = ns("string");
    s->method("Break", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "string.Break", loc);
        std::int32_t w = arg_int(in, a[1], "string.Break", loc);
        std::vector<Value> items;
        for (auto& l : word_wrap(arg_text(in, a[0]), static_cast<std::size_t>(std::max(1, w)))) {
            items.push_back(Value::string(l));
        }
        return Value::object(make_array(std::move(items)));
    });
    s->method("Capitalize", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "string.Capitalize", loc);
        std::string t = arg_text(in, a[0]);
        if (!t.empty() && t[0] >= 'a' && t[0] <= 'z') t[0] = static_cast<char>(t[0] - 'a' + 'A');
        return Value::string(t);
    });
    s->method("Equals", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "string.Equals", loc);
        return Value::boolean(arg_text(in, a[0]) == arg_text(in, a[1]));
    });
    s->method("Format", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1000, "string.Format", loc);
        std::string f = arg_text(in, a[0]), out;
        for (std::size_t i = 0; i < f.size(); ++i) {
            if (f[i] == '{' && i + 1 < f.size() && f[i + 1] == '{') {
                out += '{';
                ++i;
            } else if (f[i] == '}' && i + 1 < f.size() && f[i + 1] == '}') {
                out += '}';
                ++i;
            } else if (f[i] == '{') {
                std::size_t close = f.find('}', i);
                std::size_t n = 0, j = i + 1;
                bool digits = false;
                while (j < f.size() && f[j] >= '0' && f[j] <= '9') n = n * 10 + static_cast<std::size_t>(f[j++] - '0'), digits = true;
                if (close == std::string::npos || !digits) {
                    out += f[i];
                    continue;
                }
                // "{0:...}" format specifiers are accepted and ignored.
                if (n + 1 >= a.size()) in.fail(loc, "string.Format: no value for {" + std::to_string(n) + "}");
                out += arg_text(in, a[n + 1]);
                i = close;
            } else {
                out += f[i];
            }
        }
        return Value::string(out);
    });
    s->method("IndexOf", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 3, "string.IndexOf", loc);
        std::string t = arg_text(in, a[0]), crit = arg_text(in, a[1]);
        auto off = utf8_offsets(t);
        std::size_t start = 0;
        if (a.size() == 3) start = static_cast<std::size_t>(std::max(0, arg_int(in, a[2], "string.IndexOf", loc)));
        if (start >= off.size()) return Value::integer(-1);
        std::size_t pos = t.find(crit, off[start]);
        if (pos == std::string::npos) return Value::integer(-1);
        auto it = std::lower_bound(off.begin(), off.end(), pos);
        return Value::integer(static_cast<std::int32_t>(it - off.begin()));
    });
    s->method("Join", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 4, "string.Join", loc);
        std::string sep = arg_text(in, a[0]);
        auto arr = a[1].is_object() ? std::dynamic_pointer_cast<ArrayObject>(a[1].as_object()) : nullptr;
        if (!arr) in.fail(loc, "string.Join expects an array as its second argument");
        std::size_t n = arr->items.size();
        std::size_t start = a.size() > 2 ? static_cast<std::size_t>(std::max(0, arg_int(in, a[2], "string.Join", loc))) : 0;
        std::size_t count = a.size() > 3 ? static_cast<std::size_t>(std::max(0, arg_int(in, a[3], "string.Join", loc))) : n;
        std::string out;
        for (std::size_t i = start; i < n && i < start + count; ++i) {
            if (i > start) out += sep;
            out += in.to_text(arr->items[i]);
        }
        return Value::string(out);
    });
    s->method("Size", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "string.Size", loc);
        return Value::integer(static_cast<std::int32_t>(utf8_length(arg_text(in, a[0]))));
    });
    s->method("Split", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 100, "string.Split", loc);
        std::string t = arg_text(in, a[0]);
        bool drop = false;
        std::size_t last = a.size();
        if (a.size() > 1 && in.primitive_of(a.back()).is_bool()) {
            drop = in.primitive_of(a.back()).as_bool();
            --last;
        }
        std::vector<std::string> seps;
        for (std::size_t i = 1; i < last; ++i) seps.push_back(arg_text(in, a[i]));
        if (seps.empty()) seps.push_back(" ");
        std::vector<Value> items;
        for (auto& p : split_by(t, seps, drop)) items.push_back(Value::string(p));
        return Value::object(make_array(std::move(items)));
    });
    s->method("Sub", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 3, "string.Sub", loc);
        std::string t = arg_text(in, a[0]);
        std::int32_t start = arg_int(in, a[1], "string.Sub", loc);
        std::int32_t len = a.size() == 3 ? arg_int(in, a[2], "string.Sub", loc) : -1;
        std::size_t n = utf8_length(t);
        if (start < 0 || static_cast<std::size_t>(start) > n) {
            in.fail(loc, "string.Sub: start " + std::to_string(start) + " is outside the text (size " + std::to_string(n) + ")");
        }
        if (a.size() == 3 && (len < 0 || static_cast<std::size_t>(start) + static_cast<std::size_t>(len) > n)) {
            in.fail(loc, "string.Sub: length " + std::to_string(len) + " goes past the end of the text");
        }
        return Value::string(sub_glyphs(t, static_cast<std::size_t>(start), len < 0 ? std::string::npos : static_cast<std::size_t>(len)));
    });
    s->method("ToLower", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "string.ToLower", loc);
        return Value::string(to_lower_ascii(arg_text(in, a[0])));
    });
    s->method("ToUpper", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "string.ToUpper", loc);
        return Value::string(upper_ascii(arg_text(in, a[0])));
    });
    in.set_global("string", Value::object(s));
}

// ----------------------------------------------------------------- color

Rgb arg_rgb(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    std::string t = arg_text(in, v);
    auto c = parse_rgb(t);
    if (!c) in.fail(loc, std::string(name) + ": '" + t + "' is not a color");
    return *c;
}

std::uint8_t clamp_byte(double d) { return static_cast<std::uint8_t>(std::min(255.0, std::max(0.0, std::round(d)))); }

void register_color(Interpreter& in) {
    auto c = ns("color");
    c->method("FromRGB", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 3, 3, "color.FromRGB", loc);
        return Value::string(to_hex(Rgb{clamp_byte(arg_number(in, a[0], "color.FromRGB", loc)),
                                        clamp_byte(arg_number(in, a[1], "color.FromRGB", loc)),
                                        clamp_byte(arg_number(in, a[2], "color.FromRGB", loc))}));
    });
    c->method("ToRGB", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "color.ToRGB", loc);
        Rgb rgb = arg_rgb(in, a[0], "color.ToRGB", loc);
        return Value::object(make_array({Value::integer(rgb.r), Value::integer(rgb.g), Value::integer(rgb.b)}));
    });
    c->method("Lerp", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 3, 3, "color.Lerp", loc);
        Rgb x = arg_rgb(in, a[0], "color.Lerp", loc), y = arg_rgb(in, a[1], "color.Lerp", loc);
        double t = std::min(1.0, std::max(0.0, arg_number(in, a[2], "color.Lerp", loc)));
        return Value::string(to_hex(Rgb{clamp_byte(x.r + (y.r - x.r) * t), clamp_byte(x.g + (y.g - x.g) * t),
                                        clamp_byte(x.b + (y.b - x.b) * t)}));
    });
    c->method("Random", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 0, 0, "color.Random", loc);
        std::uniform_int_distribution<int> d(0, 255);
        return Value::string(to_hex(Rgb{static_cast<std::uint8_t>(d(in.rng())), static_cast<std::uint8_t>(d(in.rng())),
                                        static_cast<std::uint8_t>(d(in.rng()))}));
    });
    in.set_global("color", Value::object(c));
}

// --------------------------------------------------------------- storage

std::string storage_scope(Interpreter& in) {
    const Module* m = in.current_module();
    return m ? in.storage_key(m->path) : "<none>";
}

void check_storable(Interpreter& in, const Value& v, SourceLoc loc) {
    Value p = in.primitive_of(v);
    if (p.is_object()) in.fail(loc, "storage can only hold numbers, text, booleans and null, not " + in.type_of(v));
}

void register_storage(Interpreter& in) {
    auto s = ns("storage");
    s->method("Delete", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "storage.Delete", loc);
        in.storage().erase(storage_scope(in), arg_text(in, a[0]));
        return Value::null();
    });
    s->method("Get", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 2, "storage.Get", loc);
        return in.storage().get(storage_scope(in), arg_text(in, a[0]), a.size() == 2 ? a[1] : Value::null());
    });
    s->method("Has", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "storage.Has", loc);
        return Value::boolean(in.storage().has(storage_scope(in), arg_text(in, a[0])));
    });
    s->method("Incr", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 2, "storage.Incr", loc);
        std::string key = arg_text(in, a[0]);
        std::int32_t by = a.size() == 2 ? arg_int(in, a[1], "storage.Incr", loc) : 1;
        Value cur = in.storage().get(storage_scope(in), key, Value::integer(0));
        if (!cur.is_int()) in.fail(loc, "storage.Incr: the value at '" + key + "' is not an integer");
        Value next = Value::integer(static_cast<std::int32_t>(static_cast<std::uint32_t>(cur.as_int()) + static_cast<std::uint32_t>(by)));
        in.storage().set(storage_scope(in), key, next);
        return next;
    });
    s->method("Keys", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 0, 0, "storage.Keys", loc);
        std::vector<Value> keys;
        for (const auto& kv : in.storage().table(storage_scope(in))) keys.push_back(Value::string(kv.first));
        return Value::object(make_array(std::move(keys)));
    });
    s->method("Set", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "storage.Set", loc);
        check_storable(in, a[1], loc);
        in.storage().set(storage_scope(in), arg_text(in, a[0]), in.primitive_of(a[1]));
        return Value::null();
    });
    in.set_global("storage", Value::object(s));
}

// ------------------------------------------------------------------ file

// Text files next to the scripts, found in the folders import searches (or
// among the files packed by `mindstone build --add`). Read only, and only
// inside those folders.
bool find_text_file(Interpreter& in, const std::string& name, std::string* text) {
    const auto on_disk = [text](const std::string& path) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec)) return false;
        if (!text) return true;
        std::ifstream f(path, std::ios::binary);
        if (f) text->assign(std::istreambuf_iterator<char>(f), {});
        return static_cast<bool>(f);
    };
    for (const std::string& dir : in.search_dirs()) {
        const std::string path = dir.empty() || dir.back() == '/' ? dir + name : dir + "/" + name;
        if (in.options().files) {
            const std::string prefix = Interpreter::kBundlePrefix;
            auto it = in.options().files->find(path.rfind(prefix, 0) == 0 ? path.substr(prefix.size()) : path);
            if (it == in.options().files->end()) continue;
            if (text) *text = it->second;
            return true;
        }
        if (on_disk(path)) return true;
    }
    // What http.Download brought.
    const std::string folder = data_folder(in, "downloads");
    return !folder.empty() && is_data_name(name) && on_disk(folder + "/" + name);
}

std::string arg_file(Interpreter& in, const Value& v, const char* fn, SourceLoc loc) {
    const std::string name = arg_text(in, v);
    if (!is_script_relative_path(name)) {
        in.fail(loc, std::string(fn) + ": '" + name + "' is not a path inside the script's folder");
    }
    return name;
}

void register_file(Interpreter& in) {
    auto f = ns("file");
    f->method("Read", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "file.Read", loc);
        const std::string name = arg_file(in, a[0], "file.Read", loc);
        std::string text;
        if (!find_text_file(in, name, &text)) in.fail(loc, "file.Read: '" + name + "' not found");
        // Line ends as in the scripts: a file saved on Windows reads the same.
        text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
        return Value::string(text);
    });
    f->method("Exists", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "file.Exists", loc);
        return Value::boolean(find_text_file(in, arg_file(in, a[0], "file.Exists", loc), nullptr));
    });
    in.set_global("file", Value::object(f));
}

} // namespace

bool is_script_relative_path(const std::string& path) {
    if (path.empty() || path.front() == '/' || path.find_first_of("\\:") != std::string::npos) return false;
    for (const std::string& part : split_by(path, {"/"}, false)) {
        if (part.empty() || part == "." || part == "..") return false;
    }
    return true;
}

// Loose scripts share one storage folder, so each folder of scripts has its
// own sounds there; a project or a packaged game has a storage folder of its own.
std::string data_folder(const Interpreter& in, const char* kind) {
    const auto& o = in.options();
    if (o.storage_dir.empty()) return "";
    std::string dir = o.storage_dir + "/" + kind;
    if (o.files || !o.storage_base.empty()) return dir;
    // The folder's whole path as a number (FNV-1a): it may be long or have accents.
    std::uint64_t h = 14695981039346656037u;
    for (char c : in.main_dir()) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211u;
    char name[24];
    std::snprintf(name, sizeof(name), "/_%016llx", static_cast<unsigned long long>(h));
    return dir + name;
}

bool is_data_name(const std::string& name) {
    bool good = !name.empty() && name.size() <= 100 && name[0] != '.';
    for (char c : name) good = good && c != '/' && c != '\\' && c != ':' && static_cast<unsigned char>(c) >= 32;
    return good;
}

bool write_data_file(const std::string& folder, const std::string& name, const std::string& bytes) {
    const std::string path = folder + "/" + name, aside = path + ".tmp";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    std::FILE* f = std::fopen(aside.c_str(), "wb");
    bool ok = f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f && std::fclose(f) != 0) ok = false;
    if (ok) std::filesystem::rename(aside, path, ec);
    if (ok && !ec) return true;
    std::filesystem::remove(aside, ec);
    return false;
}

void register_stdlib(Interpreter& in) {
    register_lua(in);
    register_json(in);
    in.set_global("Type", Value::object(std::make_shared<NativeFunction>("Type", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "Type", loc);
        return Value::string(in.type_of(a[0]));
    })));
    auto i = ns("int");
    i->method("Parse", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "int.Parse", loc);
        std::string t = arg_text(in, a[0]);
        std::size_t b = t.find_first_not_of(" \t"), e = t.find_last_not_of(" \t");
        std::string core = b == std::string::npos ? "" : t.substr(b, e - b + 1);
        try {
            std::size_t used = 0;
            long long v = std::stoll(core, &used);
            if (used == core.size() && v >= -2147483648LL && v <= 2147483647LL) {
                return Value::integer(static_cast<std::int32_t>(v));
            }
        } catch (const std::exception&) {  // NOLINT(bugprone-empty-catch): reported below
        }
        in.fail(loc, "int.Parse: \"" + t + "\" is not an integer");
    });
    in.set_global("int", Value::object(i));
    register_math(in);
    register_string(in);
    register_color(in);
    register_storage(in);
    register_file(in);
}

} // namespace stone
