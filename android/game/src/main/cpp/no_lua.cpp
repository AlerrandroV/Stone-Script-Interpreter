// Takes the place of src/lua_bridge.cpp in the engine of games that never
// say `lua`, so the linker leaves Lua out.
#include "stone/lua_bridge.hpp"

namespace stone {

void register_lua(Interpreter&) {}

bool is_empty_lua_table(const Value&) { return false; }

} // namespace stone
