#pragma once
#include <cstdint>
#include <string>

namespace stone {

enum class TokenKind : std::uint8_t {
    Identifier,
    Number,
    String,
    Operator,   // = + - * / < > etc.
    Question,   // '?' conditional
    Colon,      // ':' else-branch marker
    Newline,
    Indent,
    Dedent,
    End,
    Error,
};

struct Token {
    TokenKind kind = TokenKind::End;
    std::string text;
    int line = 1;
    int column = 1;
};

const char* to_string(TokenKind k);

} // namespace stone
