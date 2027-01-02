#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "check.hpp"
#include "stone/interpreter.hpp"
#include "stone/natives.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

struct TestHost : Host {
    std::vector<std::string> out;
    void print(Interpreter&, const std::string& text, SourceLoc) override { out.push_back(text); }
    void command(Interpreter&, const std::string& name, const std::string& args, SourceLoc) override {
        out.push_back("<" + name + "|" + args + ">");
    }
};

struct Result {
    std::vector<std::string> out;     // prints and commands, in order
    std::vector<std::string> errors;  // runtime errors, one per failed frame
    std::string joined() const {
        std::string s;
        for (const auto& o : out) s += (s.empty() ? "" : "|") + o;
        return s;
    }
};

Result run(const std::string& src, int frames = 1, const std::string& path = "t.ss",
           const std::string& storage = "", const std::string& storage_base = "") {
    TestHost host;
    Interpreter::Options opts;
    opts.seed = 1;
    opts.storage_dir = storage;
    opts.storage_base = storage_base;
    Interpreter in(host, opts);
    register_stdlib(in);
    in.set_dynamic_global("totaltime", [] { return Value::integer(42); });
    Diagnostics d(path);
    auto inst = in.load_main(path, src, d);
    Result r;
    if (!inst) {
        r.errors.push_back("syntax: " + d.items().front().message);
        return r;
    }
    for (int f = 0; f < frames; ++f) {
        try {
            in.run_frame(*inst);
        } catch (const RuntimeError& e) {
            r.errors.push_back(e.what());
        }
    }
    r.out = host.out;
    return r;
}

// Output of a single print, or the first error.
std::string show(const std::string& expr) {
    Result r = run(">@" + expr + "@");
    if (!r.errors.empty()) return "ERROR: " + r.errors.front();
    return r.out.empty() ? "" : r.out.front();
}

bool error_contains(const Result& r, const std::string& fragment) {
    for (const auto& e : r.errors) {
        if (e.find(fragment) != std::string::npos) return true;
    }
    std::cerr << "  expected an error containing '" << fragment << "'\n";
    for (const auto& e : r.errors) std::cerr << "  got: " << e << '\n';
    return false;
}

struct TempDir {
    fs::path path;
    TempDir() {
        path = make_temp_dir("mindstone-test");
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    std::string write(const std::string& name, const std::string& text) const {
        fs::path p = path / name;
        fs::create_directories(p.parent_path());
        std::ofstream(p) << text;
        return p.string();
    }
};

void frames_and_variables() {
    // SPEC 6.1: var initializes once, values persist between frames.
    CHECK_EQ(run("var i = 0\ni++\n>@i@", 3).joined(), std::string("1|2|3"));
    CHECK_EQ(run("var a\n>@a@").joined(), std::string("null"));
    // Unknown words are their own text; user variables are case-sensitive.
    CHECK_EQ(run(">@caves@").joined(), std::string("caves"));
    CHECK_EQ(run("var abc = 1\n>@abc@ @ABC@").joined(), std::string("1 ABC"));
    // Host names are case-insensitive.
    CHECK_EQ(show("totalTime"), std::string("42"));
    CHECK_EQ(show("math.sin(0)"), std::string("0"));
    CHECK_EQ(show("MATH.PI > 3"), std::string("true"));
    // Free text after '='.
    CHECK_EQ(run("var m = Hello World!\n>@m@").joined(), std::string("Hello World!"));
    CHECK(error_contains(run("x = 1"), "not declared"));
    CHECK(error_contains(run("math = 1"), "read-only"));
}

void arithmetic() {
    CHECK_EQ(show("7 / 2"), std::string("3"));
    CHECK_EQ(show("-7 / 2"), std::string("-4"));  // rounds down (SPEC 5.2)
    CHECK_EQ(show("7 % 3"), std::string("1"));
    CHECK_EQ(show("-7 % 3"), std::string("2"));
    CHECK_EQ(show("5.0 / 2"), std::string("2.5"));
    CHECK_EQ(show("2 * 0.4"), std::string("0.8"));
    CHECK_EQ(show("1 / 3.0"), std::string("0.3333333"));
    CHECK_EQ(show("2147483647 + 1"), std::string("-2147483648"));
    CHECK_EQ(show("2 * (3 - 1)"), std::string("4"));
    CHECK_EQ(show("1 + 2 + \" x\""), std::string("3 x"));
    CHECK_EQ(show("\" x\" + 1 + 2"), std::string(" x12"));
    CHECK_EQ(show("\"t\" + true + null"), std::string("ttruenull"));
    CHECK(error_contains(run(">@1 / 0@"), "division by zero"));
    CHECK(error_contains(run(">@[] * 2@"), "cannot apply '*'"));
    CHECK_EQ(run("var a = 3\na++\na--\na--\n>@a@").joined(), std::string("2"));
}

void comparisons() {
    CHECK_EQ(show("\"Rocky Plateau\" = rocky"), std::string("true"));  // contains, any case
    CHECK_EQ(show("\"leftBegin\" = begin"), std::string("true"));
    CHECK_EQ(show("\"sword\" ! poison"), std::string("true"));
    CHECK_EQ(show("3 = 3.0"), std::string("true"));
    CHECK_EQ(show("null = null"), std::string("true"));
    CHECK_EQ(show("0 = null"), std::string("false"));
    CHECK_EQ(show("10 = \"1\""), std::string("true"));  // number as text, then contains
    CHECK_EQ(show("\"a\" < \"b\""), std::string("true"));
    CHECK_EQ(show("2 >= 2 & 1 < 2"), std::string("true"));
    CHECK_EQ(show("!0"), std::string("true"));
    CHECK(error_contains(run(">@3 < \"a\"@"), "cannot compare"));
    // Truthiness (SPEC 4.4).
    CHECK_EQ(run("?0\n  >a\n?\"\"\n  >b\n?null\n  >c\n?[]\n  >d\n?0.5\n  >e").joined(), std::string("d|e"));
    // Short-circuit: the right side is not evaluated.
    CHECK_EQ(run("var n = 0\nfunc Bump()\n  n++\n  return true\n?false & Bump()\n  >x\n?true | Bump()\n  >@n@").joined(),
             std::string("0"));
    // else-if chains.
    CHECK_EQ(run("var v = 2\n?v = 1\n  >one\n:?v = 2\n  >two\n:\n  >other").joined(), std::string("two"));
}

void functions() {
    CHECK_EQ(run("func Fib(n)\n  ?n < 2\n    return n\n  return Fib(n - 1) + Fib(n - 2)\n>@Fib(15)@").joined(),
             std::string("610"));
    // Called before its declaration line (SPEC 7.1).
    CHECK_EQ(run(">@Twice(4)@\nfunc Twice(x)\n  return x * 2").joined(), std::string("8"));
    CHECK_EQ(run("func F(a, b)\n  return b\n>@F(1)@").joined(), std::string("null"));
    CHECK_EQ(run("func F()\n  return\n>@F()@").joined(), std::string("null"));
    CHECK(error_contains(run("func F(a)\n  return a\n>@F(1, 2)@"), "takes 1 argument"));
    CHECK(error_contains(run("func R(n)\n  return R(n + 1)\nR(0)"), "stack limit of 215"));
    CHECK(error_contains(run("Nope()"), "unknown function 'Nope'"));
    // 'this' reaches the script variable (manual example).
    CHECK_EQ(run("var a = 1\nfunc TestScope(a)\n  >Script var = @this.a@, function var = @a@\nTestScope(3)").joined(),
             std::string("Script var = 1, function var = 3"));
    // Functions change script variables; their own vars reset each call.
    CHECK_EQ(run("var count = 0\nfunc Reset()\n  count = 0\nfunc Local()\n  var t = 0\n  t++\n  return t\n"
                 "count++\n?count = 2\n  Reset()\n>@count@ @Local()@ @Local()@", 3).joined(),
             std::string("1 1 1|0 1 1|1 1 1"));
    // Functions are values (SPEC 5).
    CHECK_EQ(run("func Hi(x)\n  return \"hi \" + x\nfunc Apply(f, v)\n  return f(v)\n>@Apply(Hi, you)@ @Type(Hi)@").joined(),
             std::string("hi you function"));
}

// What the compiler cannot decide when it turns names into numbers.
void evaluation_order() {
    // Until its `var` runs, a name is the one outside of the function.
    CHECK_EQ(run("var x = 1\nfunc F()\n  >@x@\n  x = 5\n  var x = 2\n  >@x@\nF()\n>@x@").joined(), std::string("1|2|5"));
    CHECK_EQ(run("var x = 1\nfunc F()\n  for i = 1..2\n    >@x@\n    var x = x + i * 10\n  >@x@\nF()").joined(),
             std::string("1|11|31"));
    CHECK_EQ(run("func F(a)\n  ?a\n    var v = 1\n  >@v@\nF(true)\nF(false)").joined(), std::string("1|v"));
    CHECK_EQ(run("func F()\n  for i = 1..2\n    var i = 9\n    >@i@\n  >@i@\nF()").joined(), std::string("1|2|9"));
    // ToString runs in the middle of an expression, and may change variables.
    CHECK_EQ(run("var x = 1\nfunc ToString()\n  x = 2\n  return me\n>@this@ @x@").joined(), std::string("me 2"));
    CHECK_EQ(run("var l = []\nvar was = l\nfunc ToString()\n  l = []\n  return me\n"
                 "l.Add(\"\" + this)\n>@l.Count()@ @was.Count()@").joined(), std::string("0 1"));
    // The function is looked for before its arguments run.
    const Result r = run("func B()\n  >b\nfunc F()\n  Nope(B())\n  var Nope = 1\nF()");
    CHECK_EQ(r.joined(), std::string(""));
    CHECK(error_contains(r, "unknown function 'Nope'"));
    // Copies of a text do not change with it.
    CHECK_EQ(run("func F()\n  var s = \"x\"\n  var t = s\n  s = s + \"y\"\n  s = s + s\n  return s + t\n>@F()@").joined(),
             std::string("xyxyx"));
    // Names made by a later piece of code of the same script.
    CHECK_EQ(run("func F()\n  return late\n>@F()@\nvar late = 3\n>@F()@", 2).joined(), std::string("late|3|3|3"));
}

void loops() {
    CHECK_EQ(run("var s = 0\nfor i = 1..5\n  s = s + i\n>@s@").joined(), std::string("15"));
    CHECK_EQ(run("var g = \"\"\nfor k = 5..-2\n  g = g + k\n>@g@").joined(), std::string("543210-1-2"));
    CHECK_EQ(run("var n = \"\"\nfor i = 1..5\n  ?i = 3\n    continue\n  n = n + i\n>@n@").joined(), std::string("1245"));
    CHECK_EQ(run("var n = \"\"\nfor i = 1..5\n  ?i = 3\n    break\n  n = n + i\n>@n@").joined(), std::string("12"));
    // Moving the loop variable out of range ends the loop (manual example).
    CHECK_EQ(run("var n = \"\"\nfor i = 1..5\n  ?i = 3\n    i = -1\n  n = n + i\n>@n@").joined(), std::string("12-1"));
    CHECK_EQ(run("var n = \"\"\nfor v : [1, 2, 3]\n  n = n + v\n>@n@").joined(), std::string("123"));
    CHECK_EQ(run("var c = 0\nfor x = 1..3\n  for y = x .. 3\n    c++\n>@c@").joined(), std::string("6"));
    CHECK_EQ(run("func Find(a, v)\n  for i = 0 .. a.Count() - 1\n    ?a[i] = v\n      return i\n  return -1\n"
                 ">@Find([5, 6, 7], 7)@").joined(),
             std::string("2"));
    CHECK(error_contains(run("for v : 3\n  >x"), "needs an array"));
}

void arrays() {
    CHECK_EQ(run("var a = [10, 3]\na.Add(5)\na.Insert(1, \"x\")\n>@a@ @a.Count()@ @a[1]@").joined(),
             std::string("[10, x, 3, 5] 4 x"));
    CHECK_EQ(run("var a = [1, 2, 3]\nvar r = a.RemoveAt(1)\na.Emplace(0, 9)\n>@a@ @r@ @a.IndexOf(3)@ @a.IndexOf(7)@").joined(),
             std::string("[9, 3] 2 1 -1"));
    CHECK_EQ(run("var a = [\"Cherry\", 2, \"Apple\", 1]\na.Sort()\n>@a@").joined(), std::string("[1, 2, Apple, Cherry]"));
    CHECK_EQ(run("var a = []\nfor i = 0..100\n  a.Add((i * 37) % 101)\na.Sort()\nvar bad = 0\nfor i = 0..100\n  ?a[i] ! i\n    bad++\n"
                 ">@bad@ @a.Count()@").joined(), std::string("0 101"));
    // What has no order between itself keeps its place, after the rest.
    CHECK_EQ(run("var a = [[3], [1], 5, [2], [0], 4]\na.Sort()\n>@a@").joined(), std::string("[4, 5, [3], [1], [2], [0]]"));
    CHECK_EQ(run("var a = []\na.Sort()\n>@a.Count()@").joined(), std::string("0"));
    CHECK_EQ(run("var a = [[1, 2], [3, 4]]\na[1][0] = 7\n>@a[1][0]@ @a.Contains(5)@").joined(), std::string("7 false"));
    CHECK_EQ(run("var a = [1]\nvar b = a\nb.Add(2)\na.Clear()\n>@b.Count()@").joined(), std::string("0"));
    // Contains uses exact equality, not '=' contains (SPEC 5.5).
    CHECK_EQ(show("[\"apple\"].Contains(\"app\")"), std::string("false"));
    CHECK(error_contains(run(">@[1][3]@"), "out of range"));
    CHECK(error_contains(run("var a = []\na.Nope()"), "no function 'Nope'"));
}

void types_and_text() {
    CHECK_EQ(show("Type(1)"), std::string("int"));
    CHECK_EQ(show("Type(1.5)"), std::string("float"));
    CHECK_EQ(show("Type(\"s\")"), std::string("string"));
    CHECK_EQ(show("Type(true)"), std::string("bool"));
    CHECK_EQ(show("Type(null)"), std::string("null"));
    CHECK_EQ(show("Type([])"), std::string("array"));
    CHECK_EQ(run("var a = 0\n?Type(a) = int\n  >integer").joined(), std::string("integer"));
    // Prints and commands go to the host after interpolation.
    CHECK_EQ(run("var w = \"vigor sword\"\nequipR @w@\n>`0,1,#red,hi @w@!").joined(),
             std::string("<equipR|vigor sword>|`0,1,#red,hi vigor sword!"));
    CHECK_EQ(run("var x = 2\n>`@x@,3,@").joined(), std::string("`2,3,@"));
}

void errors_abort_one_frame() {
    // SPEC 11: a runtime error stops the frame; the next frame runs.
    Result r = run("var n = 0\nn++\n?n = 2\n  Boom()\n>@n@", 3);
    CHECK_EQ(r.joined(), std::string("1|3"));
    CHECK_EQ(r.errors.size(), std::size_t(1));
}

void imports() {
    TempDir dir;
    dir.write("Components/Vector.ss",
              "var x = 0\nvar y = 0\nfunc Init(_x, _y)\n  x = _x\n  y = _y\n"
              "func Subtract(o)\n  x = x - o.x\n  y = y - o.y\n"
              "func ToString()\n  return \"(\" + x + \", \" + y + \")\"\n");
    dir.write("Counter.txt", "var c = 0\nc++\n");
    dir.write("PrintUtil.stone", "func Shout(m)\n  >@string.ToUpper(m)@!\n");
    dir.write("A.ss", "import B\n");
    dir.write("B.ss", "import A\n");
    dir.write("Bad.ss", "?a < b < c\n");
    std::string main = (dir.path / "main.ss").string();

    Result r = run("var from = new Components/Vector\nvar to = new Components/Vector\n"
                   "from.Init(5, 4)\nto.Init(8, 2)\nto.Subtract(from)\n>@to@ @to.x@ @Type(to)@",
                   1, main);
    CHECK_EQ(r.joined(), std::string("(3, -2) 3 object"));
    CHECK(r.errors.empty());

    // import returns one shared instance; its body runs on every import.
    r = run("import Counter\nvar a = import Counter\n>@a.c@", 2, main);
    CHECK_EQ(r.joined(), std::string("2|3"));

    r = run("var p = import PrintUtil\np.Shout(hey)", 1, main);
    CHECK_EQ(r.joined(), std::string("HEY!"));

    CHECK(error_contains(run("import A", 1, main), "circular import"));
    CHECK(error_contains(run("import Missing", 1, main), "not found"));
    CHECK(error_contains(run("import Bad", 1, main), "syntax error in 'Bad'"));
}

void error_file_names() {
    // A script outside the working directory is named relative to its own
    // folder, not with a long "../../" or absolute path.
    TempDir dir;
    std::string main = dir.write("sub/game.ss", "Boom()\n");
    TestHost host;
    Interpreter in(host, Interpreter::Options{});
    register_stdlib(in);
    Diagnostics d(main);
    auto inst = in.load_main(main, "Boom()\n", d);
    auto error_file = [&] {
        try {
            in.run_frame(*inst);
        } catch (const RuntimeError& e) {
            return e.file;
        }
        return std::string("(no error)");
    };
    CHECK_EQ(error_file(), std::string("game.ss"));
    // Android apps run with "/" as the working directory.
    const fs::path saved = fs::current_path();
    fs::current_path("/");
    std::string at_root = error_file();
    fs::current_path(saved);
    CHECK_EQ(at_root, std::string("game.ss"));
}

void storage() {
    TempDir dir;
    std::string store = (dir.path / "store").string();
    std::string main = (dir.path / "game.ss").string();
    Result r = run("storage.Set(\"best\", 120)\nstorage.Set(\"name\", \"Ana\tB\")\nstorage.Incr(\"runs\")\n"
                   "storage.Incr(\"runs\", 5)\n>@storage.Get(\"best\")@ @storage.Get(\"none\", 7)@ @storage.Has(\"name\")@ "
                   "@storage.Get(\"runs\")@ @storage.Keys()@",
                   1, main, store);
    CHECK_EQ(r.joined(), std::string("120 7 true 6 [best, name, runs]"));
    // A new interpreter reads the saved values back.
    r = run("storage.Delete(\"best\")\n>@storage.Get(\"name\")@ @storage.Has(\"best\")@ @storage.Get(\"runs\")@", 1, main, store);
    CHECK_EQ(r.joined(), std::string("Ana\tB false 6"));
    CHECK(error_contains(run("storage.Set(\"a\", [1])", 1, main, store), "storage can only hold"));
}

// With a base folder, save files are named by the path inside it, so the
// folder can move or be renamed and the scripts still find their values.
void storage_base() {
    TempDir dir;
    const fs::path project = dir.path / "Ação 2", store = dir.path / "saves";
    fs::create_directories(project / "sub");
    std::ofstream(project / "sub" / "m.ss") << "storage.Set(\"n\", 2)\nfunc N()\n  return storage.Get(\"n\")\n";
    const std::string src = "var m = import sub/m\nstorage.Incr(\"n\")\n>@storage.Get(\"n\")@ @m.N()@";
    Result r = run(src, 1, (project / "main.ss").string(), store.string(), project.string());
    CHECK_EQ(r.joined(), std::string("1 2"));
    CHECK(fs::exists(store / "main.ss.txt"));
    CHECK(fs::exists(store / "sub_m.ss.txt"));

    const fs::path renamed = dir.path / "Outro";
    fs::rename(project, renamed);
    r = run(src, 1, (renamed / "main.ss").string(), store.string(), renamed.string());
    CHECK_EQ(r.joined(), std::string("2 2"));

    // The same folder by another name (Android has /data/data and /data/user/0).
    std::error_code ec;
    fs::create_directory_symlink(renamed, dir.path / "atalho", ec);
    if (!ec) {
        r = run(src, 1, (dir.path / "atalho" / "main.ss").string(), store.string(), renamed.string());
        CHECK_EQ(r.joined(), std::string("3 2"));
    }

    // Outside the base (also a sibling whose name starts the same), and with
    // no base, the name is the full path as before.
    auto names = [&](const fs::path& script, const std::string& base) {
        TempDir out;
        run("storage.Set(\"n\", 1)", 1, script.string(), out.path.string(), base);
        std::string list;
        for (const auto& e : fs::directory_iterator(out.path)) list += e.path().filename().string() + ";";
        return list;
    };
    const fs::path other = dir.path / "Outro2" / "main.ss";
    CHECK_EQ(names(other, renamed.string()), names(other, ""));
    CHECK(names(other, "").find("Outro2_main.ss.txt") != std::string::npos);
    CHECK_EQ(names("bundle:/main.ss", renamed.string()), std::string("bundle__main.ss.txt;"));
}

void stdlib() {
    CHECK_EQ(show("math.Abs(-2)"), std::string("2"));
    CHECK_EQ(show("math.Abs(-2.5)"), std::string("2.5"));
    CHECK_EQ(show("math.Clamp(15, 0, 10)"), std::string("10"));
    CHECK_EQ(show("math.Floor(2.7)"), std::string("2"));
    CHECK_EQ(show("math.CeilToInt(4.1)"), std::string("5"));
    CHECK_EQ(show("math.RoundToInt(2.5)"), std::string("2"));
    CHECK_EQ(show("math.RoundToInt(3.5)"), std::string("4"));
    CHECK_EQ(show("math.Sign(-10)"), std::string("-1"));
    CHECK_EQ(show("math.Max(3, 10)"), std::string("10"));
    CHECK_EQ(show("math.Lerp(10, 20, 0.5)"), std::string("15"));
    CHECK_EQ(show("math.Log(5, 2)"), std::string("2.321928"));
    CHECK_EQ(show("math.Atan(2)"), std::string("1.107149"));
    CHECK_EQ(show("math.Pow(3, 2)"), std::string("9"));
    CHECK_EQ(show("string.Size(\"ação\")"), std::string("4"));
    CHECK_EQ(show("string.Sub(\"Hello World!\", 6, 3)"), std::string("Wor"));
    CHECK_EQ(show("string.Sub(\"Hello World!\", 6)"), std::string("World!"));
    CHECK_EQ(show("string.IndexOf(\"Hello World!\", llo)"), std::string("2"));
    CHECK_EQ(show("string.IndexOf(\"Hello World!\", llo, 4)"), std::string("-1"));
    CHECK_EQ(show("string.Split(\"Hello World !\")"), std::string("[Hello, World, !]"));
    CHECK_EQ(show("string.Split(\"Hello World !\", \" \", \"l\")"), std::string("[He, , o, Wor, d, !]"));
    CHECK_EQ(show("string.Split(\"Hello World !\", \"l\", \"r\", true)"), std::string("[He, o Wo, d !]"));
    CHECK_EQ(show("string.Join(\";\", [\"Hello\", \"World\", \"!\"], 1)"), std::string("World;!"));
    CHECK_EQ(show("string.Join(\";\", [\"Hello\", \"World\", \"!\"], 0, 2)"), std::string("Hello;World"));
    CHECK_EQ(show("string.Break(\"The brown fox jumps over the lazy dog\", 14)"),
             std::string("[The brown fox, jumps over the, lazy dog]"));
    CHECK_EQ(show("string.Format(\"{0} has {1}!\", Ana, 3)"), std::string("Ana has 3!"));
    CHECK_EQ(show("string.Capitalize(\"foo\")"), std::string("Foo"));
    CHECK_EQ(show("string.ToUpper(\"Foo\")"), std::string("FOO"));
    CHECK_EQ(show("string.Equals(\"a\", \"A\")"), std::string("false"));
    CHECK_EQ(show("int.Parse(\"999\") + 1"), std::string("1000"));
    CHECK(error_contains(run(">@int.Parse(\"9x\")@"), "not an integer"));
    CHECK_EQ(show("color.FromRGB(255, 0, 128)"), std::string("#ff0080"));
    CHECK_EQ(show("color.ToRGB(\"#red\")"), std::string("[255, 0, 0]"));
    CHECK_EQ(show("color.Lerp(\"#000000\", \"#ffffff\", 0.5)"), std::string("#808080"));
    CHECK(error_contains(run(">@string.Sub(\"abc\", 9)@"), "outside the text"));
    CHECK(error_contains(run(">@string.Sub(\"abc\", 1, 2147483647)@"), "past the end"));
    CHECK(error_contains(run(">@math.Sqrt()@"), "expects 1 argument"));
}

} // namespace

int main() {
    frames_and_variables();
    arithmetic();
    comparisons();
    functions();
    evaluation_order();
    loops();
    arrays();
    types_and_text();
    errors_abort_one_frame();
    imports();
    error_file_names();
    storage();
    storage_base();
    stdlib();
    return finish("interpreter");
}
