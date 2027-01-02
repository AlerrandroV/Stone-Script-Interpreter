#include "stone/runtime.hpp"

#include <algorithm>
#include <ctime>
#include <fstream>
#include <iostream>
#include <limits>
#include <thread>
#include <iterator>

#include "stone/image.hpp"
#include "stone/natives.hpp"

namespace stone {

// ---------------------------------------------------------------------- Keys

namespace {
const char* const kActionNames[Keys::kCount] = {
    "left", "right", "up", "down", "primary", "back", "ability1", "ability2", "bumpL", "bumpR",
};
}

const char* Keys::name(int action) { return kActionNames[action]; }

void Keys::press(int a, double now, bool repeat) {
    State& k = s_[a];
    if (!k.held) {
        k.held = true;
        k.begin = true;
        k.repeating = repeat;
    } else if (!k.precise && !k.repeating && !repeat && now - k.last < kTapGap) {
        // Without release events: auto-repeat never starts this fast, so a
        // second press this soon is a new tap.
        k.end = true;
        k.begin = true;
    } else {
        k.repeating = true;  // a later press while held is the auto-repeat
    }
    k.last = now;
}

void Keys::release(int a) {
    State& k = s_[a];
    k.precise = true;
    if (k.held) {
        k.held = false;
        k.end = true;
    }
}

void Keys::update(double now) {
    if (all_precise_) return;
    for (State& k : s_) {
        if (!k.held || k.precise) continue;
        // Before auto-repeat starts there is a pause of up to ~0.6 s.
        const double timeout = k.repeating ? 0.12 : 0.6;
        if (now - k.last > timeout) {
            k.held = false;
            k.end = true;
        }
    }
}

void Keys::end_frame() {
    for (State& k : s_) k.begin = k.end = false;
}

std::string Keys::text() const {
    std::string out;
    for (int i = 0; i < kCount; ++i) {
        const State& k = s_[i];
        std::string part;
        if (k.begin) part = std::string(kActionNames[i]) + "Begin";
        else if (k.held) part = kActionNames[i];
        if (k.end) part += (part.empty() ? "" : " ") + std::string(kActionNames[i]) + "End";
        if (part.empty()) continue;
        if (!out.empty()) out += ' ';
        out += part;
    }
    return out;
}

// ----------------------------------------------------------------- ButtonSet

void ButtonSet::press(const std::string& name) {
    State& s = s_[name];
    if (!s.down) s.pressed = true;
    s.down = true;
}

void ButtonSet::release(const std::string& name) {
    auto it = s_.find(name);
    if (it == s_.end() || !it->second.down) return;
    it->second.down = false;
    it->second.released = true;
}

void ButtonSet::release_all() {
    for (auto& [name, s] : s_) {
        if (s.down) {
            s.down = false;
            s.released = true;
        }
    }
}

bool ButtonSet::down(const std::string& name) const {
    auto it = s_.find(name);
    return it != s_.end() && it->second.down;
}

bool ButtonSet::pressed(const std::string& name) const {
    auto it = s_.find(name);
    return it != s_.end() && it->second.pressed;
}

bool ButtonSet::released(const std::string& name) const {
    auto it = s_.find(name);
    return it != s_.end() && it->second.released;
}

std::vector<std::string> ButtonSet::held() const {
    std::vector<std::string> out;
    for (const auto& [name, s] : s_) {
        if (s.down) out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
}

void ButtonSet::end_frame() {
    for (auto it = s_.begin(); it != s_.end();) {
        it->second.pressed = it->second.released = false;
        it = it->second.down ? std::next(it) : s_.erase(it);
    }
}

// ----------------------------------------------------------- input names

std::string normalize_key_name(const std::string& raw) {
    if (raw == " ") return "space";
    std::string n = raw;
    while (!n.empty() && n.back() == ' ') n.pop_back();
    while (!n.empty() && n.front() == ' ') n.erase(0, 1);
    if (n.size() == 1) {
        switch (n[0]) {
            case '-': return "minus";
            case '=': return "equals";
            case ',': return "comma";
            case '.': return "period";
            case '/': return "slash";
            case ';': return "semicolon";
            case '\'': return "apostrophe";
            case '`': return "grave";
            case '[': return "leftbracket";
            case ']': return "rightbracket";
            case '\\': return "backslash";
            default: break;
        }
    }
    n = to_lower_ascii(n);
    static const std::unordered_map<std::string, std::string> aliases = {
        {"esc", "escape"},      {"return", "enter"},     {"del", "delete"},     {"ins", "insert"},
        {"pgup", "pageup"},     {"pgdn", "pagedown"},    {"pgdown", "pagedown"}, {"control", "ctrl"},
        {"arrowup", "up"},      {"arrowdown", "down"},   {"arrowleft", "left"}, {"arrowright", "right"},
        {"spacebar", "space"},  {"bksp", "backspace"},
    };
    auto it = aliases.find(n);
    return it == aliases.end() ? n : it->second;
}

std::string normalize_button_name(const std::string& raw) {
    std::string n = to_lower_ascii(raw);
    // Generic layout (A B X Y), with the DualShock / DualSense names too.
    static const std::unordered_map<std::string, std::string> aliases = {
        {"cross", "a"},       {"circle", "b"},      {"square", "x"},      {"triangle", "y"},
        {"options", "start"}, {"menu", "start"},    {"share", "select"},  {"create", "select"},
        {"view", "select"},   {"ps", "home"},       {"guide", "home"},    {"mode", "home"},
        {"lb", "l1"},         {"rb", "r1"},         {"lt", "l2"},         {"rt", "r2"},
        {"ls", "l3"},         {"rs", "r3"},         {"thumbl", "l3"},     {"thumbr", "r3"},
        {"dpadup", "up"},     {"dpaddown", "down"}, {"dpadleft", "left"}, {"dpadright", "right"},
    };
    auto it = aliases.find(n);
    return it == aliases.end() ? n : it->second;
}

int axis_index(const std::string& raw) {
    std::string n = to_lower_ascii(raw);
    if (n == "lx" || n == "leftx") return Gamepad::LX;
    if (n == "ly" || n == "lefty") return Gamepad::LY;
    if (n == "rx" || n == "rightx") return Gamepad::RX;
    if (n == "ry" || n == "righty") return Gamepad::RY;
    if (n == "l2" || n == "lt") return Gamepad::L2;
    if (n == "r2" || n == "rt") return Gamepad::R2;
    return -1;
}

// ------------------------------------------------------------------- Runtime

Runtime::Runtime(Options options) : options_(std::move(options)), cfg_(options_.config) {
    Interpreter::Options io;
    io.search_paths = options_.search_paths;
    io.storage_dir = options_.storage_dir;
    io.storage_base = options_.storage_base;
    io.files_dir = options_.files_dir;
    io.seed = options_.seed;
    io.files = options_.files;
    interp_ = std::make_unique<Interpreter>(*this, io);
    register_stdlib(*interp_);
    ui_ = std::make_unique<Ui>(*this);
    register_globals();
    register_audio(*this, mixer_);
    http_library_ = register_http(*this, http_);
    register_image(*this);
    register_web();
    ui_->register_globals();
    base_.resize(cfg_.width, cfg_.height);
    final_.resize(cfg_.width, cfg_.height);
    if (options_.console) main_ = interp_->make_console_instance();
}

Runtime::~Runtime() = default;

bool Runtime::load_file(const std::string& path, Diagnostics& diags) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        diags.error({0, 0}, "cannot open file");
        return false;
    }
    std::string text((std::istreambuf_iterator<char>(in)), {});
    return load_text(path, text, diags);
}

bool Runtime::load_text(const std::string& path, const std::string& text, Diagnostics& diags) {
    main_ = interp_->load_main(path, text, diags);
    if (cfg_.title.empty()) {
        std::string name = path.substr(path.find_last_of('/') + 1);
        cfg_.title = name;
    }
    return main_ != nullptr;
}

void Runtime::record_error(const RuntimeError& e) {
    std::string msg = e.file + ":" + std::to_string(e.loc.line) + ":" + std::to_string(e.loc.col) + ": " + e.what();
    last_error_ = msg;
    if (std::find(errors_.begin(), errors_.end(), msg) == errors_.end()) errors_.push_back(msg);
}

void Runtime::step() {
    if (cfg_.fit && view_w_ > 0) {
        cfg_.width = view_w_;
        cfg_.height = view_h_;
    }
    if (base_.width() != cfg_.width || base_.height() != cfg_.height) base_.resize(cfg_.width, cfg_.height);
    base_.clear();
    prints_.clear();
    message_row_ = 0;
    deliver_http(*http_library_);
    ui_->update();
    try {
        interp_->run_frame(*main_);
    } catch (const RuntimeError& e) {
        record_error(e);  // SPEC 11: abort this frame only
    }
    compose();
    // An output that is about to open gets the first sound whole.
    const bool opening = audio_output_ == AudioOutput::Waiting && !audio_started_;
    audio_started_ = mixer_->used();
    if (audio_output_ != AudioOutput::On && (recording_ || (audio_started_ && !opening))) drop_audio();
    keys_.end_frame();
    keyboard_.end_frame();
    typed_.clear();
    for (auto& pad : pads_) pad.buttons.end_frame();
    for (auto& f : touch_.fingers) f.pressed = f.released = false;
    mouse_.buttons.end_frame();
    mouse_.wheel = 0;
    ++frame_;
    if (serve_http) serve_http();
}

void Runtime::drop_audio() {
    audio_owed_ += static_cast<double>(Mixer::kRate) / cfg_.fps;
    const std::size_t frames = static_cast<std::size_t>(audio_owed_);
    audio_owed_ -= static_cast<double>(frames);
    if (!recording_) recorded_.clear();
    const std::size_t had = recorded_.size();
    recorded_.resize(had + 2 * frames);
    mixer_->mix(recorded_.data() + had, frames);
}

void Runtime::compose() {
    // Boxes and backgrounds first; prints always on top.
    if (base_.width() == cfg_.width && base_.height() == cfg_.height) {
        final_ = base_;
    } else {
        // config changed the size during this frame: keep what still fits.
        final_.resize(cfg_.width, cfg_.height);
        for (int y = 0; y < std::min(base_.height(), cfg_.height); ++y)
            for (int x = 0; x < std::min(base_.width(), cfg_.width); ++x) final_.at(x, y) = base_.at(x, y);
    }
    ui_->draw(final_);
    for (const auto& p : prints_) final_.draw_text(p.x, p.y, p.text, p.color, frame_);
}

void Runtime::set_view(int columns, int rows) {
    // The limits of config, but a stage can be a small picture.
    const bool stage = options_.depth > 0;
    view_w_ = std::clamp(columns, stage ? 1 : 10, 400);
    view_h_ = std::clamp(rows, stage ? 1 : 5, 200);
}

void Runtime::mirror_input(const Runtime& host, bool focused, int ox, int oy, int cx, int cy, int cw, int ch) {
    if (focused) {
        keys_ = host.keys_;
        keyboard_ = host.keyboard_;
        typed_ = host.typed_;
        for (int i = 0; i < kMaxGamepads; ++i) pads_[i] = host.pads_[i];
    } else {
        for (int a = 0; a < Keys::kCount; ++a) keys_.release(a);
        keyboard_.release_all();
        for (auto& pad : pads_) pad.buttons.release_all();
        typed_.clear();
    }
    auto inside = [&](int x, int y) { return x >= cx && y >= cy && x < cx + cw && y < cy + ch; };
    for (int i = 0; i < Touch::kSlots; ++i) {
        Touch::Finger f = host.touch_.fingers[i];
        if (!inside(f.sx, f.sy)) f = Touch::Finger{};
        else f.x -= ox, f.y -= oy, f.sx -= ox, f.sy -= oy;
        if (f.down) touch_.last_x = pointer_x_ = f.x, touch_.last_y = pointer_y_ = f.y;
        touch_.fingers[i] = f;
    }
    if (host.mouse_.present && inside(host.mouse_.x, host.mouse_.y)) {
        mouse_ = host.mouse_;
        mouse_.x = pointer_x_ = host.mouse_.x - ox;
        mouse_.y = pointer_y_ = host.mouse_.y - oy;
        if (!focused) mouse_.wheel = 0;
    } else {
        mouse_.buttons.release_all();
        mouse_.wheel = 0;
    }
}

// ------------------------------------------------------- keyboard, gamepad

void Runtime::key_event(const std::string& name, bool down) {
    const std::string key = normalize_key_name(name);
    if (key.empty()) return;
    if (down) keyboard_.press(key);
    else keyboard_.release(key);
}

bool Runtime::export_file(const std::string& name, const std::string& bytes) {
    if (export_) exported_ = {name, bytes};
    return export_;
}

bool Runtime::take_export(std::string& name, std::string& bytes) {
    if (exported_.first.empty()) return false;
    name = std::exchange(exported_.first, {});
    bytes = std::exchange(exported_.second, {});
    return true;
}

bool Runtime::take_copied(std::string& text) {
    bool found = false;
    for (auto it = requests_.begin(); it != requests_.end();) {
        if (it->first != "copy") {
            ++it;
            continue;
        }
        text = std::move(it->second);  // the last one wins
        found = true;
        it = requests_.erase(it);
    }
    return found;
}

void Runtime::text_event(const std::string& utf8) { typed_ += utf8; }

void Runtime::touch_event(int action, int slot, int x, int y) {
    if (action == kTouchCancel) {
        for (auto& f : touch_.fingers) {
            if (f.down) f.released = true;
            f.down = false;
        }
        return;
    }
    if (slot < 0 || slot >= Touch::kSlots) return;
    Touch::Finger& f = touch_.fingers[slot];
    if (action == kTouchDown) {
        f.down = f.pressed = true;
        f.sx = x;
        f.sy = y;
    } else if (!f.down) {
        return;  // a move or lift without a touch first
    } else if (action == kTouchUp) {
        f.down = false;
        f.released = true;
    }
    f.x = touch_.last_x = pointer_x_ = x;
    f.y = touch_.last_y = pointer_y_ = y;
}

void Runtime::mouse_move(int x, int y) {
    mouse_.present = true;
    mouse_.x = pointer_x_ = x;
    mouse_.y = pointer_y_ = y;
}

void Runtime::mouse_button(const std::string& button, bool down) {
    mouse_.present = true;
    const std::string name = normalize_key_name(button);
    if (down) mouse_.buttons.press(name);
    else mouse_.buttons.release(name);
}

void Runtime::mouse_wheel(int delta) {
    mouse_.present = true;
    mouse_.wheel += delta;
}

void Runtime::gamepad_connected(int index, bool connected, const std::string& name) {
    if (index < 0 || index >= kMaxGamepads) return;
    Gamepad& pad = pads_[index];
    if (!connected) {
        pad.buttons.release_all();
        for (float& a : pad.axes) a = 0;
    }
    pad.connected = connected;
    pad.name = connected ? name : "";
}

void Runtime::gamepad_button(int index, const std::string& name, bool down) {
    if (index < 0 || index >= kMaxGamepads) return;
    Gamepad& pad = pads_[index];
    pad.connected = true;
    const std::string button = normalize_button_name(name);
    if (down) pad.buttons.press(button);
    else pad.buttons.release(button);
}

void Runtime::gamepad_axis(int index, int axis, float value) {
    if (index < 0 || index >= kMaxGamepads || axis < 0 || axis >= Gamepad::kAxes) return;
    pads_[index].connected = true;
    pads_[index].axes[axis] = value;
}

// --------------------------------------------------------------- prints

namespace {

// A number too long for an int stops at its limit, which is off any screen.
bool parse_int(const std::string& s, std::size_t& i, int& out) {
    while (i < s.size() && s[i] == ' ') ++i;
    const bool negative = i < s.size() && s[i] == '-';
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i;
    const std::size_t digits = i;
    long long value = 0;
    for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; ++i) {
        value = std::min<long long>(value * 10 + (s[i] - '0'), std::numeric_limits<int>::max());
    }
    if (i == digits) return false;
    out = static_cast<int>(negative ? -value : value);
    while (i < s.size() && s[i] == ' ') ++i;
    return true;
}

bool take_comma(const std::string& s, std::size_t& i) {
    if (i >= s.size() || s[i] != ',') return false;
    ++i;
    return true;
}

} // namespace

void Runtime::print(Interpreter&, const std::string& text, SourceLoc) {
    if (options_.console) {
        (options_.console_out ? *options_.console_out : std::cout) << text << '\n' << std::flush;
        return;
    }
    // SPEC 9.3: positional forms are ">mX,Y,[#color,]text".
    if (!text.empty()) {
        const char mode = text[0];
        if (mode == '(') return;  // facial expressions need the player sprite
        if (mode == '`' || mode == 'c' || mode == 'o' || mode == 'h' || mode == 'f') {
            std::size_t i = 1;
            int x = 0, y = 0;
            if (parse_int(text, i, x) && take_comma(text, i) && parse_int(text, i, y) &&
                (i == text.size() || text[i] == ',')) {
                std::string rest = i < text.size() ? text.substr(i + 1) : "";
                ColorSpec color;
                // The color field must be a valid color followed by a comma;
                // otherwise it is text, such as ascii art starting with '#'.
                if (!rest.empty() && rest[0] == '#') {
                    std::size_t comma = rest.find(',');
                    if (comma != std::string::npos) {
                        if (auto c = parse_color_spec(rest.substr(0, comma))) {
                            color = *c;
                            rest = rest.substr(comma + 1);
                        }
                    }
                }
                long long px = x, py = y;
                if (mode != '`') {
                    // No player or foe outside the game: anchor at the center.
                    px += cfg_.width / 2;
                    py += cfg_.height / 2;
                }
                if (options_.text_out) print_line(rest);
                else prints_.push_back(PrintOp{px, py, color, rest});
                return;
            }
        }
    }
    if (options_.text_out) return print_line(text);
    // Plain message: stacked from the top-left corner.
    prints_.push_back(PrintOp{0, message_row_, ColorSpec{}, text});
    int lines = 1;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n' || (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n')) ++lines;
    }
    message_row_ += lines;
}

// "\\n" is a line break, as on the screen.
void Runtime::print_line(const std::string& text) {
    std::string line;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const bool newline = text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n';
        line += newline ? '\n' : text[i];
        if (newline) ++i;
    }
    options_.text_out(line);
}

void Runtime::command(Interpreter&, const std::string& name, const std::string& args, SourceLoc) {
    // Equipment, abilities and sound only exist inside the game.
    if (options_.console) (options_.console_out ? *options_.console_out : std::cout) << "\x1b[2m<" << name << (args.empty() ? "" : " " + args) << ">\x1b[0m\n" << std::flush;
}

// -------------------------------------------------------------- globals

namespace {

using Args = std::vector<Value>;

std::tm local_now() { return local_time(std::time(nullptr)); }

std::tm utc_now() {
    std::time_t t = std::time(nullptr);
    std::tm out{};
#ifdef _WIN32
    gmtime_s(&out, &t);
#else
    gmtime_r(&t, &out);
#endif
    return out;
}

std::string format_digital(long frames, bool ms) {
    long total_ms = frames * 1000 / 30;
    long s = total_ms / 1000, m = s / 60, h = m / 60;
    char buf[48];
    if (h > 0) std::snprintf(buf, sizeof buf, "%ld:%02ld:%02ld", h, m % 60, s % 60);
    else std::snprintf(buf, sizeof buf, "%ld:%02ld", m, s % 60);
    std::string out = buf;
    if (ms) {
        std::snprintf(buf, sizeof buf, ".%03ld", total_ms % 1000);
        out += buf;
    }
    return out;
}

std::string format_casual(long frames, bool ms) {
    long total_ms = frames * 1000 / 30;
    long s = total_ms / 1000, m = s / 60, h = m / 60;
    std::string out;
    if (h) out += std::to_string(h) + "h ";
    if (h || m % 60) out += std::to_string(m % 60) + "m ";
    out += std::to_string(s % 60);
    if (ms) {
        char buf[8];
        std::snprintf(buf, sizeof buf, ".%03ld", total_ms % 1000);
        out += buf;
    }
    return out + "s";
}

} // namespace

void Runtime::register_globals() {
    Interpreter& in = *interp_;
    RuntimeConfig& c = cfg_;

    auto config = std::make_shared<HostObject>("config");
    config->getter("width", [&c] { return Value::integer(c.width); })
        .setter("width", [&c](Interpreter& in, const Value& v, SourceLoc loc) {
            int w = arg_int(in, v, "config.width", loc);
            if (w < 10 || w > 400) in.fail(loc, "config.width must be between 10 and 400, got " + std::to_string(w));
            c.width = w;
        })
        .getter("height", [&c] { return Value::integer(c.height); })
        .setter("height", [&c](Interpreter& in, const Value& v, SourceLoc loc) {
            int h = arg_int(in, v, "config.height", loc);
            if (h < 5 || h > 200) in.fail(loc, "config.height must be between 5 and 200, got " + std::to_string(h));
            c.height = h;
        })
        .getter("orientation", [&c] { return Value::string(c.orientation); })
        .setter("orientation", [&c](Interpreter& in, const Value& v, SourceLoc loc) {
            std::string o = to_lower_ascii(in.to_text(v));
            if (o != "horizontal" && o != "vertical") {
                in.fail(loc, "config.orientation must be \"horizontal\" or \"vertical\", got \"" + o + "\"");
            }
            c.orientation = o;
        })
        .getter("fps", [&c] { return Value::integer(c.fps); })
        .setter("fps", [&c](Interpreter& in, const Value& v, SourceLoc loc) {
            int f = arg_int(in, v, "config.fps", loc);
            if (f < 1 || f > 240) in.fail(loc, "config.fps must be between 1 and 240, got " + std::to_string(f));
            c.fps = f;
        })
        .getter("title", [&c] { return Value::string(c.title); })
        .setter("title", [&c](Interpreter& in, const Value& v, SourceLoc) { c.title = in.to_text(v); })
        .getter("background", [&c] { return Value::string(c.background); })
        .setter("background", [&c](Interpreter& in, const Value& v, SourceLoc loc) {
            std::string b = v.is_null() ? "" : in.to_text(v);
            if (!b.empty() && !parse_rgb(b)) in.fail(loc, "config.background: '" + b + "' is not a color");
            c.background = b;
        })
        .getter("border", [&c] { return Value::boolean(c.border); })
        .setter("border", [&c](Interpreter& in, const Value& v, SourceLoc) { c.border = in.truthy(v); })
        .getter("fit", [&c] { return Value::boolean(c.fit); })
        .setter("fit", [&c](Interpreter& in, const Value& v, SourceLoc) { c.fit = in.truthy(v); })
        .getter("zoom", [&c] { return Value::integer(c.zoom); })
        .setter("zoom", [&c](Interpreter& in, const Value& v, SourceLoc loc) {
            int z = arg_int(in, v, "config.zoom", loc);
            if (z < 1 || z > 4) in.fail(loc, "config.zoom must be between 1 and 4, got " + std::to_string(z));
            c.zoom = z;
        });
    config->text_fn = [&c] {
        return "width=" + std::to_string(c.width) + " height=" + std::to_string(c.height) + " orientation=" +
               c.orientation + " fps=" + std::to_string(c.fps) + " title=\"" + c.title + "\" background=\"" +
               c.background + "\" border=" + (c.border ? "true" : "false");
    };
    in.set_global("config", Value::object(config));

    auto screen = std::make_shared<HostObject>("screen");
    screen->getter("w", [&c] { return Value::integer(c.width); })
        .getter("h", [&c] { return Value::integer(c.height); })
        .value("i", Value::integer(0))
        .value("x", Value::integer(0));
    in.set_global("screen", Value::object(screen));

    auto key = std::make_shared<HostObject>("key");
    key->primitive_fn = [this] { return Value::string(keys_.text()); };
    in.set_global("key", Value::object(key));

    auto time = std::make_shared<HostObject>("time");
    time->primitive_fn = [this] { return Value::integer(static_cast<std::int32_t>(frame_)); };
    time->getter("year", [] { return Value::integer(local_now().tm_year + 1900); })
        .getter("month", [] { return Value::integer(local_now().tm_mon + 1); })
        .getter("day", [] { return Value::integer(local_now().tm_mday); })
        .getter("hour", [] { return Value::integer(local_now().tm_hour); })
        .getter("minute", [] { return Value::integer(local_now().tm_min); })
        .getter("second", [] { return Value::integer(local_now().tm_sec); })
        .method("FormatDigital", [](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 2, "time.FormatDigital", loc);
            return Value::string(format_digital(arg_int(in, a[0], "time.FormatDigital", loc), a.size() > 1 && in.truthy(a[1])));
        })
        .method("FormatCasual", [](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 2, "time.FormatCasual", loc);
            return Value::string(format_casual(arg_int(in, a[0], "time.FormatCasual", loc), a.size() > 1 && in.truthy(a[1])));
        });
    in.set_global("time", Value::object(time));
    in.set_dynamic_global("totaltime", [this] { return Value::integer(static_cast<std::int32_t>(frame_)); });

    auto utc = std::make_shared<HostObject>("utc");
    utc->getter("year", [] { return Value::integer(utc_now().tm_year + 1900); })
        .getter("month", [] { return Value::integer(utc_now().tm_mon + 1); })
        .getter("day", [] { return Value::integer(utc_now().tm_mday); })
        .getter("hour", [] { return Value::integer(utc_now().tm_hour); })
        .getter("minute", [] { return Value::integer(utc_now().tm_min); })
        .getter("second", [] { return Value::integer(utc_now().tm_sec); });
    in.set_global("utc", Value::object(utc));

    in.set_dynamic_global("rng", [this] {
        return Value::integer(std::uniform_int_distribution<int>(0, 9999)(interp_->rng()));
    });
    in.set_dynamic_global("rngf", [this] {
        return Value::number(std::uniform_real_distribution<double>(0.0, 1.0)(interp_->rng()));
    });

    auto loc = std::make_shared<HostObject>("loc");
    loc->primitive_fn = [] { return Value::string(""); };
    loc->getter("begin", [this] { return Value::boolean(frame_ == 0); })
        .value("loop", Value::boolean(false))
        .getter("name", [&c] { return Value::string(c.title); })
        .getter("id", [&c] { return Value::string(c.title); })
        .value("stars", Value::integer(0))
        .value("gp", Value::integer(0))
        .value("isQuest", Value::boolean(false))
        .value("averageTime", Value::integer(0))
        .value("bestTime", Value::integer(0))
        .method("Leave", [this](Interpreter&, Args&, SourceLoc) {
            quit_ = true;  // ends the program, like leaving a location
            return Value::null();
        })
        .method("Pause", [](Interpreter&, Args&, SourceLoc) { return Value::null(); });
    in.set_global("loc", Value::object(loc));

    // The pointer: on a touch screen, where a finger last touched.
    auto input = std::make_shared<HostObject>("input");
    input->getter("x", [this] { return Value::integer(pointer_x_); })
        .getter("y", [this] { return Value::integer(pointer_y_); });
    in.set_global("input", Value::object(input));

    // SPEC 15.7: touch screen (mindstone extension).
    auto finger_at = [this](Interpreter& in, Args& a, std::size_t pos, const char* fn, SourceLoc loc) -> Touch::Finger& {
        int i = arg_int(in, a[pos], fn, loc);
        if (i < 0 || i >= Touch::kSlots) {
            in.fail(loc, std::string(fn) + ": finger must be 0 to " + std::to_string(Touch::kSlots - 1));
        }
        return touch_.fingers[i];
    };
    // With no argument: any finger. With one: that finger.
    auto any_finger = [this, finger_at](Interpreter& in, Args& a, const char* fn, SourceLoc loc,
                                        bool Touch::Finger::*flag) {
        check_arity(in, a, 0, 1, fn, loc);
        if (!a.empty()) return Value::boolean(finger_at(in, a, 0, fn, loc).*flag);
        for (const auto& f : touch_.fingers) {
            if (f.*flag) return Value::boolean(true);
        }
        return Value::boolean(false);
    };
    auto in_rect = [](Interpreter& in, Args& a, const char* fn, SourceLoc loc, int x, int y) {
        check_arity(in, a, 4, 4, fn, loc);
        int rx = arg_int(in, a[0], fn, loc), ry = arg_int(in, a[1], fn, loc);
        int rw = arg_int(in, a[2], fn, loc), rh = arg_int(in, a[3], fn, loc);
        return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
    };
    // touch.x/y: the first finger on the screen, or where the last one was.
    auto first_down = [this]() -> const Touch::Finger* {
        for (const auto& f : touch_.fingers) {
            if (f.down) return &f;
        }
        return nullptr;
    };
    auto touch = std::make_shared<HostObject>("touch");
    touch->getter("x", [this, first_down] {
             const Touch::Finger* f = first_down();
             return Value::integer(f ? f->x : touch_.last_x);
         })
        .getter("y", [this, first_down] {
            const Touch::Finger* f = first_down();
            return Value::integer(f ? f->y : touch_.last_y);
        })
        .getter("count", [this] {
            int n = 0;
            for (const auto& f : touch_.fingers) n += f.down ? 1 : 0;
            return Value::integer(n);
        })
        .method("Down", [any_finger](Interpreter& in, Args& a, SourceLoc loc) {
            return any_finger(in, a, "touch.Down", loc, &Touch::Finger::down);
        })
        .method("Pressed", [any_finger](Interpreter& in, Args& a, SourceLoc loc) {
            return any_finger(in, a, "touch.Pressed", loc, &Touch::Finger::pressed);
        })
        .method("Released", [any_finger](Interpreter& in, Args& a, SourceLoc loc) {
            return any_finger(in, a, "touch.Released", loc, &Touch::Finger::released);
        })
        .method("X", [finger_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "touch.X", loc);
            return Value::integer(finger_at(in, a, 0, "touch.X", loc).x);
        })
        .method("Y", [finger_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "touch.Y", loc);
            return Value::integer(finger_at(in, a, 0, "touch.Y", loc).y);
        })
        .method("StartX", [finger_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "touch.StartX", loc);
            return Value::integer(finger_at(in, a, 0, "touch.StartX", loc).sx);
        })
        .method("StartY", [finger_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "touch.StartY", loc);
            return Value::integer(finger_at(in, a, 0, "touch.StartY", loc).sy);
        })
        .method("In", [this, in_rect](Interpreter& in, Args& a, SourceLoc loc) {
            bool hit = false;
            for (const auto& f : touch_.fingers) {
                if (f.down && in_rect(in, a, "touch.In", loc, f.x, f.y)) hit = true;
            }
            if (!hit) in_rect(in, a, "touch.In", loc, -1, -1);  // still checks the arguments
            return Value::boolean(hit);
        })
        .method("PressedIn", [this, in_rect](Interpreter& in, Args& a, SourceLoc loc) {
            bool hit = false;
            for (const auto& f : touch_.fingers) {
                if (f.pressed && in_rect(in, a, "touch.PressedIn", loc, f.sx, f.sy)) hit = true;
            }
            if (!hit) in_rect(in, a, "touch.PressedIn", loc, -1, -1);
            return Value::boolean(hit);
        });
    in.set_global("touch", Value::object(touch));

    // SPEC 15.8: the mouse (mindstone extension). The button is optional
    // and defaults to the left one.
    auto mouse_button_arg = [](Interpreter& in, Args& a, const char* fn, SourceLoc loc) {
        check_arity(in, a, 0, 1, fn, loc);
        std::string b = a.empty() ? "left" : normalize_key_name(in.to_text(a[0]));
        if (b != "left" && b != "right" && b != "middle") {
            in.fail(loc, std::string(fn) + ": unknown button '" + b + "' (use left, right or middle)");
        }
        return b;
    };
    auto mouse = std::make_shared<HostObject>("mouse");
    mouse->getter("x", [this] { return Value::integer(mouse_.x); })
        .getter("y", [this] { return Value::integer(mouse_.y); })
        .getter("wheel", [this] { return Value::integer(mouse_.wheel); })
        .getter("present", [this] { return Value::boolean(mouse_.present); })
        .method("Down", [this, mouse_button_arg](Interpreter& in, Args& a, SourceLoc loc) {
            return Value::boolean(mouse_.buttons.down(mouse_button_arg(in, a, "mouse.Down", loc)));
        })
        .method("Pressed", [this, mouse_button_arg](Interpreter& in, Args& a, SourceLoc loc) {
            return Value::boolean(mouse_.buttons.pressed(mouse_button_arg(in, a, "mouse.Pressed", loc)));
        })
        .method("Released", [this, mouse_button_arg](Interpreter& in, Args& a, SourceLoc loc) {
            return Value::boolean(mouse_.buttons.released(mouse_button_arg(in, a, "mouse.Released", loc)));
        })
        .method("In", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 4, 4, "mouse.In", loc);
            int rx = arg_int(in, a[0], "mouse.In", loc), ry = arg_int(in, a[1], "mouse.In", loc);
            int rw = arg_int(in, a[2], "mouse.In", loc), rh = arg_int(in, a[3], "mouse.In", loc);
            return Value::boolean(mouse_.x >= rx && mouse_.x < rx + rw && mouse_.y >= ry && mouse_.y < ry + rh);
        });
    in.set_global("mouse", Value::object(mouse));

    // SPEC 15.6: physical keyboard and gamepads (mindstone extension).
    auto names_array = [](const std::vector<std::string>& names) {
        auto arr = std::make_shared<ArrayObject>();
        for (const auto& n : names) arr->items.push_back(Value::string(n));
        return Value::object(arr);
    };
    auto keyboard = std::make_shared<HostObject>("keyboard");
    keyboard->getter("text", [this] { return Value::string(typed_); })
        .method("Down", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "keyboard.Down", loc);
            return Value::boolean(keyboard_.down(normalize_key_name(in.to_text(a[0]))));
        })
        .method("Pressed", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "keyboard.Pressed", loc);
            return Value::boolean(keyboard_.pressed(normalize_key_name(in.to_text(a[0]))));
        })
        .method("Released", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "keyboard.Released", loc);
            return Value::boolean(keyboard_.released(normalize_key_name(in.to_text(a[0]))));
        })
        .method("Held", [this, names_array](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 0, 0, "keyboard.Held", loc);
            return names_array(keyboard_.held());
        });
    in.set_global("keyboard", Value::object(keyboard));

    // Optional last argument: which gamepad, from 0 (default).
    auto pad_at = [this](Interpreter& in, Args& a, std::size_t pos, const char* fn, SourceLoc loc) -> Gamepad& {
        int i = a.size() > pos ? arg_int(in, a[pos], fn, loc) : 0;
        if (i < 0 || i >= kMaxGamepads) {
            in.fail(loc, std::string(fn) + ": gamepad index must be 0 to " + std::to_string(kMaxGamepads - 1));
        }
        return pads_[i];
    };
    auto gamepad = std::make_shared<HostObject>("gamepad");
    gamepad->getter("connected", [this] { return Value::boolean(pads_[0].connected); })
        .getter("name", [this] { return Value::string(pads_[0].name); })
        .getter("count", [this] {
            int n = 0;
            for (const auto& p : pads_) n += p.connected ? 1 : 0;
            return Value::integer(n);
        });
    static const char* const axis_names[] = {"lx", "ly", "rx", "ry", "l2", "r2"};
    for (int ax = 0; ax < Gamepad::kAxes; ++ax) {
        gamepad->getter(axis_names[ax], [this, ax] { return Value::number(pads_[0].axes[ax]); });
    }
    gamepad->method("Down", [pad_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 2, "gamepad.Down", loc);
            return Value::boolean(pad_at(in, a, 1, "gamepad.Down", loc).buttons.down(normalize_button_name(in.to_text(a[0]))));
        })
        .method("Pressed", [pad_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 2, "gamepad.Pressed", loc);
            return Value::boolean(pad_at(in, a, 1, "gamepad.Pressed", loc).buttons.pressed(normalize_button_name(in.to_text(a[0]))));
        })
        .method("Released", [pad_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 2, "gamepad.Released", loc);
            return Value::boolean(pad_at(in, a, 1, "gamepad.Released", loc).buttons.released(normalize_button_name(in.to_text(a[0]))));
        })
        .method("Axis", [pad_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 2, "gamepad.Axis", loc);
            std::string name = in.to_text(a[0]);
            int ax = axis_index(name);
            if (ax < 0) in.fail(loc, "gamepad.Axis: unknown axis '" + name + "' (use lx, ly, rx, ry, l2 or r2)");
            return Value::number(pad_at(in, a, 1, "gamepad.Axis", loc).axes[ax]);
        })
        .method("Held", [pad_at, names_array](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 0, 1, "gamepad.Held", loc);
            return names_array(pad_at(in, a, 0, "gamepad.Held", loc).buttons.held());
        })
        .method("IsConnected", [pad_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "gamepad.IsConnected", loc);
            return Value::boolean(pad_at(in, a, 0, "gamepad.IsConnected", loc).connected);
        })
        .method("Name", [pad_at](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "gamepad.Name", loc);
            return Value::string(pad_at(in, a, 0, "gamepad.Name", loc).name);
        });
    in.set_global("gamepad", Value::object(gamepad));

    auto sys = std::make_shared<HostObject>("sys");
    std::string os = options_.os;
    if (os.empty()) {
#if defined(__ANDROID__)
        os = "Android";
#elif defined(__APPLE__)
        os = "macOS";
#elif defined(_WIN32)
        os = "Windows";
#else
        os = "Linux";
#endif
    }
    auto args = std::make_shared<ArrayObject>();
    for (const std::string& arg : options_.args) args->items.push_back(Value::string(arg));
    sys->value("args", Value::object(args))
        .value("isPC", Value::boolean(!options_.mobile))
        .value("isMobile", Value::boolean(options_.mobile))
        .value("os", Value::string(os))
        .value("fileUrl", Value::string("local"))
        .method("Copy", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "sys.Copy", loc);
            const bool can = options_.web || clipboard_;
            if (can) requests_.emplace_back("copy", in.to_text(a[0]));
            return Value::boolean(can);
        })
        .method("ReadLine", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 0, 1, "sys.ReadLine", loc);
            std::string line;
            if (!options_.text_in || !options_.text_in(a.empty() ? "" : in.to_text(a[0]), line)) return Value::null();
            if (!line.empty() && line.back() == '\r') line.pop_back();  // typed on Windows, or from a file made there
            return Value::string(line);
        });
    in.set_global("sys", Value::object(sys));

    auto player = std::make_shared<HostObject>("player");
    player->value("name", Value::string("Player")).value("direction", Value::integer(1));
    in.set_global("player", Value::object(player));

    auto draw = std::make_shared<HostObject>("draw");
    draw->method("Bg", [this](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 3, 5, "draw.Bg", loc);
        if (a.size() == 4) in.fail(loc, "draw.Bg expects (x, y, color) or (x, y, color, w, h)");
        int x = arg_int(in, a[0], "draw.Bg", loc), y = arg_int(in, a[1], "draw.Bg", loc);
        std::string col = in.to_text(a[2]);
        auto rgb = parse_rgb(col);
        if (!rgb) in.fail(loc, "draw.Bg: '" + col + "' is not a color");
        int w = a.size() == 5 ? arg_int(in, a[3], "draw.Bg", loc) : 1;
        int h = a.size() == 5 ? arg_int(in, a[4], "draw.Bg", loc) : 1;
        for (int yy = y; yy < y + h; ++yy)
            for (int xx = x; xx < x + w; ++xx) base_.set_bg(xx, yy, *rgb);
        return Value::null();
    });
    draw->method("Box", [this](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 6, 6, "draw.Box", loc);
        int x = arg_int(in, a[0], "draw.Box", loc), y = arg_int(in, a[1], "draw.Box", loc);
        int w = arg_int(in, a[2], "draw.Box", loc), h = arg_int(in, a[3], "draw.Box", loc);
        std::string col = in.to_text(a[4]);
        auto rgb = parse_rgb(col);
        if (!rgb) in.fail(loc, "draw.Box: '" + col + "' is not a color");
        int style = arg_int(in, a[5], "draw.Box", loc);
        // Our own border sets; negative styles leave the center transparent.
        static const char32_t* const sets[] = {
            U"┌┐└┘─│", U"╔╗╚╝═║", U"╭╮╰╯─│", U"┏┓┗┛━┃", U"++++-|", U"┌┐└┘╌╎", U"██████", U"▛▜▙▟▀▌",
        };
        int idx = (style < 0 ? -style : style);
        idx = idx < 1 ? 1 : idx > 8 ? 8 : idx;
        const char32_t* g = sets[idx - 1];
        for (int yy = 0; yy < h; ++yy) {
            for (int xx = 0; xx < w; ++xx) {
                const bool top = yy == 0, bottom = yy == h - 1, left = xx == 0, right = xx == w - 1;
                char32_t ch;
                if (top && left) ch = g[0];
                else if (top && right) ch = g[1];
                else if (bottom && left) ch = g[2];
                else if (bottom && right) ch = g[3];
                else if (top || bottom) ch = g[4];
                else if (left || right) ch = idx == 8 && right ? U'▐' : g[5];
                else if (style < 0) continue;
                else ch = U' ';
                base_.put(x + xx, y + yy, ch, *rgb);
            }
        }
        return Value::null();
    });
    draw->method("Clear", [this](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 0, 0, "draw.Clear", loc);
        base_.clear();
        prints_.clear();
        message_row_ = 0;
        return Value::null();
    });
    draw->method("GetSymbol", [this](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 2, 2, "draw.GetSymbol", loc);
        int x = arg_int(in, a[0], "draw.GetSymbol", loc), y = arg_int(in, a[1], "draw.GetSymbol", loc);
        std::string s;
        if (final_.inside(x, y)) utf8_append(s, shown_as_text(final_.at(x, y).ch));  // as shown last frame
        return Value::string(s);
    });
    draw->method("Player", [](Interpreter&, Args&, SourceLoc) { return Value::null(); });
    in.set_global("draw", Value::object(draw));
}

// The `web` namespace: what only a page can do. Elsewhere the functions
// return false and web.path is a plain variable, so a script runs anywhere.
void Runtime::register_web() {
    auto web = std::make_shared<HostObject>("web");
    web->getter("available", [this] { return Value::boolean(options_.web); })
        .getter("language", [this] { return Value::string(web_language_); })
        .getter("path", [this] { return Value::string(web_path_); })
        .setter("path", [this](Interpreter& in, const Value& v, SourceLoc) {
            std::string p = in.to_text(v);
            if (p == web_path_) return;
            web_path_ = p;
            if (options_.web) requests_.emplace_back("path", p);
        })
        .method("Open", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "web.Open", loc);
            const std::string url = in.to_text(a[0]), low = to_lower_ascii(url);
            if (low.rfind("https://", 0) != 0 && low.rfind("http://", 0) != 0 && low.rfind("mailto:", 0) != 0) {
                in.fail(loc, "web.Open only opens http, https and mailto addresses, got '" + url + "'");
            }
            if (options_.web) requests_.emplace_back("open", url);
            return Value::boolean(options_.web);
        })
        .method("Copy", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "web.Copy", loc);
            if (options_.web) requests_.emplace_back("copy", in.to_text(a[0]));
            return Value::boolean(options_.web);
        });
    interp_->set_global("web", Value::object(web));
}

// ------------------------------------------------------------- run loops

int Runtime::run_text(std::ostream& err) {
    for (;;) {
        step();
        if (quit_ || http_->idle()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1000 / cfg_.fps));
    }
    for (const auto& e : errors_) err << e << '\n';
    return errors_.empty() ? 0 : 1;
}

int Runtime::run_headless(long frames, const std::vector<Press>& presses, std::ostream& out, std::ostream& err) {
    for (long f = 0; f < frames && !quit_; ++f) {
        for (const auto& p : presses) {
            if (p.frame == f) keys_.press(p.action, 0, false);
            if (p.frame + 1 == f) keys_.release(p.action);
        }
        step();
    }
    out << final_.text();
    for (const auto& e : errors_) err << e << '\n';
    return errors_.empty() ? 0 : 1;
}

} // namespace stone
