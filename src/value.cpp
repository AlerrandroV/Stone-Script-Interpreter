#include "stone/value.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>

#include "stone/interpreter.hpp"

namespace stone {

// ------------------------------------------------------------------- Value

void Value::copy_object(const Value& o) { new (&object_) ObjectPtr(o.object_); }

void Value::take_object(Value& o) noexcept {
    new (&object_) ObjectPtr(std::move(o.object_));
    o.object_.~shared_ptr();
}

void Value::replace(Value&& o) noexcept {
    if (this == &o) return;
    // The old value goes last: freeing it may reach `o`, or this one.
    Value old;
    old.tag_ = tag_;
    old.take(*this);
    tag_ = o.tag_;
    take(o);
}

void Value::release() noexcept {
    if (tag_ == Tag::Object) {
        object_.~shared_ptr();
    } else if (--text_->refs == 0) {
        delete text_;
    }
}

// ------------------------------------------------------------------ Object

bool Object::get_member(Interpreter&, const std::string&, Value&, SourceLoc) { return false; }
bool Object::set_member(Interpreter&, const std::string&, const Value&, SourceLoc) { return false; }
bool Object::call_method(Interpreter&, const std::string&, std::vector<Value>&, Value&, SourceLoc) {
    return false;
}
bool Object::primitive(Interpreter&, Value&) { return false; }
std::string Object::to_text(Interpreter&) { return "[" + type_name() + "]"; }
Value Object::call(Interpreter& in, std::vector<Value>&, SourceLoc loc) {
    in.fail(loc, "a value of type " + type_name() + " cannot be called");
}

// ------------------------------------------------------------- ArrayObject

namespace {

std::int32_t index_arg(Interpreter& in, const Value& v, SourceLoc loc) {
    Value p = in.primitive_of(v);
    if (!p.is_int()) in.fail(loc, "array index must be an integer, got " + in.type_of(v));
    return p.as_int();
}

void need_args(Interpreter& in, const std::vector<Value>& args, std::size_t n, const char* name, SourceLoc loc) {
    if (args.size() != n) {
        in.fail(loc, std::string(name) + " expects " + std::to_string(n) + " argument(s), got " +
                         std::to_string(args.size()));
    }
}

// Ordering for Sort(): numbers, then strings, then everything else (SPEC 5.5
// leaves mixed types undefined; this just keeps it deterministic).
int sort_rank(const Value& v) {
    if (v.is_null()) return 0;
    if (v.is_bool()) return 1;
    if (v.is_number()) return 2;
    if (v.is_string()) return 3;
    return 4;
}

} // namespace

bool ArrayObject::call_method(Interpreter& in, const std::string& name, std::vector<Value>& args, Value& out,
                              SourceLoc loc) {
    auto check_index = [&](std::int32_t i, std::size_t limit) {
        if (i < 0 || static_cast<std::size_t>(i) >= limit) {
            in.fail(loc, "array index " + std::to_string(i) + " is out of range (size " +
                             std::to_string(items.size()) + ")");
        }
    };
    out = Value::null();
    if (name == "Add") {
        need_args(in, args, 1, "Add", loc);
        items.push_back(args[0]);
    } else if (name == "Clear") {
        need_args(in, args, 0, "Clear", loc);
        items.clear();
    } else if (name == "Contains") {
        need_args(in, args, 1, "Contains", loc);
        bool found = false;
        for (const auto& v : items) found = found || in.same(v, args[0]);
        out = Value::boolean(found);
    } else if (name == "Count") {
        need_args(in, args, 0, "Count", loc);
        out = Value::integer(static_cast<std::int32_t>(items.size()));
    } else if (name == "Emplace") {
        need_args(in, args, 2, "Emplace", loc);
        std::int32_t i = index_arg(in, args[0], loc);
        check_index(i, items.size());
        items[static_cast<std::size_t>(i)] = args[1];
    } else if (name == "IndexOf") {
        need_args(in, args, 1, "IndexOf", loc);
        std::int32_t found = -1;
        for (std::size_t i = 0; i < items.size() && found < 0; ++i) {
            if (in.same(items[i], args[0])) found = static_cast<std::int32_t>(i);
        }
        out = Value::integer(found);
    } else if (name == "Insert") {
        need_args(in, args, 2, "Insert", loc);
        std::int32_t i = index_arg(in, args[0], loc);
        check_index(i, items.size() + 1);
        items.insert(items.begin() + i, args[1]);
    } else if (name == "RemoveAt") {
        need_args(in, args, 1, "RemoveAt", loc);
        std::int32_t i = index_arg(in, args[0], loc);
        check_index(i, items.size());
        out = items[static_cast<std::size_t>(i)];
        items.erase(items.begin() + i);
    } else if (name == "Sort") {
        need_args(in, args, 0, "Sort", loc);
        const auto less = [](const Value& a, const Value& b) {
            int ra = sort_rank(a), rb = sort_rank(b);
            if (ra != rb) return ra < rb;
            if (a.is_number()) return a.as_double() < b.as_double();
            if (a.is_string()) return a.as_string() < b.as_string();
            if (a.is_bool()) return !a.as_bool() && b.as_bool();
            return false;
        };
        // Merges runs of 1, 2, 4... items, equal ones in their order: a tenth
        // of the code of std::stable_sort, which every game would carry.
        const std::size_t n = items.size();
        std::vector<Value> from(n);
        for (std::size_t run = 1; run < n; run *= 2) {
            from.swap(items);
            for (std::size_t to = 0; to < n;) {
                std::size_t a = to, b = std::min(n, to + run);
                const std::size_t a_end = b, b_end = std::min(n, b + run);
                while (to < b_end) {
                    const bool second = a == a_end || (b < b_end && less(from[b], from[a]));
                    items[to++] = std::move(from[second ? b++ : a++]);
                }
            }
        }
    } else {
        return false;
    }
    return true;
}

std::string ArrayObject::to_text(Interpreter& in) {
    std::string s = "[";
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i) s += ", ";
        s += in.to_text(items[i]);
    }
    return s + "]";
}

// -------------------------------------------------------------- HostObject

namespace {
std::uint32_t next_id() {
    static std::atomic<std::uint32_t> last{0};
    return ++last;
}
} // namespace

HostObject::HostObject(std::string n) : name(std::move(n)), id(next_id()) {}

HostObject& HostObject::value(const std::string& key, Value v) {
    getters[to_lower_ascii(key)] = [v = std::move(v)] { return v; };
    return *this;
}
HostObject& HostObject::getter(const std::string& key, Getter g) {
    getters[to_lower_ascii(key)] = std::move(g);
    return *this;
}
HostObject& HostObject::setter(const std::string& key, Setter s) {
    setters[to_lower_ascii(key)] = std::move(s);
    return *this;
}
HostObject& HostObject::method(const std::string& key, NativeFn f) {
    methods[to_lower_ascii(key)] = std::move(f);
    return *this;
}

bool HostObject::get_member(Interpreter&, const std::string& key, Value& out, SourceLoc) {
    std::string k = to_lower_ascii(key);
    if (auto it = getters.find(k); it != getters.end()) {
        out = it->second();
        return true;
    }
    if (auto it = methods.find(k); it != methods.end()) {
        out = Value::object(std::make_shared<NativeFunction>(name + "." + key, it->second));
        return true;
    }
    return false;
}

bool HostObject::set_member(Interpreter& in, const std::string& key, const Value& v, SourceLoc loc) {
    auto it = setters.find(to_lower_ascii(key));
    if (it == setters.end()) return false;
    it->second(in, v, loc);
    return true;
}

bool HostObject::call_method(Interpreter& in, const std::string& key, std::vector<Value>& args, Value& out,
                             SourceLoc loc) {
    auto it = methods.find(to_lower_ascii(key));
    if (it == methods.end()) return false;
    out = it->second(in, args, loc);
    return true;
}

bool HostObject::primitive(Interpreter&, Value& out) {
    if (!primitive_fn) return false;
    out = primitive_fn();
    return true;
}

std::string HostObject::to_text(Interpreter& in) {
    if (text_fn) return text_fn();
    if (primitive_fn) return in.to_text(primitive_fn());
    // A namespace reads as its name, so `?Type(a) = int` works even though
    // `int` is also the namespace of int.Parse (manual example).
    return name;
}

// ----------------------------------------------------------------- helpers

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

std::string format_float(double d) {
    if (std::isnan(d)) return "NaN";
    if (std::isinf(d)) return d > 0 ? "Infinity" : "-Infinity";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.7g", d);
    std::string s = buf;
    if (s == "-0") s = "0";
    return s;
}

namespace {

// Where the glyph after the one at i starts.
std::size_t next_glyph(const std::string& s, std::size_t i) {
    const auto c = static_cast<unsigned char>(s[i]);
    const std::size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
    return std::min(i + len, s.size());
}

} // namespace

std::vector<std::size_t> utf8_offsets(const std::string& s) {
    std::vector<std::size_t> out;
    out.reserve(s.size() + 1);
    for (std::size_t i = 0; i < s.size(); i = next_glyph(s, i)) out.push_back(i);
    out.push_back(s.size());
    return out;
}

std::size_t utf8_length(const std::string& s) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < s.size(); i = next_glyph(s, i)) ++n;
    return n;
}

std::size_t utf8_offset(const std::string& s, std::size_t glyph, std::size_t from) {
    for (; glyph > 0 && from < s.size(); --glyph) from = next_glyph(s, from);
    return from;
}

std::u32string utf8_decode(const std::string& s) {
    std::u32string out;
    for (std::size_t i = 0; i < s.size();) {
        auto c = static_cast<unsigned char>(s[i]);
        char32_t cp;
        std::size_t len;
        if (c < 0x80) {
            cp = c;
            len = 1;
        } else if ((c >> 5) == 0x6) {
            cp = c & 0x1F;
            len = 2;
        } else if ((c >> 4) == 0xE) {
            cp = c & 0x0F;
            len = 3;
        } else if ((c >> 3) == 0x1E) {
            cp = c & 0x07;
            len = 4;
        } else {
            out.push_back(U'�');
            ++i;
            continue;
        }
        if (i + len > s.size()) {
            out.push_back(U'�');
            break;
        }
        for (std::size_t k = 1; k < len; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += len;
    }
    return out;
}

void utf8_append(std::string& out, char32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

} // namespace stone
