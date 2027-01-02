#include "stone/lua_bridge.hpp"

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>

#include "stone/interpreter.hpp"
#include "stone/natives.hpp"
#include "stone/parser.hpp"
#include "stone/source.hpp"

// Lua is compiled as C++ (see third_party/lua/README.md), so its headers are
// included without extern "C" and its errors are C++ exceptions.
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

namespace fs = std::filesystem;

namespace stone {

namespace {

using Args = std::vector<Value>;
using Clock = std::chrono::steady_clock;

constexpr const char* kObjectMeta = "mindstone.object";
constexpr int kMaxDepth = 64;                    // nested tables converted to arrays
constexpr std::chrono::seconds kTimeLimit{5};   // one call from StoneScript

struct LuaContext {
    lua_State* L = nullptr;
    Interpreter* in = nullptr;
    int depth = 0;  // calls from StoneScript into Lua in progress
    Clock::time_point started;
};
using CtxPtr = std::shared_ptr<LuaContext>;

// The macro goes through void*.
LuaContext*& context_slot(lua_State* L) {
    return *static_cast<LuaContext**>(lua_getextraspace(L));  // NOLINT(bugprone-casting-through-void)
}
LuaContext& context(lua_State* L) { return *context_slot(L); }

void push(lua_State* L, const CtxPtr& ctx, const Value& v);
Value to_value(lua_State* L, const CtxPtr& ctx, int idx, int depth = 0);

// Runs `body` inside lua_pcall, so a Lua error anywhere becomes a
// StoneScript error at `loc` instead of ending the program.
void run_protected(const CtxPtr& ctx, SourceLoc loc, const std::function<void(lua_State*)>& body) {
    lua_State* L = ctx->L;
    struct Call {
        const std::function<void(lua_State*)>* body;
        std::string error;
    } call{&body, ""};
    lua_pushcfunction(L, [](lua_State* L) -> int {
        auto* c = static_cast<Call*>(lua_touserdata(L, 1));
        lua_remove(L, 1);
        std::string message;
        try {
            (*c->body)(L);
            return 0;
        } catch (const RuntimeError& e) {
            message = e.what();
        } catch (const std::exception& e) {
            message = e.what();
        }
        lua_pushstring(L, message.c_str());
        return lua_error(L);
    });
    lua_pushlightuserdata(L, &call);
    const int top = lua_gettop(L) - 2;
    if (ctx->depth++ == 0) ctx->started = Clock::now();
    int status = lua_pcall(L, 1, 0, 0);
    --ctx->depth;
    if (status != LUA_OK) {
        std::string msg = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "erro sem mensagem";
        lua_settop(L, top);
        ctx->in->fail(loc, "lua: " + msg);
    }
    lua_settop(L, top);
}

// Calls the function below the `nargs` arguments on the stack; returns the
// first result.
Value call_on_stack(lua_State* L, const CtxPtr& ctx, int nargs) {
    lua_call(L, nargs, 1);
    Value v = to_value(L, ctx, -1);
    lua_pop(L, 1);
    return v;
}

// ------------------------------------------------------------ Lua values in StoneScript

// A Lua table or function seen from StoneScript.
struct LuaRef : Object {
    LuaRef(CtxPtr c, int r, bool fn) : ctx(std::move(c)), ref(r), function(fn) {}
    ~LuaRef() override {
        if (ctx->L) luaL_unref(ctx->L, LUA_REGISTRYINDEX, ref);
    }
    CtxPtr ctx;
    int ref;
    bool function;

    void push_self(lua_State* L) const { lua_rawgeti(L, LUA_REGISTRYINDEX, ref); }

    std::string type_name() const override { return function ? "function" : "object"; }
    bool is_callable() const override { return function; }

    Value call(Interpreter&, Args& args, SourceLoc loc) override {
        Value out;
        run_protected(ctx, loc, [&](lua_State* L) {
            push_self(L);
            for (const auto& a : args) push(L, ctx, a);
            out = call_on_stack(L, ctx, static_cast<int>(args.size()));
        });
        return out;
    }

    bool get_member(Interpreter&, const std::string& name, Value& out, SourceLoc loc) override {
        if (function || !ctx->L) return false;
        bool found = false;
        run_protected(ctx, loc, [&](lua_State* L) {
            push_self(L);
            lua_getfield(L, -1, name.c_str());
            found = !lua_isnil(L, -1);
            out = to_value(L, ctx, -1);
            lua_pop(L, 2);
        });
        return found;
    }

    bool set_member(Interpreter&, const std::string& name, const Value& value, SourceLoc loc) override {
        if (function || !ctx->L) return false;
        run_protected(ctx, loc, [&](lua_State* L) {
            push_self(L);
            push(L, ctx, value);
            lua_setfield(L, -2, name.c_str());
            lua_pop(L, 1);
        });
        return true;
    }

    bool members(Interpreter&, std::vector<std::pair<std::string, Value>>& out) override {
        if (function || !ctx->L) return false;
        run_protected(ctx, SourceLoc{}, [&](lua_State* L) {
            push_self(L);
            const int table = lua_gettop(L);
            lua_pushnil(L);
            while (lua_next(L, table)) {
                Value value = to_value(L, ctx, -1);
                out.emplace_back(luaL_tolstring(L, -2, nullptr), std::move(value));  // the key itself stays as it is
                lua_pop(L, 2);
            }
            lua_pop(L, 1);
        });
        return true;
    }

    // t.F(a) calls t.F(a). A function found through the metatable (a method
    // of a class) gets the table as its first argument, like t:F(a) in Lua.
    bool call_method(Interpreter& in, const std::string& name, Args& args, Value& out, SourceLoc loc) override {
        if (function || !ctx->L) return false;
        bool found = false;
        run_protected(ctx, loc, [&](lua_State* L) {
            push_self(L);
            lua_pushstring(L, name.c_str());
            lua_rawget(L, -2);
            bool own = !lua_isnil(L, -1);
            if (!own) {
                lua_pop(L, 1);
                lua_getfield(L, -1, name.c_str());
            }
            if (lua_isnil(L, -1)) {
                lua_pop(L, 2);
                return;
            }
            found = true;
            int nargs = static_cast<int>(args.size());
            if (!own) {
                lua_pushvalue(L, -2);
                ++nargs;
            }
            for (const auto& a : args) push(L, ctx, a);
            out = call_on_stack(L, ctx, nargs);
            lua_pop(L, 1);
        });
        if (!found) in.fail(loc, "a tabela Lua não tem '" + name + "'");
        return true;
    }

    std::string to_text(Interpreter&) override {
        if (!ctx->L) return function ? "[lua function]" : "[lua table]";
        std::string text;
        try {
            run_protected(ctx, SourceLoc{}, [&](lua_State* L) {
                push_self(L);
                text = luaL_tolstring(L, -1, nullptr);
                lua_pop(L, 2);
            });
        } catch (const RuntimeError&) {
            text = function ? "[lua function]" : "[lua table]";
        }
        return text;
    }
};

// A table that is a plain list 1..n, without a metatable, becomes an array.
bool is_sequence(lua_State* L, int idx, lua_Integer& n) {
    idx = lua_absindex(L, idx);
    if (lua_getmetatable(L, idx)) {
        lua_pop(L, 1);
        return false;
    }
    n = static_cast<lua_Integer>(lua_rawlen(L, idx));
    if (n == 0) return false;
    lua_Integer count = 0;
    lua_pushnil(L);
    while (lua_next(L, idx)) {
        lua_pop(L, 1);
        if (++count > n) {
            lua_pop(L, 1);
            return false;
        }
    }
    return count == n;
}

struct ObjectBox {
    ObjectPtr obj;
};

Value to_value(lua_State* L, const CtxPtr& ctx, int idx, int depth) {
    idx = lua_absindex(L, idx);
    switch (lua_type(L, idx)) {
        case LUA_TNIL:
        case LUA_TNONE:
            return Value::null();
        case LUA_TBOOLEAN:
            return Value::boolean(lua_toboolean(L, idx) != 0);
        case LUA_TNUMBER:
            if (lua_isinteger(L, idx)) {
                lua_Integer i = lua_tointeger(L, idx);
                if (i >= std::numeric_limits<std::int32_t>::min() && i <= std::numeric_limits<std::int32_t>::max()) {
                    return Value::integer(static_cast<std::int32_t>(i));
                }
                return Value::number(static_cast<double>(i));
            }
            return Value::number(lua_tonumber(L, idx));
        case LUA_TSTRING: {
            std::size_t len = 0;
            const char* s = lua_tolstring(L, idx, &len);
            return Value::string(std::string(s, len));
        }
        case LUA_TTABLE: {
            lua_Integer n = 0;
            if (depth < kMaxDepth && is_sequence(L, idx, n)) {
                auto arr = std::make_shared<ArrayObject>();
                arr->items.reserve(static_cast<std::size_t>(n));
                for (lua_Integer i = 1; i <= n; ++i) {
                    lua_rawgeti(L, idx, i);
                    arr->items.push_back(to_value(L, ctx, -1, depth + 1));
                    lua_pop(L, 1);
                }
                return Value::object(arr);
            }
            lua_pushvalue(L, idx);
            return Value::object(std::make_shared<LuaRef>(ctx, luaL_ref(L, LUA_REGISTRYINDEX), false));
        }
        case LUA_TFUNCTION:
            lua_pushvalue(L, idx);
            return Value::object(std::make_shared<LuaRef>(ctx, luaL_ref(L, LUA_REGISTRYINDEX), true));
        case LUA_TUSERDATA:
            if (auto* box = static_cast<ObjectBox*>(luaL_testudata(L, idx, kObjectMeta))) return Value::object(box->obj);
            return Value::string(luaL_tolstring(L, idx, nullptr));
        default:
            return Value::string(luaL_tolstring(L, idx, nullptr));  // threads, light userdata
    }
}

// ------------------------------------------------------------ StoneScript values in Lua

void push_object(lua_State* L, ObjectPtr obj) {
    void* mem = lua_newuserdatauv(L, sizeof(ObjectBox), 0);
    new (mem) ObjectBox{std::move(obj)};
    luaL_setmetatable(L, kObjectMeta);
}

void push(lua_State* L, const CtxPtr& ctx, const Value& v) {
    if (v.is_null()) lua_pushnil(L);
    else if (v.is_bool()) lua_pushboolean(L, v.as_bool());
    else if (v.is_int()) lua_pushinteger(L, v.as_int());
    else if (v.is_float()) lua_pushnumber(L, v.as_float());
    else if (v.is_string()) lua_pushlstring(L, v.as_string().data(), v.as_string().size());
    else if (auto ref = std::dynamic_pointer_cast<LuaRef>(v.as_object()); ref && ref->ctx == ctx) ref->push_self(L);
    else if (auto arr = std::dynamic_pointer_cast<ArrayObject>(v.as_object())) {
        lua_createtable(L, static_cast<int>(arr->items.size()), 0);
        lua_Integer i = 1;
        for (const auto& item : arr->items) {
            push(L, ctx, item);
            lua_rawseti(L, -2, i++);
        }
    } else push_object(L, v.as_object());
}

// The calling script and the globals, as one object: stone.x, stone.F(1),
// stone.math.Sqrt(9), plus stone.print, stone.eval and stone.run.
struct StoneRoot : Object {
    std::string type_name() const override { return "stone"; }

    bool get_member(Interpreter& in, const std::string& name, Value& out, SourceLoc loc) override {
        if (ScriptInstance* inst = in.current_instance(); inst && inst->get_member(in, name, out, loc)) return true;
        return in.find_global(name, out);
    }

    bool set_member(Interpreter& in, const std::string& name, const Value& value, SourceLoc) override {
        ScriptInstance* inst = in.current_instance();
        if (!inst) return false;
        inst->vars.set(name, value);
        return true;
    }

    bool call_method(Interpreter& in, const std::string& name, Args& args, Value& out, SourceLoc loc) override {
        ScriptInstance* inst = in.current_instance();
        if (name == "print") {
            std::string text;
            for (std::size_t i = 0; i < args.size(); ++i) text += (i ? " " : "") + in.to_text(args[i]);
            in.host().print(in, text, loc);
            out = Value::null();
            return true;
        }
        if (name == "eval" || name == "run") {
            check_arity(in, args, 1, 1, name == "eval" ? "stone.eval" : "stone.run", loc);
            if (!inst) in.fail(loc, "stone." + name + " precisa de um script rodando");
            std::string code = arg_text(in, args[0]);
            Diagnostics diags("<lua>");
            if (name == "eval") {
                ExprPtr expr = parse_expression(code, diags);
                if (!expr) in.fail(loc, "stone.eval: expressão inválida: " + code);
                out = in.eval_in(*inst, *expr);
                keep.push_back(std::move(expr));  // values may point into the tree
            } else {
                auto script = std::make_unique<Script>(parse_source(code, diags));
                if (diags.has_errors()) in.fail(loc, "stone.run: o código tem erros de sintaxe");
                out = in.run_chunk(*inst, std::move(script));
            }
            return true;
        }
        Value f;
        if (get_member(in, name, f, loc)) {
            out = in.call_value(f, args, loc);
            return true;
        }
        return false;
    }

    std::vector<ExprPtr> keep;
};

// The `this` of a C function called from Lua: which script is running is
// the interpreter's business; errors become Lua errors.
template <typename F>
int guarded(lua_State* L, F&& body) {
    std::string message;
    try {
        return body();
    } catch (const RuntimeError& e) {
        message = e.what();
    } catch (const std::exception& e) {
        message = e.what();
    }
    lua_pushstring(L, message.c_str());
    return lua_error(L);
}

ObjectBox* check_box(lua_State* L, int idx) { return static_cast<ObjectBox*>(luaL_checkudata(L, idx, kObjectMeta)); }

std::shared_ptr<LuaContext> shared_context(lua_State* L);

Args collect_args(lua_State* L, int first, const CtxPtr& ctx) {
    Args args;
    for (int i = first; i <= lua_gettop(L); ++i) args.push_back(to_value(L, ctx, i));
    return args;
}

// A method of a StoneScript object, as a Lua function: upvalue 1 is the
// object, upvalue 2 the name. obj:M(x) and obj.M(x) both work.
int call_method_closure(lua_State* L) {
    return guarded(L, [&] {
        ObjectBox* box = check_box(L, lua_upvalueindex(1));
        std::string name = lua_tostring(L, lua_upvalueindex(2));
        auto ctx = shared_context(L);
        int first = 1;
        if (lua_gettop(L) >= 1) {
            auto* self = static_cast<ObjectBox*>(luaL_testudata(L, 1, kObjectMeta));
            if (self && self->obj == box->obj) first = 2;
        }
        Args args = collect_args(L, first, ctx);
        Value out;
        Interpreter& in = *ctx->in;
        if (!box->obj->call_method(in, name, args, out, SourceLoc{})) {
            in.fail(SourceLoc{}, "'" + name + "' não existe em " + in.to_text(Value::object(box->obj)));
        }
        push(L, ctx, out);
        return 1;
    });
}

int object_index(lua_State* L) {
    return guarded(L, [&] {
        ObjectBox* box = check_box(L, 1);
        if (lua_type(L, 2) != LUA_TSTRING) {
            // Arrays: t[1] is the first item, as in Lua.
            if (auto arr = std::dynamic_pointer_cast<ArrayObject>(box->obj); arr && lua_isinteger(L, 2)) {
                lua_Integer i = lua_tointeger(L, 2);
                if (i >= 1 && i <= static_cast<lua_Integer>(arr->items.size())) {
                    push(L, shared_context(L), arr->items[static_cast<std::size_t>(i - 1)]);
                    return 1;
                }
            }
            lua_pushnil(L);
            return 1;
        }
        std::string name = lua_tostring(L, 2);
        auto ctx = shared_context(L);
        Value v;
        // A function of the host is called by name: its value would take the
        // object of obj:M(x) as an argument.
        const bool method = std::dynamic_pointer_cast<HostObject>(box->obj) != nullptr;
        if (box->obj->get_member(*ctx->in, name, v, SourceLoc{}) &&
            !(method && v.is_object() && std::dynamic_pointer_cast<NativeFunction>(v.as_object()))) {
            push(L, ctx, v);
        } else if (!box->obj->data_methods(name)) {
            lua_pushnil(L);
        } else {
            lua_pushvalue(L, 1);
            lua_pushvalue(L, 2);
            lua_pushcclosure(L, call_method_closure, 2);
        }
        return 1;
    });
}

int object_newindex(lua_State* L) {
    return guarded(L, [&] {
        ObjectBox* box = check_box(L, 1);
        std::string name = luaL_checkstring(L, 2);
        auto ctx = shared_context(L);
        if (!box->obj->set_member(*ctx->in, name, to_value(L, ctx, 3), SourceLoc{})) {
            ctx->in->fail(SourceLoc{}, "não é possível mudar '" + name + "'");
        }
        return 0;
    });
}

int object_call(lua_State* L) {
    return guarded(L, [&] {
        ObjectBox* box = check_box(L, 1);
        auto ctx = shared_context(L);
        Args args = collect_args(L, 2, ctx);
        push(L, ctx, ctx->in->call_value(Value::object(box->obj), args, SourceLoc{}));
        return 1;
    });
}

int object_tostring(lua_State* L) {
    return guarded(L, [&] {
        ObjectBox* box = check_box(L, 1);
        std::string text = shared_context(L)->in->to_text(Value::object(box->obj));
        lua_pushlstring(L, text.data(), text.size());
        return 1;
    });
}

int object_len(lua_State* L) {
    ObjectBox* box = check_box(L, 1);
    auto arr = std::dynamic_pointer_cast<ArrayObject>(box->obj);
    lua_pushinteger(L, arr ? static_cast<lua_Integer>(arr->items.size()) : 0);
    return 1;
}

int object_gc(lua_State* L) {
    check_box(L, 1)->~ObjectBox();
    return 0;
}

// print(...) draws like `>` (and writes to the console in the console).
int lua_print(lua_State* L) {
    return guarded(L, [&] {
        std::string text;
        for (int i = 1; i <= lua_gettop(L); ++i) {
            std::size_t len = 0;
            const char* s = luaL_tolstring(L, i, &len);
            if (i > 1) text += '\t';
            text.append(s, len);
            lua_pop(L, 1);
        }
        Interpreter& in = *context(L).in;
        in.host().print(in, text, SourceLoc{});
        return 0;
    });
}

std::string read_text(const fs::path& p, bool& ok) {
    std::ifstream in(p, std::ios::binary);
    ok = static_cast<bool>(in);
    return ok ? std::string(std::istreambuf_iterator<char>(in), {}) : std::string();
}

// package.searchers[2]: modules from the same folders as import (and from
// a packaged game's files).
int mindstone_searcher(lua_State* L) {
    return guarded(L, [&] {
        std::string name = luaL_checkstring(L, 1);
        Interpreter& in = *context(L).in;
        const auto files = in.options().files;
        for (const std::string& dir : in.search_dirs()) {
            for (const std::string& cand : lua_module_candidates(name)) {
                std::string text, label;
                bool ok = false;
                if (files) {
                    std::string key = (dir + cand).substr(std::string(Interpreter::kBundlePrefix).size());
                    auto it = files->find(key);
                    if (it == files->end()) continue;
                    text = it->second;
                    label = key;
                    ok = true;
                } else {
                    fs::path p = fs::path(dir) / cand;
                    std::error_code ec;
                    if (!fs::is_regular_file(p, ec)) continue;
                    text = read_text(p, ok);
                    label = cand;
                }
                if (!ok) continue;
                if (luaL_loadbuffer(L, text.data(), text.size(), ("@" + label).c_str()) != LUA_OK) {
                    return lua_error(L);
                }
                lua_pushstring(L, label.c_str());
                return 2;
            }
        }
        std::string msg = "\n\tnenhum " + name + ".lua nas pastas do mindstone";
        lua_pushstring(L, msg.c_str());
        return 1;
    });
}

void time_hook(lua_State* L, lua_Debug*) {
    LuaContext& ctx = context(L);
    if (ctx.depth > 0 && Clock::now() - ctx.started > kTimeLimit) {
        luaL_error(L, "o código Lua passou de %d segundos sem voltar (laço infinito?)", int(kTimeLimit.count()));
    }
}

class LuaBridge {
public:
    explicit LuaBridge(Interpreter& in) : ctx(std::make_shared<LuaContext>()) {
        ctx->in = &in;
        lua_State* L = luaL_newstate();
        if (!L) throw std::runtime_error("sem memória para o Lua");
        ctx->L = L;
        context_slot(L) = ctx.get();
        luaL_openlibs(L);

        luaL_newmetatable(L, kObjectMeta);
        const luaL_Reg meta[] = {{"__index", object_index},   {"__newindex", object_newindex},
                                 {"__call", object_call},     {"__tostring", object_tostring},
                                 {"__len", object_len},       {"__gc", object_gc},
                                 {nullptr, nullptr}};
        luaL_setfuncs(L, meta, 0);
        lua_pop(L, 1);

        // The bridge itself, for shared_context().
        lua_pushlightuserdata(L, this);
        lua_setfield(L, LUA_REGISTRYINDEX, "mindstone.bridge");

        lua_pushcfunction(L, lua_print);
        lua_setglobal(L, "print");
        push_object(L, std::make_shared<StoneRoot>());
        lua_setglobal(L, "stone");
        // os.exit would close the game (or the Android app) at once.
        lua_getglobal(L, "os");
        lua_pushnil(L);
        lua_setfield(L, -2, "exit");
        lua_pop(L, 1);
        // require() looks in the mindstone folders first.
        lua_getglobal(L, "package");
        lua_getfield(L, -1, "searchers");
        for (lua_Integer i = static_cast<lua_Integer>(lua_rawlen(L, -1)); i >= 2; --i) {
            lua_rawgeti(L, -1, i);
            lua_rawseti(L, -2, i + 1);
        }
        lua_pushcfunction(L, mindstone_searcher);
        lua_rawseti(L, -2, 2);
        lua_pop(L, 2);

        lua_sethook(L, time_hook, LUA_MASKCOUNT, 100000);
    }

    ~LuaBridge() {
        lua_State* L = ctx->L;
        ctx->L = nullptr;  // LuaRefs left behind must not touch the closed state
        if (L) lua_close(L);
    }

    CtxPtr ctx;
};

std::shared_ptr<LuaContext> shared_context(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "mindstone.bridge");
    auto* bridge = static_cast<LuaBridge*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return bridge->ctx;
}

CtxPtr bridge(Interpreter& in) {
    if (auto b = in.attachment("lua")) return std::static_pointer_cast<LuaBridge>(b)->ctx;
    auto b = std::make_shared<LuaBridge>(in);
    in.attach("lua", b);
    return b->ctx;
}

Value load_and_call(Interpreter& in, const std::string& code, const std::string& label, SourceLoc loc) {
    CtxPtr ctx = bridge(in);
    Value out;
    run_protected(ctx, loc, [&](lua_State* L) {
        if (luaL_loadbuffer(L, code.data(), code.size(), label.c_str()) != LUA_OK) lua_error(L);
        out = call_on_stack(L, ctx, 0);
    });
    return out;
}

} // namespace

bool is_empty_lua_table(const Value& value) {
    const auto* table = value.is_object() ? dynamic_cast<const LuaRef*>(value.as_object().get()) : nullptr;
    if (!table || table->function || !table->ctx->L) return false;
    lua_State* L = table->ctx->L;
    if (!lua_checkstack(L, 4)) return false;
    const int top = lua_gettop(L);
    table->push_self(L);
    bool empty = !lua_getmetatable(L, -1);
    if (empty) {
        lua_pushnil(L);
        empty = !lua_next(L, -2);
    }
    lua_settop(L, top);
    return empty;
}

std::vector<std::string> lua_module_candidates(const std::string& name) {
    std::string path = name;
    for (char& c : path) {
        if (c == '.') c = '/';
    }
    return {path + ".lua", path + "/init.lua", path + "/main.lua"};
}

std::vector<std::string> lua_imports(const std::string& text, bool is_lua) {
    std::vector<std::string> out;
    const std::string key = is_lua ? "require" : "lua.import";
    const std::string low = is_lua ? text : to_lower_ascii(text);  // StoneScript's names do not care about capitals
    std::size_t pos = 0;
    while ((pos = low.find(key, pos)) != std::string::npos) {
        const std::size_t start = pos;
        std::size_t i = pos + key.size();
        pos = i;
        if (start > 0) {
            unsigned char before = static_cast<unsigned char>(text[start - 1]);
            if (std::isalnum(before) || before == '_' || before == '.') continue;
        }
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
        if (i < text.size() && text[i] == '(') ++i;
        while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
        if (i >= text.size() || (text[i] != '"' && text[i] != '\'')) continue;
        char q = text[i++];
        std::size_t end = text.find(q, i);
        if (end == std::string::npos || end == i) continue;
        std::string name = text.substr(i, end - i);
        if (name.find_first_of("\n\\") == std::string::npos) out.push_back(name);
    }
    return out;
}

std::string lua_syntax_errors(const std::string& code) {
    lua_State* L = luaL_newstate();
    if (!L) return "0\t0\tsem memória para o Lua\n";
    std::string out;
    if (luaL_loadbuffer(L, code.data(), code.size(), "=script") != LUA_OK) {
        std::string msg = lua_tostring(L, -1);
        int line = 0;
        // "script:12: message"
        if (msg.rfind("script:", 0) == 0) {
            std::size_t colon = msg.find(':', 7);
            if (colon != std::string::npos) {
                line = std::atoi(msg.substr(7, colon - 7).c_str());
                msg = msg.substr(colon + 1);
                if (!msg.empty() && msg[0] == ' ') msg.erase(0, 1);
            }
        }
        out = std::to_string(line) + "\t0\t" + msg + "\n";
    }
    lua_close(L);
    return out;
}

void register_lua(Interpreter& in) {
    auto lua = std::make_shared<HostObject>("lua");
    lua->value("version", Value::string(LUA_RELEASE));
    lua->method("Run", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "lua.Run", loc);
        return load_and_call(in, arg_text(in, a[0]), "=lua.Run", loc);
    });
    lua->method("Eval", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "lua.Eval", loc);
        return load_and_call(in, "return " + arg_text(in, a[0]), "=lua.Eval", loc);
    });
    lua->method("Import", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "lua.Import", loc);
        CtxPtr ctx = bridge(in);
        std::string name = arg_text(in, a[0]);
        Value out;
        run_protected(ctx, loc, [&](lua_State* L) {
            lua_getglobal(L, "require");
            lua_pushstring(L, name.c_str());
            out = call_on_stack(L, ctx, 1);
        });
        return out;
    });
    lua->method("Call", [](Interpreter& in, Args& a, SourceLoc loc) {
        if (a.empty()) check_arity(in, a, 1, 1, "lua.Call", loc);
        CtxPtr ctx = bridge(in);
        std::string name = arg_text(in, a[0]);
        Value out;
        run_protected(ctx, loc, [&](lua_State* L) {
            // "a.b.c": a path through tables, from the globals.
            lua_pushglobaltable(L);
            std::size_t start = 0;
            while (true) {
                std::size_t dot = name.find('.', start);
                std::string part = name.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
                lua_getfield(L, -1, part.c_str());
                lua_remove(L, -2);
                if (dot == std::string::npos) break;
                if (!lua_istable(L, -1)) luaL_error(L, "'%s' não é uma tabela", part.c_str());
                start = dot + 1;
            }
            if (lua_isnil(L, -1)) luaL_error(L, "a função '%s' não existe", name.c_str());
            for (std::size_t i = 1; i < a.size(); ++i) push(L, ctx, a[i]);
            out = call_on_stack(L, ctx, static_cast<int>(a.size() - 1));
        });
        return out;
    });
    // For consoles: an expression shows its value, statements just run.
    lua->method("Console", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "lua.Console", loc);
        std::string code = arg_text(in, a[0]);
        CtxPtr ctx = bridge(in);
        bool expression = false;
        run_protected(ctx, loc, [&](lua_State* L) {
            std::string ret = "return " + code;
            expression = luaL_loadbuffer(L, ret.data(), ret.size(), "=lua") == LUA_OK;
            lua_pop(L, 1);
        });
        return load_and_call(in, expression ? "return " + code : code, "=lua", loc);
    });
    lua->method("Get", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "lua.Get", loc);
        CtxPtr ctx = bridge(in);
        std::string name = arg_text(in, a[0]);
        Value out;
        run_protected(ctx, loc, [&](lua_State* L) {
            lua_getglobal(L, name.c_str());
            out = to_value(L, ctx, -1);
            lua_pop(L, 1);
        });
        return out;
    });
    lua->method("Set", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "lua.Set", loc);
        CtxPtr ctx = bridge(in);
        std::string name = arg_text(in, a[0]);
        run_protected(ctx, loc, [&](lua_State* L) {
            push(L, ctx, a[1]);
            lua_setglobal(L, name.c_str());
        });
        return Value::null();
    });
    in.set_global("lua", Value::object(lua));
}

} // namespace stone
