#pragma once
#include <string>
#include <vector>

namespace stone {

class Interpreter;

// The `lua` global: Lua 5.4 inside StoneScript (SPEC 14.1). The Lua state is
// created on first use and lives as long as the interpreter. Lua code sees
// the calling script through the `stone` global.
void register_lua(Interpreter& in);

// The files a Lua module may be, in each folder searched: "a.b" or "a/b"
// gives a/b.lua, a/b/init.lua and a/b/main.lua.
std::vector<std::string> lua_module_candidates(const std::string& name);

// Lua modules a text loads with a literal name: lua.Import("x") in
// StoneScript, require("x") or require "x" in Lua. Used by mindstone build.
std::vector<std::string> lua_imports(const std::string& text, bool is_lua);

// Syntax errors of Lua code, for editors: "line\tcolumn\tmessage\n" (the
// column is 0: Lua reports only lines), or "" if it compiles.
std::string lua_syntax_errors(const std::string& code);

} // namespace stone
