// The web runtime: the interpreter compiled to WebAssembly with Emscripten.
// The page (web/shell.html) owns the canvas, the input events and the frame
// timer; this file runs the game and draws its screen into an RGBA buffer,
// with the same font, border and error line as the window runtime.
#include <emscripten/emscripten.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "stone/bundle.hpp"
#include "stone/color.hpp"
#include "stone/interpreter.hpp"
#include "stone/runtime.hpp"
#include "stone/value.hpp"

namespace stone {
namespace {

#include "font_data.inc"

constexpr int kCellW = 8, kCellH = 16;
constexpr float kStickDeadzone = 0.15f;
constexpr float kStickPress = 0.5f, kStickRelease = 0.35f;
const Rgb kBorderColor{90, 90, 90};

int glyph_index(char32_t ch) {
    const char32_t* end = kFontCodes + kFontGlyphs;
    const char32_t* it = std::lower_bound(kFontCodes, end, ch);
    return it != end && *it == ch ? static_cast<int>(it - kFontCodes) : -1;
}

// The ten `key` actions by KeyboardEvent.code (the key's place, whatever the
// layout), same keys as the window and the terminal.
int action_for_code(const std::string& code) {
    static const std::unordered_map<std::string, int> m = {
        {"ArrowLeft", 0}, {"KeyA", 0}, {"ArrowRight", 1}, {"KeyD", 1}, {"ArrowUp", 2},   {"KeyW", 2},
        {"ArrowDown", 3}, {"KeyS", 3}, {"Enter", 4},      {"NumpadEnter", 4}, {"Space", 4}, {"KeyX", 5},
        {"KeyQ", 6},      {"KeyE", 7}, {"KeyZ", 8},       {"KeyC", 9},
    };
    auto it = m.find(code);
    return it == m.end() ? -1 : it->second;
}

int action_for_button(const std::string& b) {
    static const std::unordered_map<std::string, int> m = {
        {"left", 0}, {"right", 1}, {"up", 2}, {"down", 3}, {"a", 4},
        {"b", 5},    {"x", 6},     {"y", 7},  {"l1", 8},   {"r1", 9},
    };
    auto it = m.find(b);
    return it == m.end() ? -1 : it->second;
}

struct Pad {
    float axes[6] = {};
    bool l2 = false, r2 = false;
    std::set<int> stick;
};

class Game {
public:
    std::map<std::string, std::string> files;
    std::unique_ptr<Runtime> rt;
    std::string load_errors;
    std::vector<unsigned char> pixels;
    int grid_w = 0, grid_h = 0, border = 0;
    double now = 0;
    std::string web_path;
    std::string web_language;
    int view_w = 0, view_h = 0;

    // Room on the page, in cells, border included.
    void set_view(int w, int h) {
        view_w = w;
        view_h = h;
        if (!rt) return;
        const int edge = rt->config().border ? 2 : 0;
        rt->set_view(w - edge, h - edge);
    }

    bool start(const std::string& main, const std::string& name, const std::string& storage_dir, bool mobile) {
        load_errors.clear();
        Runtime::Options o;
        o.storage_dir = storage_dir;
        o.os = "Web";
        o.mobile = mobile;
        o.web = true;
        o.files = std::make_shared<const std::map<std::string, std::string>>(files);
        try {
            rt = std::make_unique<Runtime>(o);
            rt->keys().set_precise(true);
            rt->set_audio_output(Runtime::AudioOutput::Waiting);
            rt->set_export(true);
            rt->set_network(true);
            rt->set_web_path(web_path);
            rt->set_web_language(web_language);
            if (view_w > 0) set_view(view_w, view_h);
            Diagnostics diags(main);
            if (!rt->load_text(Interpreter::kBundlePrefix + main, files.at(main), diags)) {
                for (const auto& d : diags.items()) {
                    load_errors += main + ":" + std::to_string(d.loc.line) + ":" + std::to_string(d.loc.col) + ": " +
                                   d.message + "\n";
                }
                rt.reset();
                return false;
            }
        } catch (const std::exception& e) {
            load_errors = e.what();
            rt.reset();
            return false;
        }
        if (rt->config().title.empty() || rt->config().title == main) rt->config().title = name;
        return true;
    }

    enum { kSame = 0, kDrawn = 1, kResized = 2 };
    // Draws the screen, unless it is the same as the last one drawn.
    int render() {
        const RuntimeConfig& cfg = rt->config();
        const std::string extra = cfg.background + (cfg.border ? "|1|" : "|0|") + rt->last_error();
        if (!pixels.empty() && extra == drawn_extra_ && rt->screen() == drawn_) return kSame;
        drawn_ = rt->screen();
        drawn_extra_ = extra;
        border = cfg.border ? 1 : 0;
        const Screen& screen = rt->screen();
        const int w = screen.width() + 2 * border, h = screen.height() + 2 * border;
        const bool resized = w != grid_w || h != grid_h;
        grid_w = w;
        grid_h = h;
        const int pw = w * kCellW, ph = h * kCellH;
        pixels.assign(static_cast<std::size_t>(pw) * ph * 4, 255);
        const Rgb background = parse_rgb(cfg.background).value_or(Rgb{0, 0, 0});
        auto fill = [&](int x0, int y0, int x1, int y1, Rgb c) {
            for (int y = y0; y < y1; ++y) {
                unsigned char* p = &pixels[(static_cast<std::size_t>(y) * pw + x0) * 4];
                for (int x = x0; x < x1; ++x, p += 4) {
                    p[0] = c.r;
                    p[1] = c.g;
                    p[2] = c.b;
                }
            }
        };
        auto glyph = [&](int col, int row, char32_t ch, Rgb fg) {
            if (ch == U' ' || ch < 0x20 || col < 0 || row < 0 || col >= grid_w || row >= grid_h) return;
            const bool block = is_block(ch);  // a picture: square dots that fill the character
            const int g = glyph_index(ch);
            for (int y = 0; y < kCellH; ++y) {
                for (int x = 0; x < kCellW; ++x) {
                    bool on = block  ? block_dot(ch, x / 4, y / 4)
                              : g >= 0 ? (kFontBits[g][y] & (0x80 >> x)) != 0
                                       : y >= 3 && y < 13 && x >= 1 && x < 7 && (y == 3 || y == 12 || x == 1 || x == 6);
                    if (!on) continue;
                    unsigned char* p =
                        &pixels[(static_cast<std::size_t>(row * kCellH + y) * pw + col * kCellW + x) * 4];
                    p[0] = fg.r;
                    p[1] = fg.g;
                    p[2] = fg.b;
                }
            }
        };
        fill(0, 0, pw, ph, background);
        for (int y = 0; y < screen.height(); ++y) {
            for (int x = 0; x < screen.width(); ++x) {
                const Cell& c = screen.at(x, y);
                const int px = (x + border) * kCellW, py = (y + border) * kCellH;
                if (c.has_bg) fill(px, py, px + kCellW, py + kCellH, c.bg);
                glyph(x + border, y + border, c.ch, c.fg);
            }
        }
        if (border) {
            const int sw = screen.width(), sh = screen.height();
            glyph(0, 0, U'┌', kBorderColor);
            glyph(sw + 1, 0, U'┐', kBorderColor);
            glyph(0, sh + 1, U'└', kBorderColor);
            glyph(sw + 1, sh + 1, U'┘', kBorderColor);
            for (int x = 1; x <= sw; ++x) {
                glyph(x, 0, U'─', kBorderColor);
                glyph(x, sh + 1, U'─', kBorderColor);
            }
            for (int y = 1; y <= sh; ++y) {
                glyph(0, y, U'│', kBorderColor);
                glyph(sw + 1, y, U'│', kBorderColor);
            }
        }
        if (!rt->last_error().empty()) {
            std::u32string text = utf8_decode(" erro: " + rt->last_error() + " ");
            if (static_cast<int>(text.size()) > grid_w) text.resize(static_cast<std::size_t>(grid_w));
            const int row = grid_h - 1;
            fill(0, row * kCellH, static_cast<int>(text.size()) * kCellW, (row + 1) * kCellH, Rgb{120, 20, 20});
            for (std::size_t i = 0; i < text.size(); ++i) glyph(static_cast<int>(i), row, text[i], Rgb{255, 230, 230});
        }
        return resized ? kResized : kDrawn;
    }

    // Image pixels to a screen cell, clamped like the other runtimes.
    void cell(double px, double py, int& x, int& y) const {
        const Screen& s = rt->screen();
        x = std::clamp(static_cast<int>(std::floor(px / kCellW)) - border, 0, std::max(0, s.width() - 1));
        y = std::clamp(static_cast<int>(std::floor(py / kCellH)) - border, 0, std::max(0, s.height() - 1));
    }

    void action(int a, const std::string& source, bool down) {
        if (a < 0) return;
        auto& s = sources_[a];
        const bool was = !s.empty();
        if (down) s.insert(source);
        else s.erase(source);
        if (!was && !s.empty()) rt->keys().press(a, now, false);
        if (was && s.empty()) rt->keys().release(a);
    }

    void key(const std::string& name, const std::string& code, bool down, bool repeat) {
        const std::string n = name.empty() ? std::string() : normalize_key_name(name);
        if (!n.empty()) {
            if (down && keys_down_.insert(n).second) rt->key_event(n, true);
            if (!down && keys_down_.erase(n)) rt->key_event(n, false);
        }
        if (!repeat) action(action_for_code(code), "key:" + code, down);
    }

    void pad_button(int slot, const std::string& name, bool down) {
        rt->gamepad_button(slot, name, down);
        action(action_for_button(name), "pad" + std::to_string(slot) + ":" + name, down);
    }

    void pad_axis(int slot, int index, float v) {
        if (slot < 0 || slot >= Runtime::kMaxGamepads || index < 0 || index > 5) return;
        Pad& p = pads_[slot];
        const bool trigger = index == Gamepad::L2 || index == Gamepad::R2;
        v = std::clamp(v, -1.0f, 1.0f);
        if (!trigger && std::fabs(v) < kStickDeadzone) v = 0;
        rt->gamepad_axis(slot, index, v);
        if (trigger) {
            bool& held = index == Gamepad::L2 ? p.l2 : p.r2;
            const bool now_held = held ? v > 0.35f : v > 0.5f;
            if (now_held != held) {
                held = now_held;
                rt->gamepad_button(slot, index == Gamepad::L2 ? "l2" : "r2", held);
            }
            return;
        }
        p.axes[index] = v;
        std::set<int> stick;
        auto dir = [&](float value, int negative, int positive) {
            if (value <= -kStickPress || (value <= -kStickRelease && p.stick.count(negative))) stick.insert(negative);
            else if (value >= kStickPress || (value >= kStickRelease && p.stick.count(positive))) stick.insert(positive);
        };
        dir(p.axes[Gamepad::LX], 0, 1);
        dir(p.axes[Gamepad::LY], 2, 3);
        const std::string source = "stick" + std::to_string(slot);
        for (int a = 0; a < 4; ++a) {
            const bool want = stick.count(a) > 0, had = p.stick.count(a) > 0;
            if (want != had) action(a, source, want);
        }
        p.stick = stick;
    }

    void pad_connected(int slot, bool connected, const std::string& name) {
        if (slot < 0 || slot >= Runtime::kMaxGamepads) return;
        if (!connected) {
            for (int a = 0; a < Keys::kCount; ++a) {
                for (const std::string& prefix : {"pad" + std::to_string(slot) + ":", "stick" + std::to_string(slot)}) {
                    for (auto it = sources_[a].begin(); it != sources_[a].end();) {
                        if (it->rfind(prefix, 0) == 0) {
                            const std::string s = *it++;
                            action(a, s, false);
                        } else {
                            ++it;
                        }
                    }
                }
            }
            pads_[slot] = Pad{};
        }
        rt->gamepad_connected(slot, connected, name);
    }

    void release_all() {
        for (const std::string& k : keys_down_) rt->key_event(k, false);
        keys_down_.clear();
        for (int a = 0; a < Keys::kCount; ++a) {
            if (!sources_[a].empty()) rt->keys().release(a);
            sources_[a].clear();
        }
        rt->touch_event(Runtime::kTouchCancel, 0, 0, 0);
        for (const char* b : {"left", "middle", "right"}) rt->mouse_button(b, false);
    }

private:
    Screen drawn_;
    std::string drawn_extra_;
    std::array<std::set<std::string>, Keys::kCount> sources_;
    std::set<std::string> keys_down_;
    std::array<Pad, Runtime::kMaxGamepads> pads_{};
};

Game game;
std::string text_result;

} // namespace
} // namespace stone

using stone::game;

// Called from the page (web/shell.html). Strings are UTF-8.
extern "C" {

EMSCRIPTEN_KEEPALIVE void ms_add_file(const char* name, const unsigned char* data, int size) {
    game.files[name].assign(reinterpret_cast<const char*>(data), static_cast<std::size_t>(size));
}

// The bytes of a game made with `mindstone build` (the bundle and trailer).
// Returns its name, or "" (see ms_errors).
EMSCRIPTEN_KEEPALIVE const char* ms_add_bundle(const unsigned char* data, int size) {
    stone::Bundle b;
    std::string error;
    stone::game.load_errors.clear();
    if (!stone::decode_bundle(std::string(reinterpret_cast<const char*>(data), static_cast<std::size_t>(size)), b,
                              error)) {
        stone::game.load_errors = error.empty() ? "pacote do jogo inválido" : error;
        stone::text_result.clear();
        return stone::text_result.c_str();
    }
    game.files = b.files;
    stone::text_result = b.name + "\n" + b.main;
    return stone::text_result.c_str();
}

// mobile: a touch screen is the main input (sys.isMobile).
EMSCRIPTEN_KEEPALIVE int ms_start(const char* main, const char* name, const char* storage_dir, int mobile) {
    return game.start(main, name, storage_dir, mobile != 0) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE const char* ms_errors() { return game.load_errors.c_str(); }

EMSCRIPTEN_KEEPALIVE void ms_step(double now) {
    game.now = now;
    game.rt->step();
}

EMSCRIPTEN_KEEPALIVE int ms_render() { return game.render(); }
EMSCRIPTEN_KEEPALIVE unsigned char* ms_pixels() { return game.pixels.data(); }
EMSCRIPTEN_KEEPALIVE int ms_image_width() { return game.grid_w * stone::kCellW; }
EMSCRIPTEN_KEEPALIVE int ms_image_height() { return game.grid_h * stone::kCellH; }
EMSCRIPTEN_KEEPALIVE int ms_fps() { return std::max(1, game.rt->config().fps); }
EMSCRIPTEN_KEEPALIVE int ms_fit() { return game.rt->config().fit ? game.rt->config().zoom : 0; }
EMSCRIPTEN_KEEPALIVE void ms_set_view(int columns, int rows) { game.set_view(columns, rows); }
EMSCRIPTEN_KEEPALIVE int ms_vertical() { return game.rt->config().orientation == "vertical" ? 1 : 0; }
EMSCRIPTEN_KEEPALIVE int ms_quit() { return game.rt->quit_requested() ? 1 : 0; }

EMSCRIPTEN_KEEPALIVE const char* ms_title() {
    stone::text_result = game.rt->config().title;
    return stone::text_result.c_str();
}

EMSCRIPTEN_KEEPALIVE void ms_key(const char* name, const char* code, int down, int repeat, double now) {
    game.now = now;
    game.key(name, code, down != 0, repeat != 0);
}

EMSCRIPTEN_KEEPALIVE void ms_text(const char* text) { game.rt->text_event(text); }

EMSCRIPTEN_KEEPALIVE void ms_pad_connected(int slot, int connected, const char* name) {
    game.pad_connected(slot, connected != 0, name);
}

EMSCRIPTEN_KEEPALIVE void ms_pad_button(int slot, const char* name, int down, double now) {
    game.now = now;
    game.pad_button(slot, name, down != 0);
}

EMSCRIPTEN_KEEPALIVE void ms_pad_axis(int slot, int axis, float value, double now) {
    game.now = now;
    game.pad_axis(slot, axis, value);
}

// What the script asked of the page (Runtime::take_requests): pairs of kind
// and text, each ended by U+0001.
EMSCRIPTEN_KEEPALIVE const char* ms_requests() {
    stone::text_result.clear();
    for (const auto& [kind, text] : game.rt->take_requests()) stone::text_result += kind + "\x01" + text + "\x01";
    return stone::text_result.c_str();
}

// A file for the user to keep (sound.Export): its name, or "" if there is
// none, and then its bytes, which last until the next call.
static std::string export_bytes;
EMSCRIPTEN_KEEPALIVE const char* ms_export() {
    std::string name;
    export_bytes.clear();
    game.rt->take_export(name, export_bytes);
    stone::text_result = name;
    return stone::text_result.c_str();
}
EMSCRIPTEN_KEEPALIVE const char* ms_export_bytes() { return export_bytes.data(); }
EMSCRIPTEN_KEEPALIVE int ms_export_size() { return static_cast<int>(export_bytes.size()); }

// The network (Runtime::http): ms_http_take gives the id of the next request,
// or 0, and the others its parts, which last until the next one. Headers are
// names and values, each ended by U+0001.
static stone::HttpRequest http_request;
EMSCRIPTEN_KEEPALIVE int ms_http_take() { return game.rt->http()->take(http_request) ? http_request.id : 0; }
EMSCRIPTEN_KEEPALIVE const char* ms_http_method() { return http_request.method.c_str(); }
EMSCRIPTEN_KEEPALIVE const char* ms_http_url() { return http_request.url.c_str(); }
EMSCRIPTEN_KEEPALIVE const char* ms_http_headers() {
    stone::text_result.clear();
    for (const auto& [name, value] : http_request.headers) stone::text_result += name + "\x01" + value + "\x01";
    return stone::text_result.c_str();
}
EMSCRIPTEN_KEEPALIVE const char* ms_http_body() { return http_request.body.data(); }
EMSCRIPTEN_KEEPALIVE int ms_http_body_size() { return static_cast<int>(http_request.body.size()); }
// A request to stop, or 0.
EMSCRIPTEN_KEEPALIVE int ms_http_cancelled() {
    static std::vector<int> ids;
    if (ids.empty()) ids = game.rt->http()->take_cancelled();
    if (ids.empty()) return 0;
    const int id = ids.back();
    ids.pop_back();
    return id;
}
EMSCRIPTEN_KEEPALIVE void ms_http_finish(int id, int status, const char* headers, const char* body, int size, const char* error) {
    stone::HttpResponse r;
    r.status = status;
    r.error = error;
    r.body.assign(body, static_cast<std::size_t>(size));
    std::string name;
    bool named = false;
    for (std::string part; *headers; ++headers) {
        if (*headers != '\x01') {
            part += *headers;
            continue;
        }
        if (named) r.headers.emplace_back(name, part);
        else name = part;
        named = !named;
        part.clear();
    }
    game.rt->http()->finish(id, std::move(r));
}

EMSCRIPTEN_KEEPALIVE void ms_set_path(const char* path) {
    game.web_path = path;
    if (game.rt) game.rt->set_web_path(path);
}

// The language of the browser, before ms_start.
EMSCRIPTEN_KEEPALIVE void ms_set_language(const char* tag) { game.web_language = tag; }

// What is under the pointer: 0 nothing, 1 something to click, 2 a text field.
EMSCRIPTEN_KEEPALIVE int ms_target(double px, double py) {
    int x, y;
    game.cell(px, py, x, y);
    return game.rt->ui().input_at(x, y) ? 2 : game.rt->ui().clickable_at(x, y) ? 1 : 0;
}

// 1 while a text field has the keyboard.
EMSCRIPTEN_KEEPALIVE int ms_field() { return game.rt->ui().field_focused() ? 1 : 0; }

// x and y are in image pixels (see ms_image_width).
EMSCRIPTEN_KEEPALIVE void ms_touch(int action, int slot, double px, double py) {
    int x, y;
    game.cell(px, py, x, y);
    game.rt->touch_event(action, slot, x, y);
}

EMSCRIPTEN_KEEPALIVE void ms_mouse_move(double px, double py) {
    int x, y;
    game.cell(px, py, x, y);
    game.rt->mouse_move(x, y);
}

EMSCRIPTEN_KEEPALIVE void ms_mouse_button(const char* button, int down) { game.rt->mouse_button(button, down != 0); }
EMSCRIPTEN_KEEPALIVE void ms_mouse_wheel(int delta) { game.rt->mouse_wheel(delta); }
EMSCRIPTEN_KEEPALIVE void ms_release_all() { game.release_all(); }

// Sound (SPEC 14.3): once something has played, the page opens the output and
// takes `frames` stereo frames at a time, up to 1024. Outputs: see
// Runtime::AudioOutput.
EMSCRIPTEN_KEEPALIVE int ms_audio_used() { return game.rt->mixer().used() ? 1 : 0; }
EMSCRIPTEN_KEEPALIVE void ms_audio_output(int output) {
    game.rt->set_audio_output(static_cast<stone::Runtime::AudioOutput>(output));
}
EMSCRIPTEN_KEEPALIVE const std::int16_t* ms_mix(int frames) {
    static std::int16_t piece[2 * 1024];
    game.rt->mixer().mix(piece, static_cast<std::size_t>(std::clamp(frames, 0, 1024)));
    return piece;
}

// Found by `mindstone build` in the page; read here so it stays.
EMSCRIPTEN_KEEPALIVE const char* ms_runtime_tag() { return "mindstone-web-runtime-v1"; }

} // extern "C"
