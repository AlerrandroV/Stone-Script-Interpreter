// `image` (SPEC 14.4): pictures made of characters, from the text that
// `mindstone image` writes. Every game carries this file: kept small.
#include "stone/image.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "stone/interpreter.hpp"
#include "stone/natives.hpp"
#include "stone/runtime.hpp"

namespace stone {

bool read_picture(const std::string& text, Picture& out, std::string& error) {
    out = Picture{};
    std::size_t at = 0;
    int line = 0;
    std::string row;
    const auto next = [&] {
        const bool some = at < text.size();
        const std::size_t end = std::min(text.find('\n', at), text.size());
        row.assign(text, some ? at : text.size(), some ? end - at : 0);
        while (!row.empty() && (row.back() == '\r' || row.back() == ' ')) row.pop_back();
        at = end + 1;
        ++line;
        return some;
    };
    const auto bad = [&](const char* why) {
        error = "line " + std::to_string(line) + ": " + why;
        return false;
    };

    next();
    if (std::sscanf(row.c_str(), "%d %d %d", &out.w, &out.h, &out.frames) != 3 || out.w < 1 || out.h < 1 || out.frames < 1 ||
        out.w > Picture::kMaxSide || out.h > Picture::kMaxSide ||
        static_cast<std::size_t>(out.frames) > Picture::kMaxBlocks / static_cast<std::size_t>(out.w * out.h)) {
        return bad("expected width, height and frames");
    }
    next();
    for (std::size_t i = 0; i < row.size() || i == 0; i += 7) {
        const auto rgb = parse_rgb(row.substr(i, 7));
        if (!rgb || row.size() < i + 7 || out.colors() == Picture::kMaxColors) return bad("expected colors as #rrggbb");
        for (const std::uint8_t v : {rgb->r, rgb->g, rgb->b}) out.palette += static_cast<char>(v);
    }

    const std::size_t w = static_cast<std::size_t>(out.w), whole = 3 * w * static_cast<std::size_t>(out.h);
    out.blocks.assign(whole * static_cast<std::size_t>(out.frames), static_cast<char>(Picture::kClear));
    for (std::size_t first = 0; first < out.blocks.size(); first += 3 * w) {
        next();
        char* blocks = &out.blocks[first];
        if (row == "=" && first >= whole) {  // as in the frame before
            std::memcpy(blocks, blocks - whole, 3 * w);
            continue;
        }
        const std::u32string dots = utf8_decode(row);
        for (std::size_t x = 0; x < w; ++x) {
            if (dots.size() != w || dots[x] < 0x2800 || dots[x] > 0x28FF) return bad("expected a braille character for each column");
            blocks[3 * x] = static_cast<char>(dots[x] - 0x2800);
        }
        for (std::size_t ground = 1; ground < 3; ++ground) {
            next();
            for (std::size_t x = 0; x < w; ++x) {
                const char c = row.size() == w ? row[x] : ' ';
                if (c == '.') continue;
                const char* letter = std::strchr(Picture::kLetters, c);
                const std::size_t color = letter && c ? static_cast<std::size_t>(letter - Picture::kLetters) : 99;
                if (color >= out.colors()) return bad("expected a color of the palette for each column");
                blocks[3 * x + ground] = static_cast<char>(color);
            }
        }
    }
    while (next()) {
        if (!row.empty()) return bad("more rows than expected");
    }
    return true;
}

namespace {

struct Image : HostObject {
    Runtime& rt;
    Picture p;

    explicit Image(Runtime& r) : HostObject("image"), rt(r) {}

    // Not a method of HostObject, which would hold the picture for ever:
    // it is `var f = imagem.Draw` that keeps it.
    bool get_member(Interpreter& in, const std::string& key, Value& out, SourceLoc loc) override {
        if (to_lower_ascii(key) != "draw") return HostObject::get_member(in, key, out, loc);
        out = Value::object(std::make_shared<NativeFunction>("image.Draw", [self = shared_from_this()](Interpreter& i, std::vector<Value>& a, SourceLoc at) {
            Value none;
            self->call_method(i, "draw", a, none, at);
            return none;
        }));
        return true;
    }
    bool call_method(Interpreter& in, const std::string& key, std::vector<Value>& a, Value&, SourceLoc loc) override {
        if (to_lower_ascii(key) != "draw") return false;
        check_arity(in, a, 2, 3, "image.Draw", loc);
        const int x = arg_int(in, a[0], "image.Draw", loc), y = arg_int(in, a[1], "image.Draw", loc);
        draw(rt.canvas(), x, y, a.size() == 3 && !a[2].is_null() ? arg_int(in, a[2], "image.Draw", loc) : 0);
        return true;
    }

    void draw(Screen& screen, long long x, long long y, int frame) const {
        frame %= p.frames;
        if (frame < 0) frame += p.frames;
        std::size_t i = static_cast<std::size_t>(frame) * static_cast<std::size_t>(p.w) * static_cast<std::size_t>(p.h);
        for (long long cy = y; cy < y + p.h; ++cy) {
            for (long long cx = x; cx < x + p.w; ++cx, ++i) {
                if (cx < 0 || cy < 0 || cx >= screen.width() || cy >= screen.height()) continue;
                Cell& cell = screen.at(static_cast<int>(cx), static_cast<int>(cy));
                const Picture::Block b = p.block(i);
                if (b.bg != Picture::kClear) {
                    cell.has_bg = true;
                    cell.bg = p.color(b.bg);
                    cell.ch = U' ';  // covers what was there
                }
                if (b.dots && b.color != Picture::kClear) {
                    cell.ch = kBlocks + b.dots;
                    cell.fg = p.color(b.color);
                }
            }
        }
    }
};

} // namespace

void register_image(Runtime& rt) {
    auto image = std::make_shared<HostObject>("image");
    image->method("New", [&rt](Interpreter& in, std::vector<Value>& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "image.New", loc);
        auto made = std::make_shared<Image>(rt);
        std::string error;
        if (!read_picture(in.to_text(a[0]), made->p, error)) in.fail(loc, "image.New: " + error);
        made->value("w", Value::integer(made->p.w));
        made->value("h", Value::integer(made->p.h));
        made->value("frames", Value::integer(made->p.frames));
        return Value::object(made);
    });
    rt.interpreter().set_global("image", Value::object(image));
}

} // namespace stone
