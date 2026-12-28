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

// The characters of pictures (SPEC 14.4): kBlocks + 8 dots, 2 wide and 4 high,
// as bits in the order of braille. Private use in Unicode: whoever draws the
// grid makes squares of them, and in text they are braille.
constexpr char32_t kBlocks = 0x10F800;
inline bool is_block(char32_t ch) { return ch >= kBlocks && ch < kBlocks + 256; }
inline bool block_dot(char32_t ch, int x, int y) {
    const int bit = y == 3 ? 6 + x : 3 * x + y;
    return ((ch - kBlocks) >> bit & 1) != 0;
}
inline char32_t shown_as_text(char32_t ch) { return !is_block(ch) ? ch : ch == kBlocks ? U' ' : ch - kBlocks + 0x2800; }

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
    const Cell& at(int x, int y) const { return cells_[static_cast<std::size_t>(y) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(x)]; }
    Cell& at(int x, int y) { return cells_[static_cast<std::size_t>(y) * static_cast<std::size_t>(w_) + static_cast<std::size_t>(x)]; }

    void put(int x, int y, char32_t ch, Rgb fg);  // keeps the background
    void set_bg(int x, int y, Rgb bg);

    // Draws text at (x, y): '\n' and the two characters "\n" break lines,
    // '#' is transparent (SPEC 2.8, 9.3).
    void draw_text(long long x, long long y, const std::string& text, const ColorSpec& color, long long frame);

    bool operator==(const Screen& o) const { return w_ == o.w_ && h_ == o.h_ && cells_ == o.cells_; }

    // Plain text of the grid, trailing spaces and empty rows trimmed.
    std::string text() const;

private:
    int w_ = 0, h_ = 0;
    std::vector<Cell> cells_;
};

} // namespace stone
