#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#include "stone/lexer.hpp"
#include "stone/parser.hpp"
#include "stone/source.hpp"

namespace {

int usage() {
    std::cerr << "usage: stonec [--ast | --tokens | --check] <file>\n"
                 "  --ast     print the syntax tree (default)\n"
                 "  --tokens  print the logical lines and their tokens\n"
                 "  --check   only report errors\n";
    return 2;
}

void print_tokens(const stone::SourceFile& src) {
    for (const auto& line : src.lines) {
        std::cout << line.line() << ": [" << line.indent.size() << "] " << src.expand(line.text) << '\n';
        if (stone::is_raw_statement(line.text)) {
            std::cout << "    (raw text)\n";
            continue;
        }
        for (const auto& t : stone::lex_line(line.text)) {
            if (t.kind == stone::Tok::End) break;
            std::cout << "    " << stone::to_string(t.kind) << " '" << t.text << "'\n";
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    std::string mode = "--ast";
    const char* path = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] == '-' && argv[i][1] == '-') {
            mode = argv[i];
        } else if (!path) {
            path = argv[i];
        } else {
            return usage();
        }
    }
    if (!path || (mode != "--ast" && mode != "--tokens" && mode != "--check")) return usage();

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::cerr << "stonec: cannot open " << path << '\n';
        return 1;
    }
    std::string text((std::istreambuf_iterator<char>(in)), {});

    stone::Diagnostics diags(path);
    stone::SourceFile src = stone::split_lines(text, diags);
    if (mode == "--tokens") {
        print_tokens(src);
    } else {
        stone::Script script = stone::parse(src, diags);
        if (mode == "--ast" && !diags.has_errors()) std::cout << stone::dump(script) << '\n';
    }
    diags.print(std::cerr);
    return diags.has_errors() ? 1 : 0;
}
