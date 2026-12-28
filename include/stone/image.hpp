// Pictures made of characters (SPEC 14.4): each one shows 2x4 dots in two
// colors. The text of a picture comes from `mindstone image`.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "stone/color.hpp"

namespace stone {

class Runtime;

struct Picture {
    static constexpr int kMaxSide = 500;  // characters
    static constexpr std::size_t kMaxBlocks = 1000000;  // in all frames
    // The letters of the colors; '.' is see-through.
    static constexpr const char* kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789*";
    static constexpr int kMaxColors = 63;
    static constexpr std::uint8_t kClear = 255;

    struct Block {
        std::uint8_t dots = 0;       // in the order of braille: see block_dot
        std::uint8_t color = kClear;  // of the dots
        std::uint8_t bg = kClear;     // of the rest, or see-through
    };
    int w = 0, h = 0, frames = 0;
    // Bytes in strings, which every game already has the code for: a vector
    // of each of these would make games some KB bigger.
    std::string palette;  // 3 for each color: red, green, blue
    std::string blocks;   // 3 for each one, frame by frame, row by row

    std::size_t colors() const { return palette.size() / 3; }
    Rgb color(std::size_t i) const { return {byte(palette, 3 * i), byte(palette, 3 * i + 1), byte(palette, 3 * i + 2)}; }
    Block block(std::size_t i) const { return {byte(blocks, 3 * i), byte(blocks, 3 * i + 1), byte(blocks, 3 * i + 2)}; }

private:
    static std::uint8_t byte(const std::string& s, std::size_t at) { return static_cast<std::uint8_t>(s[at]); }
};

// Reads the text given to image.New. On failure returns false and says why,
// with the line.
bool read_picture(const std::string& text, Picture& out, std::string& error);

void register_image(Runtime& rt);

} // namespace stone
