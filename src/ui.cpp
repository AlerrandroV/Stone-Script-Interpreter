#include "stone/ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <optional>

#include "stone/natives.hpp"
#include "stone/runtime.hpp"

namespace stone {

namespace {

using Args = std::vector<Value>;

constexpr int kAuto = -1;           // text.w: as wide as the text
constexpr int kMaxStageDepth = 3;   // a stage inside a stage inside a stage
constexpr int kWheelRows = 3;

int half(int a) { return a >= 0 ? a / 2 : -((-a + 1) / 2); }  // rounds down

struct Color {
    std::string text;
    ColorSpec spec;
};

Color make_color(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    Color c;
    c.spec.rgb = Rgb{r, g, b};
    c.text = to_hex(c.spec.rgb);
    return c;
}

Color arg_color(Interpreter& in, const Value& v, const std::string& name, SourceLoc loc) {
    const std::string t = in.to_text(v);
    auto spec = parse_color_spec(t);
    if (!spec) in.fail(loc, name + ": '" + t + "' is not a color");
    return Color{spec->rainbow ? t : to_hex(spec->rgb), *spec};
}

// ------------------------------------------------------------- rich text

// One character of a Text or Table, with what the metadata said about it.
struct Glyph {
    char32_t ch = U' ';
    bool has_color = false, has_bg = false;
    ColorSpec color;
    Rgb bg;
    int link = -1;
};
using Line = std::vector<Glyph>;

// Reads [color=#x]..[/color], [bg=#x]..[/bg], [link=dest]..[/link] and
// [raw=N] (the next N characters are plain text). Anything else in brackets
// stays as written.
Line parse_rich(const std::string& text, std::vector<std::string>& links) {
    const std::u32string s = utf8_decode(text);
    Line out;
    std::vector<ColorSpec> colors;
    std::vector<Rgb> bgs;
    int link = -1;
    std::size_t raw = 0;
    auto push = [&](char32_t ch) {
        Glyph g;
        g.ch = ch;
        if (!colors.empty()) g.has_color = true, g.color = colors.back();
        if (!bgs.empty()) g.has_bg = true, g.bg = bgs.back();
        g.link = link;
        out.push_back(g);
    };
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == U'\r') continue;
        if (raw > 0) {
            --raw;
            push(s[i]);
            continue;
        }
        if (s[i] == U'\\' && i + 1 < s.size() && s[i + 1] == U'n') {
            push(U'\n');
            ++i;
            continue;
        }
        if (s[i] == U'[') {
            const std::size_t end = s.find(U']', i);
            if (end != std::u32string::npos) {
                std::string tag;
                for (std::size_t k = i + 1; k < end; ++k) utf8_append(tag, s[k]);
                const std::size_t eq = tag.find('=');
                const std::string name = tag.substr(0, eq), arg = eq == std::string::npos ? "" : tag.substr(eq + 1);
                bool known = true;
                if (name == "color" && !arg.empty()) {
                    if (auto c = parse_color_spec(arg)) colors.push_back(*c);
                    else known = false;
                } else if (name == "bg" && !arg.empty()) {
                    if (auto c = parse_rgb(arg)) bgs.push_back(*c);
                    else known = false;
                } else if (name == "link" && !arg.empty()) {
                    link = static_cast<int>(links.size());
                    links.push_back(arg);
                } else if (name == "raw" && !arg.empty() && arg.size() < 9 &&
                           arg.find_first_not_of("0123456789") == std::string::npos) {
                    raw = static_cast<std::size_t>(std::atol(arg.c_str()));
                } else if (tag == "/color" && !colors.empty()) {
                    colors.pop_back();
                } else if (tag == "/bg" && !bgs.empty()) {
                    bgs.pop_back();
                } else if (tag == "/link" && link >= 0) {
                    link = -1;
                } else {
                    known = false;
                }
                if (known) {
                    i = end;
                    continue;
                }
            }
        }
        push(s[i]);
    }
    return out;
}

std::vector<Line> split_glyphs(const Line& all) {
    std::vector<Line> lines(1);
    for (const Glyph& g : all) {
        if (g.ch == U'\n') lines.emplace_back();
        else lines.back().push_back(g);
    }
    return lines;
}

int widest(const std::vector<Line>& lines) {
    std::size_t w = 0;
    for (const auto& l : lines) w = std::max(w, l.size());
    return static_cast<int>(w);
}

// Breaks at spaces; a word longer than the line is cut.
std::vector<Line> wrap_lines(const std::vector<Line>& lines, int width) {
    const std::size_t w = static_cast<std::size_t>(std::max(1, width));
    std::vector<Line> out;
    for (const Line& l : lines) {
        std::size_t at = 0;
        do {
            if (l.size() - at <= w) {
                out.emplace_back(l.begin() + static_cast<std::ptrdiff_t>(at), l.end());
                break;
            }
            std::size_t first = at;  // leading spaces are not a place to break
            while (first < l.size() && l[first].ch == U' ') ++first;
            std::size_t cut = at + w;
            while (cut > first && l[cut].ch != U' ') --cut;
            const bool at_space = cut > first;
            if (!at_space) cut = at + w;
            out.emplace_back(l.begin() + static_cast<std::ptrdiff_t>(at), l.begin() + static_cast<std::ptrdiff_t>(cut));
            at = cut;
            if (at_space) {
                while (at < l.size() && l[at].ch == U' ') ++at;
            }
        } while (at < l.size());
    }
    return out;
}

std::string plain(const Line& l) {
    std::string s;
    for (const Glyph& g : l) utf8_append(s, g.ch);
    return s;
}

// ---------------------------------------------------------------- pieces

char32_t mirror_x(char32_t c) {
    static const std::u32string a = U"/\\()<>[]{}┌┐└┘├┤╔╗╚╝╭╮╰╯▌▐", b = U"\\/)(><][}{┐┌┘└┤├╗╔╝╚╮╭╯╰▐▌";
    const std::size_t i = a.find(c);
    return i == std::u32string::npos ? c : b[i];
}
char32_t mirror_y(char32_t c) {
    static const std::u32string a = U"/\\^v┌└┐┘┬┴╔╚╗╝╭╰╮╯▀▄", b = U"\\/v^└┌┘┐┴┬╚╔╝╗╰╭╯╮▄▀";
    const std::size_t i = a.find(c);
    return i == std::u32string::npos ? c : b[i];
}

enum Kind { kPanel, kScroll, kText, kTable, kButton, kAnim, kCanvas, kList, kTabs, kInput, kStage, kKinds };

struct CanvasCell {
    char32_t ch = 0;  // 0: nothing drawn here
    Rgb fg{255, 255, 255};
    bool has_bg = false;
    Rgb bg;
};

using Sprite = std::vector<std::u32string>;

// Frames of an animation, separated by lines with only %%.
std::vector<Sprite> parse_sprites(const std::string& text) {
    std::vector<Sprite> frames(1);
    std::u32string line;
    const std::u32string s = utf8_decode(text) + U'\n';
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == U'\r') continue;
        if (s[i] != U'\n') {
            line += s[i];
            continue;
        }
        if (line == U"%%") frames.emplace_back();
        else frames.back().push_back(line);
        line.clear();
    }
    for (auto& f : frames) {
        while (f.size() > 1 && f.back().empty()) f.pop_back();
    }
    return frames;
}

} // namespace

// Every kind of component in one struct: which fields count, and which names
// the script sees, depends on `kind` (UiApi below).
struct UiNode : Object {
    Ui* ui = nullptr;  // null once the runtime is gone
    int kind = kPanel;
    std::weak_ptr<UiNode> parent;
    int x = 0, y = 0, w = 20, h = 5;
    int ax = 1, ay = 1, dx = 1, dy = 1;  // 0 left/top, 1 center, 2 right/bottom
    int visible = 2;                     // 0 false, 1 true, 2 inherit
    std::optional<Rgb> bg;
    Color color = make_color(255, 255, 255);

    // Panel, Scroll
    std::vector<std::shared_ptr<UiNode>> children;
    bool clip = false;
    int style = 1;
    double scroll = 0, flick = 0;  // Scroll and List
    bool bar = true;

    // Text, Table, Button, Input, Stage (the code)
    std::string text;
    int align = 0;
    bool wrap = true;
    Value on_link;

    // Table, List, Tabs
    Value rows;
    bool header = true;

    // Button, List, Tabs, Input
    Color tcolor = make_color(255, 255, 255), bcolor = make_color(255, 255, 255), hcolor = make_color(255, 255, 0);
    Rgb sbg{60, 60, 90};
    std::string sound = "confirm", placeholder;
    Value on_pressed, on_down, on_up, on_change, on_submit;
    int selected = 0;
    int cursor = 0, limit = 200, held = 0;
    bool hover = false;

    // Anim
    std::vector<Sprite> frames;
    std::vector<std::shared_ptr<UiNode>> layers;
    int duration = 1, tick = 0, pivot_x = 0, pivot_y = 0;
    bool flip_x = false, flip_y = false, loop = false, playing = false, paused = false;
    bool play_on_start = false, started = false, game_pause = false;

    // Canvas
    std::vector<CanvasCell> cells;
    int cells_w = 0, cells_h = 0;
    int blend = 0;

    // Stage
    std::unique_ptr<Runtime> game;
    std::string load_error;
    bool pending = false;  // starts when first drawn, with its final size
    double owed = 0;  // child frames due, for a different config.fps

    // Text and Table, after layout.
    std::vector<Line> laid;
    std::vector<std::string> links;
    bool dirty = true;

    std::string type_name() const override;
    std::string to_text(Interpreter&) override { return "[" + type_name() + "]"; }
    bool get_member(Interpreter& in, const std::string& name, Value& out, SourceLoc loc) override;
    bool set_member(Interpreter& in, const std::string& name, const Value& v, SourceLoc loc) override;
    bool call_method(Interpreter& in, const std::string& name, Args& args, Value& out, SourceLoc loc) override;

    std::shared_ptr<UiNode> self() { return std::static_pointer_cast<UiNode>(shared_from_this()); }
    bool is_box() const { return kind == kPanel || kind == kScroll; }
    bool solid() const { return bg.has_value() || (kind == kPanel && style > 0); }

    // The component's width: a text without `w` is as wide as its content.
    int width() {
        if (w != kAuto) return w;
        layout();
        return widest(laid);
    }
    void layout();
    void layout_table();
    const std::vector<Line>& lines() {
        layout();
        return laid;
    }

    // Position inside the parent, before the parent's scrolling.
    int rel_x(int pw) { return half(pw * dx - width() * ax) + x; }
    int rel_y(int ph) { return half(ph * dy - h * ay) + y; }

    int content_height() {
        if (kind == kList) return static_cast<int>(items().size());
        int bottom = 0;
        for (auto& c : children) {
            if (c->visible != 0) bottom = std::max(bottom, c->rel_y(h) + c->h);
        }
        return bottom;
    }
    int max_scroll() { return std::max(0, content_height() - h); }
    int scroll_row() { return static_cast<int>(std::floor(std::clamp(scroll, 0.0, static_cast<double>(max_scroll())))); }
    void scroll_by(double rows_down) {
        scroll = std::clamp(scroll + rows_down, 0.0, static_cast<double>(max_scroll()));
    }

    std::vector<Value> items() const {
        auto a = rows.is_object() ? std::dynamic_pointer_cast<ArrayObject>(rows.as_object()) : nullptr;
        return a ? a->items : std::vector<Value>{};
    }
    std::vector<std::string> labels() const;

    static std::size_t index(int xx, int yy, int width) {
        return static_cast<std::size_t>(yy) * static_cast<std::size_t>(width) + static_cast<std::size_t>(xx);
    }
    void fit_cells() {
        if (cells_w == w && cells_h == h) return;
        std::vector<CanvasCell> next(static_cast<std::size_t>(std::max(0, w)) * static_cast<std::size_t>(std::max(0, h)));
        for (int yy = 0; yy < std::min(h, cells_h); ++yy)
            for (int xx = 0; xx < std::min(w, cells_w); ++xx)
                next[index(xx, yy, w)] = cells[index(xx, yy, cells_w)];
        cells = std::move(next);
        cells_w = w;
        cells_h = h;
    }
    CanvasCell* cell(int cx, int cy) {
        fit_cells();
        if (cx < 0 || cy < 0 || cx >= w || cy >= h) return nullptr;
        return &cells[index(cx, cy, w)];
    }

    void load_sprites(const std::string& sheet) {
        frames = parse_sprites(sheet);
        w = 0;
        h = 0;
        for (const auto& f : frames) {
            h = std::max(h, static_cast<int>(f.size()));
            for (const auto& l : f) w = std::max(w, static_cast<int>(l.size()));
        }
        duration = std::max(1, static_cast<int>(frames.size()) * 6);
        tick = 0;
    }
    int frame_index() const {
        const int n = static_cast<int>(frames.size());
        return n <= 1 ? 0 : std::clamp(static_cast<int>(static_cast<long long>(tick) * n / std::max(1, duration)), 0, n - 1);
    }
    void advance() {
        if (play_on_start && !started) started = playing = true;
        if (!playing || paused) return;
        if (++tick < duration) return;
        if (loop) {
            tick = 0;
        } else {
            tick = duration - 1;
            playing = false;
        }
    }

    // "line:col: message", without the made-up name of the stage's script.
    std::string stage_error() const {
        const std::string e = !load_error.empty() ? load_error : game ? game->last_error() : "";
        const std::size_t at = e.find("stage.ss:");
        return at == std::string::npos ? e : e.substr(at + 9);
    }
    void load_stage(const std::string& code);
    void start_stage();
    int stage_x() const { return game ? half(w - game->screen().width()) : 0; }
    int stage_y() const { return game ? half(h - game->screen().height()) : 0; }

    int link_at(int lx, int ly) {
        layout();
        if (ly < 0 || ly >= static_cast<int>(laid.size())) return -1;
        const Line& l = laid[static_cast<std::size_t>(ly)];
        const int at = lx - half((width() - static_cast<int>(l.size())) * align);
        return at >= 0 && at < static_cast<int>(l.size()) ? l[static_cast<std::size_t>(at)].link : -1;
    }
    // Which tab is at column lx: labels are drawn as " A " side by side.
    int tab_at(int lx) const {
        int at = 0, i = 0;
        for (const std::string& s : labels()) {
            const int n = static_cast<int>(utf8_length(s)) + 2;
            if (lx >= at && lx < at + n) return i;
            at += n + 1;
            ++i;
        }
        return -1;
    }
    bool interactive(int lx, int ly) {
        switch (kind) {
            case kButton: case kInput: case kStage: return true;
            case kText: case kTable: return !on_link.is_null() && link_at(lx, ly) >= 0;
            case kList: return ly + scroll_row() < static_cast<int>(items().size());
            case kTabs: return tab_at(lx) >= 0;
            default: return false;
        }
    }
};

std::vector<std::string> UiNode::labels() const {
    std::vector<std::string> out;
    for (const Value& v : items()) out.push_back(ui ? ui->rt_.interpreter().to_text(v) : "");
    return out;
}

void UiNode::layout() {
    if (!dirty) return;
    dirty = false;
    links.clear();
    if (kind == kTable) {
        layout_table();
        return;
    }
    laid = split_glyphs(parse_rich(text, links));
    if (w != kAuto && wrap) laid = wrap_lines(laid, w);
}

void UiNode::layout_table() {
    laid.clear();
    if (!ui) return;
    Interpreter& in = ui->rt_.interpreter();
    std::vector<std::vector<std::vector<Line>>> cells_of;  // row, column -> lines
    std::vector<int> widths;
    for (const Value& row : items()) {
        cells_of.emplace_back();
        auto a = row.is_object() ? std::dynamic_pointer_cast<ArrayObject>(row.as_object()) : nullptr;
        if (!a) continue;
        for (std::size_t c = 0; c < a->items.size(); ++c) {
            cells_of.back().push_back(split_glyphs(parse_rich(in.to_text(a->items[c]), links)));
            if (widths.size() <= c) widths.push_back(1);
            widths[c] = std::max(widths[c], widest(cells_of.back().back()));
        }
    }
    if (widths.empty()) return;
    if (w != kAuto) {
        // Too wide: the widest column gives way first.
        int total = static_cast<int>(widths.size()) * 3 + 1;
        for (int c : widths) total += c;
        while (total > w) {
            auto big = std::max_element(widths.begin(), widths.end());
            if (*big <= 3) break;
            --*big;
            --total;
        }
    }
    bool tall = false;
    for (auto& row : cells_of) {
        for (std::size_t c = 0; c < row.size(); ++c) {
            row[c] = wrap_lines(row[c], widths[c]);
            tall = tall || row[c].size() > 1;
        }
    }
    auto edge = [&](char32_t left, char32_t mid, char32_t right) {
        Line l;
        auto add = [&](char32_t ch) {
            Glyph g;
            g.ch = ch;
            g.has_color = true;
            g.color = bcolor.spec;
            l.push_back(g);
        };
        for (std::size_t c = 0; c < widths.size(); ++c) {
            add(c ? mid : left);
            for (int i = 0; i < widths[c] + 2; ++i) add(U'─');
        }
        add(right);
        laid.push_back(l);
    };
    edge(U'┌', U'┬', U'┐');
    for (std::size_t r = 0; r < cells_of.size(); ++r) {
        const auto& row = cells_of[r];
        const bool head = header && r == 0;
        std::size_t height = 1;
        for (const auto& c : row) height = std::max(height, c.size());
        for (std::size_t k = 0; k < height; ++k) {
            Line l;
            Glyph side, space;
            side.ch = U'│';
            side.has_color = true;
            side.color = bcolor.spec;
            for (std::size_t c = 0; c < widths.size(); ++c) {
                l.push_back(side);
                l.push_back(space);
                Line part = c < row.size() && k < row[c].size() ? row[c][k] : Line{};
                for (Glyph& g : part) {
                    if (head && !g.has_color) g.has_color = true, g.color = hcolor.spec;
                }
                part.resize(static_cast<std::size_t>(widths[c]), space);
                l.insert(l.end(), part.begin(), part.end());
                l.push_back(space);
            }
            l.push_back(side);
            laid.push_back(l);
        }
        if (r + 1 < cells_of.size() && (head || tall)) edge(U'├', U'┼', U'┤');
    }
    edge(U'└', U'┴', U'┘');
}

void UiNode::load_stage(const std::string& code) {
    text = code;
    game.reset();
    load_error.clear();
    pending = true;
}

void UiNode::start_stage() {
    pending = false;
    game.reset();
    load_error.clear();
    owed = 0;
    if (!ui) return;
    Runtime& host = ui->rt_;
    Runtime::Options o = host.options();
    o.storage_dir.clear();  // a sample must not touch the reader's saved data
    o.files_dir.clear();
    o.args.clear();
    o.console = false;
    o.text_out = nullptr;
    o.text_in = nullptr;
    o.web = false;
    o.depth = host.options().depth + 1;
    o.config = RuntimeConfig{};
    o.config.width = std::clamp(w, 1, 400);  // smaller than a game's screen, if need be
    o.config.height = std::clamp(h, 1, 200);
    o.config.border = false;
    o.config.title = "stage";
    auto rt = std::make_unique<Runtime>(o);
    // Next to the main script, so import finds the same files.
    std::string dir = host.interpreter().main_dir();
    if (!dir.empty() && dir.back() != '/') dir += '/';
    const std::string path = dir + "stage.ss";
    Diagnostics diags("stage");
    if (rt->load_text(path, text, diags)) {
        game = std::move(rt);
    } else {
        const auto& d = diags.items().front();
        load_error = std::to_string(d.loc.line) + ":" + std::to_string(d.loc.col) + ": " + d.message;
    }
}

// ------------------------------------------------------------- script API

// What scripts can read, write and call on each kind of component.
struct UiApi {
    using Get = Value (*)(Interpreter&, UiNode&);
    using Set = void (*)(Interpreter&, UiNode&, const Value&, SourceLoc);
    using Call = Value (*)(Interpreter&, UiNode&, Args&, SourceLoc);
    struct Member {
        const char* name;
        Get get = nullptr;
        Set set = nullptr;
        Call call = nullptr;
    };
    struct Class {
        const char* label;
        std::vector<Member> members;                    // as listed in the manual
        std::map<std::string, const Member*> by_name;  // lower case, with Component's
    };

    static const std::vector<Class>& classes();
    static const std::vector<Member>& component();
    static const Class& of(const UiNode& n) { return classes()[static_cast<std::size_t>(n.kind)]; }
};

namespace {

using M = UiApi::Member;

Value num(int i) { return Value::integer(i); }
Value str(const std::string& s) { return Value::string(s); }

int get_int(Interpreter& in, const Value& v, const char* what, SourceLoc loc) { return arg_int(in, v, what, loc); }

int size_arg(Interpreter& in, const Value& v, const char* what, SourceLoc loc) {
    return std::clamp(arg_int(in, v, what, loc), 0, 4000);
}

void need(Interpreter& in, const Args& a, std::size_t lo, std::size_t hi, const char* name, SourceLoc loc) {
    check_arity(in, a, lo, hi, name, loc);
}

Value fn_arg(Interpreter& in, const Args& a, const char* name, SourceLoc loc) {
    check_arity(in, a, 1, 1, name, loc);
    if (a[0].is_null()) return a[0];
    if (!a[0].is_object() || !a[0].as_object()->is_callable()) {
        in.fail(loc, std::string(name) + " expects a function, got " + in.type_of(a[0]));
    }
    return a[0];
}

const char* const kXNames[] = {"left", "center", "right"};
const char* const kYNames[] = {"top", "center", "bottom"};

int pick(Interpreter& in, const Value& v, const char* const (&names)[3], const char* what, SourceLoc loc) {
    const std::string t = to_lower_ascii(in.to_text(v));
    for (int i = 0; i < 3; ++i) {
        if (t == names[i]) return i;
    }
    in.fail(loc, std::string(what) + ": '" + t + "' is not one of " + names[0] + ", " + names[1] + ", " + names[2]);
}

// "top_left" and, as one example in the game's manual writes, "left_bottom".
void pick_pair(Interpreter& in, const Value& v, int& hx, int& vy, const char* what, SourceLoc loc) {
    const std::string t = to_lower_ascii(in.to_text(v));
    const std::size_t u = t.find('_');
    const std::string a = t.substr(0, u), b = u == std::string::npos ? "" : t.substr(u + 1);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            if ((a == kYNames[i] && b == kXNames[j]) || (b == kYNames[i] && a == kXNames[j])) {
                vy = i;
                hx = j;
                return;
            }
        }
    }
    in.fail(loc, std::string(what) + ": '" + t + "' is not a position such as top_left or center_center");
}

std::string pair_name(int hx, int vy) { return std::string(kYNames[vy]) + "_" + kXNames[hx]; }

Value array_of(std::vector<Value> items) {
    auto a = std::make_shared<ArrayObject>();
    a->items = std::move(items);
    return Value::object(a);
}

Value array_arg(Interpreter& in, const Value& v, const char* what, SourceLoc loc) {
    if (v.is_object() && std::dynamic_pointer_cast<ArrayObject>(v.as_object())) return v;
    in.fail(loc, std::string(what) + " expects an array, got " + in.type_of(v));
}

std::shared_ptr<UiNode> node_arg(Interpreter& in, const Value& v, const char* what, SourceLoc loc) {
    auto n = v.is_object() ? std::dynamic_pointer_cast<UiNode>(v.as_object()) : nullptr;
    if (!n) in.fail(loc, std::string(what) + " expects a UI component, got " + in.type_of(v));
    return n;
}

void detach(UiNode& n) {
    if (auto p = n.parent.lock()) {
        auto& c = p->children;
        c.erase(std::remove_if(c.begin(), c.end(), [&](const auto& e) { return e.get() == &n; }), c.end());
    }
    n.parent.reset();
}

void clear_children(UiNode& n) {
    auto old = std::move(n.children);
    n.children.clear();
    for (auto& c : old) c->parent.reset();
}

void absolute(UiNode& n, int& ax, int& ay, const RuntimeConfig& cfg) {
    int px = 0, py = 0, pw = cfg.width, ph = cfg.height;
    if (auto p = n.parent.lock()) {
        absolute(*p, px, py, cfg);
        pw = p->width();
        ph = p->h;
        if (p->kind == kScroll) py -= p->scroll_row();
    }
    ax = px + n.rel_x(pw);
    ay = py + n.rel_y(ph);
}

#define COLOR_MEMBER(NAME, FIELD, LABEL)                                    \
    M{NAME, [](Interpreter&, UiNode& n) { return str(n.FIELD.text); },      \
      [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {       \
          n.FIELD = arg_color(in, v, LABEL, loc);                           \
          n.dirty = true;                                                   \
      }}
#define CALLBACK_MEMBER(NAME, FIELD, LABEL)                                        \
    M{NAME, nullptr, nullptr, [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) { \
          n.FIELD = fn_arg(in, a, LABEL, loc);                                     \
          return Value::null();                                                    \
      }}
#define BOOL_MEMBER(NAME, FIELD)                                       \
    M{NAME, [](Interpreter&, UiNode& n) { return Value::boolean(n.FIELD); }, \
      [](Interpreter& in, UiNode& n, const Value& v, SourceLoc) {      \
          n.FIELD = in.truthy(v);                                      \
          n.dirty = true;                                              \
      }}
#define INT_MEMBER(NAME, FIELD, LABEL)                                 \
    M{NAME, [](Interpreter&, UiNode& n) { return num(n.FIELD); },      \
      [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.FIELD = get_int(in, v, LABEL, loc); }}
#define TEXT_MEMBER(NAME, FIELD)                                       \
    M{NAME, [](Interpreter&, UiNode& n) { return str(n.FIELD); },      \
      [](Interpreter& in, UiNode& n, const Value& v, SourceLoc) {      \
          std::string t = in.to_text(v);                               \
          if (t != n.FIELD) {                                          \
              n.FIELD = std::move(t);                                  \
              n.dirty = true;                                          \
          }                                                            \
      }}
#define ROWS_MEMBER(NAME, LABEL)                                       \
    M{NAME, [](Interpreter&, UiNode& n) { return n.rows; },            \
      [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {  \
          n.rows = array_arg(in, v, LABEL, loc);                       \
          n.dirty = true;                                              \
      }}
#define ALIGN_MEMBER(LABEL)                                            \
    M{"align", [](Interpreter&, UiNode& n) { return str(kXNames[n.align]); }, \
      [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.align = pick(in, v, kXNames, LABEL, loc); }}
#define SCROLL_MEMBERS                                                                      \
    M{"scrollY", [](Interpreter&, UiNode& n) { return num(n.scroll_row()); },               \
      [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {                       \
          n.scroll = std::clamp(get_int(in, v, "scrollY", loc), 0, n.max_scroll());         \
          n.flick = 0;                                                                      \
      }},                                                                                   \
    M{"maxScroll", [](Interpreter&, UiNode& n) { return num(n.max_scroll()); }}

M style_member() {
    return M{"style", [](Interpreter&, UiNode& n) { return num(n.style); },
             [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.style = get_int(in, v, "style", loc); }};
}

M fit_member() {
    return M{"Fit", nullptr, nullptr, [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                 need(in, a, 0, 0, "Fit", loc);
                 n.h = static_cast<int>(n.lines().size());
                 return num(n.h);
             }};
}

M lines_member() {
    return M{"lines", [](Interpreter&, UiNode& n) {
                 std::vector<Value> out;
                 for (const Line& l : n.lines()) out.push_back(str(plain(l)));
                 return array_of(std::move(out));
             }};
}

void canvas_color(Interpreter& in, UiNode& n, Args& a, bool fg, const char* name, SourceLoc loc) {
    if (a.size() != 1 && a.size() != 3) in.fail(loc, std::string(name) + " expects (color) or (x, y, color)");
    const std::string t = in.to_text(a.back());
    auto rgb = parse_rgb(t);
    if (!rgb) in.fail(loc, std::string(name) + ": '" + t + "' is not a color");
    auto apply = [&](CanvasCell& c) {
        if (fg) c.fg = *rgb;
        else c.has_bg = true, c.bg = *rgb;
    };
    if (a.size() == 1) {
        n.fit_cells();
        for (auto& c : n.cells) apply(c);
    } else if (CanvasCell* c = n.cell(arg_int(in, a[0], name, loc), arg_int(in, a[1], name, loc))) {
        apply(*c);
    }
}

char32_t first_glyph(Interpreter& in, const Value& v) {
    const std::u32string s = utf8_decode(in.to_text(v));
    return s.empty() ? U' ' : s[0];
}

Rgb rgb_arg(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    const std::string t = in.to_text(v);
    auto rgb = parse_rgb(t);
    if (!rgb) in.fail(loc, std::string(name) + ": '" + t + "' is not a color");
    return *rgb;
}

const char* const kBlendNames[] = {"opaque", "multiply", "divide", "add", "subtract"};

Rgb blend_rgb(int mode, Rgb below, Rgb top) {
    auto one = [mode](int b, int t) {
        int r = t;
        if (mode == 1) r = b * t / 255;
        else if (mode == 2) r = t == 0 ? 255 : b * 255 / t;
        else if (mode == 3) r = b + t;
        else if (mode == 4) r = b - t;
        return static_cast<std::uint8_t>(std::clamp(r, 0, 255));
    };
    return Rgb{one(below.r, top.r), one(below.g, top.g), one(below.b, top.b)};
}

} // namespace

const std::vector<UiApi::Member>& UiApi::component() {
    static const std::vector<M> members = {
        INT_MEMBER("x", x, "component.x"),
        INT_MEMBER("y", y, "component.y"),
        M{"w", [](Interpreter&, UiNode& n) { return num(n.width()); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {
              const int w = size_arg(in, v, "component.w", loc);
              if (w != n.w) n.w = w, n.dirty = true;
          }},
        M{"h", [](Interpreter&, UiNode& n) { return num(n.h); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.h = size_arg(in, v, "component.h", loc); }},
        M{"absoluteX", [](Interpreter&, UiNode& n) {
              int ax = 0, ay = 0;
              if (n.ui) absolute(n, ax, ay, n.ui->rt_.config());
              return num(ax);
          }},
        M{"absoluteY", [](Interpreter&, UiNode& n) {
              int ax = 0, ay = 0;
              if (n.ui) absolute(n, ax, ay, n.ui->rt_.config());
              return num(ay);
          }},
        M{"anchor", [](Interpreter&, UiNode& n) { return str(pair_name(n.ax, n.ay)); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { pick_pair(in, v, n.ax, n.ay, "anchor", loc); }},
        M{"dock", [](Interpreter&, UiNode& n) { return str(pair_name(n.dx, n.dy)); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { pick_pair(in, v, n.dx, n.dy, "dock", loc); }},
        M{"ax", [](Interpreter&, UiNode& n) { return str(kXNames[n.ax]); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.ax = pick(in, v, kXNames, "ax", loc); }},
        M{"ay", [](Interpreter&, UiNode& n) { return str(kYNames[n.ay]); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.ay = pick(in, v, kYNames, "ay", loc); }},
        M{"dx", [](Interpreter&, UiNode& n) { return str(kXNames[n.dx]); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.dx = pick(in, v, kXNames, "dx", loc); }},
        M{"dy", [](Interpreter&, UiNode& n) { return str(kYNames[n.dy]); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.dy = pick(in, v, kYNames, "dy", loc); }},
        M{"parent", [](Interpreter&, UiNode& n) {
              auto p = n.parent.lock();
              return p ? Value::object(p) : Value::null();
          }},
        M{"visible",
          [](Interpreter&, UiNode& n) { return n.visible == 2 ? str("inherit") : Value::boolean(n.visible == 1); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc) {
              n.visible = to_lower_ascii(in.to_text(v)) == "inherit" ? 2 : in.truthy(v) ? 1 : 0;
          }},
        M{"bg", [](Interpreter&, UiNode& n) { return str(n.bg ? to_hex(*n.bg) : ""); },
          [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {
              if (v.is_null() || in.to_text(v).empty()) n.bg.reset();
              else n.bg = rgb_arg(in, v, "bg", loc);
          }},
        M{"Recycle", nullptr, nullptr,
          [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
              need(in, a, 0, 0, "Recycle", loc);
              if (n.ui && n.ui->root_.get() == &n) in.fail(loc, "ui.root cannot be recycled");
              detach(n);
              return Value::null();
          }},
    };
    return members;
}

const std::vector<UiApi::Class>& UiApi::classes() {
    static const std::vector<Class> all = [] {
        const std::vector<M> panel = {
            M{"children", [](Interpreter&, UiNode& n) {
                  std::vector<Value> out;
                  out.reserve(n.children.size());
                  for (const auto& c : n.children) out.push_back(Value::object(c));
                  return array_of(std::move(out));
              }},
            BOOL_MEMBER("clip", clip),
            COLOR_MEMBER("color", color, "panel.color"),
            style_member(),
            M{"Add", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 1, 2, "panel.Add", loc);
                  auto c = node_arg(in, a[0], "panel.Add", loc);
                  for (auto p = n.self(); p; p = p->parent.lock()) {
                      if (p == c) in.fail(loc, "panel.Add: a panel cannot be inside itself");
                  }
                  if (n.ui && n.ui->root_ == c) in.fail(loc, "panel.Add: ui.root cannot be inside another panel");
                  detach(*c);
                  std::size_t at = n.children.size();
                  if (a.size() == 2) at = std::min(at, static_cast<std::size_t>(std::max(0, arg_int(in, a[1], "panel.Add", loc))));
                  n.children.insert(n.children.begin() + static_cast<std::ptrdiff_t>(at), c);
                  c->parent = n.self();
                  return Value::null();
              }},
            M{"Clear", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 0, 0, "panel.Clear", loc);
                  clear_children(n);
                  return Value::null();
              }},
            M{"Remove", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 1, 1, "panel.Remove", loc);
                  std::shared_ptr<UiNode> c;
                  if (in.primitive_of(a[0]).is_int()) {
                      const int i = arg_int(in, a[0], "panel.Remove", loc);
                      if (i < 0 || i >= static_cast<int>(n.children.size())) {
                          in.fail(loc, "panel.Remove: there is no child " + std::to_string(i));
                      }
                      c = n.children[static_cast<std::size_t>(i)];
                  } else {
                      c = node_arg(in, a[0], "panel.Remove", loc);
                      if (c->parent.lock().get() != &n) in.fail(loc, "panel.Remove: the component is not in this panel");
                  }
                  detach(*c);
                  return Value::null();
              }},
        };
        std::vector<M> scroll = panel;
        scroll.push_back(BOOL_MEMBER("bar", bar));
        for (const M& m : {SCROLL_MEMBERS}) scroll.push_back(m);
        scroll.push_back(M{"contentH", [](Interpreter&, UiNode& n) { return num(n.content_height()); }});

        const std::vector<M> text = {
            ALIGN_MEMBER("text.align"),
            COLOR_MEMBER("color", color, "text.color"),
            lines_member(),
            TEXT_MEMBER("text", text),
            BOOL_MEMBER("wrap", wrap),
            fit_member(),
            CALLBACK_MEMBER("SetLinked", on_link, "text.SetLinked"),
        };
        const std::vector<M> table = {
            ROWS_MEMBER("rows", "table.rows"),
            BOOL_MEMBER("header", header),
            COLOR_MEMBER("color", color, "table.color"),
            COLOR_MEMBER("bcolor", bcolor, "table.bcolor"),
            COLOR_MEMBER("hcolor", hcolor, "table.hcolor"),
            lines_member(),
            fit_member(),
            CALLBACK_MEMBER("SetLinked", on_link, "table.SetLinked"),
        };
        const std::vector<M> button = {
            TEXT_MEMBER("text", text),
            COLOR_MEMBER("tcolor", tcolor, "button.tcolor"),
            COLOR_MEMBER("bcolor", bcolor, "button.bcolor"),
            COLOR_MEMBER("hcolor", hcolor, "button.hcolor"),
            TEXT_MEMBER("sound", sound),
            style_member(),
            ALIGN_MEMBER("button.align"),
            M{"hover", [](Interpreter&, UiNode& n) { return Value::boolean(n.hover); }},
            CALLBACK_MEMBER("SetPressed", on_pressed, "button.SetPressed"),
            CALLBACK_MEMBER("SetDown", on_down, "button.SetDown"),
            CALLBACK_MEMBER("SetUp", on_up, "button.SetUp"),
        };
        const std::vector<M> anim = {
            COLOR_MEMBER("color", color, "anim.color"),
            M{"duration", [](Interpreter&, UiNode& n) { return num(n.duration); },
              [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {
                  const int d = get_int(in, v, "anim.duration", loc);
                  if (d < 1) in.fail(loc, "anim.duration must be at least 1");
                  n.duration = d;
                  n.tick = std::min(n.tick, d - 1);
                  for (auto& l : n.layers) l->duration = d;
              }},
            BOOL_MEMBER("flipX", flip_x),
            BOOL_MEMBER("flipY", flip_y),
            M{"frame", [](Interpreter&, UiNode& n) { return num(n.frame_index()); },
              [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {
                  const int count = static_cast<int>(n.frames.size());
                  const int f = std::clamp(get_int(in, v, "anim.frame", loc), 0, count - 1);
                  n.tick = (f * n.duration + count - 1) / count;
              }},
            BOOL_MEMBER("gamePause", game_pause),
            BOOL_MEMBER("loop", loop),
            M{"playing", [](Interpreter&, UiNode& n) { return Value::boolean(n.playing); }},
            M{"paused", [](Interpreter&, UiNode& n) { return Value::boolean(n.playing && n.paused); }},
            INT_MEMBER("pivotX", pivot_x, "anim.pivotX"),
            INT_MEMBER("pivotY", pivot_y, "anim.pivotY"),
            BOOL_MEMBER("playOnStart", play_on_start),
            M{"AddLayer", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 1, 1, "anim.AddLayer", loc);
                  if (!n.ui) return Value::null();
                  auto l = n.ui->make(kAnim);
                  l->load_sprites(in.to_text(a[0]));
                  l->duration = n.duration;
                  n.layers.push_back(l);
                  return Value::object(l);
              }},
            M{"Load", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 1, 1, "anim.Load", loc);
                  n.load_sprites(in.to_text(a[0]));
                  return Value::null();
              }},
            M{"Pause", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 0, 0, "anim.Pause", loc);
                  n.paused = true;
                  return Value::null();
              }},
            M{"Play", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 0, 0, "anim.Play", loc);
                  if (!n.playing && n.tick >= n.duration - 1) n.tick = 0;
                  n.playing = n.started = true;
                  n.paused = false;
                  return Value::null();
              }},
            M{"Stop", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 0, 0, "anim.Stop", loc);
                  n.playing = n.paused = false;
                  n.tick = 0;
                  return Value::null();
              }},
        };
        const std::vector<M> canvas = {
            M{"blend", [](Interpreter&, UiNode& n) { return str(kBlendNames[n.blend]); },
              [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {
                  const std::string t = to_lower_ascii(in.to_text(v));
                  for (int i = 0; i < 5; ++i) {
                      if (t == kBlendNames[i]) {
                          n.blend = i;
                          return;
                      }
                  }
                  in.fail(loc, "canvas.blend: '" + t + "' is not opaque, multiply, divide, add or subtract");
              }},
            M{"Get", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 2, 2, "canvas.Get", loc);
                  const CanvasCell* c = n.cell(arg_int(in, a[0], "canvas.Get", loc), arg_int(in, a[1], "canvas.Get", loc));
                  std::string s;
                  if (c && c->ch) utf8_append(s, c->ch);
                  return str(s);
              }},
            M{"Set", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  if (a.size() == 1) {
                      n.fit_cells();
                      const char32_t ch = first_glyph(in, a[0]);
                      for (auto& c : n.cells) c.ch = ch;
                      return Value::null();
                  }
                  need(in, a, 3, 5, "canvas.Set", loc);
                  CanvasCell* c = n.cell(arg_int(in, a[0], "canvas.Set", loc), arg_int(in, a[1], "canvas.Set", loc));
                  // Outside the canvas nothing happens: the game's own example
                  // loops over 0..canvas.w, one more than there is.
                  if (!c) return Value::null();
                  c->ch = first_glyph(in, a.back());
                  if (a.size() >= 4) c->fg = rgb_arg(in, a[2], "canvas.Set", loc);
                  if (a.size() == 5) c->has_bg = true, c->bg = rgb_arg(in, a[3], "canvas.Set", loc);
                  return Value::null();
              }},
            M{"SetFG", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  canvas_color(in, n, a, true, "canvas.SetFG", loc);
                  return Value::null();
              }},
            M{"SetBG", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  canvas_color(in, n, a, false, "canvas.SetBG", loc);
                  return Value::null();
              }},
            M{"Print", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 4, 4, "canvas.Print", loc);
                  const int x = arg_int(in, a[0], "canvas.Print", loc), y = arg_int(in, a[1], "canvas.Print", loc);
                  const Rgb fg = rgb_arg(in, a[2], "canvas.Print", loc);
                  int cx = x, cy = y;
                  for (char32_t ch : utf8_decode(in.to_text(a[3]))) {
                      if (ch == U'\n') {
                          cx = x;
                          ++cy;
                          continue;
                      }
                      if (CanvasCell* c = ch == U'#' ? nullptr : n.cell(cx, cy)) c->ch = ch, c->fg = fg;
                      ++cx;
                  }
                  return Value::null();
              }},
            M{"Clear", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 0, 0, "canvas.Clear", loc);
                  std::fill(n.cells.begin(), n.cells.end(), CanvasCell{});
                  return Value::null();
              }},
        };
        const M selected{"selected", [](Interpreter&, UiNode& n) { return num(n.selected); },
                         [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) {
                             n.selected = get_int(in, v, "selected", loc);
                         }};
        const M sbg{"sbg", [](Interpreter&, UiNode& n) { return str(to_hex(n.sbg)); },
                    [](Interpreter& in, UiNode& n, const Value& v, SourceLoc loc) { n.sbg = rgb_arg(in, v, "sbg", loc); }};
        std::vector<M> list = {ROWS_MEMBER("items", "items"), selected,
                               COLOR_MEMBER("color", color, "color"), COLOR_MEMBER("scolor", hcolor, "scolor"), sbg,
                               CALLBACK_MEMBER("SetChanged", on_change, "SetChanged")};
        const std::vector<M> tabs = list;
        for (const M& m : {SCROLL_MEMBERS}) list.push_back(m);
        const std::vector<M> input = {
            M{"text", [](Interpreter&, UiNode& n) { return str(n.text); },
              [](Interpreter& in, UiNode& n, const Value& v, SourceLoc) {
                  n.text = in.to_text(v);
                  n.cursor = static_cast<int>(utf8_length(n.text));
              }},
            TEXT_MEMBER("placeholder", placeholder),
            COLOR_MEMBER("color", color, "input.color"),
            COLOR_MEMBER("bcolor", bcolor, "input.bcolor"),
            COLOR_MEMBER("hcolor", hcolor, "input.hcolor"),
            style_member(),
            INT_MEMBER("limit", limit, "input.limit"),
            M{"focused", [](Interpreter&, UiNode& n) {
                  return Value::boolean(n.ui && n.ui->focus_.lock().get() == &n);
              },
              [](Interpreter& in, UiNode& n, const Value& v, SourceLoc) {
                  if (!n.ui) return;
                  if (in.truthy(v)) n.ui->set_focus(n.self());
                  else if (n.ui->focus_.lock().get() == &n) n.ui->set_focus(nullptr);
              }},
            CALLBACK_MEMBER("SetChanged", on_change, "input.SetChanged"),
            CALLBACK_MEMBER("SetSubmitted", on_submit, "input.SetSubmitted"),
        };
        const std::vector<M> stage = {
            M{"code", [](Interpreter&, UiNode& n) { return str(n.text); },
              [](Interpreter& in, UiNode& n, const Value& v, SourceLoc) { n.load_stage(in.to_text(v)); }},
            M{"error", [](Interpreter&, UiNode& n) {
                  return str(n.stage_error());
              }},
            M{"running", [](Interpreter&, UiNode& n) {
                  return Value::boolean((n.pending || (n.game && !n.game->quit_requested())) && !n.paused);
              }},
            BOOL_MEMBER("paused", paused),
            M{"focused", [](Interpreter&, UiNode& n) {
                  return Value::boolean(n.ui && n.ui->focus_.lock().get() == &n);
              },
              [](Interpreter& in, UiNode& n, const Value& v, SourceLoc) {
                  if (!n.ui) return;
                  if (in.truthy(v)) n.ui->set_focus(n.self());
                  else if (n.ui->focus_.lock().get() == &n) n.ui->set_focus(nullptr);
              }},
            M{"Restart", nullptr, nullptr,
              [](Interpreter& in, UiNode& n, Args& a, SourceLoc loc) {
                  need(in, a, 0, 0, "stage.Restart", loc);
                  n.load_stage(n.text);
                  return Value::null();
              }},
        };

        std::vector<Class> out(kKinds);
        out[kPanel] = {"Panel", panel, {}};
        out[kScroll] = {"Scroll", scroll, {}};
        out[kText] = {"Text", text, {}};
        out[kTable] = {"Table", table, {}};
        out[kButton] = {"Button", button, {}};
        out[kAnim] = {"Anim", anim, {}};
        out[kCanvas] = {"Canvas", canvas, {}};
        out[kList] = {"List", list, {}};
        out[kTabs] = {"Tabs", tabs, {}};
        out[kInput] = {"Input", input, {}};
        out[kStage] = {"Stage", stage, {}};
        return out;
    }();
    // The pointers need the vectors at their final place.
    static const std::vector<Class> indexed = [] {
        std::vector<Class> out = all;
        for (Class& c : out) {
            for (const M& m : component()) c.by_name[to_lower_ascii(m.name)] = &m;
            for (const M& m : c.members) c.by_name[to_lower_ascii(m.name)] = &m;
        }
        return out;
    }();
    return indexed;
}

std::string UiNode::type_name() const { return UiApi::of(*this).label; }

bool UiNode::get_member(Interpreter& in, const std::string& name, Value& out, SourceLoc) {
    const auto& names = UiApi::of(*this).by_name;
    auto it = names.find(to_lower_ascii(name));
    if (it == names.end() || !it->second->get) return false;
    out = it->second->get(in, *this);
    return true;
}

bool UiNode::set_member(Interpreter& in, const std::string& name, const Value& v, SourceLoc loc) {
    const auto& names = UiApi::of(*this).by_name;
    auto it = names.find(to_lower_ascii(name));
    if (it == names.end() || !it->second->set) return false;
    it->second->set(in, *this, in.primitive_of(v), loc);
    return true;
}

bool UiNode::call_method(Interpreter& in, const std::string& name, Args& args, Value& out, SourceLoc loc) {
    const auto& names = UiApi::of(*this).by_name;
    auto it = names.find(to_lower_ascii(name));
    if (it == names.end() || !it->second->call) return false;
    auto keep = self();  // the call may drop the last reference
    out = it->second->call(in, *this, args, loc);
    return true;
}

// -------------------------------------------------------------------- Ui

namespace {
struct Maker {
    const char* name;
    int kind;
};
const Maker kMakers[] = {
    {"AddPanel", kPanel}, {"AddText", kText},   {"AddButton", kButton}, {"AddAnim", kAnim},
    {"AddCanvas", kCanvas}, {"AddScroll", kScroll}, {"AddList", kList}, {"AddTabs", kTabs},
    {"AddInput", kInput}, {"AddTable", kTable}, {"AddStage", kStage},
};
} // namespace

Ui::Ui(Runtime& rt) : rt_(rt) {
    // Corners, sides and center, in reading order: styles 1 to 8 of draw.Box.
    styles_ = {U"┌─┐│ │└─┘", U"╔═╗║ ║╚═╝", U"╭─╮│ │╰─╯", U"┏━┓┃ ┃┗━┛",
               U"+-+| |+-+", U"┌╌┐╎ ╎└╌┘", U"████ ████", U"▛▀▜▌ ▐▙▄▟"};
    root_ = make(kPanel);
    root_->style = 0;
    root_->ax = root_->ay = root_->dx = root_->dy = 0;
}

Ui::~Ui() {
    // Callbacks hold the script, which may hold the components: break the
    // circle, and forget this object in components the script still has.
    for (auto& weak : all_) {
        if (auto n = weak.lock()) {
            n->ui = nullptr;
            n->on_link = n->on_pressed = n->on_down = n->on_up = n->on_change = n->on_submit = n->rows = Value::null();
            n->game.reset();
        }
    }
}

std::shared_ptr<UiNode> Ui::make(int kind) {
    auto n = std::make_shared<UiNode>();
    n->ui = this;
    n->kind = kind;
    switch (kind) {
        case kScroll: n->style = 0; n->clip = true; n->color = make_color(110, 110, 110); break;
        case kText: n->w = kAuto; break;
        case kTable: n->w = kAuto; n->bcolor = make_color(110, 110, 110); break;
        case kButton: n->w = 12; n->align = 1; break;
        case kInput: n->h = 3; n->bcolor = make_color(110, 110, 110); break;
        case kTabs: n->h = 1; break;
        case kStage: n->w = 40; n->h = 12; break;
        default: break;
    }
    // Forget components that are gone, now and then.
    if (all_.size() > 64 && all_.size() == all_.capacity()) {
        all_.erase(std::remove_if(all_.begin(), all_.end(), [](const auto& w) { return w.expired(); }), all_.end());
    }
    all_.push_back(n);
    return n;
}

int Ui::add_style(Interpreter& in, const std::string& text, SourceLoc loc) {
    std::u32string g;
    for (char32_t c : utf8_decode(text)) {
        if (c != U'\n' && c != U'\r') g += c;
    }
    if (g.size() != 9) in.fail(loc, "ui.AddStyle expects 3 lines of 3 characters, got " + std::to_string(g.size()) + " characters");
    auto it = std::find(styles_.begin(), styles_.end(), g);
    if (it == styles_.end()) it = styles_.insert(styles_.end(), g);
    return static_cast<int>(it - styles_.begin()) + 1;
}

const std::u32string& Ui::style_glyphs(int style) const {
    const int i = std::clamp(std::abs(style), 1, static_cast<int>(styles_.size()));
    return styles_[static_cast<std::size_t>(i - 1)];
}

void Ui::register_globals() {
    auto ns = std::make_shared<HostObject>("ui");
    ns->getter("root", [this] { return Value::object(root_); })
        .getter("typing", [this] { return Value::boolean(typing()); });
    for (const Maker& m : kMakers) {
        ns->method(m.name, [this, m](Interpreter& in, Args& a, SourceLoc loc) {
            const std::string name = std::string("ui.") + m.name;
            const bool takes = m.kind == kText || m.kind == kAnim || m.kind == kStage;
            check_arity(in, a, m.kind == kAnim ? 1 : 0, takes ? 1 : 0, name.c_str(), loc);
            if (m.kind == kStage && rt_.options().depth >= kMaxStageDepth) {
                in.fail(loc, "ui.AddStage: too many stages inside each other");
            }
            auto n = make(m.kind);
            if (!a.empty()) {
                const std::string text = in.to_text(a[0]);
                if (m.kind == kAnim) n->load_sprites(text);
                else if (m.kind == kStage) n->load_stage(text);
                else n->text = text;
            }
            n->parent = root_;
            root_->children.push_back(n);
            return Value::object(n);
        });
    }
    ns->method("AddStyle", [this](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "ui.AddStyle", loc);
        return Value::integer(add_style(in, in.to_text(a[0]), loc));
    });
    ns->method("Clear", [this](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 0, 0, "ui.Clear", loc);
        clear_children(*root_);
        return Value::null();
    });
    rt_.interpreter().set_global("ui", Value::object(ns));
}

std::vector<std::string> Ui::api_names() {
    std::vector<std::string> out = {"ui.root", "ui.typing", "ui.AddStyle", "ui.Clear"};
    for (const Maker& m : kMakers) out.push_back(std::string("ui.") + m.name);
    for (const auto& m : UiApi::component()) out.push_back(std::string("component.") + m.name);
    for (const auto& c : UiApi::classes()) {
        for (const auto& m : c.members) {
            // A Scroll is a Panel: only what it adds counts as its own.
            const auto& panel = UiApi::classes()[kPanel].members;
            const bool inherited = c.label == std::string("Scroll") &&
                                   std::any_of(panel.begin(), panel.end(), [&](const M& p) { return p.name == std::string(m.name); });
            if (!inherited) out.push_back(to_lower_ascii(c.label) + "." + m.name);
        }
    }
    return out;
}

void Ui::call(const Value& fn, Args args) {
    if (fn.is_null()) return;
    // "The function can have any number of parameters": pass what it takes.
    if (auto f = std::dynamic_pointer_cast<ScriptFunction>(fn.as_object())) {
        args.resize(std::min(args.size(), f->decl->params.size()));
    }
    const Value keep = fn;  // NOLINT(performance-unnecessary-copy-initialization): the callback may replace itself
    try {
        rt_.interpreter().call_value(keep, args, SourceLoc{});
    } catch (const RuntimeError& e) {
        rt_.record_error(e);
    }
}

void Ui::set_focus(const std::shared_ptr<UiNode>& node) { focus_ = node; }

bool Ui::typing() const {
    auto n = focus_.lock();
    return n && hit_of(n.get()) != nullptr;
}

bool Ui::field_focused() const {
    auto n = focus_.lock();
    return n && n->kind == kInput && hit_of(n.get()) != nullptr;
}

const Ui::Hit* Ui::hit_of(const UiNode* node) const {
    for (const Hit& h : hits_) {
        if (h.node.get() == node) return &h;
    }
    return nullptr;
}

const Ui::Hit* Ui::top_at(int x, int y, const Accept& accept) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (x < it->cx || y < it->cy || x >= it->cx + it->cw || y >= it->cy + it->ch) continue;
        if (accept(*it->node, x - it->x, y - it->y)) return &*it;
        if (it->node->solid()) return nullptr;  // what is behind cannot be reached
    }
    return nullptr;
}

std::shared_ptr<UiNode> Ui::scrollable_at(int x, int y) const {
    std::shared_ptr<UiNode> found;
    top_at(x, y, [&found](const UiNode& n, int, int) {
        for (auto p = const_cast<UiNode&>(n).self(); p; p = p->parent.lock()) {
            if ((p->kind == kScroll || p->kind == kList) && p->max_scroll() > 0) {
                found = p;
                return true;
            }
        }
        return false;
    });
    return found;
}

namespace {
bool wants_click(const UiNode& n, int lx, int ly) { return const_cast<UiNode&>(n).interactive(lx, ly); }
} // namespace

bool Ui::clickable_at(int x, int y) const { return top_at(x, y, wants_click) != nullptr; }

bool Ui::input_at(int x, int y) const {
    const Hit* h = top_at(x, y, wants_click);
    return h && h->node->kind == kInput;
}

void Ui::click(const std::shared_ptr<UiNode>& n, int lx, int ly) {
    const Value me = Value::object(n);
    switch (n->kind) {
        case kButton:
            call(n->on_up, {me});
            call(n->on_pressed, {me});
            break;
        case kText:
        case kTable: {
            const int link = n->link_at(lx, ly);
            if (link >= 0) call(n->on_link, {me, Value::string(n->links[static_cast<std::size_t>(link)])});
            break;
        }
        case kList:
        case kTabs: {
            const int i = n->kind == kTabs ? n->tab_at(lx) : ly + n->scroll_row();
            if (i < 0 || i >= static_cast<int>(n->items().size())) break;
            n->selected = i;
            call(n->on_change, {me, Value::integer(i)});
            break;
        }
        case kInput: {
            const int inset = n->h >= 3 && n->style != 0 ? 1 : 0;
            const int size = static_cast<int>(utf8_length(n->text)), room = std::max(1, n->w - 2 * inset - 1);
            n->cursor = std::clamp(lx - inset + std::max(0, n->cursor - room), 0, size);
            break;
        }
        default: break;
    }
}

void Ui::type_into(UiNode& n) {
    auto keep = n.self();
    const ButtonSet& kb = rt_.keyboard();
    const std::string before = n.text;
    std::u32string s = utf8_decode(n.text);
    std::size_t at = std::min(static_cast<std::size_t>(std::max(0, n.cursor)), s.size());
    for (char32_t c : utf8_decode(rt_.typed())) {
        if (c < 0x20 || c == 0x7f || static_cast<int>(s.size()) >= n.limit) continue;
        s.insert(s.begin() + static_cast<std::ptrdiff_t>(at++), c);
    }
    // Held keys repeat after a third of a second, whatever the config.fps.
    const bool any = kb.down("backspace") || kb.down("delete") || kb.down("left") || kb.down("right");
    n.held = any ? n.held + 1 : 0;
    const bool repeat = n.held > rt_.config().fps / 3 && n.held % 2 == 0;
    auto hit = [&](const char* key) { return kb.pressed(key) || (repeat && kb.down(key)); };
    if (hit("backspace") && at > 0) s.erase(--at, 1);
    if (hit("delete") && at < s.size()) s.erase(at, 1);
    if (hit("left") && at > 0) --at;
    if (hit("right") && at < s.size()) ++at;
    if (kb.pressed("home")) at = 0;
    if (kb.pressed("end")) at = s.size();
    std::string text;
    for (char32_t c : s) utf8_append(text, c);
    n.text = text;
    n.cursor = static_cast<int>(at);
    const Value me = Value::object(keep);
    if (n.text != before) call(n.on_change, {me, Value::string(n.text)});
    if (kb.pressed("enter")) call(n.on_submit, {me, Value::string(n.text)});
}

void Ui::step_stages() {
    // Only the ones on the screen: a stage scrolled out of view waits.
    std::vector<Hit> shown;
    for (const Hit& h : hits_) {
        if (h.node->kind == kStage && h.node->game) shown.push_back(h);
    }
    const auto focus = focus_.lock();
    for (const Hit& h : shown) {
        UiNode& n = *h.node;
        if (!n.game || n.paused || n.game->quit_requested()) continue;
        Runtime& g = *n.game;
        const int ox = h.x + n.stage_x(), oy = h.y + n.stage_y();
        g.set_view(n.w, n.h);
        g.mirror_input(rt_, focus == h.node, ox, oy, h.cx, h.cy, h.cw, h.ch);
        n.owed += static_cast<double>(g.config().fps) / std::max(1, rt_.config().fps);
        int steps = std::min(4, static_cast<int>(n.owed));
        n.owed -= std::floor(n.owed);
        for (; steps > 0 && !g.quit_requested(); --steps) g.step();
    }
}

void Ui::update() {
    const Touch::Finger f = rt_.touch().fingers[0];
    const Mouse& mouse = rt_.mouse();
    auto focus = focus_.lock();
    if (focus && !hit_of(focus.get()) && !hits_.empty()) {
        // It left the screen; one just created shows up after this frame.
        bool drawn = false;
        for (auto p = focus; p; p = p->parent.lock()) drawn = drawn || p == root_;
        if (!drawn) focus_.reset();
    }

    if (mouse.wheel != 0) {
        const Hit* over = top_at(mouse.x, mouse.y, wants_click);
        const bool taken = over && over->node->kind == kStage && over->node == focus;
        if (auto s = taken ? nullptr : scrollable_at(mouse.x, mouse.y)) {
            s->flick = 0;
            s->scroll_by(-mouse.wheel * kWheelRows);
        }
    }

    if (f.pressed) {
        std::shared_ptr<UiNode> target;
        if (const Hit* h = top_at(f.sx, f.sy, wants_click)) target = h->node;
        press_ = target;
        press_x_ = f.sx;
        press_y_ = last_y_ = f.sy;
        moved_ = false;
        speed_ = 0;
        auto s = scrollable_at(f.sx, f.sy);
        drag_ = target && target->kind == kStage ? nullptr : s;
        bar_ = false;
        if (s) {
            s->flick = 0;
            const Hit* h = hit_of(s.get());
            bar_ = h && s->bar && f.sx == h->x + h->w - 1;
            if (bar_) press_.reset();
        }
        set_focus(target && (target->kind == kInput || target->kind == kStage) ? target : nullptr);
        if (target && !bar_ && target->kind == kButton) call(target->on_down, {Value::object(target)});
    }
    if (f.down || f.released) {
        if (auto s = drag_.lock()) {
            const Hit* h = hit_of(s.get());
            if (bar_ && h && h->h > 1) {
                s->scroll = static_cast<double>(std::clamp(f.y - h->y, 0, h->h - 1)) * s->max_scroll() / (h->h - 1);
            } else if (!bar_) {
                const int dy = f.y - last_y_;
                if (dy != 0) {
                    moved_ = true;
                    s->scroll_by(-dy);
                }
                speed_ = speed_ * 0.6 + dy * 0.4;
            }
            last_y_ = f.y;
        }
    }
    if (f.released) {
        auto target = press_.lock();
        auto s = drag_.lock();
        press_.reset();
        drag_.reset();
        if (s && !bar_ && moved_ && std::fabs(speed_) > 0.4) s->flick = -speed_;
        if (target && !moved_) {
            const Hit* h = top_at(f.x, f.y, wants_click);
            if (h && h->node == target) click(target, f.x - h->x, f.y - h->y);
        }
    }
    for (const Hit& h : hits_) {
        UiNode& n = *h.node;
        if (n.flick != 0) {
            n.scroll_by(n.flick);
            n.flick *= 0.92;
            if (std::fabs(n.flick) < 0.1) n.flick = 0;
        }
    }

    const Hit* under = mouse.present ? top_at(mouse.x, mouse.y, wants_click) : nullptr;
    for (const Hit& h : hits_) h.node->hover = &h == under;

    if (auto n = focus_.lock()) {
        if (rt_.keyboard().pressed("escape")) focus_.reset();
        else if (n->kind == kInput) type_into(*n);
    }
    step_stages();
}

// --------------------------------------------------------------- drawing

namespace {

struct Pen {
    Screen& out;
    int x, y, w, h;  // clip
    long frame;

    bool in(int cx, int cy) const { return cx >= x && cy >= y && cx < x + w && cy < y + h && out.inside(cx, cy); }
    void put(int cx, int cy, char32_t ch, const ColorSpec& c) {
        if (in(cx, cy)) out.put(cx, cy, ch, c.rainbow ? rainbow_at(cx, cy, frame, c.brightness) : c.rgb);
    }
    void bg(int cx, int cy, Rgb c) {
        if (in(cx, cy)) out.set_bg(cx, cy, c);
    }
    void wipe(int cx, int cy) {
        if (in(cx, cy)) out.at(cx, cy) = Cell{};
    }
    void text(int cx, int cy, const std::u32string& s, const ColorSpec& c) {
        for (char32_t ch : s) put(cx++, cy, ch, c);
    }
};

void draw_box(Pen& p, int x, int y, int w, int h, const std::u32string& g, bool fill, const ColorSpec& c) {
    for (int yy = 0; yy < h; ++yy) {
        for (int xx = 0; xx < w; ++xx) {
            const int row = yy == 0 ? 0 : yy == h - 1 ? 2 : 1, col = xx == 0 ? 0 : xx == w - 1 ? 2 : 1;
            if (row == 1 && col == 1 && !fill) continue;
            p.put(x + xx, y + yy, g[UiNode::index(col, row, 3)], c);
        }
    }
}

void fill_bg(Pen& p, int x, int y, int w, int h, Rgb c) {
    for (int yy = 0; yy < h; ++yy) {
        for (int xx = 0; xx < w; ++xx) {
            p.wipe(x + xx, y + yy);
            p.bg(x + xx, y + yy, c);
        }
    }
}

void draw_rich(Pen& p, UiNode& n, int x, int y, int hover_link) {
    const int width = n.width();
    int cy = y;
    for (const Line& l : n.lines()) {
        const int cx = x + half((width - static_cast<int>(l.size())) * n.align);
        for (std::size_t i = 0; i < l.size(); ++i) {
            const Glyph& g = l[i];
            const int gx = cx + static_cast<int>(i);
            if (n.kind == kTable || n.w == kAuto || n.wrap || gx < x + width) {
                const ColorSpec& color = g.has_color ? g.color : n.color.spec;
                if (g.has_bg) p.bg(gx, cy, g.bg);
                if (g.link >= 0 && g.link == hover_link) {
                    p.bg(gx, cy, color.rgb);
                    p.put(gx, cy, g.ch, ColorSpec{false, Rgb{0, 0, 0}, 255});
                } else {
                    p.put(gx, cy, g.ch, color);
                }
            }
        }
        ++cy;
    }
}

void draw_sprite(Pen& p, UiNode& n, int x, int y, int frame) {
    if (n.frames.empty()) return;
    const Sprite& s = n.frames[std::min(static_cast<std::size_t>(frame), n.frames.size() - 1)];
    for (int yy = 0; yy < static_cast<int>(s.size()); ++yy) {
        const std::u32string& l = s[static_cast<std::size_t>(yy)];
        for (int xx = 0; xx < static_cast<int>(l.size()); ++xx) {
            char32_t ch = l[static_cast<std::size_t>(xx)];
            if (ch == U'#') continue;
            if (n.flip_x) ch = mirror_x(ch);
            if (n.flip_y) ch = mirror_y(ch);
            p.put(x + n.pivot_x + (n.flip_x ? n.w - 1 - xx : xx), y + n.pivot_y + (n.flip_y ? n.h - 1 - yy : yy), ch,
                  n.color.spec);
        }
    }
}

} // namespace

void Ui::draw(Screen& out) {
    hits_.clear();
    root_->w = out.width();
    root_->h = out.height();
    draw_node(root_, out, 0, 0, out.width(), out.height(), Clip{0, 0, out.width(), out.height()}, true);
}

void Ui::draw_node(const std::shared_ptr<UiNode>& node, Screen& out, int px, int py, int pw, int ph, Clip clip,
                   bool visible) {
    UiNode& n = *node;
    visible = n.visible == 2 ? visible : n.visible == 1;
    const int w = n.width(), h = n.h;
    const int x = px + n.rel_x(pw), y = py + n.rel_y(ph);
    const int cx = std::max(x, clip.x), cy = std::max(y, clip.y);
    const Clip seen{cx, cy, std::min(x + w, clip.x + clip.w) - cx, std::min(y + h, clip.y + clip.h) - cy};
    const bool shows = seen.w > 0 && seen.h > 0;
    // A text may be taller than its box; everything else ends at its bounds.
    if (!shows && !n.is_box() && n.kind != kText) return;
    Pen p{out, clip.x, clip.y, clip.w, clip.h, rt_.frame()};

    if (visible) {
        if (shows) hits_.push_back(Hit{node, x, y, w, h, seen.x, seen.y, seen.w, seen.h});
        if (n.bg && shows) fill_bg(p, x, y, w, h, *n.bg);
        switch (n.kind) {
            case kPanel:
            case kScroll:
                if (n.style != 0 && shows) {
                    if (n.style > 0 && !n.bg) {
                        for (int yy = seen.y; yy < seen.y + seen.h; ++yy)
                            for (int xx = seen.x; xx < seen.x + seen.w; ++xx) p.wipe(xx, yy);
                    }
                    draw_box(p, x, y, w, h, style_glyphs(n.style), n.style > 0, n.color.spec);
                }
                break;
            case kText:
            case kTable: {
                const Mouse& m = rt_.mouse();
                const int link = m.present && !n.on_link.is_null() && shows && m.x >= seen.x && m.y >= seen.y &&
                                         m.x < seen.x + seen.w && m.y < seen.y + seen.h
                                     ? n.link_at(m.x - x, m.y - y)
                                     : -1;
                draw_rich(p, n, x, y, link);
                break;
            }
            case kButton: {
                const bool pressed = press_.lock() == node && !moved_ && rt_.touch().fingers[0].down;
                const bool box = h >= 3 && w >= 2 && n.style != 0;
                if (box) {
                    if (n.style > 0 && !n.bg) {
                        for (int yy = seen.y; yy < seen.y + seen.h; ++yy)
                            for (int xx = seen.x; xx < seen.x + seen.w; ++xx) p.wipe(xx, yy);
                    }
                    draw_box(p, x, y, w, h, style_glyphs(n.style), n.style > 0, pressed ? n.hcolor.spec : n.bcolor.spec);
                }
                std::vector<std::u32string> lines(1);
                const std::u32string text = utf8_decode(n.text);
                for (std::size_t i = 0; i < text.size(); ++i) {
                    if (text[i] == U'\n') lines.emplace_back();
                    else if (text[i] == U'\\' && i + 1 < text.size() && text[i + 1] == U'n') lines.emplace_back(), ++i;
                    else lines.back() += text[i];
                }
                const int room = std::max(0, w - (box ? 2 : 0)), left = x + (box ? 1 : 0);
                int ty = y + half(h - static_cast<int>(lines.size()));
                for (auto& l : lines) {
                    if (static_cast<int>(l.size()) > room) l.resize(static_cast<std::size_t>(room));
                    p.text(left + half((room - static_cast<int>(l.size())) * n.align), ty++, l,
                           pressed || n.hover ? n.hcolor.spec : n.tcolor.spec);
                }
                break;
            }
            case kAnim: {
                n.advance();
                const int f = n.frame_index();
                draw_sprite(p, n, x, y, f);
                for (auto& l : n.layers) draw_sprite(p, *l, x + l->x, y + l->y, f);
                break;
            }
            case kCanvas: {
                n.fit_cells();
                for (int yy = seen.y; yy < seen.y + seen.h; ++yy) {
                    for (int xx = seen.x; xx < seen.x + seen.w; ++xx) {
                        const CanvasCell& c = n.cells[static_cast<std::size_t>((yy - y) * w + xx - x)];
                        Cell& below = out.at(xx, yy);
                        if (n.blend == 0) {
                            if (c.has_bg) {
                                below = Cell{};
                                p.bg(xx, yy, c.bg);
                            }
                            if (c.ch) below.ch = c.ch, below.fg = c.fg;
                        } else {
                            below.fg = blend_rgb(n.blend, below.fg, c.fg);
                            const Rgb base = parse_rgb(rt_.config().background).value_or(Rgb{0, 0, 0});
                            if (c.has_bg) {
                                below.bg = blend_rgb(n.blend, below.has_bg ? below.bg : base, c.bg);
                                below.has_bg = true;
                            }
                            if (c.ch && c.ch != U' ') below.ch = c.ch;
                        }
                    }
                }
                break;
            }
            case kList: {
                Pen inside{out, seen.x, seen.y, seen.w, seen.h, rt_.frame()};
                const auto labels = n.labels();
                const int top = n.scroll_row();
                for (int row = 0; row < h && top + row < static_cast<int>(labels.size()); ++row) {
                    const bool on = top + row == n.selected;
                    if (on) fill_bg(inside, x, y + row, w, 1, n.sbg);
                    std::vector<std::string> unused;
                    int gx = x + 1;
                    for (const Glyph& g : parse_rich(labels[static_cast<std::size_t>(top) + static_cast<std::size_t>(row)], unused)) {
                        inside.put(gx++, y + row, g.ch, g.has_color ? g.color : on ? n.hcolor.spec : n.color.spec);
                    }
                }
                break;
            }
            case kTabs: {
                Pen inside{out, seen.x, seen.y, seen.w, seen.h, rt_.frame()};
                int gx = x, i = 0;
                for (const std::string& s : n.labels()) {
                    const std::u32string t = U" " + utf8_decode(s) + U" ";
                    const int size = static_cast<int>(t.size());
                    if (i == n.selected) fill_bg(inside, gx, y, size, 1, n.sbg);
                    inside.text(gx, y, t, i == n.selected ? n.hcolor.spec : n.color.spec);
                    gx += size + 1;
                    ++i;
                }
                break;
            }
            case kInput: {
                Pen inside{out, seen.x, seen.y, seen.w, seen.h, rt_.frame()};
                const bool focused = focus_.lock() == node;
                const bool box = h >= 3 && n.style != 0;
                if (box) draw_box(inside, x, y, w, h, style_glyphs(n.style), n.style > 0, focused ? n.hcolor.spec : n.bcolor.spec);
                const int inset = box ? 1 : 0, room = std::max(1, w - 2 * inset - 1);
                std::u32string t = utf8_decode(n.text);
                const int cursor = std::clamp(n.cursor, 0, static_cast<int>(t.size()));
                const int from = std::max(0, cursor - room);
                const int ty = y + half(h - 1);
                if (t.empty()) inside.text(x + inset, ty, utf8_decode(n.placeholder), n.bcolor.spec);
                else inside.text(x + inset, ty, t.substr(static_cast<std::size_t>(from), static_cast<std::size_t>(room) + 1), n.color.spec);
                if (focused && rt_.frame() / std::max(1, rt_.config().fps / 2) % 2 == 0) {
                    const int at = x + inset + cursor - from;
                    inside.bg(at, ty, n.color.spec.rgb);
                    inside.put(at, ty, cursor < static_cast<int>(t.size()) ? t[static_cast<std::size_t>(cursor)] : U' ',
                               ColorSpec{false, Rgb{0, 0, 0}, 255});
                }
                break;
            }
            case kStage: {
                if (n.pending) n.start_stage();
                Pen inside{out, seen.x, seen.y, seen.w, seen.h, rt_.frame()};
                if (n.game) {
                    const Screen& s = n.game->screen();
                    const auto back = parse_rgb(n.game->config().background);
                    if (back) fill_bg(inside, x, y, w, h, *back);
                    const int ox = x + n.stage_x(), oy = y + n.stage_y();
                    for (int yy = 0; yy < s.height(); ++yy) {
                        for (int xx = 0; xx < s.width(); ++xx) {
                            if (!inside.in(ox + xx, oy + yy)) continue;
                            Cell c = s.at(xx, yy);
                            Cell& to = out.at(ox + xx, oy + yy);
                            if (!c.has_bg && to.has_bg) c.has_bg = true, c.bg = to.bg;
                            to = c;
                        }
                    }
                }
                const std::string error = n.stage_error();
                if (!error.empty()) {
                    fill_bg(inside, x, y + h - 1, w, 1, Rgb{120, 20, 20});
                    inside.text(x, y + h - 1, utf8_decode(" " + error), ColorSpec{false, Rgb{255, 230, 230}, 255});
                }
                break;
            }
            default: break;
        }
    }
    if (!n.is_box()) return;

    const int up = n.kind == kScroll ? n.scroll_row() : 0;
    const Clip inner = n.clip ? seen : clip;
    if (!n.clip || shows) {
        for (const auto& c : n.children) draw_node(c, out, x, y - up, w, h, inner, visible);
    }
    if (visible && shows && n.kind == kScroll && n.bar && n.max_scroll() > 0) {
        Pen inside{out, seen.x, seen.y, seen.w, seen.h, rt_.frame()};
        const int total = n.content_height();
        const int size = std::max(1, h * h / std::max(1, total));
        const int at = (h - size) * up / std::max(1, n.max_scroll());
        for (int yy = 0; yy < h; ++yy) {
            const bool thumb = yy >= at && yy < at + size;
            inside.put(x + w - 1, y + yy, thumb ? U'█' : U'│', n.color.spec);
        }
    }
}

} // namespace stone
