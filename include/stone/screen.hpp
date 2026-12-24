#pragma once
#include <string>
#include <vector>

#include "stone/color.hpp"

namespace stone {

struct Cell {
    char32_t ch = U' ';
    Rgb fg{255, 255, 255};
    bool has_bg = false;
    Rgb bg{0, 0, 0};
    bool operator==(const Cell& o) const {
        return ch == o.ch && fg == o.fg && has_bg == o.has_bg && (!has_bg || bg == o.bg);
    }
    bool operator!=(const Cell& o) const { return !(*this == o); }
};

// The ASCII grid the script draws on.
class Screen {
public:
    Screen() = default;
    Screen(int w, int h) { resize(w, h); }

    void resize(int w, int h);
    void clear();
    int width() const { return w_; }
    int height() const { return h_; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w_ && y < h_; }
    const Cell& at(int x, int y) const { return cells_[static_cast<std::size_t>(y * w_ + x)]; }
    Cell& at(int x, int y) { return cells_[static_cast<std::size_t>(y * w_ + x)]; }

    void put(int x, int y, char32_t ch, Rgb fg);  // keeps the background
    void set_bg(int x, int y, Rgb bg);

    // Draws text at (x, y): '\n' and the two characters "\n" break lines,
    // '#' is transparent (SPEC 2.8, 9.3).
    void draw_text(int x, int y, const std::string& text, const ColorSpec& color, long long frame);

    bool operator==(const Screen& o) const { return w_ == o.w_ && h_ == o.h_ && cells_ == o.cells_; }

    // Plain text of the grid, trailing spaces and empty rows trimmed.
    std::string text() const;

private:
    int w_ = 0, h_ = 0;
    std::vector<Cell> cells_;
};

} // namespace stone
