#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "stone/lexer.hpp"

using stone::TokenKind;

static int failures = 0;

static void check(bool cond, const std::string& what) {
    if (!cond) {
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }
}

static std::vector<TokenKind> kinds(const std::string& src) {
    std::vector<TokenKind> out;
    for (const auto& t : stone::Lexer(src).tokenize()) out.push_back(t.kind);
    return out;
}

int main() {
    // Conditional with an indented block and an else branch.
    auto ks = kinds("?loc = caves\n  equip wand\n:\n  equip sword\n");
    using K = TokenKind;
    std::vector<K> expect = {
        K::Question, K::Identifier, K::Operator, K::Identifier, K::Newline,
        K::Indent, K::Identifier, K::Identifier, K::Newline,
        K::Dedent, K::Colon, K::Newline,
        K::Indent, K::Identifier, K::Identifier, K::Newline,
        K::Dedent, K::End,
    };
    check(ks == expect, "conditional block tokens");

    // Comments and blank lines do not affect indentation.
    // Blank and comment-only lines must not produce Indent/Dedent.
    bool bad_indent = false;
    for (K k : kinds("// hi\n\n  // indented comment\nx\n")) {
        bad_indent |= (k == K::Indent || k == K::Dedent);
    }
    check(!bad_indent, "comments/blank lines do not affect indentation");

    // Tabs in indentation are an error.
    bool has_err = false;
    for (K k : kinds("\tx\n")) has_err |= (k == K::Error);
    check(has_err, "tab indentation is an error");

    // Inconsistent dedent is an error.
    has_err = false;
    for (K k : kinds("a\n    b\n  c\n")) has_err |= (k == K::Error);
    check(has_err, "inconsistent dedent is an error");

    if (failures) { std::cerr << failures << " failure(s)\n"; return EXIT_FAILURE; }
    std::cout << "lexer tests passed\n";
    return EXIT_SUCCESS;
}
