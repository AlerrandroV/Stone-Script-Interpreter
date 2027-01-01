#pragma once
#include <map>
#include <memory>
#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "stone/ast.hpp"
#include "stone/value.hpp"

namespace stone {

// The files `import name` may load, in order, inside each folder searched:
// name.ss, name.txt, name.stone, then name/main.ss... (a package).
std::vector<std::string> import_candidates(const std::string& name);

class Interpreter;
class Storage;

// What the interpreter needs from its surroundings: where prints and
// commands go. Game state is exposed as globals (Interpreter::set_global).
class Host {
public:
    virtual ~Host() = default;
    // `>...` after interpolation, including the mode prefix (o, h, `, c, f, ().
    virtual void print(Interpreter&, const std::string& text, SourceLoc loc) = 0;
    // equip, loadout, activate, brew, play, disable, enable.
    virtual void command(Interpreter&, const std::string& name, const std::string& args, SourceLoc loc) = 0;
    // Lets the user choose where to save a file; false if there is no way.
    virtual bool export_file(const std::string&, const std::string&) { return false; }
};

// A parsed script file. The console appends several chunks to one module.
struct Module {
    std::string path;  // absolute file path, or a label such as "<console>"
    std::string name;  // as written in import, or the file name
    std::vector<std::unique_ptr<Script>> scripts;
    std::unordered_map<std::string, const FuncDecl*> funcs;

    void add_script(std::unique_ptr<Script> s);  // also registers its functions
};

// One running copy of a module: the main script, an `import` singleton or a
// `new` object (SPEC 10). Its members are its script variables and functions.
struct ScriptInstance : Object {
    explicit ScriptInstance(std::shared_ptr<Module> m) : module(std::move(m)) {}

    std::shared_ptr<Module> module;
    std::unordered_map<std::string, Value> vars;
    std::unordered_set<const VarDecl*> initialized;  // SPEC 6.1: var runs once

    bool get_member(Interpreter&, const std::string& name, Value& out, SourceLoc loc) override;
    bool set_member(Interpreter&, const std::string& name, const Value& value, SourceLoc loc) override;
    bool call_method(Interpreter&, const std::string& name, std::vector<Value>& args, Value& out,
                     SourceLoc loc) override;
    std::string to_text(Interpreter&) override;
};

struct ScriptFunction : Object {
    ScriptFunction(std::shared_ptr<ScriptInstance> i, const FuncDecl* d) : instance(std::move(i)), decl(d) {}
    std::shared_ptr<ScriptInstance> instance;
    const FuncDecl* decl;

    std::string type_name() const override { return "function"; }
    bool is_callable() const override { return true; }
    Value call(Interpreter& in, std::vector<Value>& args, SourceLoc loc) override;
    std::string to_text(Interpreter&) override { return "[function " + decl->name + "]"; }
};

class Interpreter {
public:
    struct Options {
        std::vector<std::string> search_paths;  // extra folders for import/new
        std::string storage_dir;                // empty: storage is kept in memory only
        // Scripts under this folder name their storage files by the path
        // inside it, so the folder can be renamed. Empty: by the full path.
        std::string storage_base;
        // The folder `file` works in, chosen by who runs the script. Empty:
        // one in storage_dir.
        std::string files_dir;
        std::uint32_t seed = 0;                 // 0: random seed
        // Scripts packed into a game executable (mindstone build), by path
        // relative to the main script's folder. When set, import and new
        // look only here, and paths start with kBundlePrefix.
        std::shared_ptr<const std::map<std::string, std::string>> files;
    };

    static constexpr const char* kBundlePrefix = "bundle:/";

    static constexpr int kMaxCallDepth = 215;  // SPEC 7.4

    Interpreter(Host& host, Options options);
    ~Interpreter();

    // Parses a file into a new main instance. Returns null on syntax errors.
    std::shared_ptr<ScriptInstance> load_main(const std::string& path, std::string_view text,
                                              Diagnostics& diags);
    // Creates an empty instance for the console.
    std::shared_ptr<ScriptInstance> make_console_instance();

    // Runs the instance's whole body once: one frame (SPEC 1.1).
    void run_frame(ScriptInstance& instance);
    // Runs one script chunk in the context of an instance (console).
    Value run_chunk(ScriptInstance& instance, std::unique_ptr<Script> chunk);
    Value eval_in(ScriptInstance& instance, const Expr& expr);

    // Globals provided by the standard library and the host. Lookup is
    // case-insensitive (SPEC 6.3).
    void set_global(const std::string& name, Value value);
    void set_dynamic_global(const std::string& name, std::function<Value()> getter);
    bool find_global(const std::string& name, Value& out) const;
    std::vector<std::string> global_names() const;  // sorted, lower case

    // Value semantics, shared with the natives.
    std::string to_text(const Value& v);
    bool truthy(const Value& v);
    bool equals(const Value& a, const Value& b, SourceLoc loc);  // the '=' operator
    bool same(const Value& a, const Value& b);                   // exact: Contains, IndexOf
    Value primitive_of(const Value& v);  // unwraps host objects with a plain value
    std::string type_of(const Value& v);
    Value call_value(const Value& callee, std::vector<Value>& args, SourceLoc loc);

    [[noreturn]] void fail(SourceLoc loc, const std::string& message) const;

    Host& host() { return host_; }
    Storage& storage() { return *storage_; }
    std::mt19937& rng() { return rng_; }
    const Options& options() const { return options_; }
    // The module whose code is running (for storage isolation and errors).
    const Module* current_module() const;
    // The name of a module's storage: see Options::storage_base.
    std::string storage_key(const std::string& module_path) const;
    // In a bundle, "script\tname" lines: scripts that were renamed after the
    // game was out, and the name their storage keeps.
    static constexpr char kSavesFile[] = ".saves";
    // The script instance whose code is running; null outside of a run.
    ScriptInstance* current_instance() const;
    // The main script's folder ("bundle:/..." inside a packaged game).
    const std::string& main_dir() const { return main_dir_; }
    // The folders searched by import and new for the running script, in order.
    std::vector<std::string> search_dirs() const;

    // Extensions that live as long as the interpreter (the Lua state). They
    // are destroyed first, while every script value still exists.
    void attach(const std::string& key, std::shared_ptr<void> ext) { attachments_[key] = std::move(ext); }
    std::shared_ptr<void> attachment(const std::string& key) const {
        auto it = attachments_.find(key);
        return it == attachments_.end() ? nullptr : it->second;
    }

    Value call_function(ScriptInstance& instance, const FuncDecl& decl, std::vector<Value>& args, SourceLoc loc);

private:
    enum class Flow { Normal, Break, Continue, Return };
    using Scope = std::unordered_map<std::string, Value>;
    struct Frame {
        ScriptInstance* instance;
        bool in_function;
        std::vector<Scope> scopes;
        Value result;
    };

    Host& host_;
    Options options_;
    std::unique_ptr<Storage> storage_;
    std::mt19937 rng_;
    std::vector<Frame> frames_;
    std::unordered_map<std::string, Value> globals_;  // lower-case keys
    std::unordered_map<std::string, std::function<Value()>> dynamic_globals_;
    std::unordered_map<std::string, std::shared_ptr<Module>> modules_;            // by path
    std::unordered_map<std::string, std::shared_ptr<ScriptInstance>> singletons_;  // import
    std::vector<std::weak_ptr<ScriptInstance>> instances_;  // all of them, to free cycles
    std::unordered_set<std::string> running_imports_;
    std::string main_dir_;
    std::map<std::string, std::string> saves_;  // from kSavesFile
    int call_depth_ = 0;
    std::map<std::string, std::shared_ptr<void>> attachments_;

    struct FrameGuard;

    std::shared_ptr<ScriptInstance> make_instance(const std::shared_ptr<Module>& mod);

    Flow exec_block(const Block& block);
    Flow exec(const Stmt& stmt);
    Flow exec_if(const IfStmt& s);
    Flow exec_for_range(const ForRange& s);
    Flow exec_for_each(const ForEach& s);
    void exec_var(const VarDecl& s);
    void assign(const Expr& target, Value value, SourceLoc loc);
    std::string render(const Template& t);

    Value eval(const Expr& e);
    Value eval_stored(const Expr& e);  // for a variable, an argument or an array
    Value eval_binary(const Binary& e);
    Value eval_call(const Call& e);
    Value lookup(const Ident& e);
    bool resolve(const std::string& name, Value& out);
    Value arith(BinaryOp op, const Value& a, const Value& b, SourceLoc loc);
    int compare(const Value& a, const Value& b, SourceLoc loc);  // < > <= >=

    std::shared_ptr<Module> load_module(const std::string& name, SourceLoc loc);
    std::shared_ptr<Module> load_bundle_module(const std::string& name, SourceLoc loc);
    std::shared_ptr<Module> parse_module(const std::string& name, const std::string& key, const std::string& text,
                                         SourceLoc loc);
    std::shared_ptr<ScriptInstance> import_module(const std::string& name, SourceLoc loc);
    std::shared_ptr<ScriptInstance> new_instance(const std::string& name, SourceLoc loc);
    void run_body(ScriptInstance& instance);

    Frame& frame() { return frames_.back(); }
    std::string display_path(const Module& m) const;
};

} // namespace stone
