#include "stone/window_runner.hpp"
#include "stone/audio_output.hpp"

#ifndef MINDSTONE_HAVE_WINDOW

namespace stone {

bool window_runtime_built() { return false; }

int run_in_window(Runtime&, const WindowOptions&, std::string& error) {
    error = "este mindstone foi compilado sem a janela (MINDSTONE_WINDOW=OFF)";
    return -1;
}

} // namespace stone

#else

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <thread>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "stone/value.hpp"

namespace stone {

namespace {

#include "font_data.inc"

constexpr int kCellW = 8, kCellH = 16;  // font pixels per cell
constexpr int kAtlasCols = 64;
constexpr float kStickDeadzone = 0.15f;
constexpr float kStickPress = 0.5f, kStickRelease = 0.35f;
const Rgb kBorderColor{90, 90, 90};

// Index of a character in the font, or -1.
int glyph_index(char32_t ch) {
    const char32_t* end = kFontCodes + kFontGlyphs;
    const char32_t* it = std::lower_bound(kFontCodes, end, ch);
    return it != end && *it == ch ? static_cast<int>(it - kFontCodes) : -1;
}

// The ten `key` actions, same keys as the terminal and the Android app.
int action_for_key(SDL_Keycode k) {
    switch (k) {
        case SDLK_LEFT: case SDLK_A: return 0;
        case SDLK_RIGHT: case SDLK_D: return 1;
        case SDLK_UP: case SDLK_W: return 2;
        case SDLK_DOWN: case SDLK_S: return 3;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: return 4;
        case SDLK_X: return 5;
        case SDLK_Q: return 6;
        case SDLK_E: return 7;
        case SDLK_Z: return 8;
        case SDLK_C: return 9;
        default: return -1;
    }
}

int action_for_button(const std::string& b) {
    static const std::unordered_map<std::string, int> m = {
        {"left", 0}, {"right", 1}, {"up", 2}, {"down", 3}, {"a", 4},
        {"b", 5},    {"x", 6},     {"y", 7},  {"l1", 8},   {"r1", 9},
    };
    auto it = m.find(b);
    return it == m.end() ? -1 : it->second;
}

// Name of a key for `keyboard` (SPEC 15.6), or "".
std::string key_name(SDL_Keycode k) {
    switch (k) {
        case SDLK_RETURN: case SDLK_KP_ENTER: return "enter";
        case SDLK_ESCAPE: return "escape";
        case SDLK_TAB: return "tab";
        case SDLK_BACKSPACE: return "backspace";
        case SDLK_DELETE: return "delete";
        case SDLK_INSERT: return "insert";
        case SDLK_HOME: return "home";
        case SDLK_END: return "end";
        case SDLK_PAGEUP: return "pageup";
        case SDLK_PAGEDOWN: return "pagedown";
        case SDLK_UP: return "up";
        case SDLK_DOWN: return "down";
        case SDLK_LEFT: return "left";
        case SDLK_RIGHT: return "right";
        case SDLK_SPACE: return "space";
        case SDLK_LSHIFT: case SDLK_RSHIFT: return "shift";
        case SDLK_LCTRL: case SDLK_RCTRL: return "ctrl";
        case SDLK_LALT: case SDLK_RALT: return "alt";
        default: break;
    }
    if (k >= SDLK_F1 && k <= SDLK_F12) return "f" + std::to_string(k - SDLK_F1 + 1);
    if (k >= SDLK_KP_1 && k <= SDLK_KP_9) return "numpad" + std::to_string(k - SDLK_KP_1 + 1);
    if (k == SDLK_KP_0) return "numpad0";
    if (k >= 0x20 && k < 0x110000 && !(k & SDLK_SCANCODE_MASK)) {
        std::string s;
        utf8_append(s, static_cast<char32_t>(k));
        return normalize_key_name(s);
    }
    return "";
}

const char* button_name(Uint8 b) {
    switch (b) {
        case SDL_GAMEPAD_BUTTON_SOUTH: return "a";
        case SDL_GAMEPAD_BUTTON_EAST: return "b";
        case SDL_GAMEPAD_BUTTON_WEST: return "x";
        case SDL_GAMEPAD_BUTTON_NORTH: return "y";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "l1";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "r1";
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "l3";
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "r3";
        case SDL_GAMEPAD_BUTTON_START: return "start";
        case SDL_GAMEPAD_BUTTON_BACK: return "select";
        case SDL_GAMEPAD_BUTTON_GUIDE: return "home";
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return "up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "down";
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "right";
        default: return nullptr;
    }
}

// An action is held while any source holds it (a key, a gamepad button, a
// stick direction), and released when the last one lets go.
class ActionHolds {
public:
    void set(Runtime& rt, int action, const std::string& source, bool down, double now) {
        if (action < 0) return;
        auto& s = sources_[action];
        const bool was = !s.empty();
        if (down) s.insert(source);
        else s.erase(source);
        if (!was && !s.empty()) rt.keys().press(action, now, false);
        if (was && s.empty()) rt.keys().release(action);
    }
    void release_all(Runtime& rt) {
        for (int a = 0; a < Keys::kCount; ++a) {
            if (!sources_[a].empty()) rt.keys().release(a);
            sources_[a].clear();
        }
    }

private:
    std::array<std::set<std::string>, Keys::kCount> sources_;
};

struct Pad {
    SDL_Gamepad* handle = nullptr;
    SDL_JoystickID id = 0;
    float axes[6] = {};
    bool l2 = false, r2 = false;
    std::set<int> stick;  // directional actions the left stick holds
};

class Window {
public:
    Window(Runtime& rt) : rt_(rt) {}
    ~Window();

    bool open(std::string& error, bool hidden);
    int run(const WindowOptions& opts);

private:
    Runtime& rt_;
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* atlas_ = nullptr;
    SDL_Texture* target_ = nullptr;
    int grid_w_ = 0, grid_h_ = 0;  // cells, border included
    int border_ = 0;
    SDL_FRect dest_{};             // where the grid lands in the window, in pixels
    std::string title_;
    ActionHolds actions_;
    std::set<std::string> keys_down_;
    std::array<Pad, Runtime::kMaxGamepads> pads_{};
    std::unordered_map<SDL_FingerID, int> fingers_;  // SDL finger -> touch slot
    double now_ = 0;

    void make_atlas();
    void fit_grid();
    void layout();
    int fit_scale() const;
    void draw();
    bool screen_cell(float wx, float wy, int& x, int& y) const;
    void handle(const SDL_Event& e);
    void key(const SDL_KeyboardEvent& k);
    void pad_added(SDL_JoystickID id);
    void pad_removed(SDL_JoystickID id);
    int pad_slot(SDL_JoystickID id) const;
    void pad_button(int slot, const char* name, bool down);
    void pad_axis(int slot, SDL_GamepadAxis axis, Sint16 value);
    void release_all();
    bool save_bmp(const std::string& path);
};

Window::~Window() {
    for (Pad& p : pads_) {
        if (p.handle) SDL_CloseGamepad(p.handle);
    }
    if (target_) SDL_DestroyTexture(target_);
    if (atlas_) SDL_DestroyTexture(atlas_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_Quit();
}

bool Window::open(std::string& error, bool hidden) {
    // Touches stay touches and the mouse stays the mouse: the runtime already
    // treats the left button as finger 0, and SDL's copies would double it.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    SDL_SetHint(SDL_HINT_APP_NAME, "mindstone");
#if defined(__linux__) || defined(__FreeBSD__)
    // Over SSH or on a server there is nothing to open a window on; say so
    // without the display libraries' own complaints.
    if (!SDL_getenv("SDL_VIDEODRIVER") && !SDL_getenv("DISPLAY") && !SDL_getenv("WAYLAND_DISPLAY")) {
        error = "nenhum display (DISPLAY e WAYLAND_DISPLAY vazios)";
        return false;
    }
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        error = SDL_GetError();
        return false;
    }
    fit_grid();
    // Start at the largest whole scale that fits most of the screen.
    int scale = 2;
    if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay())) {
        const float density = mode->pixel_density > 0 ? mode->pixel_density : 1.0f;
        const float sw = static_cast<float>(mode->w) * 0.85f, sh = static_cast<float>(mode->h) * 0.85f;
        const float fit = std::min(sw / static_cast<float>(grid_w_ * kCellW), sh / static_cast<float>(grid_h_ * kCellH)) /
                          density;
        scale = std::max(1, static_cast<int>(std::floor(fit)));
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (hidden) flags |= SDL_WINDOW_HIDDEN;
    title_ = rt_.config().title.empty() ? "mindstone" : rt_.config().title;
    if (!SDL_CreateWindowAndRenderer(title_.c_str(), grid_w_ * kCellW * scale, grid_h_ * kCellH * scale, flags,
                                     &window_, &renderer_)) {
        error = SDL_GetError();
        return false;
    }
    SDL_SetWindowMinimumSize(window_, std::min(320, grid_w_ * kCellW / 2), std::min(200, grid_h_ * kCellH / 2));
    SDL_SetRenderVSync(renderer_, 0);
    make_atlas();
    layout();
    SDL_StartTextInput(window_);
    return atlas_ != nullptr;
}

// Every glyph drawn white on transparent, 64 per row; each draw tints it.
void Window::make_atlas() {
    // + the "missing" box and the characters of pictures
    const int rows = (kFontGlyphs + 1 + 256 + kAtlasCols - 1) / kAtlasCols;
    const int w = kAtlasCols * kCellW, h = rows * kCellH;
    std::vector<Uint32> px(static_cast<std::size_t>(w) * h, 0);
    auto plot = [&](int g, int x, int y) {
        const int gx = (g % kAtlasCols) * kCellW + x, gy = (g / kAtlasCols) * kCellH + y;
        px[static_cast<std::size_t>(gy) * w + gx] = 0xFFFFFFFFu;
    };
    for (int g = 0; g < kFontGlyphs; ++g) {
        for (int y = 0; y < kCellH; ++y) {
            for (int x = 0; x < kCellW; ++x) {
                if (kFontBits[g][y] & (0x80 >> x)) plot(g, x, y);
            }
        }
    }
    // A hollow box for characters the font does not have.
    for (int y = 3; y < 13; ++y) {
        for (int x = 1; x < 7; ++x) {
            if (y == 3 || y == 12 || x == 1 || x == 6) plot(kFontGlyphs, x, y);
        }
    }
    // The dots of pictures are squares that fill the character.
    for (int b = 0; b < 256; ++b) {
        for (int y = 0; y < kCellH; ++y) {
            for (int x = 0; x < kCellW; ++x) {
                if (block_dot(kBlocks + static_cast<char32_t>(b), x / 4, y / 4)) plot(kFontGlyphs + 1 + b, x, y);
            }
        }
    }
    atlas_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!atlas_) return;
    SDL_UpdateTexture(atlas_, nullptr, px.data(), w * 4);
    SDL_SetTextureBlendMode(atlas_, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(atlas_, SDL_SCALEMODE_NEAREST);
}

// Grid size from config: the screen plus the border, if any.
void Window::fit_grid() {
    const RuntimeConfig& cfg = rt_.config();
    border_ = cfg.border ? 1 : 0;
    const int w = std::max(1, cfg.width) + 2 * border_, h = std::max(1, cfg.height) + 2 * border_;
    if (w == grid_w_ && h == grid_h_) return;
    grid_w_ = w;
    grid_h_ = h;
    if (target_) {
        SDL_DestroyTexture(target_);
        target_ = nullptr;
    }
}

// Pixels per font pixel while config.fit is on.
int Window::fit_scale() const {
    const float density = SDL_GetWindowDisplayScale(window_);
    return std::max(1, static_cast<int>(std::lround(density > 0 ? density : 1.0f))) * rt_.config().zoom;
}

// Scales the grid to the window, centered.
void Window::layout() {
    if (!target_ && renderer_) {
        target_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, grid_w_ * kCellW,
                                    grid_h_ * kCellH);
        SDL_SetTextureScaleMode(target_, SDL_SCALEMODE_NEAREST);
    }
    int out_w = 0, out_h = 0;
    SDL_GetCurrentRenderOutputSize(renderer_, &out_w, &out_h);
    const float ww = static_cast<float>(out_w), wh = static_cast<float>(out_h);
    const float gw = static_cast<float>(grid_w_ * kCellW), gh = static_cast<float>(grid_h_ * kCellH);
    const float fit = std::min(ww / gw, wh / gh);
    // Whole multiples keep every font pixel the same size, but not at the
    // cost of a big empty frame: below 85% of the space, use all of it.
    const float whole = std::floor(fit);
    const float fixed = static_cast<float>(fit_scale());
    const float scale = rt_.config().fit && fixed <= fit ? fixed : whole >= 1.0f && whole >= fit * 0.85f ? whole : fit;
    if (target_) SDL_SetTextureScaleMode(target_, scale >= 1.0f ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    dest_.w = gw * scale;
    dest_.h = gh * scale;
    dest_.x = std::floor((ww - dest_.w) / 2);
    dest_.y = std::floor((wh - dest_.h) / 2);
}

void Window::draw() {
    const Screen& screen = rt_.screen();
    const RuntimeConfig& cfg = rt_.config();
    const Rgb background = parse_rgb(cfg.background).value_or(Rgb{0, 0, 0});

    SDL_SetRenderTarget(renderer_, target_);
    SDL_SetRenderDrawColor(renderer_, background.r, background.g, background.b, 255);
    SDL_RenderClear(renderer_);

    auto glyph = [&](int col, int row, char32_t ch, Rgb fg) {
        if (ch == U' ' || ch < 0x20) return;
        int g = is_block(ch) ? kFontGlyphs + 1 + static_cast<int>(ch - kBlocks) : glyph_index(ch);
        if (g < 0) g = kFontGlyphs;
        const SDL_FRect src{static_cast<float>((g % kAtlasCols) * kCellW), static_cast<float>((g / kAtlasCols) * kCellH),
                            kCellW, kCellH};
        const SDL_FRect dst{static_cast<float>(col * kCellW), static_cast<float>(row * kCellH), kCellW, kCellH};
        SDL_SetTextureColorMod(atlas_, fg.r, fg.g, fg.b);
        SDL_RenderTexture(renderer_, atlas_, &src, &dst);
    };

    // Backgrounds first, merged into runs of the same color.
    for (int y = 0; y < screen.height(); ++y) {
        int x = 0;
        while (x < screen.width()) {
            const Cell& c = screen.at(x, y);
            if (!c.has_bg) {
                ++x;
                continue;
            }
            int end = x + 1;
            while (end < screen.width() && screen.at(end, y).has_bg && screen.at(end, y).bg == c.bg) ++end;
            SDL_SetRenderDrawColor(renderer_, c.bg.r, c.bg.g, c.bg.b, 255);
            const SDL_FRect r{static_cast<float>((x + border_) * kCellW), static_cast<float>((y + border_) * kCellH),
                              static_cast<float>((end - x) * kCellW), kCellH};
            SDL_RenderFillRect(renderer_, &r);
            x = end;
        }
    }
    for (int y = 0; y < screen.height(); ++y) {
        for (int x = 0; x < screen.width(); ++x) {
            const Cell& c = screen.at(x, y);
            glyph(x + border_, y + border_, c.ch, c.fg);
        }
    }
    if (border_) {
        const int w = screen.width(), h = screen.height();
        glyph(0, 0, U'┌', kBorderColor);
        glyph(w + 1, 0, U'┐', kBorderColor);
        glyph(0, h + 1, U'└', kBorderColor);
        glyph(w + 1, h + 1, U'┘', kBorderColor);
        for (int x = 1; x <= w; ++x) {
            glyph(x, 0, U'─', kBorderColor);
            glyph(x, h + 1, U'─', kBorderColor);
        }
        for (int y = 1; y <= h; ++y) {
            glyph(0, y, U'│', kBorderColor);
            glyph(w + 1, y, U'│', kBorderColor);
        }
    }
    // Errors over the bottom row, as the terminal shows them on its status line.
    if (!rt_.last_error().empty()) {
        std::u32string text = utf8_decode(" erro: " + rt_.last_error() + " ");
        if (static_cast<int>(text.size()) > grid_w_) text.resize(static_cast<std::size_t>(grid_w_));
        const int row = grid_h_ - 1;
        SDL_SetRenderDrawColor(renderer_, 120, 20, 20, 255);
        const SDL_FRect bar{0, static_cast<float>(row * kCellH), static_cast<float>(text.size() * kCellW), kCellH};
        SDL_RenderFillRect(renderer_, &bar);
        for (std::size_t i = 0; i < text.size(); ++i) glyph(static_cast<int>(i), row, text[i], Rgb{255, 230, 230});
    }

    SDL_SetRenderTarget(renderer_, nullptr);
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_RenderTexture(renderer_, target_, nullptr, &dest_);
    SDL_RenderPresent(renderer_);
}

// Window coordinates (SDL points) to a screen cell, clamped to the screen
// like the terminal does. False if the grid is not laid out yet.
bool Window::screen_cell(float wx, float wy, int& x, int& y) const {
    if (dest_.w <= 0 || dest_.h <= 0) return false;
    int pw = 0, ph = 0, ww = 0, wh = 0;
    SDL_GetWindowSizeInPixels(window_, &pw, &ph);
    SDL_GetWindowSize(window_, &ww, &wh);
    const float px = ww > 0 ? wx * static_cast<float>(pw) / static_cast<float>(ww) : wx;
    const float py = wh > 0 ? wy * static_cast<float>(ph) / static_cast<float>(wh) : wy;
    const float cx = (px - dest_.x) / dest_.w * static_cast<float>(grid_w_);
    const float cy = (py - dest_.y) / dest_.h * static_cast<float>(grid_h_);
    const Screen& s = rt_.screen();
    x = std::clamp(static_cast<int>(std::floor(cx)) - border_, 0, std::max(0, s.width() - 1));
    y = std::clamp(static_cast<int>(std::floor(cy)) - border_, 0, std::max(0, s.height() - 1));
    return true;
}

void Window::key(const SDL_KeyboardEvent& k) {
    if (k.key == SDLK_ESCAPE && k.down) {
        rt_.request_quit();
        return;
    }
    const std::string name = key_name(k.key);
    if (!name.empty()) {
        if (k.down && keys_down_.insert(name).second) rt_.key_event(name, true);
        if (!k.down && keys_down_.erase(name)) rt_.key_event(name, false);
    }
    if (!k.repeat) actions_.set(rt_, action_for_key(k.key), "key:" + std::to_string(k.key), k.down, now_);
}

int Window::pad_slot(SDL_JoystickID id) const {
    for (int i = 0; i < Runtime::kMaxGamepads; ++i) {
        if (pads_[i].handle && pads_[i].id == id) return i;
    }
    return -1;
}

void Window::pad_added(SDL_JoystickID id) {
    if (pad_slot(id) >= 0) return;
    for (int i = 0; i < Runtime::kMaxGamepads; ++i) {
        if (pads_[i].handle) continue;
        SDL_Gamepad* g = SDL_OpenGamepad(id);
        if (!g) return;
        pads_[i] = Pad{};
        pads_[i].handle = g;
        pads_[i].id = id;
        const char* name = SDL_GetGamepadName(g);
        rt_.gamepad_connected(i, true, name ? name : "gamepad");
        return;
    }
}

void Window::pad_removed(SDL_JoystickID id) {
    const int slot = pad_slot(id);
    if (slot < 0) return;
    for (int a = 0; a < Keys::kCount; ++a) actions_.set(rt_, a, "pad" + std::to_string(slot) + ":" + Keys::name(a), false, now_);
    SDL_CloseGamepad(pads_[slot].handle);
    pads_[slot] = Pad{};
    rt_.gamepad_connected(slot, false, "");
}

void Window::pad_button(int slot, const char* name, bool down) {
    rt_.gamepad_button(slot, name, down);
    actions_.set(rt_, action_for_button(name), "pad" + std::to_string(slot) + ":" + name, down, now_);
}

void Window::pad_axis(int slot, SDL_GamepadAxis axis, Sint16 raw) {
    Pad& p = pads_[slot];
    const bool trigger = axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    float v = std::clamp(raw / 32767.0f, -1.0f, 1.0f);
    if (!trigger && std::fabs(v) < kStickDeadzone) v = 0;
    int index = -1;
    switch (axis) {
        case SDL_GAMEPAD_AXIS_LEFTX: index = Gamepad::LX; break;
        case SDL_GAMEPAD_AXIS_LEFTY: index = Gamepad::LY; break;
        case SDL_GAMEPAD_AXIS_RIGHTX: index = Gamepad::RX; break;
        case SDL_GAMEPAD_AXIS_RIGHTY: index = Gamepad::RY; break;
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: index = Gamepad::L2; break;
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: index = Gamepad::R2; break;
        default: return;
    }
    rt_.gamepad_axis(slot, index, v);
    // Triggers also work as the l2 and r2 buttons.
    if (trigger) {
        bool& held = axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? p.l2 : p.r2;
        const bool now_held = held ? v > 0.35f : v > 0.5f;
        if (now_held != held) {
            held = now_held;
            rt_.gamepad_button(slot, axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? "l2" : "r2", held);
        }
        return;
    }
    p.axes[index] = v;
    // The left stick drives the directional actions, with some hysteresis.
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
        if (want != had) actions_.set(rt_, a, source, want, now_);
    }
    p.stick = stick;
}

// Focus lost: nothing stays held while the player is in another window.
void Window::release_all() {
    for (const std::string& k : keys_down_) rt_.key_event(k, false);
    keys_down_.clear();
    actions_.release_all(rt_);
    if (!fingers_.empty()) rt_.touch_event(Runtime::kTouchCancel, 0, 0, 0);
    fingers_.clear();
    float x, y;
    const SDL_MouseButtonFlags held = SDL_GetMouseState(&x, &y);
    if (held & SDL_BUTTON_LMASK) rt_.mouse_button("left", false);
    if (held & SDL_BUTTON_MMASK) rt_.mouse_button("middle", false);
    if (held & SDL_BUTTON_RMASK) rt_.mouse_button("right", false);
}

void Window::handle(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED: rt_.request_quit(); break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_RESIZED: layout(); break;
        case SDL_EVENT_WINDOW_FOCUS_LOST: release_all(); break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: key(e.key); break;
        case SDL_EVENT_TEXT_INPUT:
            if (e.text.text) rt_.text_event(e.text.text);
            break;
        case SDL_EVENT_MOUSE_MOTION: {
            int x, y;
            if (!screen_cell(e.motion.x, e.motion.y, x, y)) break;
            rt_.mouse_move(x, y);
            if (e.motion.state & SDL_BUTTON_LMASK) rt_.touch_event(Runtime::kTouchMove, 0, x, y);
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            int x, y;
            if (!screen_cell(e.button.x, e.button.y, x, y)) break;
            const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            rt_.mouse_move(x, y);
            const char* name = e.button.button == SDL_BUTTON_LEFT     ? "left"
                               : e.button.button == SDL_BUTTON_RIGHT  ? "right"
                               : e.button.button == SDL_BUTTON_MIDDLE ? "middle"
                                                                      : nullptr;
            if (!name) break;
            rt_.mouse_button(name, down);
            if (e.button.button == SDL_BUTTON_LEFT) {
                rt_.touch_event(down ? Runtime::kTouchDown : Runtime::kTouchUp, 0, x, y);
            }
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            int x, y;
            if (screen_cell(e.wheel.mouse_x, e.wheel.mouse_y, x, y)) rt_.mouse_move(x, y);
            float dy = e.wheel.y;
            if (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) dy = -dy;
            if (dy != 0) rt_.mouse_wheel(dy > 0 ? std::max(1, static_cast<int>(std::lround(dy)))
                                                : std::min(-1, static_cast<int>(std::lround(dy))));
            break;
        }
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED: {
            int ww = 0, wh = 0;
            SDL_GetWindowSize(window_, &ww, &wh);
            int x, y;
            if (!screen_cell(e.tfinger.x * static_cast<float>(ww), e.tfinger.y * static_cast<float>(wh), x, y)) break;
            if (e.type == SDL_EVENT_FINGER_DOWN) {
                std::set<int> used;
                for (const auto& [id, slot] : fingers_) used.insert(slot);
                if (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) used.insert(0);  // the mouse's finger
                int slot = 0;
                while (used.count(slot)) ++slot;
                if (slot >= Touch::kSlots) break;
                fingers_[e.tfinger.fingerID] = slot;
                rt_.touch_event(Runtime::kTouchDown, slot, x, y);
                break;
            }
            auto it = fingers_.find(e.tfinger.fingerID);
            if (it == fingers_.end()) break;
            if (e.type == SDL_EVENT_FINGER_MOTION) {
                rt_.touch_event(Runtime::kTouchMove, it->second, x, y);
            } else {
                rt_.touch_event(Runtime::kTouchUp, it->second, x, y);
                fingers_.erase(it);
            }
            break;
        }
        case SDL_EVENT_GAMEPAD_ADDED: pad_added(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_REMOVED: pad_removed(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: {
            const int slot = pad_slot(e.gbutton.which);
            const char* name = button_name(e.gbutton.button);
            if (slot < 0 || !name) break;
            if (e.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE && e.gbutton.down) {
                rt_.request_quit();  // the PS / Xbox button leaves, as on Android
                break;
            }
            pad_button(slot, name, e.gbutton.down);
            break;
        }
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const int slot = pad_slot(e.gaxis.which);
            if (slot >= 0) pad_axis(slot, static_cast<SDL_GamepadAxis>(e.gaxis.axis), e.gaxis.value);
            break;
        }
        default: break;
    }
}

bool Window::save_bmp(const std::string& path) {
    SDL_SetRenderTarget(renderer_, target_);
    SDL_Surface* s = SDL_RenderReadPixels(renderer_, nullptr);
    SDL_SetRenderTarget(renderer_, nullptr);
    if (!s) return false;
    const bool ok = SDL_SaveBMP(s, path.c_str());
    SDL_DestroySurface(s);
    return ok;
}

// The system's window to choose where a file goes (sound.Export,
// file.Export). The answer comes later, maybe in another thread.
void save_file_as(SDL_Window* window, const std::string& name, std::string bytes) {
    const SDL_DialogFileCallback done = [](void* data, const char* const* files, int) {
        const std::unique_ptr<std::string> bytes(static_cast<std::string*>(data));
        if (files && (!files[0] || !files[0][0])) return;  // the user gave up
        if (!files || !SDL_SaveFile(files[0], bytes->data(), bytes->size())) {
            std::cerr << "mindstone: não foi possível salvar o arquivo: " << SDL_GetError() << "\n";
        }
    };
    static const SDL_DialogFileFilter kinds[] = {{"WAV", "wav"}};  // read after this returns
    const bool wav = name.size() > 4 && to_lower_ascii(name.substr(name.size() - 4)) == ".wav";
    SDL_ShowSaveFileDialog(done, new std::string(std::move(bytes)), window, wav ? kinds : nullptr, wav ? 1 : 0, name.c_str());
}

int Window::run(const WindowOptions& opts) {
    rt_.keys().set_precise(true);  // every key, button and finger reports its release
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    auto next = start;
    long frames = 0;
    AudioOutput audio(rt_);
    while (!rt_.quit_requested()) {
        now_ = std::chrono::duration<double>(clock::now() - start).count();
        SDL_Event e;
        while (SDL_PollEvent(&e)) handle(e);
        if (rt_.quit_requested()) break;

        if (rt_.config().fit) {
            // As many cells as the window holds, at the display's own scale.
            int out_w = 0, out_h = 0;
            SDL_GetCurrentRenderOutputSize(renderer_, &out_w, &out_h);
            const int scale = fit_scale();
            const int edge = rt_.config().border ? 2 : 0;
            rt_.set_view(out_w / (kCellW * scale) - edge, out_h / (kCellH * scale) - edge);
        }
        rt_.step();
        audio.update();
        if (std::string copied; rt_.take_copied(copied)) SDL_SetClipboardText(copied.c_str());
        if (std::string name, bytes; rt_.take_export(name, bytes)) save_file_as(window_, name, std::move(bytes));

        const RuntimeConfig& cfg = rt_.config();
        if (!cfg.title.empty() && cfg.title != title_) {
            title_ = cfg.title;
            SDL_SetWindowTitle(window_, title_.c_str());
        }
        const int old_w = grid_w_, old_h = grid_h_;
        fit_grid();
        if (grid_w_ != old_w || grid_h_ != old_h || !target_) layout();
        draw();

        if (opts.frames >= 0 && ++frames >= opts.frames) break;
        if (opts.frames >= 0) continue;  // tests run as fast as they can
        next += std::chrono::microseconds(1000000 / std::max(1, cfg.fps));
        const auto now_tp = clock::now();
        if (next < now_tp) next = now_tp;  // running late: do not try to catch up
        std::this_thread::sleep_until(next);
    }
    if (!opts.screenshot.empty() && !save_bmp(opts.screenshot)) {
        std::cerr << "mindstone: não foi possível salvar " << opts.screenshot << ": " << SDL_GetError() << "\n";
        return 1;
    }
    return 0;
}

} // namespace

// Found by `mindstone build` in runtimes that can open a window (see
// build_game); read here so the linker keeps it.
extern const char kWindowRuntimeTag[];
const char kWindowRuntimeTag[] = "mindstone-window-runtime-v1";

bool window_runtime_built() {
    volatile char first = kWindowRuntimeTag[0];
    return first != 0;
}

int run_in_window(Runtime& rt, const WindowOptions& opts, std::string& error) {
    rt.set_clipboard(true);
    rt.set_export(true);
    int result;
    {
        Window w(rt);
        if (!w.open(error, false)) return -1;
#ifdef _WIN32
        // Started by a double click, Windows opened a console just for this
        // game: hide it. A console shared with a shell stays.
        DWORD pids[2];
        if (GetConsoleProcessList(pids, 2) == 1) FreeConsole();
#endif
        result = w.run(opts);
    }
    const auto& errors = rt.errors();
    if (!errors.empty()) {
        std::cerr << "mindstone: " << errors.size() << " erro(s) durante o jogo:\n";
        for (const auto& e : errors) std::cerr << "  " << e << '\n';
    }
    return result;
}

} // namespace stone

#endif // MINDSTONE_HAVE_WINDOW
