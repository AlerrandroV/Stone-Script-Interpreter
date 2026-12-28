// `json` (SPEC 14.5): reading and writing JSON in the scripts.
#include <memory>
#include <string>

#include "check.hpp"
#include "stone/json.hpp"
#include "stone/runtime.hpp"

using namespace stone;

namespace {

// Runs a script for a frame; `text` is its variable r, `error` what stopped it.
struct Run {
    std::string text, error;

    explicit Run(const std::string& src) {
        Runtime rt{Runtime::Options{}};
        Diagnostics d("x.ss");
        if (!rt.load_text("x.ss", src, d)) {
            error = "syntax: " + d.items().front().message;
            return;
        }
        rt.step();
        error = rt.last_error();
        Value v;
        if (error.empty() && rt.main().get_member(rt.interpreter(), "r", v, SourceLoc{})) text = rt.interpreter().to_text(v);
    }
};

// StoneScript texts have no escapes: the JSON goes in an ascii block.
std::string with(const std::string& json, const std::string& rest) {
    return "var d = json.Parse(ascii\n" + json + "\nasciiend)\nvar r\n" + rest;
}

bool parses(const std::string& s) {
    std::string error;
    json_parse(s, error);
    return error.empty();
}

std::string error_of(const std::string& s) {
    std::string error;
    json_parse(s, error);
    return error;
}

const std::string kDoc = R"({"nome":"Ana","a":[1,2.5,"é",null,true],"longe":3000000000,"o":{"x":-7}})";

void reads() {
    CHECK_EQ(Run(with(kDoc, "r = d.nome")).text, "Ana");
    CHECK_EQ(Run(with(kDoc, "r = d.a[1] + 1")).text, "3.5");
    CHECK_EQ(Run(with(kDoc, "r = d.a[2] + d.a[3] + d.a[4]")).text, "énulltrue");
    CHECK_EQ(Run(with(kDoc, "r = d.a.Count()")).text, "5");
    CHECK_EQ(Run(with(kDoc, "r = Type(d.longe) + Type(d.o.x) + Type(d)")).text, "floatintobject");
    CHECK_EQ(Run(with(kDoc, "r = d.o.x")).text, "-7");
    CHECK_EQ(Run("var r = json.Parse(\" 12 \") + json.Parse(\"-0\") + json.Parse(\"2e2\")").text, "212");

    std::string error;
    const Value v = json_parse(R"("a\"\\\/\b\f\n\r\t\u00e9\ud83d\ude00\ud800x")", error);
    CHECK_EQ(error, "");
    CHECK_EQ(v.as_string(), "a\"\\/\b\f\n\r\té😀\xEF\xBF\xBDx");
    CHECK(json_parse("2147483647", error).is_int());
    CHECK(json_parse("2147483648", error).is_float());
    CHECK(json_parse("-2147483648", error).is_int());
    CHECK(json_parse("\xEF\xBB\xBF[]", error).is_object());  // a byte order mark
    CHECK_EQ(error, "");
}

void objects() {
    CHECK_EQ(Run(with(kDoc, "r = d.Get(\"x\", 7) + d.Get(\"longe\", 7)")).text, "3e+09");
    CHECK_EQ(Run(with(kDoc, "r = d.Get(\"x\")")).text, "null");
    CHECK_EQ(Run(with(kDoc, "r = \"\" + d.Has(\"a\") + d.Has(\"A\")")).text, "truefalse");
    CHECK_EQ(Run(with(kDoc, "r = string.Join(\" \", d.Keys())")).text, "nome a longe o");
    CHECK_EQ(Run(with(kDoc, "d.Set(\"b c\", 1)\nd.nome = 2\nd.novo = [3]\nr = d.Get(\"b c\") + d.nome + d.novo[0]")).text, "6");
    CHECK(Run(with(kDoc, "r = d.nomee")).error.find("nomee") != std::string::npos);
    CHECK_EQ(Run(with(R"({"a":1,"b":2,"a":3})", "r = json.Text(d)")).text, R"({"a":3,"b":2})");
    CHECK_EQ(Run(with(R"({"Get":1,"keys":2})", "r = d.Get(\"Get\") + d.keys")).text, "3");
    CHECK_EQ(Run("var r = json.Object()\nr.nome = \"Ana\"\nr.p = [1, 2]").text, R"({"nome":"Ana","p":[1,2]})");
}

void writes() {
    CHECK_EQ(Run(with(kDoc, "r = json.Text(d)")).text, kDoc);
    CHECK_EQ(Run("var r = json.Text([1, 0.1, true, null, [], \"a\"])").text, R"([1,0.1,true,null,[],"a"])");
    CHECK_EQ(Run("var r = json.Text(1.0 / 3)").text, "0.3333333333333333");
    CHECK_EQ(Run("var r = json.Text(time)").text, "0");

    const std::string text = R"("a\"\\\n\r\t\u0001é😀")";
    std::string error, out;
    Runtime rt{Runtime::Options{}};
    CHECK(json_text(rt.interpreter(), json_parse(text, error), out, error));
    CHECK_EQ(out, text);

    CHECK(Run("var r = json.Text(math)").error.find("JSON") != std::string::npos);

    // Inside itself: an error, not a crash. Undone at the end, or it would leak.
    const auto itself = [&](const char* start) {
        Diagnostics d("x.ss");
        CHECK(rt.load_text("x.ss", start, d));
        rt.step();
        CHECK(rt.last_error().find("64") != std::string::npos);
        Value o;
        rt.main().get_member(rt.interpreter(), "o", o, SourceLoc{});
        CHECK_EQ(rt.interpreter().to_text(o), "[object]");  // printing it does not stop the game
        o.as_object()->set_member(rt.interpreter(), "o", Value::null(), SourceLoc{});
    };
    itself("var o = json.Object()\no.o = o\nvar r = json.Text(o)");
    itself("var o = json.Object()\no.o = [[o]]\nvar r = json.Text(o)");
}

void refuses() {
    for (std::size_t n = 0; n < kDoc.size(); ++n) CHECK(!parses(kDoc.substr(0, n)));
    CHECK(parses(kDoc + " \n"));
    for (const char* bad : {"", " ", "[1,]", "{\"a\":1,}", "{a:1}", "{\"a\" 1}", "[1 2]", "01", "1.", ".5", "+1", "1e", "-", "tru",
                            "nulll", "'a'", "\"a", "\"\\x\"", "\"\\u12g4\"", "\"\\u12\"", "\"a\nb\"", "[1]]", "NaN", "1e999", "//a\n1"}) {
        if (parses(bad)) std::cerr << "accepted: " << bad << "\n";
        CHECK(!parses(bad));
    }
    CHECK(parses(std::string(64, '[') + std::string(64, ']')));
    CHECK(!parses(std::string(65, '[') + std::string(65, ']')));
    CHECK(!parses(std::string(100000, '[')));
    CHECK(error_of("[1,\n  x]").find("line 2, column 3") != std::string::npos);
    CHECK(Run("var r = json.Parse(\"<html>\")").error.find("json.Parse: line 1, column 1") != std::string::npos);
}

void in_lua() {
    const auto lua = [](const std::string& code) { return Run("var r = lua.Run(ascii\n" + code + "\nasciiend)"); };
    CHECK_EQ(lua(R"(local d = stone.json.Parse('{"a":[1,2],"o":{"x":5}}')
return d.a[2] + d.o.x + d:Get("z", 10))").text, "17");
    CHECK_EQ(lua(R"(local d = stone.json.Parse('{"a":1}')
return tostring(d.falta))").text, "nil");
    CHECK_EQ(lua(R"(return stone.json.Text({ nome = "Ana" }))").text, R"({"nome":"Ana"})");
    CHECK_EQ(lua(R"(return stone.json.Text({ p = { 1, { x = true } } }))").text, R"({"p":[1,{"x":true}]})");
    CHECK_EQ(lua(R"(return stone.json.Text({ {}, 1 }))").text, "[[],1]");
    CHECK(lua(R"(return stone.json.Text({ f = print }))").error.find("JSON") != std::string::npos);
}

}  // namespace

int main() {
    reads();
    objects();
    writes();
    refuses();
    in_lua();
    return finish("json");
}
