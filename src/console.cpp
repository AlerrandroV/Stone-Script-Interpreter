#include "stone/console.hpp"

#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

#include "stone/parser.hpp"
#include "stone/source.hpp"
#include "stone/terminal_runner.hpp"

#ifdef MINDSTONE_HAVE_READLINE
#include <readline/history.h>
#include <readline/readline.h>
#endif

namespace stone {

namespace {

bool read_line(const char* prompt, std::string& out) {
#ifdef MINDSTONE_HAVE_READLINE
    char* line = readline(prompt);
    if (!line) return false;
    out = line;
    if (!out.empty()) add_history(line);
    free(line);
    return true;
#else
    std::cout << prompt << std::flush;
    return static_cast<bool>(std::getline(std::cin, out));
#endif
}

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
bool needs_more(const std::vector<std::string>& lines, bool& block_mode, bool& in_ascii) {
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

void print_help() {
    std::cout <<
        "Digite código StoneScript. Blocos (?, func, for) terminam com uma linha vazia.\n"
        "Uma expressão sozinha mostra o valor: 1 + 2, math.Sqrt(9), string.Size(\"oi\").\n"
        "\n"
        "Comandos do console:\n"
        "  .help           esta ajuda\n"
        "  .vars           lista as variáveis do console\n"
        "  .config         mostra a configuração atual (config.width, config.fps...)\n"
        "  .load ARQUIVO   executa um arquivo uma vez no console\n"
        "  .run ARQUIVO    roda um arquivo como jogo, com a configuração atual\n"
        "  .reset          apaga variáveis e funções do console\n"
        "  .clear          limpa a tela\n"
        "  .quit           sai (ou Ctrl+D)\n";
}

class Console {
public:
    explicit Console(Runtime::Options options) : options_(std::move(options)) {
        options_.console = true;
        reset();
    }

    int run() {
        std::cout << "mindstone " << kVersion << " - console StoneScript. Digite .help para ajuda.\n";
        std::string line;
        while (true) {
            std::vector<std::string> lines;
            bool block_mode = false, in_ascii = false;
            if (!read_line("» ", line)) break;
            if (trim(line).empty()) continue;
            if (trim(line)[0] == '.') {
                if (!dot_command(trim(line))) break;
                continue;
            }
            lines.push_back(line);
            bool eof = false;
            while (needs_more(lines, block_mode, in_ascii)) {
                if (!read_line("… ", line)) {
                    eof = true;
                    break;
                }
                lines.push_back(line);
            }
            std::string chunk;
            for (const auto& l : lines) chunk += l + "\n";
            execute(chunk, "<console>");
            if (eof) break;
        }
        std::cout << "\n";
        return 0;
    }

private:
    Runtime::Options options_;
    std::unique_ptr<Runtime> rt_;

    void reset() {
        RuntimeConfig keep = rt_ ? rt_->config() : options_.config;
        options_.config = keep;
        rt_ = std::make_unique<Runtime>(options_);
    }

    void execute(const std::string& text, const std::string& label) {
        Diagnostics diags(label);
        auto script = std::make_unique<Script>(parse_source(text, diags));
        Interpreter& in = rt_->interpreter();
        if (diags.has_errors()) {
            // Maybe it is an expression to show, like "1 + 2" or "x".
            Diagnostics ediags(label);
            ExprPtr expr = parse_expression(text, ediags);
            if (!expr) {
                diags.print(std::cout);
                return;
            }
            try {
                std::cout << repr(in, in.eval_in(rt_->main(), *expr)) << "\n";
            } catch (const RuntimeError& e) {
                std::cout << "erro: " << e.what() << "\n";
            }
            rt_->next_frame();
            // Keep the parsed expression alive: values may point into it.
            keep_.push_back(std::move(expr));
            return;
        }
        try {
            Value v = in.run_chunk(rt_->main(), std::move(script));
            if (!v.is_null()) std::cout << repr(in, v) << "\n";
        } catch (const RuntimeError& e) {
            std::cout << "erro";
            if (label != "<console>") std::cout << " em " << e.file;
            std::cout << " (linha " << e.loc.line << "): " << e.what() << "\n";
        }
        rt_->next_frame();
    }

    bool dot_command(const std::string& cmd) {
        std::string name = cmd.substr(0, cmd.find(' '));
        std::string arg = cmd.size() > name.size() ? trim(cmd.substr(name.size())) : "";
        if (name == ".quit" || name == ".exit" || name == ".q") return false;
        if (name == ".help") {
            print_help();
        } else if (name == ".vars") {
            auto& vars = rt_->main().vars;
            if (vars.empty()) std::cout << "(nenhuma variável)\n";
            for (const auto& [k, v] : vars) std::cout << k << " = " << repr(rt_->interpreter(), v) << "\n";
        } else if (name == ".config") {
            Value c;
            rt_->interpreter().find_global("config", c);
            std::cout << rt_->interpreter().to_text(c) << "\n";
        } else if (name == ".reset") {
            reset();
            std::cout << "console reiniciado (a configuração foi mantida)\n";
        } else if (name == ".clear") {
            std::cout << "\x1b[2J\x1b[H" << std::flush;
        } else if (name == ".load") {
            std::ifstream in(arg, std::ios::binary);
            if (!in) {
                std::cout << "não foi possível abrir '" << arg << "'\n";
                return true;
            }
            std::string text((std::istreambuf_iterator<char>(in)), {});
            execute(text, arg);
        } else if (name == ".run") {
            run_game(arg);
        } else {
            std::cout << "comando desconhecido: " << name << " (veja .help)\n";
        }
        return true;
    }

    void run_game(const std::string& path) {
        if (path.empty()) {
            std::cout << "uso: .run ARQUIVO\n";
            return;
        }
        Runtime::Options o = options_;
        o.console = false;
        o.config = rt_->config();
        o.config.title.clear();
        Runtime game(o);
        Diagnostics diags(path);
        if (!game.load_file(path, diags)) {
            diags.print(std::cout);
            return;
        }
        run_in_terminal(game);
    }

    std::vector<ExprPtr> keep_;
};

} // namespace

int run_console(const Runtime::Options& options) { return Console(options).run(); }

} // namespace stone
