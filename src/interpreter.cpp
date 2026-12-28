#include "stone/interpreter.hpp"

#include <sstream>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "stone/parser.hpp"
#include "stone/storage.hpp"

namespace stone {

namespace fs = std::filesystem;

namespace {

std::int32_t wrap(std::int64_t v) { return static_cast<std::int32_t>(static_cast<std::uint32_t>(v)); }

bool contains_ci(const std::string& haystack, const std::string& needle) {
    return to_lower_ascii(haystack).find(to_lower_ascii(needle)) != std::string::npos;
}

const char* op_text(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add: return "+";
        case BinaryOp::Sub: return "-";
        case BinaryOp::Mul: return "*";
        case BinaryOp::Div: return "/";
        case BinaryOp::Mod: return "%";
        case BinaryOp::Lt:  return "<";
        case BinaryOp::Gt:  return ">";
        case BinaryOp::Le:  return "<=";
        case BinaryOp::Ge:  return ">=";
        default:            return "?";
    }
}

} // namespace

// ------------------------------------------------------------------ Module

void Module::add_script(std::unique_ptr<Script> s) {
    for (const auto& st : s->body) {
        if (st->kind == StmtKind::Func) {
            const auto* f = static_cast<const FuncDecl*>(st.get());
            funcs[f->name] = f;
        }
    }
    scripts.push_back(std::move(s));
}

// ---------------------------------------------------------- ScriptInstance

bool ScriptInstance::get_member(Interpreter&, const std::string& name, Value& out, SourceLoc) {
    if (auto it = vars.find(name); it != vars.end()) {
        out = it->second;
        return true;
    }
    if (auto it = module->funcs.find(name); it != module->funcs.end()) {
        auto self = std::static_pointer_cast<ScriptInstance>(shared_from_this());
        out = Value::object(std::make_shared<ScriptFunction>(self, it->second));
        return true;
    }
    return false;
}

bool ScriptInstance::set_member(Interpreter&, const std::string& name, const Value& value, SourceLoc) {
    auto it = vars.find(name);
    if (it == vars.end()) return false;
    it->second = value;
    return true;
}

bool ScriptInstance::call_method(Interpreter& in, const std::string& name, std::vector<Value>& args, Value& out,
                                 SourceLoc loc) {
    if (auto it = module->funcs.find(name); it != module->funcs.end()) {
        out = in.call_function(*this, *it->second, args, loc);
        return true;
    }
    if (auto it = vars.find(name); it != vars.end()) {
        out = in.call_value(it->second, args, loc);
        return true;
    }
    return false;
}

std::string ScriptInstance::to_text(Interpreter& in) {
    auto it = module->funcs.find("ToString");
    if (it == module->funcs.end()) return "[" + module->name + "]";
    std::vector<Value> none;
    return in.to_text(in.call_function(*this, *it->second, none, it->second->loc));
}

Value ScriptFunction::call(Interpreter& in, std::vector<Value>& args, SourceLoc loc) {
    return in.call_function(*instance, *decl, args, loc);
}

// ------------------------------------------------------------- Interpreter

struct Interpreter::FrameGuard {
    Interpreter& in;
    FrameGuard(Interpreter& i, Frame f) : in(i) { in.frames_.push_back(std::move(f)); }
    ~FrameGuard() { in.frames_.pop_back(); }
    FrameGuard(const FrameGuard&) = delete;
    FrameGuard& operator=(const FrameGuard&) = delete;
};

Interpreter::Interpreter(Host& host, Options options)
    : host_(host), options_(std::move(options)), storage_(std::make_unique<Storage>(options_.storage_dir)) {
    rng_.seed(options_.seed ? options_.seed : std::random_device{}());
    if (!options_.files) return;
    if (auto saves = options_.files->find(kSavesFile); saves != options_.files->end()) {
        std::istringstream lines(saves->second);
        for (std::string line; std::getline(lines, line);) {
            const std::size_t tab = line.find('\t');
            if (tab != std::string::npos) saves_[line.substr(0, tab)] = line.substr(tab + 1);
        }
    }
}

Interpreter::~Interpreter() {
    // Extensions may hold script values (a Lua state does): drop them first.
    attachments_.clear();
    // A script's functions and components point back to its instance, which
    // keeps them in its variables: empty those, or nothing is ever freed.
    for (const auto& weak : instances_) {
        if (auto inst = weak.lock()) {
            auto vars = std::move(inst->vars);
            inst->vars.clear();
        }
    }
}

std::shared_ptr<ScriptInstance> Interpreter::make_instance(const std::shared_ptr<Module>& mod) {
    if (instances_.size() >= 64 && instances_.size() == instances_.capacity()) {
        instances_.erase(std::remove_if(instances_.begin(), instances_.end(), [](const auto& w) { return w.expired(); }),
                         instances_.end());
    }
    auto inst = std::make_shared<ScriptInstance>(mod);
    instances_.push_back(inst);
    return inst;
}

namespace {

bool is_bundle_path(const std::string& path) {
    return path.rfind(Interpreter::kBundlePrefix, 0) == 0;
}

// "bundle:/lib/a.ss" -> "bundle:/lib/"
std::string bundle_dir(const std::string& path) {
    return path.substr(0, path.find_last_of('/') + 1);
}

} // namespace

std::shared_ptr<ScriptInstance> Interpreter::load_main(const std::string& path, std::string_view text,
                                                       Diagnostics& diags) {
    auto script = std::make_unique<Script>(parse_source(text, diags));
    if (diags.has_errors()) return nullptr;
    auto mod = std::make_shared<Module>();
    if (is_bundle_path(path)) {
        // Inside a game executable: paths stay as they are, no filesystem.
        mod->path = path;
        mod->name = path.substr(path.find_last_of('/') + 1);
        mod->add_script(std::move(script));
        main_dir_ = bundle_dir(path);
        modules_[mod->path] = mod;
        return make_instance(mod);
    }
    std::error_code ec;
    fs::path abs = fs::absolute(path, ec);
    mod->path = ec ? path : abs.lexically_normal().string();
    mod->name = fs::path(path).filename().string();
    mod->add_script(std::move(script));
    main_dir_ = fs::path(mod->path).parent_path().string();
    modules_[mod->path] = mod;
    return make_instance(mod);
}

std::shared_ptr<ScriptInstance> Interpreter::make_console_instance() {
    auto mod = std::make_shared<Module>();
    mod->path = "<console>";
    mod->name = "console";
    std::error_code ec;
    main_dir_ = fs::current_path(ec).string();
    return make_instance(mod);
}

void Interpreter::run_frame(ScriptInstance& instance) {
    FrameGuard guard(*this, Frame{&instance, false, {}, {}});
    for (const auto& script : instance.module->scripts) {
        if (exec_block(script->body) == Flow::Return) break;
    }
}

Value Interpreter::run_chunk(ScriptInstance& instance, std::unique_ptr<Script> chunk) {
    const Script* s = chunk.get();
    instance.module->add_script(std::move(chunk));
    FrameGuard guard(*this, Frame{&instance, false, {}, {}});
    if (s->body.size() == 1 && s->body[0]->kind == StmtKind::ExprStmt) {
        return eval(*static_cast<const ExprStmt&>(*s->body[0]).expr);
    }
    exec_block(s->body);
    return Value::null();
}

Value Interpreter::eval_in(ScriptInstance& instance, const Expr& expr) {
    FrameGuard guard(*this, Frame{&instance, false, {}, {}});
    return eval(expr);
}

void Interpreter::set_global(const std::string& name, Value value) { globals_[to_lower_ascii(name)] = std::move(value); }

void Interpreter::set_dynamic_global(const std::string& name, std::function<Value()> getter) {
    dynamic_globals_[to_lower_ascii(name)] = std::move(getter);
}

bool Interpreter::find_global(const std::string& name, Value& out) const {
    std::string key = to_lower_ascii(name);
    if (auto it = dynamic_globals_.find(key); it != dynamic_globals_.end()) {
        out = it->second();
        return true;
    }
    if (auto it = globals_.find(key); it != globals_.end()) {
        out = it->second;
        return true;
    }
    return false;
}

const Module* Interpreter::current_module() const {
    return frames_.empty() ? nullptr : frames_.back().instance->module.get();
}

ScriptInstance* Interpreter::current_instance() const {
    return frames_.empty() ? nullptr : frames_.back().instance;
}

std::string Interpreter::storage_key(const std::string& module_path) const {
    if (is_bundle_path(module_path) && !saves_.empty()) {
        const std::string rel = module_path.substr(std::string(kBundlePrefix).size());
        if (auto it = saves_.find(rel); it != saves_.end()) return kBundlePrefix + it->second;
        for (const auto& [script, name] : saves_) {
            if (name == rel) return module_path + "~";  // another script has this name's data
        }
    }
    if (options_.storage_base.empty() || module_path.empty() || is_bundle_path(module_path)) return module_path;
    // Canonical on both sides: the same folder may have two names (Android's
    // /data/data/PKG and /data/user/0/PKG).
    std::error_code ec;
    const fs::path base = fs::weakly_canonical(options_.storage_base, ec);
    if (ec) return module_path;
    const fs::path file = fs::weakly_canonical(module_path, ec);
    if (ec) return module_path;
    const fs::path rel = file.lexically_relative(base);
    if (rel.empty() || rel == "." || *rel.begin() == "..") return module_path;
    return rel.generic_string();
}

std::vector<std::string> Interpreter::global_names() const {
    std::vector<std::string> names;
    names.reserve(globals_.size() + dynamic_globals_.size());
    for (const auto& kv : globals_) names.push_back(kv.first);
    for (const auto& kv : dynamic_globals_) names.push_back(kv.first);
    std::sort(names.begin(), names.end());
    return names;
}

std::vector<std::string> Interpreter::search_dirs() const {
    std::vector<std::string> dirs;
    if (options_.files) {
        if (const Module* cur = current_module(); cur && is_bundle_path(cur->path)) dirs.push_back(bundle_dir(cur->path));
        dirs.push_back(main_dir_);
        dirs.push_back(main_dir_ + "Stonescript/");
        dirs.push_back(main_dir_ + "packages/");
        // The project's folder, when the main script is in a folder of it.
        if (main_dir_ != kBundlePrefix) {
            dirs.push_back(kBundlePrefix);
            dirs.push_back(std::string(kBundlePrefix) + "packages/");
        }
        return dirs;
    }
    if (const Module* cur = current_module(); cur && !cur->path.empty() && cur->path[0] != '<') {
        dirs.push_back(fs::path(cur->path).parent_path().string());
    }
    if (!main_dir_.empty()) {
        dirs.push_back(main_dir_);
        dirs.push_back((fs::path(main_dir_) / "Stonescript").string());
        dirs.push_back((fs::path(main_dir_) / "packages").string());
    }
    for (const auto& p : options_.search_paths) dirs.push_back(p);
    return dirs;
}

// Paths in error messages: relative to the working directory when the file
// is under it (the terminal tool), else relative to the main script's folder.
// A working directory of "/" does not count: Android apps run there, and
// every path would show up in full.
std::string Interpreter::display_path(const Module& m) const {
    if (m.path.empty() || m.path[0] == '<') return m.path;
    if (is_bundle_path(m.path)) return m.path.substr(std::string(kBundlePrefix).size());
    auto relative_to = [&](const fs::path& base) -> std::string {
        if (base.empty()) return {};
        fs::path rel = fs::path(m.path).lexically_relative(base);
        if (rel.empty() || rel.string().rfind("..", 0) == 0) return {};
        return rel.string();
    };
    std::error_code ec;
    const fs::path cwd = fs::current_path(ec);
    std::string shown;
    if (!ec && cwd != cwd.root_path()) shown = relative_to(cwd);
    if (shown.empty()) shown = relative_to(main_dir_);
    return shown.empty() ? m.path : shown;
}

void Interpreter::fail(SourceLoc loc, const std::string& message) const {
    const Module* m = current_module();
    throw RuntimeError(loc, m ? display_path(*m) : "", message);
}

// ------------------------------------------------------- value semantics

std::string Interpreter::to_text(const Value& v) {
    if (v.is_null()) return "null";
    if (v.is_bool()) return v.as_bool() ? "true" : "false";
    if (v.is_int()) return std::to_string(v.as_int());
    if (v.is_float()) return format_float(v.as_float());
    if (v.is_string()) return v.as_string();
    return v.as_object()->to_text(*this);
}

Value Interpreter::primitive_of(const Value& v) {
    if (!v.is_object()) return v;
    Value out;
    if (v.as_object()->primitive(*this, out)) return out;
    return v;
}

bool Interpreter::truthy(const Value& v) {
    Value p = primitive_of(v);
    if (p.is_null()) return false;
    if (p.is_bool()) return p.as_bool();
    if (p.is_int()) return p.as_int() != 0;
    if (p.is_float()) return p.as_float() != 0.0;
    if (p.is_string()) return !p.as_string().empty();
    return true;
}

std::string Interpreter::type_of(const Value& v) {
    Value p = primitive_of(v);
    if (p.is_null()) return "null";
    if (p.is_bool()) return "bool";
    if (p.is_int()) return "int";
    if (p.is_float()) return "float";
    if (p.is_string()) return "string";
    return p.as_object()->type_name();
}

bool Interpreter::equals(const Value& a, const Value& b, SourceLoc) {
    Value x = primitive_of(a), y = primitive_of(b);
    if (x.is_null() || y.is_null()) return x.is_null() && y.is_null();
    if (x.is_int() && y.is_int()) return x.as_int() == y.as_int();
    if (x.is_number() && y.is_number()) return x.as_double() == y.as_double();
    if (x.is_bool() && y.is_bool()) return x.as_bool() == y.as_bool();
    if (x.is_object() && y.is_object()) return x.as_object() == y.as_object();
    if (x.is_string() || y.is_string()) return contains_ci(to_text(x), to_text(y));  // SPEC 5.4
    return false;
}

bool Interpreter::same(const Value& a, const Value& b) {
    if (a.is_null() || b.is_null()) return a.is_null() && b.is_null();
    if (a.is_number() && b.is_number()) return a.as_double() == b.as_double();
    if (a.is_bool() && b.is_bool()) return a.as_bool() == b.as_bool();
    if (a.is_string() && b.is_string()) return a.as_string() == b.as_string();
    if (a.is_object() && b.is_object()) return a.as_object() == b.as_object();
    return false;
}

int Interpreter::compare(const Value& a, const Value& b, SourceLoc loc) {
    Value x = primitive_of(a), y = primitive_of(b);
    if (x.is_int() && y.is_int()) return (x.as_int() > y.as_int()) - (x.as_int() < y.as_int());
    if (x.is_number() && y.is_number()) return (x.as_double() > y.as_double()) - (x.as_double() < y.as_double());
    if (x.is_string() && y.is_string()) return x.as_string().compare(y.as_string()) < 0 ? -1 : x.as_string() == y.as_string() ? 0 : 1;
    fail(loc, "cannot compare " + type_of(a) + " with " + type_of(b));
}

Value Interpreter::arith(BinaryOp op, const Value& a, const Value& b, SourceLoc loc) {
    Value x = primitive_of(a), y = primitive_of(b);
    if (op == BinaryOp::Add && (x.is_string() || y.is_string())) {
        return Value::string(to_text(x) + to_text(y));  // SPEC 5.3
    }
    if (!x.is_number() || !y.is_number()) {
        fail(loc, std::string("cannot apply '") + op_text(op) + "' to " + type_of(a) + " and " + type_of(b));
    }
    if (x.is_int() && y.is_int()) {
        const std::int64_t l = x.as_int(), r = y.as_int();
        switch (op) {
            case BinaryOp::Add: return Value::integer(wrap(l + r));
            case BinaryOp::Sub: return Value::integer(wrap(l - r));
            case BinaryOp::Mul: return Value::integer(wrap(l * r));
            case BinaryOp::Div: {
                if (r == 0) fail(loc, "division by zero");
                std::int64_t q = l / r;
                if (l % r != 0 && ((l < 0) != (r < 0))) --q;  // SPEC 5.2: rounds down
                return Value::integer(wrap(q));
            }
            case BinaryOp::Mod: {
                if (r == 0) fail(loc, "modulo by zero");
                std::int64_t m = l % r;
                if (m != 0 && ((m < 0) != (r < 0))) m += r;  // consistent with floor division
                return Value::integer(wrap(m));
            }
            default: break;
        }
    }
    const double l = x.as_double(), r = y.as_double();
    switch (op) {
        case BinaryOp::Add: return Value::number(l + r);
        case BinaryOp::Sub: return Value::number(l - r);
        case BinaryOp::Mul: return Value::number(l * r);
        case BinaryOp::Div:
            if (r == 0) fail(loc, "division by zero");
            return Value::number(l / r);
        case BinaryOp::Mod:
            if (r == 0) fail(loc, "modulo by zero");
            return Value::number(l - r * std::floor(l / r));
        default: break;
    }
    fail(loc, "internal error: bad arithmetic operator");
}

Value Interpreter::call_value(const Value& callee, std::vector<Value>& args, SourceLoc loc) {
    if (callee.is_object() && callee.as_object()->is_callable()) return callee.as_object()->call(*this, args, loc);
    if (callee.is_string()) fail(loc, "unknown function '" + callee.as_string() + "'");
    fail(loc, "a value of type " + type_of(callee) + " is not a function");
}

Value Interpreter::call_function(ScriptInstance& instance, const FuncDecl& decl, std::vector<Value>& args,
                                 SourceLoc loc) {
    if (call_depth_ >= kMaxCallDepth) {
        fail(loc, "stack limit of " + std::to_string(kMaxCallDepth) + " calls exceeded in '" + decl.name + "'");
    }
    if (args.size() > decl.params.size()) {
        fail(loc, "'" + decl.name + "' takes " + std::to_string(decl.params.size()) + " argument(s), got " +
                      std::to_string(args.size()));
    }
    Scope params;
    for (std::size_t i = 0; i < decl.params.size(); ++i) {
        params[decl.params[i]] = i < args.size() ? args[i] : Value::null();  // SPEC 7.1
    }
    struct Depth {
        int& d;
        explicit Depth(int& x) : d(x) { ++d; }
        ~Depth() { --d; }
    } depth(call_depth_);
    FrameGuard guard(*this, Frame{&instance, true, {std::move(params)}, {}});
    exec_block(decl.body);
    return frame().result;
}

// ------------------------------------------------------------ statements

Interpreter::Flow Interpreter::exec_block(const Block& block) {
    for (const auto& s : block) {
        Flow f = exec(*s);
        if (f != Flow::Normal) return f;
    }
    return Flow::Normal;
}

Interpreter::Flow Interpreter::exec(const Stmt& s) {
    switch (s.kind) {
        case StmtKind::If:
            return exec_if(static_cast<const IfStmt&>(s));
        case StmtKind::Var:
            exec_var(static_cast<const VarDecl&>(s));
            return Flow::Normal;
        case StmtKind::Func:
            return Flow::Normal;  // registered when the module loaded
        case StmtKind::ForRange:
            return exec_for_range(static_cast<const ForRange&>(s));
        case StmtKind::ForEach:
            return exec_for_each(static_cast<const ForEach&>(s));
        case StmtKind::Return: {
            const auto& r = static_cast<const ReturnStmt&>(s);
            Value v = r.value ? eval_stored(*r.value) : Value::null();
            frame().result = std::move(v);
            return Flow::Return;
        }
        case StmtKind::Break:
            return Flow::Break;
        case StmtKind::Continue:
            return Flow::Continue;
        case StmtKind::Import:
            import_module(static_cast<const ImportStmt&>(s).path, s.loc);
            return Flow::Normal;
        case StmtKind::Assign: {
            const auto& a = static_cast<const AssignStmt&>(s);
            assign(*a.target, eval_stored(*a.value), s.loc);
            return Flow::Normal;
        }
        case StmtKind::IncDec: {
            const auto& n = static_cast<const IncDecStmt&>(s);
            Value cur = primitive_of(eval(*n.target));
            Value next;
            if (cur.is_int()) next = Value::integer(wrap(static_cast<std::int64_t>(cur.as_int()) + n.delta));
            else if (cur.is_float()) next = Value::number(cur.as_float() + n.delta);
            else fail(s.loc, std::string(n.delta > 0 ? "'++'" : "'--'") + " needs a number, got " + type_of(cur));
            assign(*n.target, std::move(next), s.loc);
            return Flow::Normal;
        }
        case StmtKind::Command: {
            const auto& c = static_cast<const CommandStmt&>(s);
            host_.command(*this, c.name, render(c.args), s.loc);
            return Flow::Normal;
        }
        case StmtKind::Print:
            host_.print(*this, render(static_cast<const PrintStmt&>(s).text), s.loc);
            return Flow::Normal;
        case StmtKind::ExprStmt:
            eval(*static_cast<const ExprStmt&>(s).expr);
            return Flow::Normal;
    }
    return Flow::Normal;
}

Interpreter::Flow Interpreter::exec_if(const IfStmt& s) {
    for (const auto& br : s.branches) {
        if (truthy(eval(*br.cond))) return exec_block(br.body);
    }
    if (s.has_else) return exec_block(s.else_body);
    return Flow::Normal;
}

void Interpreter::exec_var(const VarDecl& s) {
    if (frame().in_function) {
        Value v = s.init ? eval_stored(*s.init) : Value::null();
        frame().scopes.front()[s.name] = std::move(v);
        return;
    }
    ScriptInstance* inst = frame().instance;
    if (inst->initialized.count(&s)) return;  // SPEC 6.1: only the first time
    Value v = s.init ? eval_stored(*s.init) : Value::null();
    inst->vars[s.name] = std::move(v);
    inst->initialized.insert(&s);
}

namespace {
// Pops the loop scope even when the body throws. Indexes the frame by
// position because calls inside the loop may reallocate the frame stack.
template <typename Frames>
struct ScopeGuard {
    Frames& frames;
    std::size_t index;
    ~ScopeGuard() { frames[index].scopes.pop_back(); }
};
} // namespace

Interpreter::Flow Interpreter::exec_for_range(const ForRange& s) {
    Value a = primitive_of(eval(*s.from));
    Value b = primitive_of(eval(*s.to));
    if (!a.is_number() || !b.is_number()) fail(s.loc, "loop bounds must be numbers");
    const std::int64_t first = static_cast<std::int64_t>(std::floor(a.as_double()));
    const std::int64_t last = static_cast<std::int64_t>(std::floor(b.as_double()));
    const int step = first <= last ? 1 : -1;
    const std::size_t fi = frames_.size() - 1;
    frames_[fi].scopes.emplace_back();
    ScopeGuard<std::vector<Frame>> guard{frames_, fi};

    std::int64_t v = first;
    while (step > 0 ? (v >= first && v <= last) : (v <= first && v >= last)) {
        frames_[fi].scopes.back()[s.var] = Value::integer(wrap(v));
        Flow f = exec_block(s.body);
        if (f == Flow::Break) break;
        if (f == Flow::Return) return f;
        // SPEC 8.1: the body may move the loop variable, even out of range.
        Value cur = primitive_of(frames_[fi].scopes.back()[s.var]);
        if (!cur.is_number()) fail(s.loc, "loop variable '" + s.var + "' must stay a number");
        v = static_cast<std::int64_t>(std::floor(cur.as_double())) + step;
    }
    return Flow::Normal;
}

Interpreter::Flow Interpreter::exec_for_each(const ForEach& s) {
    Value it = eval(*s.iterable);
    auto arr = it.is_object() ? std::dynamic_pointer_cast<ArrayObject>(it.as_object()) : nullptr;
    if (!arr) fail(s.loc, "'for " + s.var + " :' needs an array, got " + type_of(it));
    const std::size_t fi = frames_.size() - 1;
    frames_[fi].scopes.emplace_back();
    ScopeGuard<std::vector<Frame>> guard{frames_, fi};
    for (std::size_t i = 0; i < arr->items.size(); ++i) {
        frames_[fi].scopes.back()[s.var] = arr->items[i];
        Flow f = exec_block(s.body);
        if (f == Flow::Break) break;
        if (f == Flow::Return) return f;
    }
    return Flow::Normal;
}

void Interpreter::assign(const Expr& target, Value value, SourceLoc loc) {
    switch (target.kind) {
        case ExprKind::Ident: {
            const std::string& name = static_cast<const Ident&>(target).name;
            Frame& f = frame();
            for (auto it = f.scopes.rbegin(); it != f.scopes.rend(); ++it) {
                if (auto v = it->find(name); v != it->end()) {
                    v->second = std::move(value);
                    return;
                }
            }
            if (auto v = f.instance->vars.find(name); v != f.instance->vars.end()) {
                v->second = std::move(value);
                return;
            }
            Value g;
            if (find_global(name, g)) fail(loc, "'" + name + "' is read-only");
            fail(loc, "'" + name + "' is not declared; declare it with 'var " + name + "' first");
        }
        case ExprKind::Member: {
            const auto& m = static_cast<const Member&>(target);
            if (m.object->kind == ExprKind::This) {
                auto& vars = frame().instance->vars;
                auto v = vars.find(m.name);
                if (v == vars.end()) fail(loc, "script variable '" + m.name + "' is not declared");
                v->second = std::move(value);
                return;
            }
            Value obj = eval(*m.object);
            if (obj.is_object() && obj.as_object()->set_member(*this, m.name, value, loc)) return;
            fail(loc, "cannot assign to '" + m.name + "' on a value of type " + type_of(obj));
        }
        case ExprKind::Index: {
            const auto& ix = static_cast<const Index&>(target);
            Value obj = eval(*ix.object);
            auto arr = obj.is_object() ? std::dynamic_pointer_cast<ArrayObject>(obj.as_object()) : nullptr;
            if (!arr) fail(loc, "only arrays can be indexed, got " + type_of(obj));
            Value idx = primitive_of(eval(*ix.index));
            if (!idx.is_int()) fail(loc, "array index must be an integer");
            if (idx.as_int() < 0 || static_cast<std::size_t>(idx.as_int()) >= arr->items.size()) {
                fail(loc, "array index " + std::to_string(idx.as_int()) + " is out of range (size " +
                              std::to_string(arr->items.size()) + ")");
            }
            arr->items[static_cast<std::size_t>(idx.as_int())] = std::move(value);
            return;
        }
        default:
            fail(loc, "this expression cannot be assigned to");
    }
}

std::string Interpreter::render(const Template& t) {
    std::string out;
    for (const auto& p : t.parts) out += p.expr ? to_text(eval(*p.expr)) : p.literal;
    return out;
}

// ----------------------------------------------------------- expressions

bool Interpreter::resolve(const std::string& name, Value& out) {
    Frame& f = frame();
    for (auto it = f.scopes.rbegin(); it != f.scopes.rend(); ++it) {
        if (auto v = it->find(name); v != it->end()) {
            out = v->second;
            return true;
        }
    }
    if (auto v = f.instance->vars.find(name); v != f.instance->vars.end()) {
        out = v->second;
        return true;
    }
    if (auto fn = f.instance->module->funcs.find(name); fn != f.instance->module->funcs.end()) {
        auto self = std::static_pointer_cast<ScriptInstance>(f.instance->shared_from_this());
        out = Value::object(std::make_shared<ScriptFunction>(self, fn->second));
        return true;
    }
    return find_global(name, out);
}

Value Interpreter::lookup(const Ident& e) {
    Value v;
    if (resolve(e.name, v)) return v;
    return Value::string(e.name);  // SPEC 2.7: an unknown word is its own text
}

// `time` and `key` are live objects. What a script keeps is their value now:
// after `start = time`, `time - start` has to grow. Objects that are more
// than their value, such as `loc`, stay as they are.
Value Interpreter::eval_stored(const Expr& e) {
    Value v = eval(e);
    if (e.kind != ExprKind::Ident || !v.is_object()) return v;
    const auto* host = dynamic_cast<const HostObject*>(v.as_object().get());
    if (!host || !host->primitive_fn) return v;
    Value now = host->primitive_fn();
    const bool only_value = host->getters.empty() && host->methods.empty();
    return now.is_int() || only_value ? now : v;
}

Value Interpreter::eval(const Expr& e) {
    switch (e.kind) {
        case ExprKind::Int:
            return Value::integer(static_cast<const IntLit&>(e).value);
        case ExprKind::Float:
            return Value::number(static_cast<const FloatLit&>(e).value);
        case ExprKind::String:
            return Value::string(static_cast<const StringLit&>(e).value);
        case ExprKind::Bool:
            return Value::boolean(static_cast<const BoolLit&>(e).value);
        case ExprKind::Null:
            return Value::null();
        case ExprKind::Ident:
            return lookup(static_cast<const Ident&>(e));
        case ExprKind::This:
            return Value::object(frame().instance->shared_from_this());
        case ExprKind::Array: {
            auto arr = std::make_shared<ArrayObject>();
            for (const auto& el : static_cast<const ArrayLit&>(e).elements) arr->items.push_back(eval_stored(*el));
            return Value::object(arr);
        }
        case ExprKind::Unary: {
            const auto& u = static_cast<const Unary&>(e);
            Value v = eval(*u.operand);
            if (u.op == UnaryOp::Not) return Value::boolean(!truthy(v));
            Value p = primitive_of(v);
            if (p.is_int()) return Value::integer(wrap(-static_cast<std::int64_t>(p.as_int())));
            if (p.is_float()) return Value::number(-p.as_float());
            fail(e.loc, "cannot negate a value of type " + type_of(v));
        }
        case ExprKind::Binary:
            return eval_binary(static_cast<const Binary&>(e));
        case ExprKind::Member: {
            const auto& m = static_cast<const Member&>(e);
            Value obj = eval(*m.object);
            Value out;
            if (obj.is_object() && obj.as_object()->get_member(*this, m.name, out, e.loc)) return out;
            if (obj.is_string()) {
                fail(e.loc, "cannot read '" + m.name + "' from the text \"" + obj.as_string() +
                                "\" (is '" + obj.as_string() + "' defined?)");
            }
            fail(e.loc, "a value of type " + type_of(obj) + " has no member '" + m.name + "'");
        }
        case ExprKind::Index: {
            const auto& ix = static_cast<const Index&>(e);
            Value obj = eval(*ix.object);
            auto arr = obj.is_object() ? std::dynamic_pointer_cast<ArrayObject>(obj.as_object()) : nullptr;
            if (!arr) fail(e.loc, "only arrays can be indexed, got " + type_of(obj));
            Value idx = primitive_of(eval(*ix.index));
            if (!idx.is_int()) fail(e.loc, "array index must be an integer, got " + type_of(idx));
            if (idx.as_int() < 0 || static_cast<std::size_t>(idx.as_int()) >= arr->items.size()) {
                fail(e.loc, "array index " + std::to_string(idx.as_int()) + " is out of range (size " +
                                std::to_string(arr->items.size()) + ")");
            }
            return arr->items[static_cast<std::size_t>(idx.as_int())];
        }
        case ExprKind::Call:
            return eval_call(static_cast<const Call&>(e));
        case ExprKind::New:
            return Value::object(new_instance(static_cast<const NewExpr&>(e).path, e.loc));
        case ExprKind::Import:
            return Value::object(import_module(static_cast<const ImportExpr&>(e).path, e.loc));
    }
    fail(e.loc, "internal error: unknown expression");
}

Value Interpreter::eval_binary(const Binary& e) {
    switch (e.op) {
        case BinaryOp::And:
            return Value::boolean(truthy(eval(*e.lhs)) && truthy(eval(*e.rhs)));  // SPEC 4.3
        case BinaryOp::Or:
            return Value::boolean(truthy(eval(*e.lhs)) || truthy(eval(*e.rhs)));
        default:
            break;
    }
    Value l = eval(*e.lhs);
    Value r = eval(*e.rhs);
    try {
        switch (e.op) {
            case BinaryOp::Eq: return Value::boolean(equals(l, r, e.loc));
            case BinaryOp::Ne: return Value::boolean(!equals(l, r, e.loc));
            case BinaryOp::Lt: return Value::boolean(compare(l, r, e.loc) < 0);
            case BinaryOp::Gt: return Value::boolean(compare(l, r, e.loc) > 0);
            case BinaryOp::Le: return Value::boolean(compare(l, r, e.loc) <= 0);
            case BinaryOp::Ge: return Value::boolean(compare(l, r, e.loc) >= 0);
            default: return arith(e.op, l, r, e.loc);
        }
    } catch (const RuntimeError& err) {
        // A name that resolved to nothing became its own text (SPEC 2.7).
        // When that breaks math or ordering, say which name was unknown.
        for (const Expr* side : {e.lhs.get(), e.rhs.get()}) {
            const Value& v = side == e.lhs.get() ? l : r;
            if (side->kind == ExprKind::Ident && v.is_string() &&
                v.as_string() == static_cast<const Ident*>(side)->name) {
                throw RuntimeError(err.loc, err.file, std::string(err.what()) + " ('" + v.as_string() +
                                   "' is not defined here; game state such as hp or foe only exists inside Stone Story)");
            }
        }
        throw;
    }
}

Value Interpreter::eval_call(const Call& c) {
    auto eval_args = [&] {
        std::vector<Value> args;
        args.reserve(c.args.size());
        for (const auto& a : c.args) args.push_back(eval_stored(*a));
        return args;
    };

    if (c.callee->kind == ExprKind::Ident) {
        const std::string& name = static_cast<const Ident&>(*c.callee).name;
        Frame& f = frame();
        // Fast path: a function of the running script.
        bool shadowed = f.instance->vars.count(name) > 0;
        for (const auto& scope : f.scopes) shadowed = shadowed || scope.count(name) > 0;
        if (!shadowed) {
            if (auto fn = f.instance->module->funcs.find(name); fn != f.instance->module->funcs.end()) {
                ScriptInstance* inst = f.instance;
                std::vector<Value> args = eval_args();
                return call_function(*inst, *fn->second, args, c.loc);
            }
        }
        Value callee;
        if (!resolve(name, callee)) fail(c.loc, "unknown function '" + name + "'");
        std::vector<Value> args = eval_args();
        return call_value(callee, args, c.loc);
    }

    if (c.callee->kind == ExprKind::Member) {
        const auto& m = static_cast<const Member&>(*c.callee);
        Value obj = eval(*m.object);
        std::vector<Value> args = eval_args();
        if (obj.is_object()) {
            Value out;
            if (obj.as_object()->call_method(*this, m.name, args, out, c.loc)) return out;
            Value member;
            if (obj.as_object()->get_member(*this, m.name, member, c.loc)) return call_value(member, args, c.loc);
            fail(c.loc, "a value of type " + type_of(obj) + " has no function '" + m.name + "'");
        }
        if (obj.is_string()) {
            fail(c.loc, "cannot call '" + m.name + "' on the text \"" + obj.as_string() + "\" (is '" +
                            obj.as_string() + "' defined?)");
        }
        fail(c.loc, "cannot call '" + m.name + "' on a value of type " + type_of(obj));
    }

    Value callee = eval(*c.callee);
    std::vector<Value> args = eval_args();
    return call_value(callee, args, c.loc);
}

// --------------------------------------------------------------- modules

std::vector<std::string> import_candidates(const std::string& name) {
    std::vector<std::string> out;
    for (const char* ext : {".ss", ".txt", ".stone"}) out.push_back(name + ext);
    // A package: "import cores" loads packages/cores/main.ss.
    for (const char* ext : {".ss", ".txt", ".stone"}) out.push_back(name + "/main" + ext);
    return out;
}

std::shared_ptr<Module> Interpreter::load_bundle_module(const std::string& name, SourceLoc loc) {
    const std::vector<std::string> dirs = search_dirs();
    std::string key;
    const std::string* text = nullptr;
    for (const auto& dir : dirs) {
        for (const std::string& file : import_candidates(name)) {
            std::string cand = dir + file;  // dir is "bundle:/..." ending in '/'
            auto it = options_.files->find(cand.substr(std::string(kBundlePrefix).size()));
            if (it != options_.files->end()) {
                key = cand;
                text = &it->second;
                break;
            }
        }
        if (text) break;
    }
    if (!text) fail(loc, "script '" + name + "' not found (tried " + name + ".ss, .txt and .stone)");
    if (auto it = modules_.find(key); it != modules_.end()) return it->second;
    return parse_module(name, key, *text, loc);
}

std::shared_ptr<Module> Interpreter::parse_module(const std::string& name, const std::string& key,
                                                  const std::string& text, SourceLoc loc) {
    Diagnostics diags(key);
    auto script = std::make_unique<Script>(parse_source(text, diags));
    if (diags.has_errors()) {
        const auto& d = diags.items().front();
        std::string more = diags.items().size() > 1 ? " (and " + std::to_string(diags.items().size() - 1) + " more)" : "";
        fail(loc, "syntax error in '" + name + "' at " + std::to_string(d.loc.line) + ":" + std::to_string(d.loc.col) +
                      ": " + d.message + more);
    }
    auto mod = std::make_shared<Module>();
    mod->path = key;
    mod->name = name;
    mod->add_script(std::move(script));
    modules_[key] = mod;
    return mod;
}

std::shared_ptr<Module> Interpreter::load_module(const std::string& name, SourceLoc loc) {
    if (options_.files) return load_bundle_module(name, loc);
    std::vector<fs::path> dirs;
    if (const Module* cur = current_module(); cur && !cur->path.empty() && cur->path[0] != '<') {
        dirs.push_back(fs::path(cur->path).parent_path());
    }
    if (!main_dir_.empty()) {
        dirs.push_back(main_dir_);
        dirs.push_back(fs::path(main_dir_) / "Stonescript");
        dirs.push_back(fs::path(main_dir_) / "packages");
    }
    for (const auto& p : options_.search_paths) dirs.push_back(p);

    fs::path found;
    for (const auto& dir : dirs) {
        for (const std::string& file : import_candidates(name)) {
            fs::path cand = dir / file;
            std::error_code ec;
            if (fs::is_regular_file(cand, ec)) {
                found = cand;
                break;
            }
        }
        if (!found.empty()) break;
    }
    if (found.empty()) fail(loc, "script '" + name + "' not found (tried " + name + ".ss, .txt and .stone)");

    std::error_code ec;
    std::string key = fs::weakly_canonical(found, ec).string();
    if (ec) key = found.string();
    if (auto it = modules_.find(key); it != modules_.end()) return it->second;

    std::ifstream in(found, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), {});
    return parse_module(name, key, text, loc);
}

std::shared_ptr<ScriptInstance> Interpreter::import_module(const std::string& name, SourceLoc loc) {
    auto mod = load_module(name, loc);
    auto& inst = singletons_[mod->path];
    if (!inst) inst = make_instance(mod);
    if (running_imports_.count(mod->path)) fail(loc, "circular import of '" + name + "'");
    running_imports_.insert(mod->path);
    struct Done {
        std::unordered_set<std::string>& set;
        std::string key;
        ~Done() { set.erase(key); }
    } done{running_imports_, mod->path};
    auto keep = inst;  // the map may rehash while the body runs
    run_body(*keep);
    return keep;
}

std::shared_ptr<ScriptInstance> Interpreter::new_instance(const std::string& name, SourceLoc loc) {
    auto mod = load_module(name, loc);
    auto inst = make_instance(mod);
    if (call_depth_ >= kMaxCallDepth) fail(loc, "stack limit exceeded while creating '" + name + "'");
    struct Depth {
        int& d;
        explicit Depth(int& x) : d(x) { ++d; }
        ~Depth() { --d; }
    } depth(call_depth_);
    run_body(*inst);  // SPEC 10: the body of a `new` object runs once
    return inst;
}

void Interpreter::run_body(ScriptInstance& instance) {
    FrameGuard guard(*this, Frame{&instance, false, {}, {}});
    for (const auto& script : instance.module->scripts) {
        if (exec_block(script->body) == Flow::Return) break;
    }
}

} // namespace stone
