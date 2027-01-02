// Runs the instructions of bytecode.hpp.
#include <algorithm>
#include <cmath>

#include "stone/interpreter.hpp"

namespace stone {

namespace {

std::int32_t wrap(std::int64_t v) { return static_cast<std::int32_t>(static_cast<std::uint32_t>(v)); }

// SPEC 5.2: rounds down.
std::int64_t divide(std::int64_t l, std::int64_t r) {
    const std::int64_t q = l / r;
    return l % r != 0 && ((l < 0) != (r < 0)) ? q - 1 : q;
}
std::int64_t modulo(std::int64_t l, std::int64_t r) {
    const std::int64_t m = l % r;
    return m != 0 && ((m < 0) != (r < 0)) ? m + r : m;
}
double modulo(double l, double r) { return l - r * std::floor(l / r); }

BinaryOp binary_of(Op op) {
    return static_cast<BinaryOp>(static_cast<int>(op) - static_cast<int>(Op::Add) + static_cast<int>(BinaryOp::Add));
}
static_assert(static_cast<int>(Op::Ge) - static_cast<int>(Op::Add) ==
              static_cast<int>(BinaryOp::Ge) - static_cast<int>(BinaryOp::Add));
static_assert(static_cast<int>(Op::JumpGe) - static_cast<int>(Op::JumpEq) ==
              static_cast<int>(Op::Ge) - static_cast<int>(Op::Eq));

} // namespace

struct Interpreter::FrameGuard {
    Interpreter& in;
    FrameGuard(Interpreter& i, ScriptInstance& instance) : in(i) { in.frames_.push_back({&instance}); }
    ~FrameGuard() { in.frames_.pop_back(); }
    FrameGuard(const FrameGuard&) = delete;
    FrameGuard& operator=(const FrameGuard&) = delete;
};

// The arguments of a native, in a vector that is used again.
struct Interpreter::Arguments {
    Interpreter& in;
    std::vector<Value> list;
    Arguments(Interpreter& i, Value* from, int count) : in(i) {
        if (!in.spare_args_.empty()) {
            list = std::move(in.spare_args_.back());
            in.spare_args_.pop_back();
        }
        for (int k = 0; k < count; ++k) list.push_back(std::move(from[k]));
    }
    ~Arguments() {
        list.clear();
        in.spare_args_.push_back(std::move(list));
    }
    Arguments(const Arguments&) = delete;
    Arguments& operator=(const Arguments&) = delete;
};

// The registers of one call, all null again when it ends.
struct Interpreter::Window {
    Registers& all;
    std::size_t block, used;
    int count;
    Value* regs;
    Window(Registers& r, int n) : all(r), block(r.block), used(r.used), count(n) {
        constexpr std::size_t kBlock = 4096;
        const auto size = static_cast<std::size_t>(n);
        while (all.block < all.blocks.size() && all.used + size > all.blocks[all.block].size()) {
            ++all.block;
            all.used = 0;
        }
        if (all.block == all.blocks.size()) all.blocks.emplace_back(std::max(kBlock, size));
        regs = all.blocks[all.block].data() + all.used;
        all.used += size;
    }
    ~Window() {
        for (int i = 0; i < count; ++i) regs[i] = Value();
        all.block = block;
        all.used = used;
    }
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
};

// ------------------------------------------------------------- entry points

void Interpreter::run_frame(ScriptInstance& instance) {
    const FrameGuard guard(*this, instance);
    Value result;
    // By index: a script may add others to its module.
    for (std::size_t i = 0; i < instance.module->scripts.size(); ++i) {
        const Script& s = *instance.module->scripts[i];
        if (!s.code) s.code = compile(*instance.module, s);
        if (!run(instance, *s.code, nullptr, 0, result)) break;
    }
}

Value Interpreter::run_chunk(ScriptInstance& instance, std::unique_ptr<Script> chunk) {
    const Script& s = *chunk;
    instance.module->add_script(std::move(chunk));
    if (s.body.size() == 1 && s.body[0]->kind == StmtKind::ExprStmt) {
        return eval_in(instance, *static_cast<const ExprStmt&>(*s.body[0]).expr);
    }
    const FrameGuard guard(*this, instance);
    if (!s.code) s.code = compile(*instance.module, s);
    Value result;
    run(instance, *s.code, nullptr, 0, result);
    return Value::null();
}

Value Interpreter::eval_in(ScriptInstance& instance, const Expr& expr) {
    const FrameGuard guard(*this, instance);
    const auto code = compile(*instance.module, expr);
    Value result;
    run(instance, *code, nullptr, 0, result);
    return result;
}

Value Interpreter::call_function(ScriptInstance& instance, const FuncDecl& decl, std::vector<Value>& args,
                                 SourceLoc loc) {
    std::vector<Value> own = args;
    return call_script(instance, decl, own.data(), static_cast<int>(own.size()), loc);
}

Value Interpreter::call_script(ScriptInstance& instance, const FuncDecl& decl, Value* args, int count, SourceLoc loc) {
    if (call_depth_ >= kMaxCallDepth) {
        fail(loc, "stack limit of " + std::to_string(kMaxCallDepth) + " calls exceeded in '" + decl.name + "'");
    }
    if (count > static_cast<int>(decl.params.size())) {
        fail(loc, "'" + decl.name + "' takes " + std::to_string(decl.params.size()) + " argument(s), got " +
                      std::to_string(count));
    }
    if (!decl.code) decl.code = compile(*instance.module, decl);
    struct Depth {
        int& d;
        explicit Depth(int& x) : d(x) { ++d; }
        ~Depth() { --d; }
    } depth(call_depth_);
    const FrameGuard guard(*this, instance);
    Value result;
    run(instance, *decl.code, args, count, result);
    return result;
}

// ------------------------------------------------------------------- names

bool Interpreter::resolve(ScriptInstance& instance, int sym, Value& out) {
    if (const Value* v = instance.vars.at(sym)) {
        out = *v;
        return true;
    }
    Module::Symbol& s = instance.module->symbols[static_cast<std::size_t>(sym)];
    if (s.function) {
        auto self = std::static_pointer_cast<ScriptInstance>(instance.shared_from_this());
        out = Value::object(std::make_shared<ScriptFunction>(self, s.function));
        return true;
    }
    if (s.version != globals_version_) {
        const std::string key = to_lower_ascii(s.name);
        const auto getter = dynamic_globals_.find(key);
        const auto global = globals_.find(key);
        s.getter = getter == dynamic_globals_.end() ? nullptr : &getter->second;
        s.global = global == globals_.end() ? nullptr : &global->second;
        s.version = globals_version_;
    }
    if (s.getter) {
        out = (*s.getter)();
    } else if (s.global) {
        out = *s.global;
    } else {
        return false;
    }
    return true;
}

Value Interpreter::lookup(ScriptInstance& instance, int sym) {
    Value v;
    if (!resolve(instance, sym, v)) {  // SPEC 2.7: an unknown word is its own text
        v = Value::string(instance.module->symbols[static_cast<std::size_t>(sym)].name);
    }
    return v;
}

void Interpreter::assign(ScriptInstance& instance, int sym, Value value, SourceLoc loc) {
    if (Value* v = instance.vars.at(sym)) {
        *v = std::move(value);
        return;
    }
    const std::string name = instance.module->symbols[static_cast<std::size_t>(sym)].name;
    Value g;
    if (find_global(name, g)) fail(loc, "'" + name + "' is read-only");
    fail(loc, "'" + name + "' is not declared; declare it with 'var " + name + "' first");
}

// `time` and `key` are live objects. What a script keeps is their value now:
// after `start = time`, `time - start` has to grow. Objects that are more
// than their value, such as `loc`, stay as they are.
void Interpreter::settle(Value& v) {
    if (!v.is_object()) return;
    const HostObject* host = v.as_object()->as_host();
    if (!host || !host->primitive_fn) return;
    Value now = host->primitive_fn();
    const bool only_value = host->getters.empty() && host->methods.empty();
    if (now.is_int() || only_value) v = std::move(now);
}

// -------------------------------------------------------------- operations

void Interpreter::operate(Value& out, Op op, const Value& x, const Value& y, const Binary* from, SourceLoc loc) {
    try {
        switch (op) {
            case Op::Eq: out = Value::boolean(equals(x, y, loc)); return;
            case Op::Ne: out = Value::boolean(!equals(x, y, loc)); return;
            case Op::Lt: out = Value::boolean(compare(x, y, loc) < 0); return;
            case Op::Gt: out = Value::boolean(compare(x, y, loc) > 0); return;
            case Op::Le: out = Value::boolean(compare(x, y, loc) <= 0); return;
            case Op::Ge: out = Value::boolean(compare(x, y, loc) >= 0); return;
            default: out = arith(binary_of(op), x, y, loc); return;
        }
    } catch (const RuntimeError& err) {
        // A name that resolved to nothing became its own text (SPEC 2.7).
        // When that breaks math or ordering, say which name was unknown.
        for (const Expr* side : {from->lhs.get(), from->rhs.get()}) {
            const Value& v = side == from->lhs.get() ? x : y;
            if (side->kind == ExprKind::Ident && v.is_string() &&
                v.as_string() == static_cast<const Ident*>(side)->name) {
                throw RuntimeError(err.loc, err.file, std::string(err.what()) + " ('" + v.as_string() +
                                   "' is not defined here; game state such as hp or foe only exists inside Stone Story)");
            }
        }
        throw;
    }
}

void Interpreter::index(Value& out, const Value& object, const Value& index, SourceLoc loc) {
    const ArrayObject* arr = object.is_object() ? object.as_object()->as_array() : nullptr;
    if (!arr) fail(loc, "only arrays can be indexed, got " + type_of(object));
    const Value idx = primitive_of(index);
    if (!idx.is_int()) fail(loc, "array index must be an integer, got " + type_of(idx));
    if (idx.as_int() < 0 || static_cast<std::size_t>(idx.as_int()) >= arr->items.size()) {
        fail(loc, "array index " + std::to_string(idx.as_int()) + " is out of range (size " +
                      std::to_string(arr->items.size()) + ")");
    }
    out = Value(arr->items[static_cast<std::size_t>(idx.as_int())]);
}

void Interpreter::set_index(const Value& object, const Value& index, const Value& value, SourceLoc loc) {
    ArrayObject* arr = object.is_object() ? object.as_object()->as_array() : nullptr;
    if (!arr) fail(loc, "only arrays can be indexed, got " + type_of(object));
    const Value idx = primitive_of(index);
    if (!idx.is_int()) fail(loc, "array index must be an integer");
    if (idx.as_int() < 0 || static_cast<std::size_t>(idx.as_int()) >= arr->items.size()) {
        fail(loc, "array index " + std::to_string(idx.as_int()) + " is out of range (size " +
                      std::to_string(arr->items.size()) + ")");
    }
    arr->items[static_cast<std::size_t>(idx.as_int())] = value;
}

Value Interpreter::increment(const Value& v, int delta, SourceLoc loc) {
    const Value cur = primitive_of(v);
    if (cur.is_int()) return Value::integer(wrap(static_cast<std::int64_t>(cur.as_int()) + delta));
    if (cur.is_float()) return Value::number(cur.as_float() + delta);
    fail(loc, std::string(delta > 0 ? "'++'" : "'--'") + " needs a number, got " + type_of(cur));
}

std::string Interpreter::render(const std::vector<TextPart>& parts, const Code& code, const Value* regs) {
    std::string out = std::move(text_);
    out.clear();
    for (const TextPart& p : parts) {
        if (p.literal) {
            out += *p.literal;
            continue;
        }
        const Value& v = p.operand >= 0 ? regs[p.operand] : code.consts.data()[~p.operand];
        if (v.is_string()) {
            out += v.as_string();
        } else {
            out += to_text(v);
        }
    }
    return out;
}

Value Interpreter::run_site(ScriptInstance& instance, const Code& code, Site& site, Value* regs, SourceLoc loc) {
    Value held;  // a variable, which the call may replace
    const Value* object = nullptr;
    if (!site.by_name) {
        object = site.object >= 0 ? &regs[site.object] : &code.consts.data()[~site.object];
    } else {
        const Module::Symbol& s = instance.module->symbols[static_cast<std::size_t>(site.sym)];
        // The global objects, such as `math`, are never replaced.
        if (s.global && !s.getter && !s.function && s.version == globals_version_ && !instance.vars.at(site.sym)) {
            object = s.global;
        } else {
            held = lookup(instance, site.sym);
            object = &held;
        }
    }
    Value* const args = regs + site.first;
    if (object->is_object()) {
        Object& target = *object->as_object();
        HostObject* host = target.as_host();
        if (host && host->id == site.host) {
            Arguments list(*this, args, site.count);
            return (*site.fn)(*this, list.list, loc);
        }
        if (ArrayObject* arr = target.as_array()) {  // the two that run the most
            if (site.count == 1 && site.method == "Add") {
                arr->items.push_back(std::move(args[0]));
                return Value::null();
            }
            if (site.count == 0 && site.method == "Count") {
                return Value::integer(static_cast<std::int32_t>(arr->items.size()));
            }
        }
        Value out;
        {
            Arguments list(*this, args, site.count);
            if (target.call_method(*this, site.method, list.list, out, loc)) {
                if (host) {
                    if (const auto it = host->methods.find(to_lower_ascii(site.method)); it != host->methods.end()) {
                        site.fn = &it->second;
                        site.host = host->id;
                    }
                }
                return out;
            }
            Value member;
            if (target.get_member(*this, site.method, member, loc)) return call_value(member, list.list, loc);
        }
        fail(loc, "a value of type " + type_of(*object) + " has no function '" + site.method + "'");
    }
    if (object->is_string()) {
        fail(loc, "cannot call '" + site.method + "' on the text \"" + object->as_string() + "\" (is '" +
                      object->as_string() + "' defined?)");
    }
    fail(loc, "cannot call '" + site.method + "' on a value of type " + type_of(*object));
}

// ---------------------------------------------------------------- the loop

bool Interpreter::run(ScriptInstance& instance, const Code& code, Value* args, int count, Value& result) {
    const Window window(registers_, code.registers);
    Value* const regs = window.regs;
    for (int i = 0; i < count; ++i) regs[i] = std::move(args[i]);
    for (int i = code.params; i < code.locals; ++i) regs[i] = Value::unset();

    const Value* const consts = code.consts.data();
    const Ins* const start = code.ins.data();
    const Ins* pc = start;
    const auto operand = [regs, consts](std::int32_t i) -> const Value& { return i >= 0 ? regs[i] : consts[~i]; };
    // They take the instruction, not `pc`, which then stays in a register.
    const auto loc = [&code, start](const Ins& i) { return code.locs[static_cast<std::size_t>(&i - start)]; };
    const auto source = [&code, start](const Ins& i) { return code.operations.at(static_cast<std::size_t>(&i - start)); };
    const auto kept = [&](std::int32_t i, bool look) {
        Value v = operand(i);
        if (look) settle(v);
        return v;
    };
    const auto name = [&](std::int32_t i) -> const std::string& { return code.names[static_cast<std::size_t>(i)]; };

    for (;;) {
        const Ins& i = *pc++;
        switch (i.op) {
            case Op::Move:
                regs[i.a] = operand(i.x);
                if (i.z) settle(regs[i.a]);
                break;
            case Op::Get:
                if (const Value* v = instance.vars.at(i.x)) {
                    regs[i.a] = *v;
                } else {
                    regs[i.a] = lookup(instance, i.x);
                }
                if (i.z) settle(regs[i.a]);
                break;
            case Op::GetLocal:
                if (!regs[i.y].is_unset()) {
                    regs[i.a] = regs[i.y];
                } else if (i.z != kFunction) {
                    regs[i.a] = lookup(instance, i.x);
                } else if (!resolve(instance, i.x, regs[i.a])) {
                    fail(loc(i), "unknown function '" + instance.module->symbols[static_cast<std::size_t>(i.x)].name + "'");
                }
                if (i.z == 1) settle(regs[i.a]);
                break;
            case Op::Set:
                if (Value* v = instance.vars.at(i.x); v && !(i.a && operand(i.y).is_object())) {
                    *v = operand(i.y);
                } else {
                    assign(instance, i.x, kept(i.y, i.a), loc(i));
                }
                break;
            case Op::SetLocal:
                if (!regs[i.z].is_unset()) {
                    regs[i.z] = operand(i.y);
                    if (i.a) settle(regs[i.z]);
                } else {
                    assign(instance, i.x, kept(i.y, i.a), loc(i));
                }
                break;
            case Op::Declare: {
                instance.vars.set(i.x, kept(i.y, i.a));
                const auto number = static_cast<std::size_t>(i.z);
                if (number >= instance.declared.size()) {
                    instance.declared.resize(static_cast<std::size_t>(instance.module->declarations));
                }
                instance.declared[number] = true;
                break;
            }
            case Op::SkipVar:
                if (const auto n = static_cast<std::size_t>(i.x); n < instance.declared.size() && instance.declared[n]) {
                    pc = start + i.y;
                }
                break;
            case Op::Inc:
                if (const Value& v = operand(i.x); v.is_int()) {
                    regs[i.a].set_int(wrap(static_cast<std::int64_t>(v.as_int()) + i.y));
                } else {
                    regs[i.a] = increment(v, i.y, loc(i));
                }
                break;
            case Op::IncName:
                if (Value* v = instance.vars.at(i.x); v && v->is_int()) {
                    v->set_int(wrap(static_cast<std::int64_t>(v->as_int()) + i.y));
                } else {
                    assign(instance, i.x, increment(lookup(instance, i.x), i.y, loc(i)), loc(i));
                }
                break;

#define STONE_ARITHMETIC(OP, INT, FLOAT, INT_CAN, FLOAT_CAN)                     \
    case Op::OP: {                                                               \
        const Value& x = operand(i.x);                                           \
        const Value& y = operand(i.y);                                           \
        if (x.is_int() && y.is_int()) {                                          \
            const std::int64_t l = x.as_int(), r = y.as_int();                   \
            if (INT_CAN) {                                                       \
                regs[i.a].set_int(wrap(INT));                                    \
                break;                                                           \
            }                                                                    \
        } else if (x.is_number() && y.is_number()) {                             \
            const double l = x.as_double(), r = y.as_double();                   \
            if (FLOAT_CAN) {                                                     \
                regs[i.a].set_float(FLOAT);                                      \
                break;                                                           \
            }                                                                    \
        }                                                                        \
        operate(regs[i.a], i.op, x, y, source(i), loc(i));                         \
        break;                                                                   \
    }
            STONE_ARITHMETIC(Sub, l - r, l - r, true, true)
            STONE_ARITHMETIC(Mul, l * r, l * r, true, true)
            STONE_ARITHMETIC(Div, divide(l, r), l / r, r != 0, r != 0)
            STONE_ARITHMETIC(Mod, modulo(l, r), modulo(l, r), r != 0, r != 0)
#undef STONE_ARITHMETIC
            case Op::Add: {
                const Value& x = operand(i.x);
                const Value& y = operand(i.y);
                if (x.is_int() && y.is_int()) {
                    regs[i.a].set_int(wrap(static_cast<std::int64_t>(x.as_int()) + y.as_int()));
                } else if (x.is_number() && y.is_number()) {
                    regs[i.a].set_float(x.as_double() + y.as_double());
                } else if (std::string* text = i.z || i.a == i.x ? regs[i.x].own_string() : nullptr; text && !y.is_object()) {
                    // Nobody else has this text: add to it instead of copying it.
                    if (y.is_string()) {
                        *text += y.as_string();
                    } else {
                        *text += to_text(y);
                    }
                    if (i.a != i.x) regs[i.a] = std::move(regs[i.x]);
                } else {
                    operate(regs[i.a], i.op, x, y, source(i), loc(i));
                }
                break;
            }

#define STONE_COMPARISON(OP, SIGN)                                               \
    case Op::OP: {                                                               \
        const Value& x = operand(i.x);                                           \
        const Value& y = operand(i.y);                                           \
        if (x.is_int() && y.is_int()) {                                          \
            regs[i.a].set_bool(x.as_int() SIGN y.as_int());                      \
        } else if (x.is_number() && y.is_number()) {                             \
            regs[i.a].set_bool(x.as_double() SIGN y.as_double());                \
        } else {                                                                 \
            operate(regs[i.a], i.op, x, y, source(i), loc(i));                     \
        }                                                                        \
        break;                                                                   \
    }                                                                            \
    case Op::Jump##OP: {                                                         \
        const Value& x = operand(i.x);                                           \
        const Value& y = operand(i.y);                                           \
        bool is = false;                                                         \
        if (x.is_int() && y.is_int()) {                                          \
            is = x.as_int() SIGN y.as_int();                                     \
        } else if (x.is_number() && y.is_number()) {                             \
            is = x.as_double() SIGN y.as_double();                               \
        } else {                                                                 \
            Value v;                                                             \
            operate(v, Op::OP, x, y, source(i), loc(i));                           \
            is = v.as_bool();                                                    \
        }                                                                        \
        if (is == (i.a != 0)) pc = start + i.z;                                  \
        break;                                                                   \
    }
            STONE_COMPARISON(Eq, ==)
            STONE_COMPARISON(Ne, !=)
            STONE_COMPARISON(Lt, <)
            STONE_COMPARISON(Gt, >)
            STONE_COMPARISON(Le, <=)
            STONE_COMPARISON(Ge, >=)
#undef STONE_COMPARISON

            case Op::JumpIf: {
                const Value& v = operand(i.x);
                if ((v.is_bool() ? v.as_bool() : truthy(v)) == (i.a != 0)) pc = start + i.z;
                break;
            }
            case Op::Jump:
                pc = start + i.z;
                break;
            case Op::Not:
                regs[i.a] = Value::boolean(!truthy(operand(i.x)));
                break;
            case Op::Bool:
                regs[i.a] = Value::boolean(truthy(operand(i.x)));
                break;
            case Op::Neg: {
                const Value v = primitive_of(operand(i.x));
                if (v.is_int()) {
                    regs[i.a].set_int(wrap(-static_cast<std::int64_t>(v.as_int())));
                } else if (v.is_float()) {
                    regs[i.a].set_float(-v.as_float());
                } else {
                    fail(loc(i), "cannot negate a value of type " + type_of(operand(i.x)));
                }
                break;
            }
            case Op::Array:
                regs[i.a] = Value::object(std::make_shared<ArrayObject>());
                break;
            case Op::Append:
                regs[i.x].as_object()->as_array()->items.push_back(kept(i.y, i.a));
                break;
            case Op::This:
                regs[i.a] = Value::object(instance.shared_from_this());
                break;
            case Op::Member: {
                const Value& object = operand(i.x);
                Value out;
                if (!object.is_object() || !object.as_object()->get_member(*this, name(i.y), out, loc(i))) {
                    if (object.is_string()) {
                        fail(loc(i), "cannot read '" + name(i.y) + "' from the text \"" + object.as_string() + "\" (is '" +
                                        object.as_string() + "' defined?)");
                    }
                    fail(loc(i), "a value of type " + type_of(object) + " has no member '" + name(i.y) + "'");
                }
                regs[i.a] = std::move(out);
                break;
            }
            case Op::SetMember: {
                const Value value = kept(i.z, i.a);
                const Value& object = operand(i.x);
                if (!object.is_object() || !object.as_object()->set_member(*this, name(i.y), value, loc(i))) {
                    fail(loc(i), "cannot assign to '" + name(i.y) + "' on a value of type " + type_of(object));
                }
                break;
            }
            case Op::SetThis: {
                Value value = kept(i.y, i.a);
                Value* v = instance.vars.at(i.x);
                if (!v) {
                    fail(loc(i), "script variable '" + instance.module->symbols[static_cast<std::size_t>(i.x)].name +
                                    "' is not declared");
                }
                *v = std::move(value);
                break;
            }
            case Op::NeedArray: {
                const Value* object = i.a == 0 ? &operand(i.x) : instance.vars.at(i.x);
                if (!object || !object->is_object() || !object->as_object()->as_array()) {
                    fail(loc(i), "only arrays can be indexed, got " + type_of(object ? *object : lookup(instance, i.x)));
                }
                break;
            }
            case Op::Index:
            case Op::IndexName: {
                const Value* object = i.op == Op::Index ? &operand(i.x) : instance.vars.at(i.x);
                const Value& at = operand(i.y);
                if (object && object->is_object() && at.is_int()) {
                    const ArrayObject* arr = object->as_object()->as_array();
                    if (const auto n = static_cast<std::uint32_t>(at.as_int()); arr && n < arr->items.size()) {
                        regs[i.a] = arr->items[n];
                        break;
                    }
                }
                if (object) {
                    index(regs[i.a], *object, at, loc(i));
                } else {
                    index(regs[i.a], lookup(instance, i.x), at, loc(i));
                }
                break;
            }
            case Op::SetIndex:
            case Op::SetIndexName: {
                const Value* object = i.op == Op::SetIndex ? &operand(i.x) : instance.vars.at(i.x);
                const Value& at = operand(i.y);
                // Only an object may have to settle.
                if (object && !(i.a && operand(i.z).is_object()) && object->is_object() && at.is_int()) {
                    ArrayObject* arr = object->as_object()->as_array();
                    if (const auto n = static_cast<std::uint32_t>(at.as_int()); arr && n < arr->items.size()) {
                        arr->items[n] = operand(i.z);
                        break;
                    }
                }
                set_index(object ? *object : lookup(instance, i.x), at, kept(i.z, i.a), loc(i));
                break;
            }
            case Op::Function:
                if (!resolve(instance, i.x, regs[i.a])) {
                    fail(loc(i), "unknown function '" + instance.module->symbols[static_cast<std::size_t>(i.x)].name + "'");
                }
                break;
            case Op::CallName: {
                if (const Value* v = instance.vars.at(i.x)) {
                    const Value callee = *v;  // the call may replace the variable
                    Arguments list(*this, regs + i.y, i.z);
                    regs[i.a] = call_value(callee, list.list, loc(i));
                    break;
                }
                const FuncDecl& f = *instance.module->symbols[static_cast<std::size_t>(i.x)].function;
                regs[i.a] = call_script(instance, f, regs + i.y, i.z, loc(i));
                break;
            }
            case Op::Call: {
                const Site& site = code.sites[static_cast<std::size_t>(i.x)];
                Arguments list(*this, regs + site.first, site.count);
                regs[i.a] = call_value(operand(site.object), list.list, loc(i));
                break;
            }
            case Op::CallMethod:
                regs[i.a] = run_site(instance, code, code.sites[static_cast<std::size_t>(i.x)], regs, loc(i));
                break;
            case Op::New:
                regs[i.a] = Value::object(new_instance(name(i.x), loc(i)));
                break;
            case Op::Import:
                regs[i.a] = Value::object(import_module(name(i.x), loc(i)));
                break;
            case Op::Range: {
                const Value from = primitive_of(operand(i.x));
                const Value to = primitive_of(operand(i.y));
                if (!from.is_number() || !to.is_number()) fail(loc(i), "loop bounds must be numbers");
                const double first = std::floor(from.as_double());
                regs[i.a].set_int(wrap(static_cast<std::int64_t>(first)));
                regs[i.a + 1].set_float(first);
                regs[i.a + 2].set_float(std::floor(to.as_double()));
                break;
            }
            case Op::RangeNext: {
                // SPEC 8.1: the body may move the loop variable, even out of range.
                Value& v = regs[i.a];
                const double first = regs[i.a + 1].as_float(), last = regs[i.a + 2].as_float();
                double now = 0;
                if (v.is_int()) {
                    now = v.as_int();
                } else {
                    const Value cur = primitive_of(v);
                    if (!cur.is_number()) fail(loc(i), "loop variable '" + name(i.y) + "' must stay a number");
                    now = std::floor(cur.as_double());
                }
                now += first <= last ? 1 : -1;
                if (first <= last ? (now >= first && now <= last) : (now <= first && now >= last)) {
                    v.set_int(wrap(static_cast<std::int64_t>(now)));
                    pc = start + i.z;
                }
                break;
            }
            case Op::Each: {
                const Value& array = operand(i.x);
                if (!array.is_object() || !array.as_object()->as_array()) {
                    fail(loc(i), "'for " + name(i.y) + " :' needs an array, got " + type_of(array));
                }
                regs[i.a + 1] = array;
                regs[i.a + 2].set_int(0);
                break;
            }
            case Op::EachNext: {
                const auto& items = regs[i.a + 1].as_object()->as_array()->items;
                const std::int32_t at = regs[i.a + 2].as_int();
                if (static_cast<std::size_t>(at) < items.size()) {
                    regs[i.a] = items[static_cast<std::size_t>(at)];
                    regs[i.a + 2].set_int(at + 1);
                } else {
                    pc = start + i.z;
                }
                break;
            }
            case Op::Text: {
                const Value& v = operand(i.x);
                regs[i.a] = v.is_object() ? Value::string(to_text(v)) : Value(v);
                break;
            }
            case Op::Print: {
                std::string text = render(code.texts[static_cast<std::size_t>(i.x)], code, regs);
                host_.print(*this, text, loc(i));
                text_ = std::move(text);
                break;
            }
            case Op::Command: {
                const std::string text = render(code.texts[static_cast<std::size_t>(i.x)], code, regs);
                host_.command(*this, name(i.y), text, loc(i));
                break;
            }
            case Op::Return:
                result = kept(i.x, i.a);
                return false;
            case Op::End:
                return true;
        }
    }
}

} // namespace stone
