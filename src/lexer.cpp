#include "stone/lexer.hpp"

#include <cctype>

namespace stone {

const char* to_string(TokenKind k) {
    switch (k) {
        case TokenKind::Identifier: return "Identifier";
        case TokenKind::Number:     return "Number";
        case TokenKind::String:     return "String";
        case TokenKind::Operator:   return "Operator";
        case TokenKind::Question:   return "Question";
        case TokenKind::Colon:      return "Colon";
        case TokenKind::Newline:    return "Newline";
        case TokenKind::Indent:     return "Indent";
        case TokenKind::Dedent:     return "Dedent";
        case TokenKind::End:        return "End";
        case TokenKind::Error:      return "Error";
    }
    return "?";
}

Lexer::Lexer(std::string_view source) : src_(source) {}

char Lexer::peek(std::size_t off) const {
    return pos_ + off < src_.size() ? src_[pos_ + off] : '\0';
}

char Lexer::advance() {
    char c = src_[pos_++];
    if (c == '\n') { ++line_; col_ = 1; }
    else { ++col_; }
    return c;
}

void Lexer::push(std::vector<Token>& out, TokenKind k, std::string text, int line, int col) {
    out.push_back(Token{k, std::move(text), line, col});
}

void Lexer::handle_line_start(std::vector<Token>& out) {
    // Count leading spaces of the current line; blank and comment-only lines
    // do not affect indentation.
    int width = 0;
    std::size_t p = pos_;
    while (p < src_.size() && src_[p] == ' ') { ++width; ++p; }
    if (p < src_.size() && src_[p] == '\t') {
        push(out, TokenKind::Error, "tab in indentation", line_, 1);
        return;
    }
    if (p >= src_.size() || src_[p] == '\n' || src_[p] == '\r') return;
    if (src_[p] == '/' && p + 1 < src_.size() && src_[p + 1] == '/') return;

    while (pos_ < p) advance();

    if (width > indent_stack_.back()) {
        indent_stack_.push_back(width);
        push(out, TokenKind::Indent, "", line_, 1);
    } else {
        while (width < indent_stack_.back()) {
            indent_stack_.pop_back();
            push(out, TokenKind::Dedent, "", line_, 1);
        }
        if (width != indent_stack_.back()) {
            push(out, TokenKind::Error, "inconsistent dedent", line_, 1);
        }
    }
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> out;
    handle_line_start(out);

    while (!at_end()) {
        char c = peek();
        int line = line_, col = col_;

        if (c == '\n') {
            advance();
            push(out, TokenKind::Newline, "", line, col);
            handle_line_start(out);
            continue;
        }
        if (c == ' ' || c == '\r') { advance(); continue; }

        // Line comment.
        if (c == '/' && peek(1) == '/') {
            while (!at_end() && peek() != '\n') advance();
            continue;
        }
        // Block comment.
        if (c == '/' && peek(1) == '*') {
            advance(); advance();
            while (!at_end() && !(peek() == '*' && peek(1) == '/')) advance();
            if (!at_end()) { advance(); advance(); }
            continue;
        }

        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            std::string s;
            while (!at_end() && (std::isalnum(static_cast<unsigned char>(peek())) ||
                                 peek() == '_' || peek() == '.')) {
                s += advance();
            }
            push(out, TokenKind::Identifier, s, line, col);
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(c))) {
            std::string s;
            while (!at_end() && (std::isdigit(static_cast<unsigned char>(peek())) || peek() == '.')) {
                s += advance();
            }
            push(out, TokenKind::Number, s, line, col);
            continue;
        }

        if (c == '"') {
            advance();
            std::string s;
            while (!at_end() && peek() != '"' && peek() != '\n') s += advance();
            if (at_end() || peek() != '"') {
                push(out, TokenKind::Error, "unterminated string", line, col);
                break;
            }
            advance();
            push(out, TokenKind::String, s, line, col);
            continue;
        }

        if (c == '?') { advance(); push(out, TokenKind::Question, "?", line, col); continue; }
        if (c == ':') { advance(); push(out, TokenKind::Colon, ":", line, col); continue; }

        // Multi-char operators first, then single-char.
        static const char* two_char[] = {"==", "!=", "<=", ">=", "&&", "||"};
        bool matched = false;
        for (const char* op : two_char) {
            if (peek() == op[0] && peek(1) == op[1]) {
                advance(); advance();
                push(out, TokenKind::Operator, op, line, col);
                matched = true;
                break;
            }
        }
        if (matched) continue;

        if (std::string_view("=+-*/%<>!(),.[]{}").find(c) != std::string_view::npos) {
            advance();
            push(out, TokenKind::Operator, std::string(1, c), line, col);
            continue;
        }

        advance();
        push(out, TokenKind::Error, std::string("unexpected '") + c + "'", line, col);
    }

    // Close any open blocks and terminate.
    while (indent_stack_.size() > 1) {
        indent_stack_.pop_back();
        push(out, TokenKind::Dedent, "", line_, col_);
    }
    push(out, TokenKind::End, "", line_, col_);
    return out;
}

} // namespace stone
