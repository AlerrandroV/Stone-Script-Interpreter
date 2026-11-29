// mindstone: runs StoneScript files in the terminal, or opens a console.
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include "stone/console.hpp"
#include "stone/lexer.hpp"
#include "stone/parser.hpp"
#include "stone/runtime.hpp"
#include "stone/source.hpp"
#include "stone/terminal_runner.hpp"

using namespace stone;

namespace {

int usage(std::ostream& os, int code) {
    os << "uso: mindstone [opções] [arquivo.ss]\n"
          "\n"
          "  mindstone                abre o console\n"
          "  mindstone jogo.ss        roda o script no terminal (Esc sai)\n"
          "\n"
          "opções:\n"
          "  --check                  só verifica a sintaxe\n"
          "  --frames N               roda N frames sem terminal e imprime a tela final\n"
          "  --press F:AÇÃO           com --frames: aperta AÇÃO no frame F (ex.: 3:left)\n"
          "  --width N, --height N    tamanho inicial da tela (config.width/height)\n"
          "  --fps N                  frames por segundo iniciais (config.fps)\n"
          "  --seed N                 semente fixa para rng, rngf e color.Random\n"
          "  -I PASTA                 pasta extra onde procurar import/new\n"
          "  --storage PASTA          onde o storage é salvo\n"
          "  --no-storage             storage só em memória\n"
          "  --ast, --tokens          ferramentas de depuração do parser\n"
          "  --version, --help\n"
          "\n"
          "teclas: setas ou WASD; Enter/Espaço = primary; x = back; q/e = ability1/2;\n"
          "        z/c = bumpL/bumpR\n";
    return code;
}

std::string default_storage_dir() {
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) return std::string(xdg) + "/mindstone/storage";
    if (const char* home = std::getenv("HOME"); home && *home) return std::string(home) + "/.local/share/mindstone/storage";
    return "";
}

bool read_file(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

void print_tokens(const SourceFile& src) {
    for (const auto& line : src.lines) {
        std::cout << line.line() << ": [" << line.indent.size() << "] " << src.expand(line.text) << '\n';
        if (is_raw_statement(line.text)) {
            std::cout << "    (texto cru)\n";
            continue;
        }
        for (const auto& t : lex_line(line.text)) {
            if (t.kind == Tok::End) break;
            std::cout << "    " << to_string(t.kind) << " '" << t.text << "'\n";
        }
    }
}

bool parse_number(const char* s, long& out) {
    char* end = nullptr;
    out = std::strtol(s, &end, 10);
    return end && *end == '\0' && end != s;
}

} // namespace

int main(int argc, char** argv) {
    Runtime::Options opts;
    opts.storage_dir = default_storage_dir();
    std::string mode = "run";
    std::string path;
    long frames = -1;
    std::vector<Runtime::Press> presses;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char* what) -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "mindstone: " << a << " precisa de " << what << "\n";
                std::exit(2);
            }
            return argv[++i];
        };
        auto number = [&](const char* what) {
            long v;
            const char* s = need(what);
            if (!parse_number(s, v)) {
                std::cerr << "mindstone: " << a << " espera um número, recebeu '" << s << "'\n";
                std::exit(2);
            }
            return v;
        };
        if (a == "--help" || a == "-h") return usage(std::cout, 0);
        if (a == "--version") {
            std::cout << "mindstone " << kVersion << "\n";
            return 0;
        }
        if (a == "--check" || a == "--ast" || a == "--tokens") mode = a.substr(2);
        else if (a == "--frames") frames = number("um número de frames");
        else if (a == "--width") opts.config.width = static_cast<int>(number("um número"));
        else if (a == "--height") opts.config.height = static_cast<int>(number("um número"));
        else if (a == "--fps") opts.config.fps = static_cast<int>(number("um número"));
        else if (a == "--seed") opts.seed = static_cast<std::uint32_t>(number("um número"));
        else if (a == "-I") opts.search_paths.push_back(need("uma pasta"));
        else if (a == "--storage") opts.storage_dir = need("uma pasta");
        else if (a == "--no-storage") opts.storage_dir.clear();
        else if (a == "--press") {
            std::string spec = need("FRAME:AÇÃO");
            std::size_t colon = spec.find(':');
            long f;
            int action = -1;
            if (colon != std::string::npos && parse_number(spec.substr(0, colon).c_str(), f)) {
                for (int k = 0; k < Keys::kCount; ++k) {
                    if (spec.substr(colon + 1) == Keys::name(k)) action = k;
                }
            }
            if (action < 0) {
                std::cerr << "mindstone: --press espera FRAME:AÇÃO (left, right, up, down, primary, back, "
                             "ability1, ability2, bumpL, bumpR), recebeu '" << spec << "'\n";
                return 2;
            }
            presses.push_back(Runtime::Press{f, action});
        } else if (!a.empty() && a[0] == '-') {
            std::cerr << "mindstone: opção desconhecida '" << a << "'\n";
            return usage(std::cerr, 2);
        } else if (path.empty()) {
            path = a;
        } else {
            return usage(std::cerr, 2);
        }
    }

    if (path.empty()) {
        if (mode != "run" || frames >= 0) return usage(std::cerr, 2);
        return run_console(opts);
    }

    std::string text;
    if (!read_file(path, text)) {
        std::cerr << "mindstone: não foi possível abrir " << path << "\n";
        return 1;
    }
    Diagnostics diags(path);

    if (mode == "tokens" || mode == "ast" || mode == "check") {
        SourceFile src = split_lines(text, diags);
        if (mode == "tokens") {
            print_tokens(src);
        } else {
            Script script = parse(src, diags);
            if (mode == "ast" && !diags.has_errors()) std::cout << dump(script) << '\n';
        }
        diags.print(std::cerr);
        return diags.has_errors() ? 1 : 0;
    }

    Runtime rt(opts);
    if (!rt.load_file(path, diags)) {
        diags.print(std::cerr);
        return 1;
    }
    if (frames >= 0) return rt.run_headless(frames, presses, std::cout, std::cerr);
    return run_in_terminal(rt);
}
