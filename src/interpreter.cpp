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
            symbols[static_cast<std::size_t>(symbol(f->name))].function = f;
        }
    }
    scripts.push_back(std::move(s));
}

int Module::symbol(const std::string& name) {
    const auto [it, fresh] = numbers_.emplace(name, static_cast<int>(symbols.size()));
    if (fresh) symbols.emplace_back().name = name;
    return it->second;
}

int Module::find_symbol(const std::string& name) const {
    const auto it = numbers_.find(name);
    return it == numbers_.end() ? -1 : it->second;
}

const FuncDecl* Module::function(const std::string& name) const {
    const int i = find_symbol(name);
    return i < 0 ? nullptr : symbols[static_cast<std::size_t>(i)].function;
}

// --------------------------------------------------------------- Variables

Value* Variables::find(const std::string& name) {
    const int i = module_->find_symbol(name);
    return i < 0 ? nullptr : at(i);
}

void Variables::set(int symbol, Value value) {
    const auto i = static_cast<std::size_t>(symbol);
    if (i >= values_.size()) values_.resize(module_->symbols.size(), Value::unset());
    values_[i] = std::move(value);
}

void Variables::erase(const std::string& name) {
    if (Value* v = find(name)) *v = Value::unset();
}

std::vector<std::pair<std::string, Value>> Variables::list() const {
    std::vector<std::pair<std::string, Value>> out;
    for (std::size_t i = 0; i < values_.size(); ++i) {
        if (!values_[i].is_unset()) out.emplace_back(module_->symbols[i].name, values_[i]);
    }
    return out;
}

// ---------------------------------------------------------- ScriptInstance

bool ScriptInstance::get_member(Interpreter&, const std::string& name, Value& out, SourceLoc) {
    if (const Value* v = vars.find(name)) {
        out = *v;
        return true;
    }
    if (const FuncDecl* f = module->function(name)) {
        auto self = std::static_pointer_cast<ScriptInstance>(shared_from_this());
        out = Value::object(std::make_shared<ScriptFunction>(self, f));
        return true;
    }
    return false;
}

bool ScriptInstance::set_member(Interpreter&, const std::string& name, const Value& value, SourceLoc) {
    Value* v = vars.find(name);
    if (!v) return false;
    *v = value;
    return true;
}

bool ScriptInstance::call_method(Interpreter& in, const std::string& name, std::vector<Value>& args, Value& out,
                                 SourceLoc loc) {
    if (const FuncDecl* f = module->function(name)) {
        out = in.call_function(*this, *f, args, loc);
        return true;
    }
    if (const Value* v = vars.find(name)) {
        const Value callee = *v;  // NOLINT(performance-unnecessary-copy-initialization): the call may replace it
        out = in.call_value(callee, args, loc);
        return true;
    }
    return false;
}

std::string ScriptInstance::to_text(Interpreter& in) {
    const FuncDecl* f = module->function("ToString");
    if (!f) return "[" + module->name + "]";
    std::vector<Value> none;
    return in.to_text(in.call_function(*this, *f, none, f->loc));
}

Value ScriptFunction::call(Interpreter& in, std::vector<Value>& args, SourceLoc loc) {
    return in.call_function(*instance, *decl, args, loc);
}

// ------------------------------------------------------------- Interpreter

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
        if (auto inst = weak.lock()) inst->vars.clear();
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

void Interpreter::set_global(const std::string& name, Value value) {
    globals_[to_lower_ascii(name)] = std::move(value);
    ++globals_version_;
}

void Interpreter::set_dynamic_global(const std::string& name, std::function<Value()> getter) {
    dynamic_globals_[to_lower_ascii(name)] = std::move(getter);
    ++globals_version_;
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
    run_frame(*keep);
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
    run_frame(*inst);  // SPEC 10: the body of a `new` object runs once
    return inst;
}

} // namespace stone
