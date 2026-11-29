#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace stone {

enum class Tok : std::uint8_t {
    Ident,   // also keywords; the parser tells them apart
    Int,
    Float,
    String,  // text holds the contents without quotes
    Hash,    // a #word such as #ffffff or #red (SPEC 2.7)
    Ascii,   // text holds the ascii block index
    Op,
    End,
    Error,   // text holds the message
};

struct Token {
    Tok kind = Tok::End;
    std::string text;
    std::size_t offset = 0;  // byte offset in the lexed text
    std::size_t length = 0;
};

const char* to_string(Tok kind);

// Tokenizes the text of one logical line. Never throws: bad input becomes an
// Error token and lexing continues. The result always ends with an End token.
std::vector<Token> lex_line(std::string_view text);

} // namespace stone
