#include "stone/lexer.hpp"

#include <cctype>

#include "stone/source.hpp"

namespace stone {

namespace {

bool is_ident_start(char c) {
    auto u = static_cast<unsigned char>(c);
    return std::isalpha(u) || c == '_' || u >= 0x80;
}

bool is_ident_char(char c) {
    return is_ident_start(c) || std::isdigit(static_cast<unsigned char>(c));
}

bool is_digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

} // namespace

const char* to_string(Tok kind) {
    switch (kind) {
        case Tok::Ident:  return "Ident";
        case Tok::Int:    return "Int";
        case Tok::Float:  return "Float";
        case Tok::String: return "String";
        case Tok::Hash:   return "Hash";
        case Tok::Ascii:  return "Ascii";
        case Tok::Op:     return "Op";
        case Tok::End:    return "End";
        case Tok::Error:  return "Error";
    }
    return "?";
}

std::vector<Token> lex_line(std::string_view s) {
    std::vector<Token> out;
    std::size_t i = 0;
    auto push = [&](Tok kind, std::string text, std::size_t begin) {
        out.push_back(Token{kind, std::move(text), begin, i - begin});
    };

    while (i < s.size()) {
        const char c = s[i];
        const std::size_t b = i;

        if (c == ' ' || c == '\t') {
            ++i;
            continue;
        }
        if (c == kAsciiOpen) {
            std::size_t close = s.find(kAsciiClose, i);
            if (close == std::string_view::npos) {
                ++i;
                push(Tok::Error, "malformed ascii marker", b);
                continue;
            }
            std::string idx(s.substr(i + 1, close - i - 1));
            i = close + 1;
            push(Tok::Ascii, idx, b);
            continue;
        }
        if (is_ident_start(c)) {
            while (i < s.size() && is_ident_char(s[i])) ++i;
            push(Tok::Ident, std::string(s.substr(b, i - b)), b);
            continue;
        }
        if (is_digit(c)) {
            while (i < s.size() && is_digit(s[i])) ++i;
            // "5..8" is a range, so a dot only starts a fraction before a digit.
            if (i + 1 < s.size() && s[i] == '.' && is_digit(s[i + 1])) {
                ++i;
                while (i < s.size() && is_digit(s[i])) ++i;
                push(Tok::Float, std::string(s.substr(b, i - b)), b);
            } else {
                push(Tok::Int, std::string(s.substr(b, i - b)), b);
            }
            continue;
        }
        if (c == '"') {
            ++i;
            std::size_t start = i;
            while (i < s.size() && s[i] != '"') ++i;
            if (i >= s.size()) {
                push(Tok::Error, "string is missing its closing quote", b);
                continue;
            }
            std::string value(s.substr(start, i - start));
            ++i;
            push(Tok::String, std::move(value), b);
            continue;
        }
        if (c == '#') {
            ++i;
            while (i < s.size() && is_ident_char(s[i])) ++i;
            push(Tok::Hash, std::string(s.substr(b, i - b)), b);
            continue;
        }

        static constexpr std::string_view two_char[] = {"..", "++", "--", "<=", ">="};
        bool matched = false;
        for (auto op : two_char) {
            if (s.substr(i, 2) == op) {
                i += 2;
                push(Tok::Op, std::string(op), b);
                matched = true;
                break;
            }
        }
        if (matched) continue;

        if (std::string_view("=!<>+-*/%&|()[],.:?").find(c) != std::string_view::npos) {
            ++i;
            push(Tok::Op, std::string(1, c), b);
            continue;
        }

        ++i;
        push(Tok::Error, std::string("unexpected character '") + c + "'", b);
    }

    out.push_back(Token{Tok::End, "", s.size(), 0});
    return out;
}

} // namespace stone
