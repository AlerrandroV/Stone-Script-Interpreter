#pragma once
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "stone/color.hpp"
#include "stone/interpreter.hpp"
#include "stone/screen.hpp"

namespace stone {

// Game settings, readable and writable from scripts through `config`
// (SPEC 15.1). Changes take effect on the next frame.
struct RuntimeConfig {
    int width = 80;
    int height = 24;
    std::string orientation = "horizontal";  // or "vertical"; used by mobile builds
    int fps = 30;
    std::string title;
    std::string background;  // "" = terminal default
    bool border = true;
};

// The ten custom input actions (SPEC 15.3).
class Keys {
public:
    static constexpr int kCount = 10;
    static const char* name(int action);

    void press(int action, double now, bool repeat);
    void release(int action);
    // Terminals without release events: a key counts as released once its
    // repeats stop arriving.
    void update(double now);
    void end_frame();  // clears the Begin/End flags
    std::string text() const;
    // Touch screens, gamepads and real keyboards report every release, so
    // there is nothing to guess (SPEC 15.3).
    void set_precise(bool p) { all_precise_ = p; }

private:
    // Auto-repeat starts 250-600 ms after a key goes down on common systems,
    // so a repeated press sooner than this is a separate tap.
    static constexpr double kTapGap = 0.25;

    struct State {
        bool held = false, begin = false, end = false;
        bool precise = false;    // this key has sent real release events
        bool repeating = false;  // auto-repeat has started
        double last = 0;
    };
    State s_[kCount];
    bool all_precise_ = false;
};

// Runs a script frame by frame and draws it: the host for `mindstone`.
class Runtime : public Host {
public:
    struct Options {
        RuntimeConfig config;
        std::vector<std::string> search_paths;
        std::string storage_dir;
        std::uint32_t seed = 0;
        bool console = false;  // prints go to stdout instead of the screen
    };
    struct Press {
        long frame;
        int action;
    };

    explicit Runtime(Options options);
    ~Runtime() override;

    bool load_file(const std::string& path, Diagnostics& diags);
    int run_headless(long frames, const std::vector<Press>& presses, std::ostream& out, std::ostream& err);

    void step();  // runs one frame and composes the screen
    const Screen& screen() const { return final_; }
    const std::vector<std::string>& errors() const { return errors_; }
    Interpreter& interpreter() { return *interp_; }
    ScriptInstance& main() { return *main_; }
    RuntimeConfig& config() { return cfg_; }
    long frame() const { return frame_; }
    void next_frame() { ++frame_; }
    void record_error(const RuntimeError& e);
    const std::string& last_error() const { return last_error_; }
    Keys& keys() { return keys_; }
    bool quit_requested() const { return quit_; }  // loc.Leave() or the user
    void request_quit() { quit_ = true; }

    void print(Interpreter&, const std::string& text, SourceLoc loc) override;
    void command(Interpreter&, const std::string& name, const std::string& args, SourceLoc loc) override;

private:
    struct PrintOp {
        int x, y;
        ColorSpec color;
        std::string text;
    };

    Options options_;
    RuntimeConfig cfg_;
    std::unique_ptr<Interpreter> interp_;
    std::shared_ptr<ScriptInstance> main_;
    Screen base_, final_;
    std::vector<PrintOp> prints_;
    int message_row_ = 0;
    Keys keys_;
    long frame_ = 0;
    bool quit_ = false;
    std::vector<std::string> errors_;  // unique messages, in order
    std::string last_error_;

    void register_globals();
    void compose();
};

} // namespace stone
