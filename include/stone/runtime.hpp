#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <ostream>
#include <unordered_map>
#include <string>
#include <utility>
#include <vector>

#include "stone/audio.hpp"
#include "stone/color.hpp"
#include "stone/http.hpp"
#include "stone/interpreter.hpp"
#include "stone/screen.hpp"
#include "stone/ui.hpp"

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
    // The screen takes the size of the terminal, window or page (SPEC 15.1).
    bool fit = false;
    int zoom = 1;  // with fit: character size, 1 to 4 (window and web)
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

// Named digital inputs (keyboard keys, gamepad buttons) with the edges of
// the current frame: Pressed and Released are true for one frame.
class ButtonSet {
public:
    void press(const std::string& name);
    void release(const std::string& name);
    void release_all();
    bool down(const std::string& name) const;
    bool pressed(const std::string& name) const;
    bool released(const std::string& name) const;
    std::vector<std::string> held() const;  // sorted
    void end_frame();

private:
    struct State {
        bool down = false, pressed = false, released = false;
    };
    std::unordered_map<std::string, State> s_;
};

// One game controller (SPEC 15.6).
struct Gamepad {
    enum Axis { LX, LY, RX, RY, L2, R2, kAxes };
    bool connected = false;
    std::string name;
    ButtonSet buttons;
    float axes[kAxes] = {0, 0, 0, 0, 0, 0};
};

// Fingers on a touch screen (SPEC 15.7). A finger keeps its slot from the
// moment it touches until it lifts. Positions are screen cells.
struct Touch {
    static constexpr int kSlots = 10;
    struct Finger {
        bool down = false, pressed = false, released = false;
        int x = -1, y = -1;    // current (or last) position
        int sx = -1, sy = -1;  // where it touched
    };
    Finger fingers[kSlots];
    int last_x = -1, last_y = -1;  // last position of any finger
};

// The mouse (SPEC 15.8): position in screen cells, buttons "left", "right"
// and "middle", and the wheel turned during the frame.
struct Mouse {
    bool present = false;  // a mouse event has arrived
    int x = -1, y = -1;
    ButtonSet buttons;
    int wheel = 0;
};

// Canonical input names (SPEC 15.6): lower case, with aliases resolved, so
// "Space", " " and "space" are the same key and "cross" is button "a".
std::string normalize_key_name(const std::string& name);
std::string normalize_button_name(const std::string& name);
int axis_index(const std::string& name);  // -1 if unknown

// Runs a script frame by frame and draws it: the host for `mindstone`.
class Runtime : public Host {
public:
    struct Options {
        RuntimeConfig config;
        std::vector<std::string> search_paths;
        std::string storage_dir;
        std::string storage_base;  // see Interpreter::Options::storage_base
        std::string files_dir;     // see Interpreter::Options::files_dir
        std::vector<std::string> args;  // sys.args
        std::uint32_t seed = 0;
        bool console = false;  // prints go to console_out instead of the screen
        std::ostream* console_out = nullptr;  // nullptr: stdout
        // A program without a screen: each print is a line here, without its
        // place and color, as soon as it is printed. See run_text.
        std::function<void(const std::string&)> text_out;
        // Shows the question and waits for a line, for sys.ReadLine; false if
        // there are no more. Only such a program has it.
        std::function<bool(const std::string& question, std::string& line)> text_in;
        std::string os;        // sys.os; empty means the build platform
        bool mobile = false;   // sys.isMobile (and not sys.isPC)
        // Scripts of a game executable; see Interpreter::Options::files.
        std::shared_ptr<const std::map<std::string, std::string>> files;
        bool web = false;  // the host is a web page: web.Open and others work
        int depth = 0;     // how many ui stages this runtime is inside of
    };
    struct Press {
        long frame;
        int action;
    };

    explicit Runtime(Options options);
    ~Runtime() override;

    bool load_file(const std::string& path, Diagnostics& diags);
    // Loads the main script from memory; `path` names it in errors.
    bool load_text(const std::string& path, const std::string& text, Diagnostics& diags);
    int run_headless(long frames, const std::vector<Press>& presses, std::ostream& out, std::ostream& err);

    // Runs the script once, or until the answers of `http` have come.
    int run_text(std::ostream& err);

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

    // Keyboard and gamepad events from the host, applied right away; the
    // frame's Pressed/Released edges and typed text clear after each step.
    static constexpr int kMaxGamepads = 4;
    void key_event(const std::string& name, bool down);
    void text_event(const std::string& utf8);
    void gamepad_connected(int index, bool connected, const std::string& name);
    void gamepad_button(int index, const std::string& name, bool down);
    void gamepad_axis(int index, int axis, float value);
    // Touch (SPEC 15.7): slot is the finger, x and y are screen cells.
    enum TouchAction { kTouchDown = 0, kTouchMove = 1, kTouchUp = 2, kTouchCancel = 3 };
    void touch_event(int action, int slot, int x, int y);
    void mouse_move(int x, int y);
    void mouse_button(const std::string& button, bool down);
    void mouse_wheel(int delta);  // positive: rolled up, away from the user

    // Sound (SPEC 14.3). The host plays what mixer() mixes. Until it says On,
    // each step drops one frame's worth, so sounds end at their time even
    // without a sound card. Waiting: there will be an output (`audio.available`).
    enum class AudioOutput { None, Waiting, On };
    void set_audio_output(AudioOutput output) { audio_output_ = output; }
    AudioOutput audio_output() const { return audio_output_; }
    Mixer& mixer() { return *mixer_; }
    // Keeps what each step drops, for `--audio FILE`.
    void record_audio() { recording_ = true; }
    const std::vector<std::int16_t>& recorded_audio() const { return recorded_; }

    // The network (SPEC 14.6). A host that has one says so before the script is
    // loaded, and serves http() after each frame.
    void set_network(bool available) { network_ = available; }
    bool network() const { return network_; }
    std::function<void()> serve_http;  // called after each frame, if set
    int downloads = 0;  // files http.Download has written: audio.Load reads again
    const std::shared_ptr<HttpClient>& http() const { return http_; }

    // Input state of the current frame, for the ui.
    const Options& options() const { return options_; }
    const ButtonSet& keyboard() const { return keyboard_; }
    const std::string& typed() const { return typed_; }
    const Touch& touch() const { return touch_; }
    const Mouse& mouse() const { return mouse_; }
    Ui& ui() { return *ui_; }

    // For a ui stage: this runtime sees the host's input. The keyboard only
    // when focused; the pointer inside the clip rectangle, moved by (ox, oy).
    void mirror_input(const Runtime& host, bool focused, int ox, int oy, int cx, int cy, int cw, int ch);

    // Room for the screen, in cells, used while config.fit is on.
    void set_view(int columns, int rows);

    // Web pages (SPEC 15.14). The page tells the address after '#'; what the
    // script asks for is taken after each frame: {"open", url}, {"copy",
    // text} or {"path", path}.
    void set_web_path(const std::string& path) { web_path_ = path; }
    // web.language: what the browser tells about the reader, as "pt-BR".
    void set_web_language(const std::string& tag) { web_language_ = tag; }
    // The host can put text in the clipboard: it asks for it after each step.
    void set_clipboard(bool available) { clipboard_ = available; }
    bool take_copied(std::string& text);  // false if sys.Copy was not called
    // Where draw.Bg and the pictures draw, below the ui and the prints.
    Screen& canvas() { return base_; }
    // The host lets the user choose where to save a file: it asks for it
    // after each step (sound.Export, file.Export).
    void set_export(bool available) { export_ = available; }
    bool export_file(const std::string& name, const std::string& bytes) override;  // false if the host cannot
    bool take_export(std::string& name, std::string& bytes);
    std::vector<std::pair<std::string, std::string>> take_requests() { return std::exchange(requests_, {}); }

    void print(Interpreter&, const std::string& text, SourceLoc loc) override;
    void command(Interpreter&, const std::string& name, const std::string& args, SourceLoc loc) override;

private:
    struct PrintOp {
        long long x, y;  // any int, plus the center of the screen
        ColorSpec color;
        std::string text;
    };

    Options options_;
    RuntimeConfig cfg_;
    std::shared_ptr<Mixer> mixer_ = std::make_shared<Mixer>();
    std::atomic<AudioOutput> audio_output_{AudioOutput::None};  // the output's thread sets it if it fails
    bool recording_ = false, audio_started_ = false;
    std::vector<std::int16_t> recorded_;
    double audio_owed_ = 0;  // part of a sample left from the last step
    std::shared_ptr<HttpClient> http_ = std::make_shared<HttpClient>();
    std::shared_ptr<HttpLibrary> http_library_;
    bool network_ = false;
    std::unique_ptr<Interpreter> interp_;
    std::shared_ptr<ScriptInstance> main_;
    Screen base_, final_;
    std::vector<PrintOp> prints_;
    int message_row_ = 0;
    Keys keys_;
    ButtonSet keyboard_;
    std::string typed_;
    Gamepad pads_[kMaxGamepads];
    Touch touch_;
    Mouse mouse_;
    int pointer_x_ = -1, pointer_y_ = -1;  // input.x/y: last mouse or touch
    long frame_ = 0;
    bool quit_ = false;
    std::vector<std::string> errors_;  // unique messages, in order
    std::string last_error_;

    std::unique_ptr<Ui> ui_;
    int view_w_ = 0, view_h_ = 0;
    std::string web_path_;
    std::string web_language_;
    std::vector<std::pair<std::string, std::string>> requests_;
    bool clipboard_ = false;
    bool export_ = false;
    std::pair<std::string, std::string> exported_;  // name and bytes; no name: nothing

    void register_globals();
    void print_line(const std::string& text);
    void drop_audio();
    void register_web();
    void compose();
};

// The `audio` global (src/audio_library.cpp).
void register_audio(Runtime& rt, const std::shared_ptr<Mixer>& mixer);

} // namespace stone
