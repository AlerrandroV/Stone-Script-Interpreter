#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace stone {

struct Rgb {
    std::uint8_t r = 255, g = 255, b = 255;
    bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Rgb& o) const { return !(*this == o); }
};

// A print color: a fixed color, or the rainbow (#rainXX, SPEC 9.3).
struct ColorSpec {
    bool rainbow = false;
    Rgb rgb;
    std::uint8_t brightness = 255;  // rainbow only
};

// Accepts "#rrggbb", "#rgb" and names such as "#red" (the '#' is optional).
std::optional<Rgb> parse_rgb(std::string_view text);
// parse_rgb plus "#rainXX".
std::optional<ColorSpec> parse_color_spec(std::string_view text);
std::string to_hex(Rgb c);
// Color of one rainbow cell; the hue moves with position and time.
Rgb rainbow_at(int x, int y, long long frame, std::uint8_t brightness);

} // namespace stone
