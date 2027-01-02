#include "stone/repl.hpp"

#include <cctype>
#include <fstream>
#include <iterator>

#include "stone/parser.hpp"
#include "stone/source.hpp"

namespace stone {

namespace {

std::string trim(const std::string& s) {
    std::size_t b = s.find_first_not_of(" \t"), e = s.find_last_not_of(" \t");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

bool starts_word(const std::string& s, const char* w) {
    std::string t = trim(s);
    std::size_t n = std::char_traits<char>::length(w);
    return t.compare(0, n, w) == 0 && (t.size() == n || t[n] == ' ' || t[n] == '(');
}

int bracket_depth(const std::string& s) {
    int d = 0;
    bool str = false;
    for (char c : s) {
        if (str) {
            if (c == '"') str = false;
        } else if (c == '"') {
            str = true;
        } else if (c == '(' || c == '[') {
            ++d;
        } else if (c == ')' || c == ']') {
            --d;
        }
    }
    return d;
}

bool ends_with_word(const std::string& s, const std::string& w) {
    std::string t = trim(s);
    if (t.size() < w.size() || t.compare(t.size() - w.size(), w.size(), w) != 0) return false;
    return t.size() == w.size() || !(std::isalnum(static_cast<unsigned char>(t[t.size() - w.size() - 1])) || t[t.size() - w.size() - 1] == '_');
}

// Blocks ('?', func, for) end with an empty line; other statements continue
// while a bracket is open, an ascii block is open, or the line ends with an
// operator.
bool needs_more_lines(const std::vector<std::string>& lines, bool& block_mode, bool& in_ascii) {
    const std::string& last = lines.back();
    if (in_ascii) {
        if (trim(last).rfind("asciiend", 0) == 0) in_ascii = false;
        return true;
    }
    if (ends_with_word(last, "ascii")) {
        in_ascii = true;
        return true;
    }
    if (lines.size() == 1) {
        std::string t = trim(last);
        block_mode = !t.empty() && (t[0] == '?' || starts_word(t, "func") || starts_word(t, "for"));
    }
    if (block_mode) return !trim(last).empty();
    std::string all;
    for (const auto& l : lines) all += l + "\n";
    if (bracket_depth(all) > 0) return true;
    std::string t = trim(last);
    return !t.empty() && std::string("|&+-*/%,=(").find(t.back()) != std::string::npos;
}

std::string repr(Interpreter& in, const Value& v) {
    if (v.is_string()) return "\"" + v.as_string() + "\"";
    return in.to_text(v);
}

} // namespace

Repl::Repl(Runtime::Options options) : options_(std::move(options)) {
    options_.console = true;
    options_.console_out = &out_;
    reset();
}

const char* Repl::help() {
    return "Digite código StoneScript. Blocos (?, func, for) terminam com uma linha vazia.\n"
           "Uma expressão sozinha mostra o valor: 1 + 2, math.Sqrt(9), string.Size(\"oi\").\n"
           "\n"
           "Comandos do console:\n"
           "  .help           esta ajuda\n"
           "  .vars           lista as variáveis do console\n"
           "  .config         mostra a configuração atual (config.width, config.fps...)\n"
           "  .load ARQUIVO   executa um arquivo uma vez no console\n"
           "  .run ARQUIVO    roda um arquivo como jogo, com a configuração atual\n"
           "  .lua CÓDIGO     roda uma linha de Lua (stone.x lê as variáveis do console)\n"
           "  .reset          apaga variáveis e funções do console\n"
           "  .clear          limpa a tela\n"
           "  .quit           sai\n";
}

void Repl::reset() {
    RuntimeConfig keep = rt_ ? rt_->config() : options_.config;
    options_.config = keep;
    rt_ = std::make_unique<Runtime>(options_);
    keep_.clear();
}

Repl::Result Repl::take(Result r) {
    r.output = out_.str();
    out_.str("");
    out_.clear();
    return r;
}

bool Repl::needs_more() { return needs_more_lines(pending_, block_mode_, in_ascii_); }

Repl::Result Repl::feed(const std::string& line) {
    Result r;
    if (pending_.empty()) {
        if (trim(line).empty()) return r;
        if (trim(line)[0] == '.') {
            dot_command(trim(line), r);
            return take(r);
        }
        block_mode_ = false;
        in_ascii_ = false;
    }
    pending_.push_back(line);
    if (needs_more()) return r;
    return finish();
}

Repl::Result Repl::finish() {
    if (pending_.empty()) return {};
    std::string chunk;
    for (const auto& l : pending_) chunk += l + "\n";
    pending_.clear();
    execute(chunk, "<console>");
    return take();
}

void Repl::execute(const std::string& text, const std::string& label) {
    Diagnostics diags(label);
    auto script = std::make_unique<Script>(parse_source(text, diags));
    Interpreter& in = rt_->interpreter();
    if (diags.has_errors()) {
        // Maybe it is an expression to show, like "1 + 2" or "x".
        Diagnostics ediags(label);
        ExprPtr expr = parse_expression(text, ediags);
        if (!expr) {
            diags.print(out_);
            return;
        }
        try {
            out_ << repr(in, in.eval_in(rt_->main(), *expr)) << "\n";
        } catch (const RuntimeError& e) {
            out_ << "\x1b[31merro: " << e.what() << "\x1b[0m\n";
        }
        rt_->next_frame();
        keep_.push_back(std::move(expr));
        return;
    }
    try {
        Value v = in.run_chunk(rt_->main(), std::move(script));
        if (!v.is_null()) out_ << repr(in, v) << "\n";
    } catch (const RuntimeError& e) {
        out_ << "\x1b[31merro";
        if (label != "<console>") out_ << " em " << e.file;
        out_ << " (linha " << e.loc.line << "): " << e.what() << "\x1b[0m\n";
    }
    rt_->next_frame();
}

bool Repl::dot_command(const std::string& cmd, Result& r) {
    std::string name = cmd.substr(0, cmd.find(' '));
    std::string arg = cmd.size() > name.size() ? trim(cmd.substr(name.size())) : "";
    if (name == ".quit" || name == ".exit" || name == ".q") {
        r.command = ".quit";
    } else if (name == ".help") {
        out_ << help();
    } else if (name == ".vars") {
        const auto vars = rt_->main().vars.list();
        if (vars.empty()) out_ << "(nenhuma variável)\n";
        for (const auto& [k, v] : vars) out_ << k << " = " << repr(rt_->interpreter(), v) << "\n";
    } else if (name == ".config") {
        Value c;
        rt_->interpreter().find_global("config", c);
        out_ << rt_->interpreter().to_text(c) << "\n";
    } else if (name == ".reset") {
        reset();
        out_ << "console reiniciado (a configuração foi mantida)\n";
    } else if (name == ".lua") {
        if (arg.empty()) {
            out_ << "uso: .lua CÓDIGO   (por exemplo: .lua 2^10  ou  .lua for i=1,3 do print(i) end)\n";
            return true;
        }
        // Runs inside the console's script, so stone.x sees its variables.
        auto& vars = rt_->main().vars;
        vars.set("__lua_console", Value::string(arg));
        Interpreter& in = rt_->interpreter();
        Diagnostics d("<console>");
        ExprPtr expr = parse_expression("lua.Console(__lua_console)", d);
        try {
            Value v = in.eval_in(rt_->main(), *expr);
            if (!v.is_null()) out_ << repr(in, v) << "\n";
        } catch (const RuntimeError& e) {
            out_ << "\x1b[31merro: " << e.what() << "\x1b[0m\n";
        }
        vars.erase("__lua_console");
        keep_.push_back(std::move(expr));
        rt_->next_frame();
    } else if (name == ".clear" || name == ".run") {
        r.command = name;
        r.arg = arg;
    } else if (name == ".load") {
        std::ifstream in(arg, std::ios::binary);
        if (!in) {
            out_ << "não foi possível abrir '" << arg << "'\n";
            return true;
        }
        std::string text((std::istreambuf_iterator<char>(in)), {});
        execute(text, arg);
    } else {
        out_ << "comando desconhecido: " << name << " (veja .help)\n";
    }
    return true;
}

} // namespace stone
