#include "stone/parser.hpp"

#include <charconv>
#include <cstdlib>
#include <limits>
#include <optional>

#include "stone/lexer.hpp"

namespace stone {

namespace {

struct ParseError {
    std::size_t offset;  // in the logical line's text
    std::string message;
};

bool is_blank(char c) { return c == ' ' || c == '\t'; }

bool starts_with(std::string_view s, std::string_view prefix) {
    return s.substr(0, prefix.size()) == prefix;
}

bool is_keyword(std::string_view w) {
    static constexpr std::string_view kws[] = {
        "var", "func", "return", "for", "break", "continue", "import", "new",
        "this", "true", "false", "null", "ascii", "asciiend",
    };
    for (auto k : kws) {
        if (w == k) return true;
    }
    return false;
}

std::string describe(const Token& t) {
    switch (t.kind) {
        case Tok::End:    return "end of line";
        case Tok::String: return "\"" + t.text + "\"";
        case Tok::Ascii:  return "ascii block";
        default:          return "'" + t.text + "'";
    }
}

// Parses expressions from one piece of a logical line. `base` is where that
// piece starts inside the line, so offsets map back to source positions.
class ExprParser {
public:
    ExprParser(std::string_view text, std::size_t base, const SourceFile& src, const LogicalLine& line)
        : text_(text), base_(base), src_(src), line_(line), toks_(lex_line(text)) {}

    const Token& peek() const { return toks_[pos_]; }
    bool at_end() const { return peek().kind == Tok::End; }
    bool at_op(std::string_view op) const { return peek().kind == Tok::Op && peek().text == op; }
    bool at_ident(std::string_view w) const { return peek().kind == Tok::Ident && peek().text == w; }

    const Token& next() {
        const Token& t = toks_[pos_];
        if (t.kind != Tok::End) ++pos_;
        return t;
    }

    [[noreturn]] void fail(const Token& t, std::string message) const {
        throw ParseError{base_ + t.offset, std::move(message)};
    }

    SourceLoc loc(const Token& t) const { return line_.loc_at(base_ + t.offset); }

    void expect_op(std::string_view op) {
        if (!at_op(op)) fail(peek(), "expected '" + std::string(op) + "', found " + describe(peek()));
        next();
    }

    void expect_end() {
        if (!at_end()) fail(peek(), "unexpected " + describe(peek()));
    }

    std::string expect_name(const char* what) {
        const Token& t = peek();
        if (t.kind != Tok::Ident || is_keyword(t.text)) {
            fail(t, std::string("expected ") + what + ", found " + describe(t));
        }
        next();
        return t.text;
    }

    // Path/Name for import and new.
    std::string parse_path() {
        std::string path = expect_name("a script name");
        while (at_op("/")) {
            next();
            path += '/';
            path += expect_name("a script name after '/'");
        }
        return path;
    }

    ExprPtr parse_expr() { return parse_or(); }

    // SPEC 2.7: the right side of `var x =` and of assignments. If the rest of
    // the line is not one complete expression, it is taken as literal text.
    ExprPtr parse_expr_or_text_to_end() {
        const std::size_t save = pos_;
        if (at_end()) fail(peek(), "expected a value after '='");
        try {
            ExprPtr e = parse_expr();
            if (at_end()) return e;
        } catch (const ParseError&) {  // NOLINT(bugprone-empty-catch): it is plain text then
        }
        pos_ = save;
        const Token& start = toks_[save];
        std::string_view raw = text_.substr(start.offset);
        while (!raw.empty() && is_blank(raw.back())) raw.remove_suffix(1);
        auto lit = std::make_unique<StringLit>(loc(start), src_.expand(raw));
        pos_ = toks_.size() - 1;
        return lit;
    }

private:
    std::string_view text_;
    std::size_t base_;
    const SourceFile& src_;
    const LogicalLine& line_;
    std::vector<Token> toks_;
    std::size_t pos_ = 0;

    ExprPtr binary(BinaryOp op, ExprPtr l, ExprPtr r, SourceLoc at) {
        return std::make_unique<Binary>(at, op, std::move(l), std::move(r));
    }

    ExprPtr parse_or() {
        ExprPtr l = parse_and();
        while (at_op("|")) {
            SourceLoc at = loc(next());
            l = binary(BinaryOp::Or, std::move(l), parse_and(), at);
        }
        return l;
    }

    ExprPtr parse_and() {
        ExprPtr l = parse_cmp();
        while (at_op("&")) {
            SourceLoc at = loc(next());
            l = binary(BinaryOp::And, std::move(l), parse_cmp(), at);
        }
        return l;
    }

    std::optional<BinaryOp> cmp_op() const {
        if (peek().kind != Tok::Op) return std::nullopt;
        const std::string& t = peek().text;
        if (t == "=") return BinaryOp::Eq;
        if (t == "!") return BinaryOp::Ne;
        if (t == "<") return BinaryOp::Lt;
        if (t == ">") return BinaryOp::Gt;
        if (t == "<=") return BinaryOp::Le;
        if (t == ">=") return BinaryOp::Ge;
        return std::nullopt;
    }

    ExprPtr parse_cmp() {
        ExprPtr l = parse_add();
        if (auto op = cmp_op()) {
            SourceLoc at = loc(next());
            l = binary(*op, std::move(l), parse_add(), at);
            if (cmp_op()) fail(peek(), "comparisons cannot be chained; combine them with '&'");
        }
        return l;
    }

    ExprPtr parse_add() {
        ExprPtr l = parse_mul();
        while (at_op("+") || at_op("-")) {
            BinaryOp op = peek().text == "+" ? BinaryOp::Add : BinaryOp::Sub;
            SourceLoc at = loc(next());
            l = binary(op, std::move(l), parse_mul(), at);
        }
        return l;
    }

    ExprPtr parse_mul() {
        ExprPtr l = parse_unary();
        while (at_op("*") || at_op("/") || at_op("%")) {
            const std::string& t = peek().text;
            BinaryOp op = t == "*" ? BinaryOp::Mul : t == "/" ? BinaryOp::Div : BinaryOp::Mod;
            SourceLoc at = loc(next());
            l = binary(op, std::move(l), parse_unary(), at);
        }
        return l;
    }

    ExprPtr parse_unary() {
        if (at_op("!") || at_op("-")) {
            UnaryOp op = peek().text == "!" ? UnaryOp::Not : UnaryOp::Neg;
            SourceLoc at = loc(next());
            return std::make_unique<Unary>(at, op, parse_unary());
        }
        return parse_postfix();
    }

public:
    ExprPtr parse_postfix() {
        ExprPtr e = parse_primary();
        for (;;) {
            if (at_op(".")) {
                SourceLoc at = loc(next());
                const Token& t = peek();
                if (t.kind != Tok::Ident) fail(t, "expected a member name after '.', found " + describe(t));
                next();
                e = std::make_unique<Member>(at, std::move(e), t.text);
            } else if (at_op("[")) {
                SourceLoc at = loc(next());
                ExprPtr idx = parse_expr();
                expect_op("]");
                e = std::make_unique<Index>(at, std::move(e), std::move(idx));
            } else if (at_op("(")) {
                next();
                SourceLoc at = e->loc;  // errors point at the function name
                auto call = std::make_unique<Call>(at, std::move(e));
                parse_args(call->args);
                e = std::move(call);
            } else {
                return e;
            }
        }
    }

private:
    // After '('. Each argument is an expression, or else literal text up to
    // the next ',' or ')' (SPEC 2.7), as in `Print(Hello World!)`.
    void parse_args(std::vector<ExprPtr>& args) {
        if (at_op(")")) {
            next();
            return;
        }
        for (;;) {
            const std::size_t save = pos_;
            ExprPtr arg;
            try {
                arg = parse_expr();
                if (!at_op(",") && !at_op(")")) arg = nullptr;
            } catch (const ParseError&) {
                arg = nullptr;
            }
            if (!arg) {
                pos_ = save;
                arg = raw_arg();
            }
            args.push_back(std::move(arg));
            if (at_op(",")) {
                next();
                continue;
            }
            if (at_op(")")) {
                next();
                return;
            }
            fail(peek(), "expected ',' or ')' in argument list, found " + describe(peek()));
        }
    }

    ExprPtr raw_arg() {
        const Token& start = peek();
        std::size_t i = start.offset;
        int depth = 0;
        bool in_str = false;
        for (; i < text_.size(); ++i) {
            char c = text_[i];
            if (in_str) {
                if (c == '"') in_str = false;
                continue;
            }
            if (c == '"') {
                in_str = true;
            } else if (c == '(' || c == '[') {
                ++depth;
            } else if ((c == ')' || c == ']') && depth > 0) {
                --depth;
            } else if (depth == 0 && (c == ',' || c == ')')) {
                break;
            }
        }
        if (i >= text_.size()) fail(start, "argument list is missing its closing ')'");
        std::string_view raw = text_.substr(start.offset, i - start.offset);
        while (!raw.empty() && is_blank(raw.back())) raw.remove_suffix(1);
        if (raw.empty()) fail(start, "expected an argument");
        auto lit = std::make_unique<StringLit>(loc(start), src_.expand(raw));
        while (peek().kind != Tok::End && peek().offset < i) next();
        return lit;
    }

    ExprPtr parse_primary() {
        const Token& t = peek();
        const SourceLoc at = loc(t);
        switch (t.kind) {
            case Tok::Int: {
                next();
                std::int64_t v = 0;
                auto [p, ec] = std::from_chars(t.text.data(), t.text.data() + t.text.size(), v);
                if (ec != std::errc() || v > std::numeric_limits<std::int32_t>::max()) {
                    fail(t, "integer literal is too large");
                }
                return std::make_unique<IntLit>(at, static_cast<std::int32_t>(v));
            }
            case Tok::Float:
                next();
                return std::make_unique<FloatLit>(at, std::strtod(t.text.c_str(), nullptr));
            case Tok::String:
            case Tok::Hash:
                next();
                return std::make_unique<StringLit>(at, t.text);
            case Tok::Ascii: {
                next();
                std::size_t idx = std::stoul(t.text);
                return std::make_unique<StringLit>(at, idx < src_.ascii_blocks.size() ? src_.ascii_blocks[idx] : "");
            }
            case Tok::Ident: {
                if (t.text == "true" || t.text == "false") {
                    next();
                    return std::make_unique<BoolLit>(at, t.text == "true");
                }
                if (t.text == "null") {
                    next();
                    return std::make_unique<NullLit>(at);
                }
                if (t.text == "this") {
                    next();
                    return std::make_unique<ThisExpr>(at);
                }
                if (t.text == "new") {
                    next();
                    return std::make_unique<NewExpr>(at, parse_path());
                }
                if (t.text == "import") {
                    next();
                    return std::make_unique<ImportExpr>(at, parse_path());
                }
                if (is_keyword(t.text)) fail(t, "unexpected keyword '" + t.text + "'");
                next();
                return std::make_unique<Ident>(at, t.text);
            }
            case Tok::Op:
                if (t.text == "(") {
                    next();
                    ExprPtr e = parse_expr();
                    expect_op(")");
                    return e;
                }
                if (t.text == "[") {
                    next();
                    auto arr = std::make_unique<ArrayLit>(at);
                    while (!at_op("]")) {
                        arr->elements.push_back(parse_expr());
                        if (at_op(",")) {
                            next();
                        } else if (!at_op("]")) {
                            fail(peek(), "expected ',' or ']' in array, found " + describe(peek()));
                        }
                    }
                    next();
                    return arr;
                }
                break;
            case Tok::Error:
                fail(t, t.text);
            case Tok::End:
                break;
        }
        fail(t, "expected a value, found " + describe(t));
    }
};

class Parser {
public:
    Parser(const SourceFile& src, Diagnostics& diags) : src_(src), lines_(src.lines), diags_(diags) {}

    Script parse() {
        Script script;
        script.body = parse_block("");
        // Anything left starts with an indentation that matches no level.
        while (li_ < lines_.size()) {
            error_at_line(lines_[li_], "unexpected indentation");
            Block discard = parse_block(lines_[li_].indent);
        }
        return script;
    }

private:
    const SourceFile& src_;
    const std::vector<LogicalLine>& lines_;
    Diagnostics& diags_;
    std::size_t li_ = 0;
    std::vector<std::string> indents_;
    int loop_depth_ = 0;
    int nesting_ = 0;  // > 0 inside any block

    void error_at_line(const LogicalLine& line, std::string message) {
        diags_.error(line.loc_at(0), std::move(message));
    }

    void report(const LogicalLine& line, const ParseError& e) {
        diags_.error(line.loc_at(e.offset), e.message);
    }

    bool is_outer_level(const std::string& indent) const {
        for (const auto& lvl : indents_) {
            if (lvl == indent) return true;
        }
        return false;
    }

    Block parse_block(const std::string& indent) {
        indents_.push_back(indent);
        Block out;
        while (li_ < lines_.size()) {
            const LogicalLine& line = lines_[li_];
            if (line.indent == indent) {
                parse_statement(out);
                continue;
            }
            const bool deeper = line.indent.size() > indent.size() && starts_with(line.indent, indent);
            const bool shallower = line.indent.size() < indent.size() && starts_with(indent, line.indent);
            if (deeper) {
                // Report once and swallow the whole misplaced block.
                error_at_line(line, "unexpected indentation");
                Block discard = parse_block(line.indent);
                continue;
            }
            if (shallower) {
                if (is_outer_level(line.indent)) break;
                error_at_line(line, "indentation does not match any outer level");
                ++li_;
                continue;
            }
            error_at_line(line, "indentation mixes tabs and spaces inconsistently with the lines above");
            ++li_;
        }
        indents_.pop_back();
        return out;
    }

    // Parses the block indented under the line just consumed, if any.
    Block child_block(const std::string& opener_indent) {
        if (li_ < lines_.size()) {
            const std::string& next = lines_[li_].indent;
            if (next.size() > opener_indent.size() && starts_with(next, opener_indent)) {
                ++nesting_;
                Block b = parse_block(next);
                --nesting_;
                return b;
            }
        }
        return {};
    }

    ExprPtr parse_condition(const LogicalLine& line, std::size_t offset) {
        std::string_view text = std::string_view(line.text).substr(offset);
        ExprParser p(text, offset, src_, line);
        if (p.at_end()) p.fail(p.peek(), "expected a condition");
        ExprPtr e = p.parse_expr();
        p.expect_end();
        return e;
    }

    Template parse_template(const LogicalLine& line, std::size_t start, bool trim_ends) {
        std::string_view s = line.text;
        std::size_t b = start, e = s.size();
        if (trim_ends) {
            while (b < e && is_blank(s[b])) ++b;
            while (e > b && is_blank(s[e - 1])) --e;
        }
        Template t;
        std::string lit;
        auto flush = [&] {
            if (!lit.empty()) t.parts.push_back(Template::Part{std::move(lit), nullptr});
            lit.clear();
        };
        std::size_t i = b;
        while (i < e) {
            const char c = s[i];
            if (c == kAsciiOpen) {
                std::size_t close = s.find(kAsciiClose, i);
                lit += src_.expand(s.substr(i, close - i + 1));
                i = close + 1;
                continue;
            }
            if (c != '@') {
                lit += c;
                ++i;
                continue;
            }
            std::size_t j = s.find('@', i + 1);
            if (j == std::string_view::npos || j >= e) {
                lit += '@';  // SPEC 9.1: an unpaired '@' is literal
                ++i;
                continue;
            }
            try {
                ExprParser p(s.substr(i + 1, j - i - 1), i + 1, src_, line);
                if (p.at_end()) throw ParseError{i, "empty interpolation"};
                ExprPtr ex = p.parse_expr();
                p.expect_end();
                flush();
                t.parts.push_back(Template::Part{"", std::move(ex)});
            } catch (const ParseError&) {
                lit += src_.expand(s.substr(i, j - i + 1));
            }
            i = j + 1;
        }
        flush();
        return t;
    }

    void parse_statement(Block& out) {
        const LogicalLine& line = lines_[li_];
        const std::string_view text = line.text;
        const SourceLoc at = line.loc_at(0);

        if (text.front() == '?') {
            parse_if(out);
            return;
        }
        if (text.front() == ':') {
            error_at_line(line, "':' must follow a '?' block at the same indentation");
            ++li_;
            Block discard = child_block(line.indent);
            return;
        }
        if (text.front() == '>') {
            ++li_;
            auto p = std::make_unique<PrintStmt>(at);
            p->text = parse_template(line, 1, false);
            out.push_back(std::move(p));
            return;
        }
        if (is_raw_statement(text)) {
            std::size_t n = 0;
            while (n < text.size() && !is_blank(text[n])) ++n;
            ++li_;
            auto c = std::make_unique<CommandStmt>(at, std::string(text.substr(0, n)));
            c->args = parse_template(line, n, true);
            out.push_back(std::move(c));
            return;
        }

        ExprParser p(text, 0, src_, line);
        const Token first = p.peek();
        ++li_;
        try {
            if (first.kind == Tok::Ident && first.text == "func") {
                parse_func(p, line, out);
                return;
            }
            if (first.kind == Tok::Ident && first.text == "for") {
                parse_for(p, line, out);
                return;
            }
            if (StmtPtr s = parse_simple(p, line)) out.push_back(std::move(s));
        } catch (const ParseError& e) {
            report(line, e);
            // A broken block opener still owns its block; skip it quietly.
            if (first.kind == Tok::Ident && (first.text == "func" || first.text == "for")) {
                Block discard = child_block(line.indent);
            }
        }
    }

    void parse_if(Block& out) {
        const LogicalLine& opener = lines_[li_];
        auto node = std::make_unique<IfStmt>(opener.loc_at(0));
        bool ok = true;

        auto branch = [&](const LogicalLine& line, std::size_t offset) {
            IfStmt::Branch br;
            br.loc = line.loc_at(0);
            try {
                br.cond = parse_condition(line, offset);
            } catch (const ParseError& e) {
                report(line, e);
                ok = false;
            }
            ++li_;
            br.body = child_block(line.indent);
            node->branches.push_back(std::move(br));
        };

        branch(opener, 1);
        while (li_ < lines_.size()) {
            const LogicalLine& line = lines_[li_];
            if (line.indent != opener.indent || line.text.front() != ':') break;
            if (line.text.size() >= 2 && line.text[1] == '?') {
                branch(line, 2);
                continue;
            }
            std::string_view rest = std::string_view(line.text).substr(1);
            while (!rest.empty() && is_blank(rest.front())) rest.remove_prefix(1);
            if (!rest.empty()) {
                diags_.error(line.loc_at(1), "unexpected text after ':'");
                ok = false;
            }
            ++li_;
            node->has_else = true;
            node->else_body = child_block(line.indent);
            break;
        }
        if (ok) out.push_back(std::move(node));
    }

    void parse_func(ExprParser& p, const LogicalLine& line, Block& out) {
        p.next();  // func
        if (nesting_ > 0) p.fail(p.peek(), "'func' is only allowed at the top level of a script");
        auto f = std::make_unique<FuncDecl>(line.loc_at(0), p.expect_name("a function name"));
        p.expect_op("(");
        if (!p.at_op(")")) {
            for (;;) {
                f->params.push_back(p.expect_name("a parameter name"));
                if (p.at_op(",")) {
                    p.next();
                    continue;
                }
                break;
            }
        }
        p.expect_op(")");
        p.expect_end();
        const int saved_loops = loop_depth_;
        loop_depth_ = 0;
        f->body = child_block(line.indent);
        loop_depth_ = saved_loops;
        out.push_back(std::move(f));
    }

    void parse_for(ExprParser& p, const LogicalLine& line, Block& out) {
        p.next();  // for
        std::string var = p.expect_name("a loop variable");
        StmtPtr node;
        if (p.at_op("=")) {
            p.next();
            auto r = std::make_unique<ForRange>(line.loc_at(0), var);
            r->from = p.parse_expr();
            p.expect_op("..");
            r->to = p.parse_expr();
            p.expect_end();
            ++loop_depth_;
            r->body = child_block(line.indent);
            --loop_depth_;
            node = std::move(r);
        } else if (p.at_op(":")) {
            p.next();
            auto r = std::make_unique<ForEach>(line.loc_at(0), var);
            r->iterable = p.parse_expr();
            p.expect_end();
            ++loop_depth_;
            r->body = child_block(line.indent);
            --loop_depth_;
            node = std::move(r);
        } else {
            p.fail(p.peek(), "expected '=' or ':' after the loop variable");
        }
        out.push_back(std::move(node));
    }

    static bool is_assignable(const Expr& e) {
        return e.kind == ExprKind::Ident || e.kind == ExprKind::Member || e.kind == ExprKind::Index;
    }

    // Statements that never open a block.
    StmtPtr parse_simple(ExprParser& p, const LogicalLine& line) {
        const Token& first = p.peek();
        const SourceLoc at = line.loc_at(0);
        if (first.kind == Tok::Ident) {
            const std::string& w = first.text;
            if (w == "var") {
                p.next();
                auto v = std::make_unique<VarDecl>(at, p.expect_name("a variable name"));
                if (!p.at_end()) {
                    p.expect_op("=");
                    v->init = p.parse_expr_or_text_to_end();
                }
                return v;
            }
            if (w == "return") {
                p.next();
                auto r = std::make_unique<ReturnStmt>(at);
                if (!p.at_end()) {
                    r->value = p.parse_expr();
                    p.expect_end();
                }
                return r;
            }
            if (w == "break" || w == "continue") {
                p.next();
                p.expect_end();
                if (loop_depth_ == 0) p.fail(first, "'" + w + "' is only allowed inside a loop");
                if (w == "break") return std::make_unique<BreakStmt>(at);
                return std::make_unique<ContinueStmt>(at);
            }
            if (w == "import") {
                p.next();
                auto s = std::make_unique<ImportStmt>(at, p.parse_path());
                p.expect_end();
                return s;
            }
        }

        ExprPtr target = p.parse_postfix();
        if (p.at_op("=")) {
            if (!is_assignable(*target)) p.fail(p.peek(), "the left side of '=' cannot be assigned to");
            p.next();
            return std::make_unique<AssignStmt>(at, std::move(target), p.parse_expr_or_text_to_end());
        }
        if (p.at_op("++") || p.at_op("--")) {
            if (!is_assignable(*target)) p.fail(p.peek(), "'++' and '--' need a variable");
            int delta = p.peek().text == "++" ? 1 : -1;
            p.next();
            p.expect_end();
            return std::make_unique<IncDecStmt>(at, std::move(target), delta);
        }
        if (target->kind != ExprKind::Call || !p.at_end()) {
            if (!p.at_end()) p.fail(p.peek(), "unexpected " + describe(p.peek()));
            p.fail(first, "only function calls, assignments and commands can be used as statements");
        }
        return std::make_unique<ExprStmt>(at, std::move(target));
    }
};

} // namespace

Script parse(const SourceFile& source, Diagnostics& diags) {
    return Parser(source, diags).parse();
}

Script parse_source(std::string_view text, Diagnostics& diags) {
    SourceFile src = split_lines(text, diags);
    return parse(src, diags);
}

ExprPtr parse_expression(std::string_view text, Diagnostics& diags) {
    SourceFile src = split_lines(text, diags);
    if (diags.has_errors()) return nullptr;
    if (src.lines.size() != 1) {
        diags.error({1, 1}, "expected a single expression");
        return nullptr;
    }
    const LogicalLine& line = src.lines.front();
    try {
        ExprParser p(line.text, 0, src, line);
        ExprPtr e = p.parse_expr();
        p.expect_end();
        return e;
    } catch (const ParseError& e) {
        diags.error(line.loc_at(e.offset), e.message);
        return nullptr;
    }
}

} // namespace stone
