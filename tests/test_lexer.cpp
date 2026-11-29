#include <vector>

#include "check.hpp"
#include "stone/lexer.hpp"

using namespace stone;

static std::string kinds(const std::string& text) {
    std::string out;
    for (const auto& t : lex_line(text)) {
        if (!out.empty()) out += ' ';
        out += to_string(t.kind);
        if (t.kind == Tok::Op || t.kind == Tok::Ident || t.kind == Tok::Int || t.kind == Tok::Float) {
            out += ':' + t.text;
        }
    }
    return out;
}

int main() {
    CHECK_EQ(kinds("?loc = caves"), std::string("Op:? Ident:loc Op:= Ident:caves End"));
    // A range is not a float.
    CHECK_EQ(kinds("5..-2"), std::string("Int:5 Op:.. Op:- Int:2 End"));
    CHECK_EQ(kinds("2.5 * a"), std::string("Float:2.5 Op:* Ident:a End"));
    CHECK_EQ(kinds("a<=b>=c"), std::string("Ident:a Op:<= Ident:b Op:>= Ident:c End"));
    CHECK_EQ(kinds("i++"), std::string("Ident:i Op:++ End"));
    CHECK_EQ(kinds("foe.buffs.count"),
             std::string("Ident:foe Op:. Ident:buffs Op:. Ident:count End"));
    CHECK_EQ(kinds("#ffffff"), std::string("Hash End"));
    CHECK_EQ(kinds("\"a b\""), std::string("String End"));
    CHECK_EQ(kinds("\"open"), std::string("Error End"));
    CHECK_EQ(kinds("a ; b"), std::string("Ident:a Error Ident:b End"));

    auto toks = lex_line("  x = 10");
    CHECK_EQ(toks[0].offset, std::size_t(2));
    CHECK_EQ(toks[2].offset, std::size_t(6));
    CHECK_EQ(toks[2].length, std::size_t(2));
    return finish("lexer");
}
