#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "stone/diagnostic.hpp"

namespace stone {

// Inside LogicalLine::text an ascii block is replaced by
// kAsciiOpen <index into SourceFile::ascii_blocks> kAsciiClose.
constexpr char kAsciiOpen = '\x01';
constexpr char kAsciiClose = '\x02';

// One statement's worth of source: comments removed, '^' continuations and
// bracket continuations joined, ascii blocks replaced by markers (SPEC 2.2-2.8).
struct LogicalLine {
    // Maps an offset in `text` back to a physical position.
    struct Span {
        std::size_t offset;
        int line;
        int col;
    };

    std::string indent;  // leading spaces/tabs of the first physical line
    std::string text;    // content without indentation or trailing blanks
    std::vector<Span> spans;

    int line() const { return spans.empty() ? 0 : spans.front().line; }
    SourceLoc loc_at(std::size_t offset) const;
};

struct SourceFile {
    std::vector<LogicalLine> lines;
    std::vector<std::string> ascii_blocks;

    // Returns `text` with every ascii marker replaced by the block's contents.
    std::string expand(std::string_view text) const;
};

SourceFile split_lines(std::string_view source, Diagnostics& diags);

// True for the words that start a command statement (SPEC 9.2).
bool is_command_word(std::string_view word);

// True if the line is a print ('>') or a command: their argument is raw text,
// so brackets inside it never continue onto the next line.
bool is_raw_statement(std::string_view text);

} // namespace stone
