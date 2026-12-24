#include "stone/console.hpp"

#include <iostream>

#include "stone/repl.hpp"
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

void run_game(Repl& repl, const std::string& path) {
    if (path.empty()) {
        std::cout << "uso: .run ARQUIVO\n";
        return;
    }
    Runtime::Options o = repl.options();
    o.console = false;
    o.console_out = nullptr;
    o.config = repl.config();
    o.config.title.clear();
    Runtime game(o);
    Diagnostics diags(path);
    if (!game.load_file(path, diags)) {
        diags.print(std::cout);
        return;
    }
    run_in_terminal(game);
}

} // namespace

int run_console(const Runtime::Options& options) {
    Repl repl(options);
    std::cout << "mindstone " << kVersion << " - console StoneScript. Digite .help para ajuda.\n";
    std::string line;
    while (true) {
        Repl::Result r;
        if (!read_line(repl.prompt(), line)) {
            r = repl.finish();
            std::cout << r.output;
            break;
        }
        r = repl.feed(line);
        std::cout << r.output << std::flush;
        if (r.command == ".quit") break;
        if (r.command == ".clear") std::cout << "\x1b[2J\x1b[H" << std::flush;
        if (r.command == ".run") run_game(repl, r.arg);
    }
    std::cout << "\n";
    return 0;
}

} // namespace stone
