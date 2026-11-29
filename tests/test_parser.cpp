#include "check.hpp"
#include "stone/parser.hpp"

using namespace stone;

// Returns the AST dump, or "ERROR: <first message>" if parsing failed.
static std::string ast(const std::string& text) {
    Diagnostics d;
    Script s = parse_source(text, d);
    if (d.has_errors()) return "ERROR: " + d.items().front().message;
    return dump(s);
}

static bool fails_with(const std::string& text, const std::string& fragment) {
    Diagnostics d;
    parse_source(text, d);
    for (const auto& item : d.items()) {
        if (item.message.find(fragment) != std::string::npos) return true;
    }
    std::cerr << "  expected an error containing '" << fragment << "' for:\n" << text << '\n';
    for (const auto& item : d.items()) std::cerr << "  got: " << item.message << '\n';
    return false;
}

static int first_error_line(const std::string& text) {
    Diagnostics d;
    parse_source(text, d);
    return d.has_errors() ? d.items().front().loc.line : 0;
}

static void conditions() {
    CHECK_EQ(ast("?loc = caves\n  loadout 1\n:?loc = deadwood\n  loadout 2\n:\n  loadout 3\n"),
             std::string("(if (? (= loc caves) (cmd loadout \"1\")) (? (= loc deadwood) (cmd loadout \"2\"))"
                         " (else (cmd loadout \"3\")))"));
    // Nested blocks and dedent back to the top level.
    CHECK_EQ(ast("?loc = cave\n  loadout 1\n  ?foe = boss\n    equip grap\n?hp < 10\n  activate potion\n"),
             std::string("(if (? (= loc cave) (cmd loadout \"1\") (if (? (= foe boss) (cmd equip \"grap\")))))\n"
                         "(if (? (< hp 10) (cmd activate \"potion\")))"));
    // One-space indentation and tabs both work.
    CHECK_EQ(ast("?a\n x()\n"), std::string("(if (? a (call x)))"));
    CHECK_EQ(ast("?a\n\tx()\n"), std::string("(if (? a (call x)))"));
    // Negation, not-equal, spaces after '?'.
    CHECK_EQ(ast("? !ai.enabled\n  x()\n"), std::string("(if (? (not (. ai enabled)) (call x)))"));
    CHECK_EQ(ast("?foe ! poison\n  x()\n"), std::string("(if (? (! foe poison) (call x)))"));
    // A '?' with no block is allowed.
    CHECK_EQ(ast("?a\nx()\n"), std::string("(if (? a))\n(call x)"));
    // Continuation lines.
    CHECK_EQ(ast("?loc=caves |\n^loc = mine\n  equip repeating\n"),
             std::string("(if (? (| (= loc caves) (= loc mine)) (cmd equip \"repeating\")))"));
    CHECK_EQ(ast("?loc=caves\n^| loc=mine\n  equip repeating\n"),
             std::string("(if (? (| (= loc caves) (= loc mine)) (cmd equip \"repeating\")))"));
}

static void expressions() {
    CHECK_EQ(ast("var a = 1 + 2 * 3 - 4 % 2"), std::string("(var a (- (+ 1 (* 2 3)) (% 4 2)))"));
    CHECK_EQ(ast("var a = 2 * (3 - 1)"), std::string("(var a (* 2 (- 3 1)))"));
    // '&' binds tighter than '|', comparison tighter than both.
    CHECK_EQ(ast("var r = a = 1 | b = 2 & c"), std::string("(var r (| (= a 1) (& (= b 2) c)))"));
    CHECK_EQ(ast("?time % 8 < 4\n  x()\n"), std::string("(if (? (< (% time 8) 4) (call x)))"));
    CHECK_EQ(ast("?hp < maxhp - 5\n  x()\n"), std::string("(if (? (< hp (- maxhp 5)) (call x)))"));
    CHECK_EQ(ast("var a = 5.0"), std::string("(var a 5.0)"));
    CHECK_EQ(ast("var a = 2 * 0.4"), std::string("(var a (* 2 0.4))"));
    CHECK_EQ(ast("var a = -7"), std::string("(var a (neg 7))"));
    CHECK_EQ(ast("var t = true & !false | null"), std::string("(var t (| (& true (not false)) null))"));
    CHECK_EQ(ast("var m = a + \" x \" + b"), std::string("(var m (+ (+ a \" x \") b))"));
    CHECK_EQ(ast("var n = foe.debuffs.GetCount(\"debuff_chill\")"),
             std::string("(var n (call (. (. foe debuffs) GetCount) \"debuff_chill\"))"));
    CHECK_EQ(ast("value = a[1][0]"), std::string("(set value (idx (idx a 1) 0))"));
}

static void free_text() {
    // SPEC 2.7: text that is not an expression becomes a string.
    CHECK_EQ(ast("var message = Hello World!"), std::string("(var message \"Hello World!\")"));
    CHECK_EQ(ast("x = Hello World!"), std::string("(set x \"Hello World!\")"));
    CHECK_EQ(ast("Print(Hello World!)"), std::string("(call Print \"Hello World!\")"));
    CHECK_EQ(ast("F(a, Hi there, 3)"), std::string("(call F a \"Hi there\" 3)"));
    // Single bare words stay names; the interpreter resolves them later.
    CHECK_EQ(ast("var color = rainE1"), std::string("(var color rainE1)"));
    CHECK_EQ(ast("button.text = te.xt(Play)"), std::string("(set (. button text) (call (. te xt) Play))"));
    CHECK_EQ(ast("print.LowerLeft(0,-1,#ffffff,\"Health: \" + hp)"),
             std::string("(call (. print LowerLeft) 0 (neg 1) \"#ffffff\" (+ \"Health: \" hp))"));
    // Functions passed by name are plain names.
    CHECK_EQ(ast("button.SetPressed(OnClick)"), std::string("(call (. button SetPressed) OnClick)"));
}

static void statements() {
    CHECK_EQ(ast("var i"), std::string("(var i)"));
    CHECK_EQ(ast("i++\na.b--"), std::string("(inc i)\n(dec (. a b))"));
    CHECK_EQ(ast("a[0] = 4"), std::string("(set (idx a 0) 4)"));
    CHECK_EQ(ast("this.a = 1"), std::string("(set (. this a) 1)"));
    CHECK_EQ(ast("var v = new Components/Vector\nimport Games/Blackjack\nvar p = import PrintUtil"),
             std::string("(var v (new Components/Vector))\n(import Games/Blackjack)\n(var p (import PrintUtil))"));
    CHECK_EQ(ast("var fruits = [\n  \"apple\",\n  \"banana\",\n]\n"),
             std::string("(var fruits [\"apple\" \"banana\"])"));
    CHECK_EQ(ast("var m = [[1,2], [3,4]]"), std::string("(var m [[1 2] [3 4]])"));
    CHECK_EQ(ast("var e = []"), std::string("(var e [])"));
}

static void functions_and_loops() {
    CHECK_EQ(ast("func RandomRange(min, max)\n  ?min >= max\n    return min\n"
                 "  return min + rng % (max - min + 1)\n"),
             std::string("(func RandomRange (min max) (if (? (>= min max) (return min)))"
                         " (return (+ min (% rng (+ (- max min) 1)))))"));
    CHECK_EQ(ast("func F()\n  return\n"), std::string("(func F () (return))"));
    CHECK_EQ(ast("for i = 1..5\n  a = a + i\n"), std::string("(for i 1 5 (set a (+ a i)))"));
    CHECK_EQ(ast("for k = 5..-2\n  g = g + k\n"), std::string("(for k 5 (neg 2) (set g (+ g k)))"));
    CHECK_EQ(ast("for y = x/2 .. x/2 + 6\n  f(y)\n"),
             std::string("(for y (/ x 2) (+ (/ x 2) 6) (call f y))"));
    CHECK_EQ(ast("for i = 0 .. a.Count() - 1\n  f(i)\n"),
             std::string("(for i 0 (- (call (. a Count)) 1) (call f i))"));
    CHECK_EQ(ast("for v : a\n  ?v = 3\n    continue\n  break\n"),
             std::string("(foreach v a (if (? (= v 3) (continue))) (break))"));
}

static void commands_and_prints() {
    CHECK_EQ(ast("equip vigor crossbow *8 +5"), std::string("(cmd equip \"vigor crossbow *8 +5\")"));
    CHECK_EQ(ast("equipR @weaponName@"), std::string("(cmd equipR @weaponName)"));
    CHECK_EQ(ast("loadout 1  // use loadout 1"), std::string("(cmd loadout \"1\")"));
    CHECK_EQ(ast("disable hud ru"), std::string("(cmd disable \"hud ru\")"));
    CHECK_EQ(ast("brew bronze + tar"), std::string("(cmd brew \"bronze + tar\")"));
    CHECK_EQ(ast(">Hello World!"), std::string("(print \"Hello World!\")"));
    CHECK_EQ(ast(">( OwO"), std::string("(print \"( OwO\")"));
    CHECK_EQ(ast(">FOE = @foeInfo@!"), std::string("(print \"FOE = \" @foeInfo \"!\")"));
    CHECK_EQ(ast(">Chill = @foe.debuffs.GetCount(\"debuff_chill\")@"),
             std::string("(print \"Chill = \" @(call (. (. foe debuffs) GetCount) \"debuff_chill\"))"));
    CHECK_EQ(ast(">`@posX@,@posY@,#@color@,Hello World!"),
             std::string("(print \"`\" @posX \",\" @posY \",#\" @color \",Hello World!\")"));
    // SPEC 9.1: an unpaired '@' is literal (the rogue-like example).
    CHECK_EQ(ast(">`@x@,@y@,#ffffff,@"), std::string("(print \"`\" @x \",\" @y \",#ffffff,@\")"));
    // A pair that does not hold an expression stays as text.
    CHECK_EQ(ast(">mail a@b c@d"), std::string("(print \"mail a@b c@d\")"));
    CHECK_EQ(ast(">@this.a@"), std::string("(print @(. this a))"));
}

static void ascii_blocks() {
    CHECK_EQ(ast(">h-2,-3,#yellow,ascii\n##_\n#| |\nasciiend\n"),
             std::string("(print \"h-2,-3,#yellow,##_\\n#| |\")"));
    CHECK_EQ(ast("var s\ns = ascii\n#.-.\n(   )\nasciiend\n"),
             std::string("(var s)\n(set s \"#.-.\\n(   )\")"));
    // '@' inside ascii art is never interpolation.
    CHECK_EQ(ast(">`0,0,ascii\n@x@\nasciiend\n"), std::string("(print \"`0,0,@x@\")"));
    CHECK_EQ(ast("var f = [ascii\n o\nasciiend\n^, ascii\n\\o/\nasciiend\n^]\n"),
             std::string("(var f [\" o\" \"\\\\o/\"])"));
}

static void errors() {
    CHECK(fails_with("?a < b < c\n  x()\n", "chained"));
    CHECK(fails_with("x()\n  y()\n", "unexpected indentation"));
    CHECK(fails_with("?a\n    x()\n  y()\n", "does not match any outer level"));
    CHECK(fails_with("?a\n\tx()\n  y()\n", "tabs and spaces"));
    CHECK(fails_with("?a\n  func F()\n    x()\n", "top level"));
    CHECK(fails_with("break\n", "inside a loop"));
    CHECK(fails_with("for i = 1..3\n  func F()\n    break\n", "top level"));
    CHECK(fails_with(":\n  x()\n", "must follow a '?'"));
    CHECK(fails_with("?a\n  x()\n: y\n", "after ':'"));
    CHECK(fails_with("a + 1\n", "unexpected '+'"));
    CHECK(fails_with("a\n", "only function calls"));
    CHECK(fails_with("var x =\n", "expected a value"));
    CHECK(fails_with("for i 1..3\n", "expected '=' or ':'"));
    CHECK(fails_with("var a = ascii\nxx\n", "asciiend"));
    CHECK(fails_with("var 3 = 1\n", "variable name"));
    // In a condition there is no free-text fallback, so the literal is an error.
    CHECK(fails_with("?x = 99999999999\n  y()\n", "too large"));
    // After '=' the free-text rule applies (SPEC 2.7) and it becomes a string.
    CHECK_EQ(ast("var x = 99999999999"), std::string("(var x \"99999999999\")"));
    // Errors keep going: two independent errors are both reported.
    {
        Diagnostics d;
        parse_source("a\n?b < c < d\n  x()\n", d);
        CHECK_EQ(d.items().size(), std::size_t(2));
    }
    // A broken '?' line does not produce follow-up indentation errors.
    {
        Diagnostics d;
        parse_source("?a < b < c\n  x()\n  y()\n", d);
        CHECK_EQ(d.items().size(), std::size_t(1));
    }
    // Locations point at the physical line, also through continuations.
    CHECK_EQ(first_error_line("x()\n?a <\n^ b < c\n  y()\n"), 3);
}

int main() {
    conditions();
    expressions();
    free_text();
    statements();
    functions_and_loops();
    commands_and_prints();
    ascii_blocks();
    errors();
    return finish("parser");
}
