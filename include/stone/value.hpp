#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "stone/diagnostic.hpp"

namespace stone {

class Interpreter;
struct Object;
using ObjectPtr = std::shared_ptr<Object>;

// A StoneScript value (SPEC 5). Built with the named factories so that no
// accidental conversion (const char* -> bool) can sneak in.
class Value {
public:
    Value() = default;

    static Value null() { return Value(); }
    static Value boolean(bool b) { return Value(Storage(b)); }
    static Value integer(std::int32_t i) { return Value(Storage(i)); }
    static Value number(double d) { return Value(Storage(d)); }
    static Value string(std::string s) { return Value(Storage(std::move(s))); }
    static Value object(ObjectPtr o) { return Value(Storage(std::move(o))); }

    bool is_null() const { return std::holds_alternative<std::monostate>(v_); }
    bool is_bool() const { return std::holds_alternative<bool>(v_); }
    bool is_int() const { return std::holds_alternative<std::int32_t>(v_); }
    bool is_float() const { return std::holds_alternative<double>(v_); }
    bool is_number() const { return is_int() || is_float(); }
    bool is_string() const { return std::holds_alternative<std::string>(v_); }
    bool is_object() const { return std::holds_alternative<ObjectPtr>(v_); }

    bool as_bool() const { return std::get<bool>(v_); }
    std::int32_t as_int() const { return std::get<std::int32_t>(v_); }
    double as_float() const { return std::get<double>(v_); }
    double as_double() const { return is_int() ? as_int() : as_float(); }
    const std::string& as_string() const { return std::get<std::string>(v_); }
    const ObjectPtr& as_object() const { return std::get<ObjectPtr>(v_); }

private:
    using Storage = std::variant<std::monostate, bool, std::int32_t, double, std::string, ObjectPtr>;
    explicit Value(Storage s) : v_(std::move(s)) {}
    Storage v_;
};

// Thrown for errors while a script runs. Aborts the current frame (SPEC 11).
struct RuntimeError : std::runtime_error {
    RuntimeError(SourceLoc l, std::string f, const std::string& message)
        : std::runtime_error(message), loc(l), file(std::move(f)) {}
    SourceLoc loc;
    std::string file;
};

using NativeFn = std::function<Value(Interpreter&, std::vector<Value>& args, SourceLoc loc)>;

// Everything that is not a primitive: arrays, script instances, functions and
// host objects. Member names are case-sensitive for script objects and
// case-insensitive for host objects (SPEC 6.3).
struct Object : std::enable_shared_from_this<Object> {
    virtual ~Object() = default;

    // The string Type() returns.
    virtual std::string type_name() const { return "object"; }

    // Reads a member. Returns false if there is no such member.
    virtual bool get_member(Interpreter&, const std::string& name, Value& out, SourceLoc loc);
    // Writes a member. Returns false if the member cannot be assigned.
    virtual bool set_member(Interpreter&, const std::string& name, const Value& value, SourceLoc loc);
    // Calls a method. Returns false if there is no such method.
    virtual bool call_method(Interpreter&, const std::string& name, std::vector<Value>& args, Value& out,
                             SourceLoc loc);

    // The names and values it holds, for json.Text. False if it is not plain data.
    virtual bool members(Interpreter&, std::vector<std::pair<std::string, Value>>&) { return false; }
    // For data read from JSON: whether `name` is a method. Lua sees nil for
    // any other name that is not there, and a method everywhere else.
    virtual bool data_methods(const std::string&) const { return true; }

    // Host objects that also act as a plain value, like `time` (a number with
    // members) or `key` (a string with members).
    virtual bool primitive(Interpreter&, Value& out);

    virtual std::string to_text(Interpreter&);

    virtual bool is_callable() const { return false; }
    virtual Value call(Interpreter&, std::vector<Value>& args, SourceLoc loc);
};

struct ArrayObject : Object {
    std::vector<Value> items;

    std::string type_name() const override { return "array"; }
    bool call_method(Interpreter&, const std::string& name, std::vector<Value>& args, Value& out,
                     SourceLoc loc) override;
    std::string to_text(Interpreter&) override;
};

struct NativeFunction : Object {
    NativeFunction(std::string n, NativeFn f) : name(std::move(n)), fn(std::move(f)) {}
    std::string name;
    NativeFn fn;

    std::string type_name() const override { return "function"; }
    bool is_callable() const override { return true; }
    Value call(Interpreter& in, std::vector<Value>& args, SourceLoc loc) override { return fn(in, args, loc); }
    std::string to_text(Interpreter&) override { return "[function " + name + "]"; }
};

// A host object assembled from callbacks: namespaces such as `math`, and
// state objects such as `config` or `time`. Member keys are stored lower-case.
struct HostObject : Object {
    using Getter = std::function<Value()>;
    using Setter = std::function<void(Interpreter&, const Value&, SourceLoc)>;

    explicit HostObject(std::string n) : name(std::move(n)) {}

    std::string name;
    std::unordered_map<std::string, Getter> getters;
    std::unordered_map<std::string, Setter> setters;
    std::unordered_map<std::string, NativeFn> methods;
    std::function<Value()> primitive_fn;   // optional
    std::function<std::string()> text_fn;  // optional

    HostObject& value(const std::string& key, Value v);
    HostObject& getter(const std::string& key, Getter g);
    HostObject& setter(const std::string& key, Setter s);
    HostObject& method(const std::string& key, NativeFn f);

    bool get_member(Interpreter&, const std::string& name, Value& out, SourceLoc loc) override;
    bool set_member(Interpreter&, const std::string& name, const Value& value, SourceLoc loc) override;
    bool call_method(Interpreter&, const std::string& name, std::vector<Value>& args, Value& out,
                     SourceLoc loc) override;
    bool primitive(Interpreter&, Value& out) override;
    std::string to_text(Interpreter&) override;
};

// ------------------------------------------------------------------ helpers

std::string to_lower_ascii(std::string s);

// Formats a float the way the game shows them: up to 7 significant digits,
// no trailing zeros, whole numbers without a decimal point (SPEC 5.2).
std::string format_float(double d);

// UTF-8 helpers. Strings are measured in glyphs (code points), not bytes.
std::vector<std::size_t> utf8_offsets(const std::string& s);  // start of each glyph, plus s.size()
// The byte where the glyph `glyph` places after byte `from` starts (s.size() past the end).
std::size_t utf8_offset(const std::string& s, std::size_t glyph, std::size_t from = 0);
std::size_t utf8_length(const std::string& s);
std::u32string utf8_decode(const std::string& s);
void utf8_append(std::string& out, char32_t c);

} // namespace stone
