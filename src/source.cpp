#include "stone/source.hpp"

#include <cctype>

namespace stone {

namespace {

bool is_ident_char(char c) {
    auto u = static_cast<unsigned char>(c);
    return std::isalnum(u) || c == '_' || u >= 0x80;
}

bool is_blank(char c) { return c == ' ' || c == '\t'; }

std::string_view trim(std::string_view s) {
    while (!s.empty() && is_blank(s.front())) s.remove_prefix(1);
    while (!s.empty() && is_blank(s.back())) s.remove_suffix(1);
    return s;
}

bool starts_with(std::string_view s, std::string_view prefix) {
    return s.substr(0, prefix.size()) == prefix;
}

std::vector<std::string_view> physical_lines(std::string_view src) {
    std::vector<std::string_view> out;
    std::size_t start = 0;
    while (start <= src.size()) {
        std::size_t nl = src.find('\n', start);
        std::size_t end = nl == std::string_view::npos ? src.size() : nl;
        std::string_view line = src.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        out.push_back(line);
        if (nl == std::string_view::npos) break;
        start = nl + 1;
    }
    return out;
}

// Replaces comments with spaces so columns stay valid. `in_block` carries the
// state of a /* */ comment across lines. Quoted strings are left alone.
std::string strip_comments(std::string_view s, bool& in_block) {
    std::string out;
    out.reserve(s.size());
    bool in_str = false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        char n = i + 1 < s.size() ? s[i + 1] : '\0';
        if (in_block) {
            if (c == '*' && n == '/') {
                in_block = false;
                out += "  ";
                ++i;
            } else {
                out += ' ';
            }
            continue;
        }
        if (in_str) {
            out += c;
            if (c == '"') in_str = false;
            continue;
        }
        if (c == '"') {
            in_str = true;
            out += c;
        } else if (c == '/' && n == '/') {
            break;
        } else if (c == '/' && n == '*') {
            in_block = true;
            out += "  ";
            ++i;
        } else {
            out += c;
        }
    }
    return out;
}

// Net count of open '[' and '(' outside quoted strings.
int bracket_depth(std::string_view s) {
    int depth = 0;
    bool in_str = false;
    for (char c : s) {
        if (in_str) {
            if (c == '"') in_str = false;
        } else if (c == '"') {
            in_str = true;
        } else if (c == '[' || c == '(') {
            ++depth;
        } else if (c == ']' || c == ')') {
            --depth;
        }
    }
    return depth;
}

// SPEC 2.5: inside an open bracket, a line continues the statement if it is
// indented deeper than the statement or starts with the closing bracket.
bool continues_bracket(const LogicalLine& cur, std::string_view indent, std::string_view content) {
    if (is_raw_statement(cur.text) || bracket_depth(cur.text) <= 0) return false;
    if (content.front() == ']' || content.front() == ')') return true;
    return indent.size() > cur.indent.size() && starts_with(indent, cur.indent);
}

bool ends_with_ascii_word(std::string_view s) {
    constexpr std::string_view kw = "ascii";
    if (s.size() < kw.size() || s.substr(s.size() - kw.size()) != kw) return false;
    return s.size() == kw.size() || !is_ident_char(s[s.size() - kw.size() - 1]);
}

void append(LogicalLine& line, std::string_view piece, int lineno, int col) {
    line.spans.push_back(LogicalLine::Span{line.text.size(), lineno, col});
    line.text += piece;
}

} // namespace

SourceLoc LogicalLine::loc_at(std::size_t offset) const {
    const Span* best = spans.empty() ? nullptr : &spans.front();
    for (const auto& s : spans) {
        if (s.offset <= offset) best = &s;
    }
    if (!best) return {};
    return SourceLoc{best->line, best->col + static_cast<int>(offset - best->offset)};
}

std::string SourceFile::expand(std::string_view text) const {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != kAsciiOpen) {
            out += text[i];
            continue;
        }
        std::size_t close = text.find(kAsciiClose, i);
        if (close == std::string_view::npos) break;
        std::size_t idx = std::stoul(std::string(text.substr(i + 1, close - i - 1)));
        if (idx < ascii_blocks.size()) out += ascii_blocks[idx];
        i = close;
    }
    return out;
}

bool is_command_word(std::string_view w) {
    static constexpr std::string_view words[] = {
        "equip", "equipL", "equipR", "loadout", "activate", "brew", "play", "disable", "enable",
    };
    for (auto cw : words) {
        if (w == cw) return true;
    }
    return false;
}

bool is_raw_statement(std::string_view text) {
    if (!text.empty() && text.front() == '>') return true;
    std::size_t n = 0;
    while (n < text.size() && is_ident_char(text[n])) ++n;
    if (n == 0 || !is_command_word(text.substr(0, n))) return false;
    return n == text.size() || is_blank(text[n]);
}

SourceFile split_lines(std::string_view source, Diagnostics& diags) {
    SourceFile out;
    auto phys = physical_lines(source);

    bool in_block = false;
    int block_line = 0;
    bool in_ascii = false;
    int ascii_line = 0;
    std::size_t ascii_index = 0;
    std::string ascii_buf;
    bool ascii_empty = true;
    long cur = -1;  // index of the logical line being built

    for (std::size_t i = 0; i < phys.size(); ++i) {
        const int lineno = static_cast<int>(i) + 1;
        std::string_view raw = phys[i];

        if (in_ascii) {
            std::string_view t = trim(raw);
            if (starts_with(t, "asciiend")) {
                out.ascii_blocks[ascii_index] = ascii_buf;
                in_ascii = false;
                std::string_view rest = trim(t.substr(8));
                if (!rest.empty() && cur >= 0) {
                    int col = static_cast<int>(raw.size() - rest.size()) + 1;
                    append(out.lines[cur], rest, lineno, col);
                }
            } else {
                if (!ascii_empty) ascii_buf += '\n';
                ascii_buf += raw;
                ascii_empty = false;
            }
            continue;
        }

        bool was_in_block = in_block;
        std::string code = strip_comments(raw, in_block);
        if (!was_in_block && in_block) block_line = lineno;

        std::size_t ind = 0;
        while (ind < code.size() && is_blank(code[ind])) ++ind;
        std::size_t end = code.size();
        while (end > ind && is_blank(code[end - 1])) --end;
        if (ind == end) continue;  // blank or comment-only line

        std::string_view indent(code.data(), ind);
        std::string_view content(code.data() + ind, end - ind);
        const int col = static_cast<int>(ind) + 1;

        if (content.front() == '^') {
            if (cur < 0) {
                diags.error({lineno, col}, "'^' continues a line, but there is no previous line");
                continue;
            }
            append(out.lines[cur], content.substr(1), lineno, col + 1);
        } else if (cur >= 0 && continues_bracket(out.lines[cur], indent, content)) {
            append(out.lines[cur], content, lineno, col);
        } else {
            LogicalLine line;
            line.indent = std::string(indent);
            append(line, content, lineno, col);
            out.lines.push_back(std::move(line));
            cur = static_cast<long>(out.lines.size()) - 1;
        }

        LogicalLine& line = out.lines[cur];
        if (ends_with_ascii_word(line.text)) {
            line.text.resize(line.text.size() - 5);
            ascii_index = out.ascii_blocks.size();
            out.ascii_blocks.emplace_back();
            line.text += kAsciiOpen;
            line.text += std::to_string(ascii_index);
            line.text += kAsciiClose;
            in_ascii = true;
            ascii_line = lineno;
            ascii_buf.clear();
            ascii_empty = true;
        }
    }

    if (in_ascii) diags.error({ascii_line, 1}, "'ascii' block is missing its 'asciiend'");
    if (in_block) diags.error({block_line, 1}, "block comment is missing its closing '*/'");
    return out;
}

} // namespace stone
