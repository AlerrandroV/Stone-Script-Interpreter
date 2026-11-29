#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

#include "stone/lexer.hpp"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: stonec <file.stone>\n";
        return 2;
    }
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) {
        std::cerr << "stonec: cannot open " << argv[1] << "\n";
        return 1;
    }
    std::string source((std::istreambuf_iterator<char>(in)), {});

    // For now: dump tokens. The parser and interpreter come next.
    stone::Lexer lexer(source);
    int errors = 0;
    for (const auto& t : lexer.tokenize()) {
        std::cout << t.line << ':' << t.column << ' ' << stone::to_string(t.kind);
        if (!t.text.empty()) std::cout << " '" << t.text << '\'';
        std::cout << '\n';
        if (t.kind == stone::TokenKind::Error) ++errors;
    }
    return errors ? 1 : 0;
}
