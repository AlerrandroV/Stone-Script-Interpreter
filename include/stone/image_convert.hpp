// `mindstone image`: pictures into StoneScript code (SPEC 14.4). The terminal
// tool and the Android IDE have it; games do not.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace stone {

struct Pixels {
    int w = 0, h = 0;
    std::vector<std::uint32_t> argb;
};

// Any PNG. Errors are in Portuguese, for the user.
bool read_png(const std::string& bytes, Pixels& out, std::string& error);

struct ImageOptions {
    std::string name = "imagem";  // of the script, for its comments
    int width = 0;                // in characters; 0: each pixel is a dot
    int colors = 63;
};

// In the first line of the scripts it makes.
constexpr const char* kImageMark = "Feita por `mindstone image`";

// A name for the script and its variable: "Foto (1).png" gives Foto_1. A
// sequence loses its numbers: andar1.png, andar2.png... give andar.
std::string image_name(const std::string& file, bool sequence);

// One or more pictures of the same size, the frames of a sequence.
bool convert_images(const std::vector<Pixels>& frames, const ImageOptions& options, std::string& script, std::string& error);

// What a converted script shows, a pixel for each dot (its first frame).
bool preview_image(const std::string& script, Pixels& out, std::string& error);

} // namespace stone
