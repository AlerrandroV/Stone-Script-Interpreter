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
#include "stone/bytecode.hpp"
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

    // A name its code uses, numbered by its place here.
    struct Symbol {
        std::string name;
        const FuncDecl* function = nullptr;
        // Where the global of that name was, in the version of Interpreter::globals_.
        std::uint32_t version = 0;
        const Value* global = nullptr;
        const std::function<Value()>* getter = nullptr;
    };
    std::vector<Symbol> symbols;
    int declarations = 0;  // `var` statements outside of functions

    void add_script(std::unique_ptr<Script> s);  // also registers its functions
    int symbol(const std::string& name);         // its number, a new one if needed
    int find_symbol(const std::string& name) const;  // or -1
    const FuncDecl* function(const std::string& name) const;  // or null

private:
    std::unordered_map<std::string, int> numbers_;
};

// The variables of an instance, by symbol of its module.
class Variables {
public:
    explicit Variables(std::shared_ptr<Module> m) : module_(std::move(m)) {}

    // Null if there is no such variable, or its `var` has not run yet.
    Value* at(int symbol) {
        const auto i = static_cast<std::size_t>(symbol);
        return i < values_.size() && !values_[i].is_unset() ? &values_[i] : nullptr;
    }
    Value* find(const std::string& name);
    void set(int symbol, Value value);
    void set(const std::string& name, Value value) { set(module_->symbol(name), std::move(value)); }
    void erase(const std::string& name);
    void clear() { std::vector<Value>().swap(values_); }
    std::vector<std::pair<std::string, Value>> list() const;  // in the order of the code

private:
    std::shared_ptr<Module> module_;
    std::vector<Value> values_;
};

// One running copy of a module: the main script, an `import` singleton or a
// `new` object (SPEC 10). Its members are its script variables and functions.
struct ScriptInstance : Object {
    explicit ScriptInstance(const std::shared_ptr<Module>& m) : module(m), vars(m) {}

    std::shared_ptr<Module> module;
    Variables vars;
    std::vector<bool> declared;  // the `var` statements that ran (SPEC 6.1: once)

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
    struct Frame {
        ScriptInstance* instance;
    };
    // The registers of the running functions, in blocks that never move.
    struct Registers {
        std::vector<std::vector<Value>> blocks;
        std::size_t block = 0, used = 0;
    };

    Host& host_;
    Options options_;
    std::unique_ptr<Storage> storage_;
    std::mt19937 rng_;
    std::vector<Frame> frames_;
    Registers registers_;
    std::vector<std::vector<Value>> spare_args_;  // kept to call natives without allocating
    std::string text_;                            // the same, for prints
    std::uint32_t globals_version_ = 1;           // changes with the two maps below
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
    struct Arguments;
    struct Window;

    std::shared_ptr<ScriptInstance> make_instance(const std::shared_ptr<Module>& mod);

    // vm.cpp. False if a `return` ended the script.
    bool run(ScriptInstance& instance, const Code& code, Value* args, int count, Value& result);
    Value call_script(ScriptInstance& instance, const FuncDecl& decl, Value* args, int count, SourceLoc loc);
    Value run_site(ScriptInstance& instance, const Code& code, Site& site, Value* regs, SourceLoc loc);
    void operate(Value& out, Op op, const Value& x, const Value& y, const Binary* from, SourceLoc loc);
    void index(Value& out, const Value& object, const Value& index, SourceLoc loc);
    void set_index(const Value& object, const Value& index, const Value& value, SourceLoc loc);
    void assign(ScriptInstance& instance, int sym, Value value, SourceLoc loc);
    Value increment(const Value& v, int delta, SourceLoc loc);
    std::string render(const std::vector<TextPart>& parts, const Code& code, const Value* regs);
    bool resolve(ScriptInstance& instance, int sym, Value& out);
    Value lookup(ScriptInstance& instance, int sym);
    void settle(Value& v);  // for a variable, an argument or an array
    Value arith(BinaryOp op, const Value& a, const Value& b, SourceLoc loc);
    int compare(const Value& a, const Value& b, SourceLoc loc);  // < > <= >=

    std::shared_ptr<Module> load_module(const std::string& name, SourceLoc loc);
    std::shared_ptr<Module> load_bundle_module(const std::string& name, SourceLoc loc);
    std::shared_ptr<Module> parse_module(const std::string& name, const std::string& key, const std::string& text,
                                         SourceLoc loc);
    std::shared_ptr<ScriptInstance> import_module(const std::string& name, SourceLoc loc);
    std::shared_ptr<ScriptInstance> new_instance(const std::string& name, SourceLoc loc);
    std::string display_path(const Module& m) const;
};

} // namespace stone
