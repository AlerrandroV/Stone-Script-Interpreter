// `json` (SPEC 14.5). Every game carries this file: kept small.
#include "stone/json.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "stone/interpreter.hpp"
#include "stone/natives.hpp"

namespace stone {

namespace {

constexpr int kMaxLevels = 64;

// A JSON object: data.name reads what is there, Get("name") what may not be.
struct JsonObject : Object {
    std::vector<std::pair<std::string, Value>> items;       // in the order of the text
    std::unordered_map<std::string, std::size_t> where;

    Value* find(const std::string& name) {
        const auto it = where.find(name);
        return it == where.end() ? nullptr : &items[it->second].second;
    }
    void put(const std::string& name, Value value) {
        const auto [it, fresh] = where.emplace(name, items.size());
        if (fresh) items.emplace_back(name, std::move(value));
        else items[it->second].second = std::move(value);
    }

    bool get_member(Interpreter&, const std::string& name, Value& out, SourceLoc) override {
        const Value* found = find(name);
        if (found) out = *found;
        return found != nullptr;
    }
    bool set_member(Interpreter&, const std::string& name, const Value& value, SourceLoc) override {
        put(name, value);
        return true;
    }
    bool data_methods(const std::string& name) const override {
        const std::string n = to_lower_ascii(name);
        return n == "get" || n == "set" || n == "has" || n == "keys";
    }
    bool members(Interpreter&, std::vector<std::pair<std::string, Value>>& out) override {
        out = items;
        return true;
    }

    bool call_method(Interpreter& in, const std::string& name, std::vector<Value>& a, Value& out, SourceLoc loc) override {
        if (!data_methods(name)) return false;
        const char kind = to_lower_ascii(name)[0];
        const std::size_t least = kind == 'k' ? 0 : kind == 's' ? 2 : 1;
        check_arity(in, a, least, kind == 'g' ? 2 : least, name.c_str(), loc);
        const std::string key = a.empty() ? "" : in.to_text(a[0]);
        const Value* found = find(key);
        out = Value::null();
        if (kind == 'g') {
            out = found ? *found : a.size() > 1 ? a[1] : out;
        } else if (kind == 's') {
            put(key, a[1]);
        } else if (kind == 'h') {
            out = Value::boolean(found != nullptr);
        } else {
            auto keys = std::make_shared<ArrayObject>();
            for (const auto& item : items) keys->items.push_back(Value::string(item.first));
            out = Value::object(keys);
        }
        return true;
    }

    std::string to_text(Interpreter& in) override {
        std::string text, error;
        return json_text(in, Value::object(shared_from_this()), text, error) ? text : "[object]";
    }
};

struct Reader {
    const std::string& text;
    std::string& error;
    std::size_t at = 0;

    bool bad(const char* why) {
        std::size_t line = 1, column = 1;
        for (std::size_t i = 0; i < at && i < text.size(); ++i) {
            const bool next = text[i] == '\n';
            line += next;
            column = next ? 1 : column + ((text[i] & 0xC0) != 0x80);
        }
        error = "line " + std::to_string(line) + ", column " + std::to_string(column) + ": " + why;
        return false;
    }
    char peek() const { return at < text.size() ? text[at] : '\0'; }
    void space() {
        while (at < text.size() && std::strchr(" \t\r\n", text[at]) && text[at]) ++at;
    }
    bool digits() {
        const std::size_t from = at;
        while (peek() >= '0' && peek() <= '9') ++at;
        return at > from;
    }

    bool number(Value& out) {
        const std::size_t from = at;
        bool whole = true;
        if (peek() == '-') ++at;
        if (peek() == '0') ++at;
        else if (!digits()) return bad("expected a number");
        if (peek() == '.') {
            whole = false;
            ++at;
            if (!digits()) return bad("expected a digit");
        }
        if (peek() == 'e' || peek() == 'E') {
            whole = false;
            ++at;
            if (peek() == '+' || peek() == '-') ++at;
            if (!digits()) return bad("expected a digit");
        }
        const double d = std::strtod(text.substr(from, at - from).c_str(), nullptr);
        if (!std::isfinite(d)) return bad("the number is too big");
        out = whole && std::fabs(d + 0.5) <= 2147483647.5 ? Value::integer(static_cast<std::int32_t>(d)) : Value::number(d);
        return true;
    }

    bool hex(char32_t& code) {
        code = 0;
        for (int i = 0; i < 4; ++i, ++at) {
            const char* digit = peek() ? std::strchr("0123456789abcdef0123456789ABCDEF", peek()) : nullptr;
            if (!digit) return bad("expected four hexadecimal digits");
            code = code * 16 + static_cast<char32_t>(digit - "0123456789abcdef0123456789ABCDEF") % 16;
        }
        return true;
    }

    bool string(std::string& out) {
        if (peek() != '"') return bad("expected a text in quotes");
        for (++at; peek() != '"';) {
            if (at >= text.size()) return bad("the text has no closing quote");
            const char c = text[at];
            if (static_cast<unsigned char>(c) < ' ') return bad("a line break or control character inside a text");
            ++at;
            if (c != '\\') {
                out += c;
                continue;
            }
            static const char kFrom[] = "\"\\/bfnrtu", kTo[] = "\"\\/\b\f\n\r\t";
            const char* escape = peek() ? std::strchr(kFrom, peek()) : nullptr;
            if (!escape) return bad("unknown escape");
            ++at;
            if (*escape != 'u') {
                out += kTo[escape - kFrom];
                continue;
            }
            char32_t code = 0, low = 0;
            if (!hex(code)) return false;
            if (code >= 0xD800 && code < 0xDC00 && text.compare(at, 2, "\\u") == 0) {  // two halves of one character
                const std::size_t back = at;
                at += 2;
                if (!hex(low)) return false;
                if (low >= 0xDC00 && low < 0xE000) code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                else at = back;
            }
            utf8_append(out, code >= 0xD800 && code < 0xE000 ? 0xFFFD : code);
        }
        ++at;
        return true;
    }

    bool value(Value& out, int level) {
        space();
        const char c = peek();
        if (c == '"') {
            std::string s;
            if (!string(s)) return false;
            out = Value::string(std::move(s));
            return true;
        }
        if (c == '[' || c == '{') {
            if (level == kMaxLevels) return bad("more than 64 levels");
            const char close = c == '[' ? ']' : '}';
            auto list = std::make_shared<ArrayObject>();
            auto object = std::make_shared<JsonObject>();
            ++at;
            space();
            for (bool first = true; peek() != close; first = false) {
                if (!first) {
                    if (peek() != ',') return bad(c == '[' ? "expected , or ]" : "expected , or }");
                    ++at;
                    space();
                }
                std::string name;
                if (c == '{') {
                    if (!string(name)) return false;
                    space();
                    if (peek() != ':') return bad("expected :");
                    ++at;
                }
                Value item;
                if (!value(item, level + 1)) return false;
                if (c == '[') list->items.push_back(std::move(item));
                else object->put(name, std::move(item));
                space();
                if (peek() != close && peek() != ',') return bad(c == '[' ? "expected , or ]" : "expected , or }");
            }
            ++at;
            out = c == '[' ? Value::object(list) : Value::object(object);
            return true;
        }
        for (const char* word : {"true", "false", "null"}) {
            if (text.compare(at, std::strlen(word), word) != 0) continue;
            at += std::strlen(word);
            out = *word == 'n' ? Value::null() : Value::boolean(*word == 't');
            return true;
        }
        if (c != '-' && (c < '0' || c > '9')) return bad("expected a value");
        return number(out);
    }
};

void write_string(const std::string& s, std::string& out) {
    out += '"';
    for (const char c : s) {
        if (c && std::strchr("\"\\\n\r\t", c)) {
            out += '\\';
            out += c == '\n' ? 'n' : c == '\r' ? 'r' : c == '\t' ? 't' : c;
        } else if (static_cast<unsigned char>(c) < ' ') {
            char code[8];
            std::snprintf(code, sizeof code, "\\u%04x", static_cast<unsigned>(c));
            out += code;
        } else {
            out += c;
        }
    }
    out += '"';
}

bool write(Interpreter& in, const Value& v, int level, std::string& out, std::string& error) {
    if (v.is_string()) {
        write_string(v.as_string(), out);
    } else if (v.is_float()) {
        if (!std::isfinite(v.as_float())) {
            error = "JSON has no way to write " + format_float(v.as_float());
            return false;
        }
        char text[40];
        for (int digits = 15; digits <= 17; ++digits) {  // the shortest that reads back the same
            std::snprintf(text, sizeof text, "%.*g", digits, v.as_float());
            if (std::strtod(text, nullptr) == v.as_float()) break;
        }
        out += text;
    } else if (!v.is_object()) {
        out += in.to_text(v);
    } else {
        Object& object = *v.as_object();
        const auto* list = dynamic_cast<const ArrayObject*>(&object);
        std::vector<std::pair<std::string, Value>> members;
        Value plain;
        if (!list && object.primitive(in, plain)) return write(in, plain, level, out, error);
        if (!list && !object.members(in, members)) {
            error = "JSON has no way to write " + in.to_text(v);
            return false;
        }
        if (level == kMaxLevels) {
            error = "more than 64 levels: is a list or object inside itself?";
            return false;
        }
        // An empty Lua table is written as a list.
        const bool square = list || (members.empty() && !dynamic_cast<const JsonObject*>(&object));
        out += square ? '[' : '{';
        const std::size_t count = list ? list->items.size() : members.size();
        for (std::size_t i = 0; i < count; ++i) {
            if (i) out += ',';
            if (!list) {
                write_string(members[i].first, out);
                out += ':';
            }
            if (!write(in, list ? list->items[i] : members[i].second, level + 1, out, error)) return false;
        }
        out += square ? ']' : '}';
    }
    return true;
}

} // namespace

Value json_parse(const std::string& text, std::string& error) {
    error.clear();
    Reader reader{text, error};
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) reader.at = 3;
    Value out;
    if (reader.value(out, 0)) {
        reader.space();
        if (reader.at == text.size()) return out;
        reader.bad("something after the end of the value");
    }
    return Value::null();
}

bool json_text(Interpreter& in, const Value& value, std::string& out, std::string& error) {
    out.clear();
    return write(in, value, 0, out, error);
}

void register_json(Interpreter& interpreter) {
    auto json = std::make_shared<HostObject>("json");
    json->method("Parse", [](Interpreter& in, std::vector<Value>& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "json.Parse", loc);
        std::string error;
        const Value out = json_parse(in.to_text(a[0]), error);
        if (!error.empty()) in.fail(loc, "json.Parse: " + error);
        return out;
    });
    json->method("Text", [](Interpreter& in, std::vector<Value>& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "json.Text", loc);
        std::string out, error;
        if (!json_text(in, a[0], out, error)) in.fail(loc, "json.Text: " + error);
        return Value::string(out);
    });
    json->method("Object", [](Interpreter& in, std::vector<Value>& a, SourceLoc loc) {
        check_arity(in, a, 0, 0, "json.Object", loc);
        return Value::object(std::make_shared<JsonObject>());
    });
    interpreter.set_global("json", Value::object(json));
}

} // namespace stone
