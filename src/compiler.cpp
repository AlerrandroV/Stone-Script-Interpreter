// Turns the tree of a script into the instructions of bytecode.hpp.
#include <algorithm>
#include <limits>

#include "stone/bytecode.hpp"
#include "stone/interpreter.hpp"

namespace stone {

namespace {

// Whether its value, if it has one, can only be a number.
bool numeric(const Expr& e) {
    if (e.kind == ExprKind::Int || e.kind == ExprKind::Float) return true;
    if (e.kind == ExprKind::Unary) return static_cast<const Unary&>(e).op == UnaryOp::Neg;
    if (e.kind != ExprKind::Binary) return false;
    const auto& b = static_cast<const Binary&>(e);
    return (b.op >= BinaryOp::Sub && b.op <= BinaryOp::Mod) ||
           (b.op == BinaryOp::Add && numeric(*b.lhs) && numeric(*b.rhs));
}

// Whether evaluating it cannot run script code nor change any value. A text
// plus an object, or compared to one, calls the ToString of the object.
bool quiet(const Expr& e) {
    switch (e.kind) {
        case ExprKind::Unary:
            return quiet(*static_cast<const Unary&>(e).operand);
        case ExprKind::Binary: {
            const auto& b = static_cast<const Binary&>(e);
            const bool texts = b.op == BinaryOp::Add || b.op == BinaryOp::Eq || b.op == BinaryOp::Ne;
            return quiet(*b.lhs) && quiet(*b.rhs) && (!texts || numeric(*b.lhs) || numeric(*b.rhs));
        }
        case ExprKind::Member:
            return quiet(*static_cast<const Member&>(e).object);
        case ExprKind::Index:
            return quiet(*static_cast<const Index&>(e).object) && quiet(*static_cast<const Index&>(e).index);
        case ExprKind::Array: {
            const auto& items = static_cast<const ArrayLit&>(e).elements;
            return std::all_of(items.begin(), items.end(), [](const ExprPtr& i) { return quiet(*i); });
        }
        case ExprKind::Call:
        case ExprKind::New:
        case ExprKind::Import:
            return false;
        default:
            return true;
    }
}

bool quiet(const std::vector<ExprPtr>& list) {
    return std::all_of(list.begin(), list.end(), [](const ExprPtr& e) { return quiet(*e); });
}

Op op_of(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add: return Op::Add;
        case BinaryOp::Sub: return Op::Sub;
        case BinaryOp::Mul: return Op::Mul;
        case BinaryOp::Div: return Op::Div;
        case BinaryOp::Mod: return Op::Mod;
        case BinaryOp::Eq:  return Op::Eq;
        case BinaryOp::Ne:  return Op::Ne;
        case BinaryOp::Lt:  return Op::Lt;
        case BinaryOp::Gt:  return Op::Gt;
        case BinaryOp::Le:  return Op::Le;
        default:            return Op::Ge;
    }
}

Op jump_of(BinaryOp op) {
    switch (op) {
        case BinaryOp::Eq: return Op::JumpEq;
        case BinaryOp::Ne: return Op::JumpNe;
        case BinaryOp::Lt: return Op::JumpLt;
        case BinaryOp::Gt: return Op::JumpGt;
        case BinaryOp::Le: return Op::JumpLe;
        default:           return Op::JumpGe;
    }
}

bool is_comparison(const Expr& e) {
    return e.kind == ExprKind::Binary && static_cast<const Binary&>(e).op >= BinaryOp::Eq &&
           static_cast<const Binary&>(e).op <= BinaryOp::Ge;
}

// An object that is more than its value becomes the value when it is kept: the
// instruction has to look, but only at a name (Interpreter::settle).
int kept(const Expr& e) { return e.kind == ExprKind::Ident ? 1 : 0; }

class Compiler {
public:
    explicit Compiler(Module& m) : module_(m), code_(std::make_shared<Code>()) {}

    std::shared_ptr<const Code> script(const Script& s) {
        block(s.body);
        return finish(SourceLoc{});
    }

    std::shared_ptr<const Code> function(const FuncDecl& f) {
        in_function_ = true;
        for (const auto& p : f.params) {
            locals_.push_back({p, true});  // of two with one name, the last one counts
        }
        code_->params = static_cast<int>(f.params.size());
        declare(f.body);
        code_->locals = static_cast<int>(locals_.size());
        top_ = code_->registers = code_->locals;
        block(f.body);
        return finish(f.loc);
    }

    std::shared_ptr<const Code> expression(const Expr& e) {
        emit(Op::Return, e.loc, 0, value(e));
        return finish(e.loc);
    }

private:
    struct Local {
        std::string name;
        bool known;  // it has a value whenever the code being compiled runs
    };
    struct Loop {
        std::string var;
        int reg;
        std::vector<std::size_t> breaks, continues;
    };

    Module& module_;
    std::shared_ptr<Code> code_;
    bool in_function_ = false;
    std::vector<Local> locals_;
    std::vector<Loop> loops_;
    int top_ = 0;  // the first register not in use

    // Gives back the temporaries taken since it was made.
    struct Scratch {
        int& top;
        int was;
        explicit Scratch(int& t) : top(t), was(t) {}
        ~Scratch() { top = was; }
        Scratch(const Scratch&) = delete;
        Scratch& operator=(const Scratch&) = delete;
    };

    std::shared_ptr<const Code> finish(SourceLoc loc) {
        emit(Op::End, loc);
        if (code_->registers > std::numeric_limits<std::uint16_t>::max() - 8) {
            throw RuntimeError(loc, module_.path, "this code is too big: split it into functions");
        }
        return code_;
    }

    void declare(const Block& body) {
        const auto add = [this](const std::string& name) {
            if (local(name) < 0) locals_.push_back({name, false});
        };
        for (const auto& s : body) {
            switch (s->kind) {
                case StmtKind::Var:
                    add(static_cast<const VarDecl&>(*s).name);
                    break;
                case StmtKind::If: {
                    const auto& i = static_cast<const IfStmt&>(*s);
                    for (const auto& br : i.branches) declare(br.body);
                    declare(i.else_body);
                    break;
                }
                case StmtKind::ForRange:
                    declare(static_cast<const ForRange&>(*s).body);
                    break;
                case StmtKind::ForEach:
                    declare(static_cast<const ForEach&>(*s).body);
                    break;
                default:
                    break;
            }
        }
    }

    // The register of a variable of the function, or -1.
    int local(const std::string& name) const {
        for (std::size_t i = locals_.size(); i-- > 0;) {
            if (locals_[i].name == name) return static_cast<int>(i);
        }
        return -1;
    }

    // Where a name is, seen from the code being compiled.
    struct Place {
        int reg;     // -1: not in a register
        bool known;  // false: the register may have no value yet
    };
    Place place(const std::string& name) const {
        for (std::size_t i = loops_.size(); i-- > 0;) {
            if (loops_[i].var == name) return {loops_[i].reg, true};
        }
        const int i = local(name);
        return {i, i >= 0 && locals_[static_cast<std::size_t>(i)].known};
    }

    std::size_t emit(Op op, SourceLoc loc, int a = 0, int x = 0, int y = 0, int z = 0) {
        code_->ins.push_back({op, static_cast<std::uint16_t>(a), x, y, z});
        code_->locs.push_back(loc);
        return code_->ins.size() - 1;
    }

    int here() const { return static_cast<int>(code_->ins.size()); }

    // Jumps have their target in z, SkipVar in y.
    void land(std::size_t jump) { code_->ins[jump].z = here(); }
    void land(const std::vector<std::size_t>& jumps) {
        for (const std::size_t j : jumps) land(j);
    }

    int temporary() {
        code_->registers = std::max(code_->registers, top_ + 1);
        return top_++;
    }

    int constant(Value v) {
        code_->consts.push_back(std::move(v));
        return ~static_cast<int>(code_->consts.size() - 1);
    }

    int name(const std::string& n) {
        const auto it = std::find(code_->names.begin(), code_->names.end(), n);
        if (it != code_->names.end()) return static_cast<int>(it - code_->names.begin());
        code_->names.push_back(n);
        return static_cast<int>(code_->names.size() - 1);
    }

    // ------------------------------------------------------- expressions

    // The operand that holds the value: a constant, the variable itself, or a
    // new temporary.
    int value(const Expr& e) {
        switch (e.kind) {
            case ExprKind::Int:
                return constant(Value::integer(static_cast<const IntLit&>(e).value));
            case ExprKind::Float:
                return constant(Value::number(static_cast<const FloatLit&>(e).value));
            case ExprKind::String:
                return constant(Value::string(static_cast<const StringLit&>(e).value));
            case ExprKind::Bool:
                return constant(Value::boolean(static_cast<const BoolLit&>(e).value));
            case ExprKind::Null:
                return constant(Value::null());
            case ExprKind::Ident:
                if (const Place p = place(static_cast<const Ident&>(e).name); p.known) return p.reg;
                break;
            default:
                break;
        }
        const int t = temporary();
        into(t, e);
        return t;
    }

    // Puts the value in a register. With `settle`, as it is kept.
    void into(int dst, const Expr& e, bool settle = false) {
        const Scratch scratch(top_);
        switch (e.kind) {
            case ExprKind::Ident: {
                const std::string& n = static_cast<const Ident&>(e).name;
                const Place p = place(n);
                if (p.known) {
                    emit(Op::Move, e.loc, dst, p.reg, 0, settle);
                } else if (p.reg >= 0) {
                    emit(Op::GetLocal, e.loc, dst, module_.symbol(n), p.reg, settle);
                } else {
                    emit(Op::Get, e.loc, dst, module_.symbol(n), 0, settle);
                }
                return;
            }
            case ExprKind::This:
                emit(Op::This, e.loc, dst);
                return;
            case ExprKind::Array: {
                const int arr = fresh(dst);
                emit(Op::Array, e.loc, arr);
                for (const auto& item : static_cast<const ArrayLit&>(e).elements) {
                    const Scratch each(top_);
                    emit(Op::Append, item->loc, kept(*item), arr, value(*item));
                }
                if (arr != dst) emit(Op::Move, e.loc, dst, arr);
                return;
            }
            case ExprKind::Unary: {
                const auto& u = static_cast<const Unary&>(e);
                emit(u.op == UnaryOp::Not ? Op::Not : Op::Neg, e.loc, dst, value(*u.operand));
                return;
            }
            case ExprKind::Binary: {
                const auto& b = static_cast<const Binary&>(e);
                if (b.op == BinaryOp::And || b.op == BinaryOp::Or) {
                    const int out = fresh(dst);
                    emit(Op::Bool, e.loc, out, value(*b.lhs));
                    const std::size_t skip = emit(Op::JumpIf, e.loc, b.op == BinaryOp::Or, out);
                    emit(Op::Bool, e.loc, out, value(*b.rhs));
                    land(skip);
                    if (out != dst) emit(Op::Move, e.loc, dst, out);
                    return;
                }
                const int first = top_;
                const int l = value(*b.lhs);
                const int r = value(*b.rhs);
                code_->operations[emit(op_of(b.op), e.loc, dst, l, r, l >= first)] = &b;
                return;
            }
            case ExprKind::Member: {
                const auto& m = static_cast<const Member&>(e);
                emit(Op::Member, e.loc, dst, value(*m.object), name(m.name));
                return;
            }
            case ExprKind::Index: {
                const auto& ix = static_cast<const Index&>(e);
                if (const int sym = by_name(*ix.object); sym >= 0 && quiet(*ix.index)) {
                    need_array(sym, true, ix, e.loc);
                    emit(Op::IndexName, e.loc, dst, sym, value(*ix.index));
                    return;
                }
                const int object = value(*ix.object);
                need_array(object, false, ix, e.loc);
                emit(Op::Index, e.loc, dst, object, value(*ix.index));
                return;
            }
            case ExprKind::Call:
                call(dst, static_cast<const Call&>(e));
                return;
            case ExprKind::New:
                emit(Op::New, e.loc, dst, name(static_cast<const NewExpr&>(e).path));
                return;
            case ExprKind::Import:
                emit(Op::Import, e.loc, dst, name(static_cast<const ImportExpr&>(e).path));
                return;
            default:
                emit(Op::Move, e.loc, dst, value(e));
                return;
        }
    }

    // Indexing something else is an error even before the index has its own.
    void need_array(int object, bool by_name, const Index& ix, SourceLoc loc) {
        const ExprKind k = ix.index->kind;
        if (k != ExprKind::Int && k != ExprKind::Ident) emit(Op::NeedArray, loc, by_name, object);
    }

    // A register to build a value in before the expression ends: not the one of
    // a variable, which the rest of the expression may read.
    int fresh(int dst) {
        const bool variable = dst < static_cast<int>(locals_.size()) ||
                              std::any_of(loops_.begin(), loops_.end(), [dst](const Loop& l) { return l.reg == dst; });
        return variable ? temporary() : dst;
    }

    // The symbol of a name that is in no register, or -1.
    int by_name(const Expr& e) {
        if (e.kind != ExprKind::Ident) return -1;
        const std::string& n = static_cast<const Ident&>(e).name;
        return place(n).reg < 0 ? module_.symbol(n) : -1;
    }

    int arguments(const std::vector<ExprPtr>& args) {
        const int first = top_;
        for (std::size_t i = 0; i < args.size(); ++i) temporary();
        for (std::size_t i = 0; i < args.size(); ++i) into(first + static_cast<int>(i), *args[i], true);
        return first;
    }

    void call(int dst, const Call& c) {
        const int count = static_cast<int>(c.args.size());
        Site site{0, false, 0, {}, 0, count};
        Op op = Op::Call;
        if (c.callee->kind == ExprKind::Member) {
            const auto& m = static_cast<const Member&>(*c.callee);
            op = Op::CallMethod;
            site.method = m.name;
            site.sym = by_name(*m.object);
            site.by_name = site.sym >= 0 && quiet(c.args);
            if (!site.by_name) site.object = value(*m.object);
        } else if (const int sym = by_name(*c.callee); sym >= 0) {
            if (module_.symbols[static_cast<std::size_t>(sym)].function) {
                emit(Op::CallName, c.loc, dst, sym, arguments(c.args), count);
                return;
            }
            site.object = temporary();
            emit(Op::Function, c.loc, site.object, sym);
        } else {
            site.object = value(*c.callee);
            // Not in a variable of the function: then it has to be a function.
            if (c.callee->kind == ExprKind::Ident && site.object >= code_->locals &&
                code_->ins.back().op == Op::GetLocal) {
                code_->ins.back().z = kFunction;
            }
        }
        site.first = arguments(c.args);
        code_->sites.push_back(std::move(site));
        emit(op, c.loc, dst, static_cast<int>(code_->sites.size() - 1));
    }

    // Jumps, to be landed by the caller, if the truth of `e` is `when`.
    void jump_if(const Expr& e, bool when, std::vector<std::size_t>& jumps) {
        const Scratch scratch(top_);
        if (e.kind == ExprKind::Unary && static_cast<const Unary&>(e).op == UnaryOp::Not) {
            jump_if(*static_cast<const Unary&>(e).operand, !when, jumps);
            return;
        }
        if (is_comparison(e)) {
            const auto& b = static_cast<const Binary&>(e);
            const int l = value(*b.lhs);
            const int r = value(*b.rhs);
            jumps.push_back(emit(jump_of(b.op), e.loc, when, l, r));
            code_->operations[jumps.back()] = &b;
            return;
        }
        if (e.kind == ExprKind::Binary) {
            const auto& b = static_cast<const Binary&>(e);
            if (b.op == BinaryOp::And || b.op == BinaryOp::Or) {
                if (when == (b.op == BinaryOp::Or)) {  // either side is enough
                    jump_if(*b.lhs, when, jumps);
                    jump_if(*b.rhs, when, jumps);
                } else {
                    std::vector<std::size_t> skip;
                    jump_if(*b.lhs, !when, skip);
                    jump_if(*b.rhs, when, jumps);
                    land(skip);
                }
                return;
            }
        }
        jumps.push_back(emit(Op::JumpIf, e.loc, when, value(e)));
    }

    int text(const Template& t) {
        std::vector<TextPart> parts;
        for (std::size_t i = 0; i < t.parts.size(); ++i) {
            const auto& p = t.parts[i];
            if (!p.expr) {
                parts.push_back({&p.literal, 0});
                continue;
            }
            int operand = value(*p.expr);
            // The text of an object is made now: its ToString and what comes
            // next may change each other's variables.
            const bool last = std::all_of(t.parts.begin() + static_cast<std::ptrdiff_t>(i) + 1, t.parts.end(),
                                          [](const Template::Part& n) { return !n.expr; });
            if (!last && operand >= 0) {
                const int t2 = temporary();
                emit(Op::Text, p.expr->loc, t2, operand);
                operand = t2;
            }
            parts.push_back({nullptr, operand});
        }
        code_->texts.push_back(std::move(parts));
        return static_cast<int>(code_->texts.size() - 1);
    }

    // -------------------------------------------------------- statements

    void block(const Block& body) {
        std::vector<bool> before;
        before.reserve(locals_.size());
        for (const Local& l : locals_) before.push_back(l.known);
        for (const auto& s : body) statement(*s);
        // What a block declares may not have run for the code after it.
        for (std::size_t i = 0; i < before.size(); ++i) locals_[i].known = before[i];
    }

    void assign(const Expr& target, int operand, int settle, SourceLoc loc) {
        switch (target.kind) {
            case ExprKind::Ident: {
                const std::string& n = static_cast<const Ident&>(target).name;
                const Place p = place(n);
                if (p.known) {
                    emit(Op::Move, loc, p.reg, operand, 0, settle);
                } else if (p.reg >= 0) {
                    emit(Op::SetLocal, loc, settle, module_.symbol(n), operand, p.reg);
                } else {
                    emit(Op::Set, loc, settle, module_.symbol(n), operand);
                }
                return;
            }
            case ExprKind::Member: {
                const auto& m = static_cast<const Member&>(target);
                if (m.object->kind == ExprKind::This) {
                    emit(Op::SetThis, loc, settle, module_.symbol(m.name), operand);
                } else {
                    emit(Op::SetMember, loc, settle, value(*m.object), name(m.name), operand);
                }
                return;
            }
            case ExprKind::Index: {
                const auto& ix = static_cast<const Index&>(target);
                if (const int sym = by_name(*ix.object); sym >= 0 && quiet(*ix.index)) {
                    need_array(sym, true, ix, loc);
                    emit(Op::SetIndexName, loc, settle, sym, value(*ix.index), operand);
                    return;
                }
                const int object = value(*ix.object);
                need_array(object, false, ix, loc);
                emit(Op::SetIndex, loc, settle, object, value(*ix.index), operand);
                return;
            }
            default:
                throw RuntimeError(loc, module_.path, "this expression cannot be assigned to");
        }
    }

    void statement(const Stmt& s) {
        const Scratch scratch(top_);
        switch (s.kind) {
            case StmtKind::If:
                branches(static_cast<const IfStmt&>(s));
                return;
            case StmtKind::Var:
                variable(static_cast<const VarDecl&>(s));
                return;
            case StmtKind::Func:
                return;  // registered when the module loaded
            case StmtKind::ForRange: {
                const auto& f = static_cast<const ForRange&>(s);
                const int from = value(*f.from);
                const int to = value(*f.to);
                const int reg = temporary();
                temporary();
                temporary();
                emit(Op::Range, s.loc, reg, from, to);
                loop(f.var, reg, f.body, s.loc, false);
                return;
            }
            case StmtKind::ForEach: {
                const auto& f = static_cast<const ForEach&>(s);
                const int array = value(*f.iterable);
                const int reg = temporary();
                temporary();
                temporary();
                // The message of an error says the name of the variable.
                emit(Op::Each, s.loc, reg, array, name(f.var));
                loop(f.var, reg, f.body, s.loc, true);
                return;
            }
            case StmtKind::Return: {
                const auto& r = static_cast<const ReturnStmt&>(s);
                const int v = r.value ? value(*r.value) : constant(Value::null());
                emit(Op::Return, s.loc, r.value ? kept(*r.value) : 0, v);
                return;
            }
            case StmtKind::Break:
                loops_.back().breaks.push_back(emit(Op::Jump, s.loc));
                return;
            case StmtKind::Continue:
                loops_.back().continues.push_back(emit(Op::Jump, s.loc));
                return;
            case StmtKind::Import:
                emit(Op::Import, s.loc, temporary(), name(static_cast<const ImportStmt&>(s).path));
                return;
            case StmtKind::Assign: {
                const auto& a = static_cast<const AssignStmt&>(s);
                if (a.target->kind == ExprKind::Ident) {
                    if (const Place p = place(static_cast<const Ident&>(*a.target).name); p.known) {
                        into(p.reg, *a.value, true);
                        return;
                    }
                }
                const int v = value(*a.value);
                assign(*a.target, v, kept(*a.value), s.loc);
                return;
            }
            case StmtKind::IncDec: {
                const auto& n = static_cast<const IncDecStmt&>(s);
                if (const int sym = by_name(*n.target); sym >= 0) {
                    emit(Op::IncName, s.loc, 0, sym, n.delta);
                    return;
                }
                const int v = value(*n.target);
                const int next = temporary();
                const bool local = n.target->kind == ExprKind::Ident && place(static_cast<const Ident&>(*n.target).name).known;
                emit(Op::Inc, s.loc, local ? v : next, v, n.delta);
                if (!local) assign(*n.target, next, 0, s.loc);
                return;
            }
            case StmtKind::Command: {
                const auto& c = static_cast<const CommandStmt&>(s);
                const int t = text(c.args);
                emit(Op::Command, s.loc, 0, t, name(c.name));
                return;
            }
            case StmtKind::Print: {
                const int t = text(static_cast<const PrintStmt&>(s).text);
                emit(Op::Print, s.loc, 0, t);
                return;
            }
            case StmtKind::ExprStmt: {
                const int t = temporary();
                into(t, *static_cast<const ExprStmt&>(s).expr);
                return;
            }
        }
    }

    void branches(const IfStmt& s) {
        std::vector<std::size_t> ends;
        for (std::size_t i = 0; i < s.branches.size(); ++i) {
            std::vector<std::size_t> next;
            jump_if(*s.branches[i].cond, false, next);
            block(s.branches[i].body);
            if (i + 1 < s.branches.size() || s.has_else) ends.push_back(emit(Op::Jump, s.loc));
            land(next);
        }
        if (s.has_else) block(s.else_body);
        land(ends);
    }

    void variable(const VarDecl& s) {
        if (in_function_) {
            const int reg = local(s.name);
            if (s.init) {
                into(reg, *s.init, true);
            } else {
                emit(Op::Move, s.loc, reg, constant(Value::null()));
            }
            locals_[static_cast<std::size_t>(reg)].known = true;
            return;
        }
        const int number = module_.declarations++;
        const std::size_t skip = emit(Op::SkipVar, s.loc, 0, number);
        const int v = s.init ? value(*s.init) : constant(Value::null());
        emit(Op::Declare, s.loc, s.init ? kept(*s.init) : 0, module_.symbol(s.name), v, number);
        code_->ins[skip].y = here();
    }

    void loop(const std::string& var, int reg, const Block& body, SourceLoc loc, bool each) {
        loops_.push_back({var, reg, {}, {}});
        const int start = here();
        std::size_t next = 0;
        if (each) next = emit(Op::EachNext, loc, reg);
        block(body);
        land(loops_.back().continues);
        if (each) {
            emit(Op::Jump, loc, 0, 0, 0, start);
            land(next);
        } else {
            emit(Op::RangeNext, loc, reg, 0, name(var), start);
        }
        land(loops_.back().breaks);
        loops_.pop_back();
    }
};

} // namespace

std::shared_ptr<const Code> compile(Module& module, const Script& script) { return Compiler(module).script(script); }
std::shared_ptr<const Code> compile(Module& module, const FuncDecl& f) { return Compiler(module).function(f); }
std::shared_ptr<const Code> compile(Module& module, const Expr& expr) { return Compiler(module).expression(expr); }

} // namespace stone
