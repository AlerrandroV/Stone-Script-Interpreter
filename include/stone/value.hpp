#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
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
    Value() noexcept : raw_(0) {}
    Value(const Value& o) : tag_(o.tag_) { copy(o); }
    Value(Value&& o) noexcept : tag_(o.tag_) { take(o); }
    Value& operator=(const Value& o) {
        if (plain() && o.plain()) {
            tag_ = o.tag_;
            raw_ = o.raw_;
        } else {
            replace(Value(o));
        }
        return *this;
    }
    Value& operator=(Value&& o) noexcept {
        if (plain() && o.plain()) {
            tag_ = o.tag_;
            raw_ = o.raw_;
        } else {
            replace(std::move(o));
        }
        return *this;
    }
    ~Value() {
        if (!plain()) release();
    }

    static Value null() { return {}; }
    static Value boolean(bool b) {
        Value v;
        v.tag_ = Tag::Bool;
        v.raw_ = b ? 1 : 0;
        return v;
    }
    static Value integer(std::int32_t i) {
        Value v;
        v.set_int(i);
        return v;
    }
    static Value number(double d) {
        Value v;
        v.set_float(d);
        return v;
    }
    static Value string(std::string s) {
        Value v;
        v.text_ = new Text{std::move(s), 1};
        v.tag_ = Tag::String;
        return v;
    }
    static Value object(ObjectPtr o) {
        Value v;
        new (&v.object_) ObjectPtr(std::move(o));
        v.tag_ = Tag::Object;
        return v;
    }
    // A variable whose `var` has not run yet. Scripts never see it.
    static Value unset() {
        Value v;
        v.tag_ = Tag::Unset;
        return v;
    }

    bool is_null() const { return tag_ == Tag::Null; }
    bool is_unset() const { return tag_ == Tag::Unset; }
    bool is_bool() const { return tag_ == Tag::Bool; }
    bool is_int() const { return tag_ == Tag::Int; }
    bool is_float() const { return tag_ == Tag::Float; }
    bool is_number() const { return is_int() || is_float(); }
    bool is_string() const { return tag_ == Tag::String; }
    bool is_object() const { return tag_ == Tag::Object; }

    bool as_bool() const { return raw_ != 0; }
    std::int32_t as_int() const { return static_cast<std::int32_t>(raw_); }
    double as_float() const { return float_; }
    double as_double() const { return is_int() ? as_int() : as_float(); }
    const std::string& as_string() const { return text_->chars; }
    const ObjectPtr& as_object() const { return object_; }

    void set_bool(bool b) {
        if (!plain()) release();
        tag_ = Tag::Bool;
        raw_ = b ? 1 : 0;
    }
    void set_int(std::int32_t i) {
        if (!plain()) release();
        tag_ = Tag::Int;
        raw_ = i;
    }
    void set_float(double d) {
        if (!plain()) release();
        tag_ = Tag::Float;
        float_ = d;
    }
    // The text, to add to it, if no other value shares it. Null otherwise.
    std::string* own_string() { return is_string() && text_->refs == 1 ? &text_->chars : nullptr; }

private:
    enum class Tag : std::uint8_t { Null, Unset, Bool, Int, Float, String, Object };
    // Texts never change once shared, so copies of a value point to the same
    // one. The count is not atomic: a script's values stay in its thread.
    struct Text {
        std::string chars;
        std::uint32_t refs;
    };

    bool plain() const { return tag_ < Tag::String; }
    void copy(const Value& o) {
        if (o.plain()) {
            raw_ = o.raw_;
        } else if (o.tag_ == Tag::String) {
            text_ = o.text_;
            ++text_->refs;
        } else {
            copy_object(o);
        }
    }
    void take(Value& o) noexcept {  // tag_ is already o's; leaves it null
        if (tag_ == Tag::Object) {
            take_object(o);
        } else {
            raw_ = o.raw_;
        }
        o.tag_ = Tag::Null;
    }
    // Apart, so that each library does not carry its own copies of them.
    void copy_object(const Value& o);
    void take_object(Value& o) noexcept;
    void replace(Value&& o) noexcept;
    void release() noexcept;  // of a text or an object

    union {
        std::int64_t raw_;  // bool, int and, to copy them, float and text
        double float_;
        Text* text_;
        ObjectPtr object_;
    };
    Tag tag_ = Tag::Null;
};

// Thrown for errors while a script runs. Aborts the current frame (SPEC 11).
struct RuntimeError : std::runtime_error {
    RuntimeError(SourceLoc l, std::string f, const std::string& message)
        : std::runtime_error(message), loc(l), file(std::move(f)) {}
    SourceLoc loc;
    std::string file;
};

using NativeFn = std::function<Value(Interpreter&, std::vector<Value>& args, SourceLoc loc)>;

struct ArrayObject;
struct HostObject;

// Everything that is not a primitive: arrays, script instances, functions and
// host objects. Member names are case-sensitive for script objects and
// case-insensitive for host objects (SPEC 6.3).
struct Object : std::enable_shared_from_this<Object> {
    virtual ~Object() = default;

    // What it is, without the cost of a dynamic_cast.
    virtual ArrayObject* as_array() { return nullptr; }
    virtual HostObject* as_host() { return nullptr; }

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

    ArrayObject* as_array() override { return this; }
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

    explicit HostObject(std::string n);

    HostObject* as_host() override { return this; }

    std::string name;
    // Never repeated: a call keeps the method it found in the object of this id.
    const std::uint32_t id;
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
