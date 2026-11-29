#include "stone/runtime.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iostream>
#include <iterator>
#include <thread>

#include "stone/natives.hpp"
#include "stone/terminal.hpp"

namespace stone {

// ---------------------------------------------------------------------- Keys

namespace {
const char* const kActionNames[Keys::kCount] = {
    "left", "right", "up", "down", "primary", "back", "ability1", "ability2", "bumpL", "bumpR",
};
}

const char* Keys::name(int action) { return kActionNames[action]; }

int Keys::action_for_key(int key) {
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

// ------------------------------------------------------------------- Runtime

Runtime::Runtime(Options options) : options_(std::move(options)), cfg_(options_.config) {
    Interpreter::Options io;
    io.search_paths = options_.search_paths;
    io.storage_dir = options_.storage_dir;
    io.seed = options_.seed;
    interp_ = std::make_unique<Interpreter>(*this, io);
    register_stdlib(*interp_);
    register_globals();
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
    if (base_.width() != cfg_.width || base_.height() != cfg_.height) base_.resize(cfg_.width, cfg_.height);
    base_.clear();
    prints_.clear();
    message_row_ = 0;
    try {
        interp_->run_frame(*main_);
    } catch (const RuntimeError& e) {
        record_error(e);  // SPEC 11: abort this frame only
    }
    compose();
    keys_.end_frame();
    ++frame_;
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
    for (const auto& p : prints_) final_.draw_text(p.x, p.y, p.text, p.color, frame_);
}

// --------------------------------------------------------------- prints

namespace {

bool parse_int(const std::string& s, std::size_t& i, int& out) {
    while (i < s.size() && s[i] == ' ') ++i;
    std::size_t start = i;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i;
    std::size_t digits = i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
    if (i == digits) return false;
    out = std::stoi(s.substr(start, i - start));
    while (i < s.size() && s[i] == ' ') ++i;
    return true;
}

} // namespace

void Runtime::print(Interpreter&, const std::string& text, SourceLoc) {
    if (options_.console) {
        std::cout << text << std::endl;
        return;
    }
    // SPEC 9.3: positional forms are ">mX,Y,[#color,]text".
    if (!text.empty()) {
        const char mode = text[0];
        if (mode == '(') return;  // facial expressions need the player sprite
        if (mode == '`' || mode == 'c' || mode == 'o' || mode == 'h' || mode == 'f') {
            std::size_t i = 1;
            int x = 0, y = 0;
            if (parse_int(text, i, x) && i < text.size() && text[i] == ',' && parse_int(text, ++i, y) &&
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
                if (mode != '`') {
                    // No player or foe outside the game: anchor at the center.
                    x += cfg_.width / 2;
                    y += cfg_.height / 2;
                }
                prints_.push_back(PrintOp{x, y, color, rest});
                return;
            }
        }
    }
    // Plain message: stacked from the top-left corner.
    prints_.push_back(PrintOp{0, message_row_, ColorSpec{}, text});
    int lines = 1;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n' || (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == 'n')) ++lines;
    }
    message_row_ += lines;
}

void Runtime::command(Interpreter&, const std::string& name, const std::string& args, SourceLoc) {
    // Equipment, abilities and sound only exist inside the game.
    if (options_.console) std::cout << "\x1b[2m<" << name << (args.empty() ? "" : " " + args) << ">\x1b[0m" << std::endl;
}

// -------------------------------------------------------------- globals

namespace {

using Args = std::vector<Value>;

std::tm local_now() {
    std::time_t t = std::time(nullptr);
    std::tm out{};
    localtime_r(&t, &out);
    return out;
}

std::tm utc_now() {
    std::time_t t = std::time(nullptr);
    std::tm out{};
    gmtime_r(&t, &out);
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
        .setter("border", [&c](Interpreter& in, const Value& v, SourceLoc) { c.border = in.truthy(v); });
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

    auto input = std::make_shared<HostObject>("input");
    input->value("x", Value::integer(-1)).value("y", Value::integer(-1));
    in.set_global("input", Value::object(input));

    auto sys = std::make_shared<HostObject>("sys");
    sys->value("isPC", Value::boolean(true))
        .value("isMobile", Value::boolean(false))
        .value("os", Value::string("Linux"))
        .value("fileUrl", Value::string("local"));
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
        if (final_.inside(x, y)) utf8_append(s, final_.at(x, y).ch);  // as shown last frame
        return Value::string(s);
    });
    draw->method("Player", [](Interpreter&, Args&, SourceLoc) { return Value::null(); });
    in.set_global("draw", Value::object(draw));
}

// ------------------------------------------------------------- run loops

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

int Runtime::run_terminal() {
    Terminal term;
    if (!term.open()) {
        std::cerr << "mindstone: this needs an interactive terminal (use --frames N to run without one)\n";
        return 1;
    }
    Renderer renderer;
    std::string title;
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    auto next = start;
    while (!quit_) {
        const double now = std::chrono::duration<double>(clock::now() - start).count();
        for (const auto& ev : term.poll()) {
            if (ev.key == kKeyEscape || ev.key == kKeyCtrlC) {
                quit_ = true;
                break;
            }
            int a = Keys::action_for_key(ev.key);
            if (a < 0) continue;
            if (ev.type == KeyEvent::Release) keys_.release(a);
            else keys_.press(a, now, ev.type == KeyEvent::Repeat);
        }
        if (quit_) break;
        keys_.update(now);
        if (term.take_resized()) renderer.invalidate();

        step();

        if (cfg_.title != title) {
            title = cfg_.title;
            term.set_title(title);
        }
        Renderer::Layout layout;
        term.size(layout.cols, layout.rows);
        layout.border = cfg_.border;
        layout.background = cfg_.background;
        std::string status = last_error_.empty() ? "Esc: sair  ·  setas/WASD  ·  Enter/Espaço  ·  x z c q e"
                                                 : "erro: " + last_error_;
        term.write(renderer.render(final_, layout, status, term.truecolor()));

        next += std::chrono::microseconds(1000000 / std::max(1, cfg_.fps));
        const auto now_tp = clock::now();
        if (next < now_tp) next = now_tp;  // running late: do not try to catch up
        std::this_thread::sleep_until(next);
    }
    term.close();
    if (!errors_.empty()) {
        std::cerr << "mindstone: " << errors_.size() << " runtime error(s):\n";
        for (const auto& e : errors_) std::cerr << "  " << e << '\n';
    }
    return 0;
}

} // namespace stone
