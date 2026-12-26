#include "stone/terminal_runner.hpp"
#include "stone/audio_output.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>
#include <unordered_map>

#include "stone/crypto.hpp"
#include "stone/terminal.hpp"

namespace stone {

namespace {

// SPEC 15.3: terminal keys for the ten actions.
int action_for_key(int key) {
    switch (key) {
        case kKeyLeft: case 'a': return 0;
        case kKeyRight: case 'd': return 1;
        case kKeyUp: case 'w': return 2;
        case kKeyDown: case 's': return 3;
        case kKeyEnter: case ' ': return 4;
        case 'x': return 5;
        case 'q': return 6;
        case 'e': return 7;
        case 'z': return 8;
        case 'c': return 9;
        default: return -1;
    }
}

// Name of a terminal key for the `keyboard` namespace (SPEC 15.6).
std::string key_name(int key) {
    switch (key) {
        case kKeyUp: return "up";
        case kKeyDown: return "down";
        case kKeyLeft: return "left";
        case kKeyRight: return "right";
        case kKeyEnter: return "enter";
        case 9: return "tab";
        case 127: return "backspace";
        default: break;
    }
    if (key < 32 || key >= 0x110000) return "";
    std::string s;
    utf8_append(s, static_cast<char32_t>(key));
    return normalize_key_name(s);
}

// Most terminals never report key releases. Like Keys::update, a key
// counts as released once its auto-repeat stops (SPEC 15.3).
class HeldKeys {
public:
    void press(Runtime& rt, const std::string& name, double now, bool repeat) {
        State& k = keys_[name];
        if (!k.held) {
            rt.key_event(name, true);
            k.held = true;
            k.repeating = repeat;
        } else if (!k.precise && !k.repeating && !repeat && now - k.last < kTapGap) {
            // Auto-repeat never starts this fast: this is a second tap.
            rt.key_event(name, false);
            rt.key_event(name, true);
        } else {
            k.repeating = true;
        }
        k.last = now;
    }
    void release(Runtime& rt, const std::string& name) {
        State& k = keys_[name];
        k.precise = true;
        if (k.held) rt.key_event(name, false);
        k.held = false;
    }
    void update(Runtime& rt, double now) {
        for (auto& [name, k] : keys_) {
            if (!k.held || k.precise) continue;
            if (now - k.last > (k.repeating ? 0.12 : 0.6)) {
                rt.key_event(name, false);
                k.held = false;
            }
        }
    }

private:
    static constexpr double kTapGap = 0.25;  // same rule as Keys
    struct State {
        bool held = false, precise = false, repeating = false;
        double last = 0;
    };
    std::unordered_map<std::string, State> keys_;
};

} // namespace

// SPEC 15.8: mouse reports become mouse events in screen cells (a pointer
// outside the screen counts as its nearest edge). The left button also acts
// as finger 0 of the touch screen, so games made for touch work with a mouse.
static void handle_mouse(Runtime& rt, const std::vector<MouseEvent>& events, const Renderer& renderer) {
    static const char* const names[] = {"left", "middle", "right"};
    const int w = rt.screen().width(), h = rt.screen().height();
    for (const MouseEvent& ev : events) {
        const int x = std::clamp(ev.x - renderer.origin_x(), 0, std::max(0, w - 1));
        const int y = std::clamp(ev.y - renderer.origin_y(), 0, std::max(0, h - 1));
        rt.mouse_move(x, y);
        switch (ev.type) {
            case MouseEvent::Wheel: rt.mouse_wheel(ev.wheel); break;
            case MouseEvent::Press:
                if (ev.button < 3) rt.mouse_button(names[ev.button], true);
                if (ev.button == 0) rt.touch_event(Runtime::kTouchDown, 0, x, y);
                break;
            case MouseEvent::Release:
                if (ev.button < 3) rt.mouse_button(names[ev.button], false);
                if (ev.button == 0) rt.touch_event(Runtime::kTouchUp, 0, x, y);
                break;
            case MouseEvent::Move: rt.touch_event(Runtime::kTouchMove, 0, x, y); break;
        }
    }
}

int run_in_terminal(Runtime& rt) {
    Terminal term;
    if (!term.open()) {
        std::cerr << "mindstone: this needs an interactive terminal (use --frames N to run without one)\n";
        return 1;
    }
    Renderer renderer;
    HeldKeys held;
    std::string title, copied;
    rt.set_clipboard(true);
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    auto next = start;
    AudioOutput audio(rt);
    while (!rt.quit_requested()) {
        const double now = std::chrono::duration<double>(clock::now() - start).count();
        for (const auto& ev : term.poll()) {
            if (ev.key == kKeyEscape || ev.key == kKeyCtrlC) {
                rt.request_quit();
                break;
            }
            const std::string name = key_name(ev.key);
            if (!name.empty()) {
                if (ev.type == KeyEvent::Release) {
                    held.release(rt, name);
                } else {
                    held.press(rt, name, now, ev.type == KeyEvent::Repeat);
                    if (ev.key >= 32 && ev.key < 0x110000 && ev.key != 127) {
                        std::string text;
                        utf8_append(text, static_cast<char32_t>(ev.key));
                        rt.text_event(text);
                    }
                }
            }
            int a = action_for_key(ev.key);
            if (a < 0) continue;
            if (ev.type == KeyEvent::Release) rt.keys().release(a);
            else rt.keys().press(a, now, ev.type == KeyEvent::Repeat);
        }
        if (rt.quit_requested()) break;
        handle_mouse(rt, term.take_mouse(), renderer);
        rt.keys().update(now);
        held.update(rt, now);
        if (term.take_resized()) renderer.invalidate();

        if (rt.config().fit) {
            int cols = 0, rows = 0;
            term.size(cols, rows);
            const int edge = rt.config().border ? 2 : 0;
            rt.set_view(cols - edge, rows - edge - 1);  // the last row is the status bar
        }
        rt.step();
        audio.update();
        // OSC 52: the terminal puts the text in the clipboard, over ssh too.
        if (rt.take_copied(copied)) term.write("\x1b]52;c;" + crypto::base64_encode(copied) + "\x07");

        const RuntimeConfig& cfg = rt.config();
        if (cfg.title != title) {
            title = cfg.title;
            term.set_title(title);
        }
        Renderer::Layout layout;
        term.size(layout.cols, layout.rows);
        layout.border = cfg.border;
        layout.background = cfg.background;
        std::string status = rt.last_error().empty() ? "Esc: sair  ·  setas/WASD  ·  Enter/Espaço  ·  x z c q e"
                                                     : "erro: " + rt.last_error();
        term.write(renderer.render(rt.screen(), layout, status, term.truecolor()));

        next += std::chrono::microseconds(1000000 / std::max(1, cfg.fps));
        const auto now_tp = clock::now();
        if (next < now_tp) next = now_tp;  // running late: do not try to catch up
        std::this_thread::sleep_until(next);
    }
    term.close();
    const auto& errors = rt.errors();
    if (!errors.empty()) {
        std::cerr << "mindstone: " << errors.size() << " runtime error(s):\n";
        for (const auto& e : errors) std::cerr << "  " << e << '\n';
    }
    return 0;
}

} // namespace stone
