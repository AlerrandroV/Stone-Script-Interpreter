#include "stone/screen.hpp"

#include "stone/value.hpp"

namespace stone {

void Screen::resize(int w, int h) {
    w_ = w < 0 ? 0 : w;
    h_ = h < 0 ? 0 : h;
    cells_.assign(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_), Cell{});
}

void Screen::clear() { cells_.assign(cells_.size(), Cell{}); }

void Screen::put(int x, int y, char32_t ch, Rgb fg) {
    if (!inside(x, y)) return;
    Cell& c = at(x, y);
    c.ch = ch;
    c.fg = fg;
}

void Screen::set_bg(int x, int y, Rgb bg) {
    if (!inside(x, y)) return;
    Cell& c = at(x, y);
    c.has_bg = true;
    c.bg = bg;
}

void Screen::draw_text(long long x, long long y, const std::string& text, const ColorSpec& color, long long frame) {
    std::u32string glyphs = utf8_decode(text);
    long long cx = x, cy = y;
    for (std::size_t i = 0; i < glyphs.size(); ++i) {
        char32_t ch = glyphs[i];
        if (ch == U'\n' || (ch == U'\\' && i + 1 < glyphs.size() && glyphs[i + 1] == U'n')) {
            if (ch == U'\\') ++i;
            cx = x;
            ++cy;
            continue;
        }
        if (ch == U'\r') continue;
        if (ch != U'#' && cx >= 0 && cy >= 0 && cx < w_ && cy < h_) {
            const int px = static_cast<int>(cx), py = static_cast<int>(cy);
            put(px, py, ch == U'\t' ? U' ' : ch, color.rainbow ? rainbow_at(px, py, frame, color.brightness) : color.rgb);
        }
        ++cx;
    }
}

std::string Screen::text() const {
    std::vector<std::string> rows;
    for (int y = 0; y < h_; ++y) {
        std::string row;
        for (int x = 0; x < w_; ++x) utf8_append(row, shown_as_text(at(x, y).ch));
        while (!row.empty() && row.back() == ' ') row.pop_back();
        rows.push_back(row);
    }
    while (!rows.empty() && rows.back().empty()) rows.pop_back();
    std::string out;
    for (const auto& r : rows) out += r + "\n";
    return out;
}

} // namespace stone
