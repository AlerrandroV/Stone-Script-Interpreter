// Lua inside StoneScript (SPEC 14.1): values both ways, modules, the
// `stone` global, errors and packaged games.
#include <fstream>
#include <map>

#include "check.hpp"
#include "stone/interpreter.hpp"
#include "stone/lua_bridge.hpp"
#include "stone/natives.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

struct TestHost : Host {
    std::vector<std::string> out;
    void print(Interpreter&, const std::string& text, SourceLoc) override { out.push_back(text); }
    void command(Interpreter&, const std::string&, const std::string&, SourceLoc) override {}
};

struct Result {
    std::string out;                  // prints joined with |
    std::vector<std::string> errors;  // one per failed frame
};

Result run(const std::string& src, int frames = 1, const std::string& path = "t.ss",
           std::shared_ptr<const std::map<std::string, std::string>> files = nullptr) {
    TestHost host;
    Interpreter::Options opts;
    opts.seed = 1;
    opts.files = files;
    Interpreter in(host, opts);
    register_stdlib(in);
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
    for (const auto& o : host.out) r.out += (r.out.empty() ? "" : "|") + o;
    return r;
}

std::string out(const std::string& src) {
    Result r = run(src);
    if (!r.errors.empty()) return "ERRO: " + r.errors.front();
    return r.out;
}

void write(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

} // namespace

int main() {
    {  // values from Lua
        CHECK_EQ(out(">@lua.Eval(\"1 + 2\")@"), std::string("3"));
        CHECK_EQ(out(">@lua.Eval(\"7 / 2\")@"), std::string("3.5"));
        CHECK_EQ(out(">@lua.Eval(\"'oi' .. 'la'\")@"), std::string("oila"));
        CHECK_EQ(out(">@lua.Eval(\"1 < 2\")@"), std::string("true"));
        CHECK_EQ(out(">@lua.Eval(\"nil\") = null@"), std::string("true"));
        CHECK_EQ(out(">@lua.Eval(\"{1, {2, 3}, 'x'}\")@"), std::string("[1, [2, 3], x]"));
        CHECK_EQ(out(">@Type(lua.Eval(\"{a = 1}\"))@ @lua.Eval(\"{a = 1}\").a@"), std::string("object 1"));
        CHECK_EQ(out(">@lua.Eval(\"2^10\")@"), std::string("1024"));
        CHECK_EQ(out(">@lua.Eval(\"math.maxinteger\") > 0@"), std::string("true"));  // too big for int: a number
        CHECK_EQ(out(">@lua.version@"), std::string("Lua 5.4.7"));
        CHECK_EQ(out(">@lua.Eval(\"stone.math.Dot({1, 2}, {3, 4})\")@"), std::string("11"));
        CHECK_EQ(out(">@lua.Eval(\"stone.math.Normalize({3, 4})[1]\")@"), std::string("0.6"));
        CHECK_EQ(out(">@lua.Eval(\"#stone.math.Normalize({3, 4})\")@"), std::string("2"));
        CHECK_EQ(out(">@lua.Eval(\"math.type(stone.math.Dot({1, 2}, {3, 4}))\")@"), std::string("integer"));
        CHECK_EQ(out(">@lua.Eval(\"stone.math.MatMul({{1, 2}, {3, 4}}, {5, 6})\")@"), std::string("[17, 39]"));
        // A list with nothing left, and an object, which is not a list.
        CHECK_EQ(out(">@lua.Eval(\"stone.math.Sum({})\")@"), std::string("0"));
        CHECK_EQ(out(">@lua.Eval(\"select(2, pcall(stone.math.Mean, {})):match('empty')\")@"), std::string("empty"));
        CHECK_EQ(out(">@lua.Eval(\"select(2, pcall(stone.math.Sum, {x = 1})):match('object')\")@"), std::string("object"));
        CHECK_EQ(out(">@lua.Eval(\"select(2, pcall(stone.math.Sum, setmetatable({}, {}))):match('object')\")@"), std::string("object"));
    }
    {  // values to Lua, globals, calls
        CHECK_EQ(out("lua.Set(\"t\", [10, [20, 30], \"x\", true])\n>@lua.Eval(\"#t .. t[2][2] .. t[3] .. tostring(t[4])\")@"),
                 std::string("430xtrue"));
        CHECK_EQ(out("lua.Run(\"function dobro(n) return n * 2 end\")\n>@lua.Call(\"dobro\", 21)@"), std::string("42"));
        CHECK_EQ(out(">@lua.Call(\"string.rep\", \"ab\", 3)@"), std::string("ababab"));
        CHECK_EQ(out("var f = lua.Eval(\"function(a, b) return a .. b end\")\n>@f(\"x\", 1)@ @Type(f)@"),
                 std::string("x1 function"));
        CHECK_EQ(out(">@lua.Run(\"local x = 6 return x * 7\")@"), std::string("42"));
        CHECK_EQ(out(">@lua.Run(\"x = 1\") = null@ @lua.Get(\"x\")@"), std::string("true 1"));
        CHECK_EQ(out(">@lua.Console(\"1 + 1\")@ @lua.Console(\"y = 5\") = null@ @lua.Get(\"y\")@"),
                 std::string("2 true 5"));
    }
    {  // the stone global: the calling script
        const char* src =
            "var pontos = 10\n"
            "func Triplo(n)\n"
            "  return n * 3\n"
            "lua.Run(\"stone.pontos = stone.pontos + 5\")\n"
            ">@pontos@ @lua.Eval(\"stone.Triplo(4)\")@ @lua.Eval(\"stone.math.Sqrt(81)\")@\n"
            "lua.Run(\"print('do', 'lua') stone.print('stone', 1)\")\n"
            ">@lua.Eval(\"stone.eval('pontos * 2')\")@\n"
            "lua.Run(\"stone.run('var nova = 3')\")\n"
            ">@nova@\n";
        CHECK_EQ(out(src), std::string("15 12 9|do\tlua|stone 1|30|3"));
        // The Lua state lasts across frames.
        Result r = run("lua.Run(\"n = (n or 0) + 1\")\n>@lua.Get(\"n\")@", 3);
        CHECK_EQ(r.out, std::string("1|2|3"));
    }
    {  // errors
        Result r = run("lua.Run(\"error('quebrou')\")");
        CHECK(!r.errors.empty() && r.errors[0].find("quebrou") != std::string::npos);
        r = run("lua.Run(\"x = = 1\")");
        CHECK(!r.errors.empty() && r.errors[0].find("lua:") != std::string::npos);
        r = run("lua.Run(\"stone.math.Sqrt('x')\")");
        CHECK(!r.errors.empty() && r.errors[0].find("math.Sqrt") != std::string::npos);
        r = run("lua.Run(\"os.exit(1)\")");
        CHECK(!r.errors.empty() && r.errors[0].find("exit") != std::string::npos);
        r = run("lua.Import(\"nao_existe\")");
        CHECK(!r.errors.empty() && r.errors[0].find("nao_existe") != std::string::npos);
        r = run("lua.Call(\"nada\")");
        CHECK(!r.errors.empty() && r.errors[0].find("nada") != std::string::npos);
        // After an error the state keeps working.
        r = run("lua.Run(\"ok = 1\")\nlua.Run(\"error('x')\")", 1);
        CHECK_EQ(r.errors.size(), std::size_t(1));
    }

    const fs::path dir = make_temp_dir("mindstone-lua");
    {  // modules from disk: the main folder, packages/, require, methods
        write(dir / "util.lua",
              "local M = {}\n"
              "function M.soma(a, b) return a + b end\n"
              "local P = {} P.__index = P\n"
              "function M.ponto(x, y) return setmetatable({x = x, y = y}, P) end\n"
              "function P:total() return self.x + self.y end\n"
              "return M\n");
        write(dir / "packages/vetor/init.lua", "local u = require('util')\nreturn { soma = u.soma }\n");
        write(dir / "packages/vetor/extra.lua", "return { nome = 'extra' }\n");
        const std::string src =
            "var u = lua.Import(\"util\")\n"
            "var v = lua.Import(\"vetor\")\n"
            "var p = u.ponto(2, 5)\n"
            ">@u.soma(1, 2)@ @v.soma(3, 4)@ @p.total()@ @p.x@ @lua.Import(\"vetor.extra\").nome@\n";
        Result r = run(src, 1, (dir / "jogo.ss").string());
        CHECK(r.errors.empty());
        if (!r.errors.empty()) std::cerr << r.errors[0] << "\n";
        CHECK_EQ(r.out, std::string("3 7 7 2 extra"));
    }
    {  // a packaged game: the same modules from the bundle's files
        auto files = std::make_shared<std::map<std::string, std::string>>();
        (*files)["main.ss"] = "var v = lua.Import(\"vetor\")\n>@v.soma(3, 4)@";
        (*files)["util.lua"] = "return { soma = function(a, b) return a + b end }";
        (*files)["packages/vetor/init.lua"] = "return require('util')";
        Result r = run(files->at("main.ss"), 1, std::string(Interpreter::kBundlePrefix) + "main.ss", files);
        CHECK(r.errors.empty());
        if (!r.errors.empty()) std::cerr << r.errors[0] << "\n";
        CHECK_EQ(r.out, std::string("7"));
    }
    {  // what mindstone build follows
        auto names = lua_imports("var a = lua.Import(\"um\")\nvar b = lua.Import( 'dois.tres' )\nxlua.Import(\"nao\")",
                                 false);
        CHECK_EQ(names.size(), std::size_t(2));
        if (names.size() == 2) {
            CHECK_EQ(names[0], std::string("um"));
            CHECK_EQ(names[1], std::string("dois.tres"));
        }
        names = lua_imports("local a = require('x')\nlocal b = require \"y.z\"\nfoo.require('n')", true);
        CHECK_EQ(names.size(), std::size_t(2));
        auto c = lua_module_candidates("a.b");
        CHECK_EQ(c.at(0), std::string("a/b.lua"));
        CHECK_EQ(c.at(1), std::string("a/b/init.lua"));
    }
    {  // syntax check for editors
        CHECK_EQ(lua_syntax_errors("local x = 1\nreturn x"), std::string(""));
        std::string e = lua_syntax_errors("local x = 1\nif x then\n");
        CHECK(e.rfind("4\t0\t", 0) == 0 || e.rfind("3\t0\t", 0) == 0);
        CHECK(e.find("end") != std::string::npos);
    }
    {  // Lua values outliving the interpreter are harmless
        std::shared_ptr<Object> kept;
        {
            TestHost host;
            Interpreter in(host, {});
            register_stdlib(in);
            Diagnostics d("t.ss");
            auto inst = in.load_main("t.ss", "var t = lua.Eval(\"{a = 1}\")", d);
            in.run_frame(*inst);
            kept = inst->vars.find("t")->as_object();
        }
        TestHost host;
        Interpreter in(host, {});
        CHECK(kept->to_text(in) == "[lua table]");
    }

    std::error_code ec;
    fs::remove_all(dir, ec);
    if (g_failures) std::cerr << g_failures << " failure(s)\n";
    return g_failures ? 1 : 0;
}
