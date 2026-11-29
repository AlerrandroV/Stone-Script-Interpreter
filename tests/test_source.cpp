#include "check.hpp"
#include "stone/source.hpp"

using namespace stone;

static SourceFile split(const std::string& text, Diagnostics& d) { return split_lines(text, d); }

int main() {
    {  // comments are removed, blank lines skipped
        Diagnostics d;
        auto f = split("// header\n\n?a = 1  // trailing\n/* one\ntwo */\n  x()\n", d);
        CHECK(!d.has_errors());
        CHECK_EQ(f.lines.size(), std::size_t(2));
        CHECK_EQ(f.lines[0].text, std::string("?a = 1"));
        CHECK_EQ(f.lines[1].indent, std::string("  "));
        CHECK_EQ(f.lines[1].line(), 6);
    }
    {  // '//' inside quotes is not a comment
        Diagnostics d;
        auto f = split("var u = \"http://x\" // c\n", d);
        CHECK_EQ(f.lines[0].text, std::string("var u = \"http://x\""));
    }
    {  // '^' joins without adding spaces, and positions map back
        Diagnostics d;
        auto f = split("?loc=caves |\n^loc = mine\n", d);
        CHECK_EQ(f.lines.size(), std::size_t(1));
        CHECK_EQ(f.lines[0].text, std::string("?loc=caves |loc = mine"));
        SourceLoc l = f.lines[0].loc_at(12);  // the 'l' of the second "loc"
        CHECK_EQ(l.line, 2);
        CHECK_EQ(l.col, 2);
    }
    {  // multi-line arrays join while the bracket is open
        Diagnostics d;
        auto f = split("var a = [\n  1,\n  2,\n]\nx()\n", d);
        CHECK_EQ(f.lines.size(), std::size_t(2));
        CHECK_EQ(f.lines[0].text, std::string("var a = [1,2,]"));
    }
    {  // brackets in prints and commands never join lines
        Diagnostics d;
        auto f = split(">( OwO\n  >next\n", d);
        CHECK_EQ(f.lines.size(), std::size_t(2));
    }
    {  // an unbalanced bracket at the same indentation does not join
        Diagnostics d;
        auto f = split("var s = :(\nx()\n", d);
        CHECK_EQ(f.lines.size(), std::size_t(2));
    }
    {  // ascii blocks are raw: no comments, indentation kept
        Diagnostics d;
        auto f = split(">`0,0,ascii\n // not a comment\n  ##\nasciiend\n", d);
        CHECK(!d.has_errors());
        CHECK_EQ(f.ascii_blocks.size(), std::size_t(1));
        CHECK_EQ(f.ascii_blocks[0], std::string(" // not a comment\n  ##"));
        CHECK_EQ(f.expand(f.lines[0].text), std::string(">`0,0, // not a comment\n  ##"));
    }
    {  // missing asciiend and missing */ are errors
        Diagnostics d1;
        split("var a = ascii\nxx\n", d1);
        CHECK(d1.has_errors());
        Diagnostics d2;
        split("/* open\nx()\n", d2);
        CHECK(d2.has_errors());
    }
    {  // raw statement detection
        CHECK(is_raw_statement(">hi"));
        CHECK(is_raw_statement("equip vigor sword"));
        CHECK(is_raw_statement("loadout 1"));
        CHECK(!is_raw_statement("equipment = 3"));
        CHECK(!is_raw_statement("var x = 1"));
    }
    return finish("source");
}
