#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "stone/token.hpp"

namespace stone {

// Turns source text into tokens. Indentation is emitted as Indent/Dedent
// tokens so the parser can work with blocks without re-scanning whitespace.
// Tab characters are rejected in indentation (report an Error token).
class Lexer {
public:
    explicit Lexer(std::string_view source);
    std::vector<Token> tokenize();

private:
    std::string_view src_;
    std::size_t pos_ = 0;
    int line_ = 1;
    int col_ = 1;
    std::vector<int> indent_stack_{0};

    char peek(std::size_t off = 0) const;
    char advance();
    bool at_end() const { return pos_ >= src_.size(); }
    void handle_line_start(std::vector<Token>& out);
    void push(std::vector<Token>& out, TokenKind k, std::string text, int line, int col);
};

} // namespace stone
