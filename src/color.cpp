#include "stone/color.hpp"

#include <cmath>
#include <cstdio>

namespace stone {

namespace {

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

} // namespace

std::optional<Rgb> parse_rgb(std::string_view text) {
    if (!text.empty() && text.front() == '#') text.remove_prefix(1);
    std::string name = lower(text);
    // The six documented constants, plus a few common names (SPEC 9.3).
    struct Named {
        const char* name;
        Rgb rgb;
    };
    static const Named named[] = {
        {"white", {255, 255, 255}}, {"cyan", {0, 255, 255}},   {"yellow", {255, 255, 0}},
        {"green", {0, 255, 0}},     {"blue", {64, 128, 255}},  {"red", {255, 0, 0}},
        {"magenta", {255, 0, 255}}, {"black", {0, 0, 0}},      {"gray", {128, 128, 128}},
        {"grey", {128, 128, 128}},  {"orange", {255, 165, 0}}, {"purple", {160, 32, 240}},
    };
    for (const auto& n : named) {
        if (name == n.name) return n.rgb;
    }
    auto byte = [&](std::size_t i) { return hex_digit(name[i]) * 16 + hex_digit(name[i + 1]); };
    if (name.size() == 6) {
        for (char c : name) {
            if (hex_digit(c) < 0) return std::nullopt;
        }
        return Rgb{static_cast<std::uint8_t>(byte(0)), static_cast<std::uint8_t>(byte(2)),
                   static_cast<std::uint8_t>(byte(4))};
    }
    if (name.size() == 3) {
        for (char c : name) {
            if (hex_digit(c) < 0) return std::nullopt;
        }
        return Rgb{static_cast<std::uint8_t>(hex_digit(name[0]) * 17), static_cast<std::uint8_t>(hex_digit(name[1]) * 17),
                   static_cast<std::uint8_t>(hex_digit(name[2]) * 17)};
    }
    return std::nullopt;
}

std::optional<ColorSpec> parse_color_spec(std::string_view text) {
    std::string_view t = text;
    if (!t.empty() && t.front() == '#') t.remove_prefix(1);
    if (lower(t.substr(0, 4)) == "rain") {
        ColorSpec spec;
        spec.rainbow = true;
        if (t.size() == 6 && hex_digit(t[4]) >= 0 && hex_digit(t[5]) >= 0) {
            spec.brightness = static_cast<std::uint8_t>(hex_digit(t[4]) * 16 + hex_digit(t[5]));
        }
        return spec;
    }
    if (auto rgb = parse_rgb(text)) {
        ColorSpec spec;
        spec.rgb = *rgb;
        return spec;
    }
    return std::nullopt;
}

std::string to_hex(Rgb c) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "#%02x%02x%02x", c.r, c.g, c.b);
    return buf;
}

Rgb rainbow_at(int x, int y, long long frame, std::uint8_t brightness) {
    const double hue = std::fmod((x + y) * 18.0 + static_cast<double>(frame) * 6.0, 360.0);
    const double v = brightness / 255.0;
    const double c = v, h = hue / 60.0;
    const double xx = c * (1 - std::fabs(std::fmod(h, 2.0) - 1));
    double r = 0, g = 0, b = 0;
    if (h < 1) r = c, g = xx;
    else if (h < 2) r = xx, g = c;
    else if (h < 3) g = c, b = xx;
    else if (h < 4) g = xx, b = c;
    else if (h < 5) r = xx, b = c;
    else r = c, b = xx;
    return Rgb{static_cast<std::uint8_t>(r * 255), static_cast<std::uint8_t>(g * 255), static_cast<std::uint8_t>(b * 255)};
}

} // namespace stone
