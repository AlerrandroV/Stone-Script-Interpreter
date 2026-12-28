#include "stone/image_convert.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>

#include "stone/crypto.hpp"
#include "stone/image.hpp"
#include "stone/screen.hpp"
#include "stone/value.hpp"
#include "stone/zip.hpp"

namespace stone {
namespace {

std::uint32_t be32(const std::string& s, std::size_t at) {
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < 4; ++i) v = v << 8 | static_cast<unsigned char>(s[at + i]);
    return v;
}

// The seven passes of an interlaced PNG: first column and row, and steps.
struct Pass {
    int x, y, dx, dy;
};
const Pass kPasses[7] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};
const Pass kWhole = {0, 0, 1, 1};

constexpr std::uint64_t kMaxPixels = 64000000;

} // namespace

bool read_png(const std::string& bytes, Pixels& out, std::string& error) {
    out = Pixels{};
    const auto bad = [&](const char* why) {
        error = why;
        return false;
    };
    static const char kBroken[] = "o PNG está incompleto ou corrompido";
    if (bytes.compare(0, 8, "\x89PNG\r\n\x1a\n") != 0) return bad("não é uma imagem PNG");
    std::string header, palette, clear, packed;
    bool ended = false;
    for (std::size_t at = 8; !ended;) {
        if (at + 12 > bytes.size()) break;
        const std::size_t size = be32(bytes, at);
        if (size > bytes.size() - at - 12) break;
        const std::string kind = bytes.substr(at + 4, 4);
        if (crypto::crc32(bytes.substr(at + 4, size + 4)) != be32(bytes, at + 8 + size)) return bad(kBroken);
        if (kind == "IDAT") packed.append(bytes, at + 8, size);
        if (kind == "IHDR") header = bytes.substr(at + 8, size);
        if (kind == "PLTE") palette = bytes.substr(at + 8, size);
        if (kind == "tRNS") clear = bytes.substr(at + 8, size);
        ended = kind == "IEND";
        at += size + 12;
    }
    if (header.size() != 13 || packed.size() < 2) return bad(kBroken);
    const std::uint32_t w = be32(header, 0), h = be32(header, 4);
    const int bits = static_cast<unsigned char>(header[8]), color = static_cast<unsigned char>(header[9]);
    const bool interlaced = header[12] == 1;
    const int channels = color == 0 || color == 3 ? 1 : color == 2 ? 3 : color == 4 ? 2 : color == 6 ? 4 : 0;
    const bool small = bits == 1 || bits == 2 || bits == 4;
    if (!channels || !(bits == 8 || (bits == 16 && color != 3) || (small && channels == 1)) || header[10] || header[11] ||
        header[12] < 0 || header[12] > 1 || !w || !h || (color == 3 && palette.size() < 3)) {
        return bad(kBroken);
    }
    if (std::uint64_t(w) * h > kMaxPixels) return bad("a imagem é grande demais (o máximo é 64 milhões de pixels)");

    const std::size_t bpp = static_cast<std::size_t>(std::max(1, bits * channels / 8));
    const auto columns = [&](const Pass& p) { return (static_cast<int>(w) - p.x + p.dx - 1) / p.dx; };
    const auto rows = [&](const Pass& p) { return (static_cast<int>(h) - p.y + p.dy - 1) / p.dy; };
    const auto stride = [&](const Pass& p) { return (static_cast<std::size_t>(columns(p)) * static_cast<std::size_t>(bits * channels) + 7) / 8; };
    const Pass* passes = interlaced ? kPasses : &kWhole;
    const int count = interlaced ? 7 : 1;
    std::uint64_t size = 0;
    for (int i = 0; i < count; ++i) {
        if (columns(passes[i]) > 0 && rows(passes[i]) > 0) size += (stride(passes[i]) + 1) * static_cast<std::uint64_t>(rows(passes[i]));
    }
    // DEFLATE makes data at most 1032 times smaller: a header that says more
    // is wrong, and must not take the memory it asks for.
    std::string data;
    if ((packed[0] & 15) != 8 || (packed[1] & 32) || size / 1032 > packed.size() ||
        !zip::inflate(packed.substr(2), static_cast<std::uint32_t>(size), data)) {
        return bad(kBroken);
    }

    out.w = static_cast<int>(w);
    out.h = static_cast<int>(h);
    out.argb.resize(static_cast<std::size_t>(w) * h);
    const auto byte = [](char c) { return static_cast<int>(static_cast<unsigned char>(c)); };
    const auto clear_at = [&](std::size_t i) { return byte(clear[2 * i]) << 8 | byte(clear[2 * i + 1]); };
    std::size_t at = 0;
    for (int i = 0; i < count; ++i) {
        const Pass& p = passes[i];
        if (columns(p) <= 0 || rows(p) <= 0) continue;
        const std::size_t width = stride(p);
        for (int row = 0; row < rows(p); ++row, at += width + 1) {
            const char filter = data[at];
            if (filter < 0 || filter > 4) return bad(kBroken);
            char* line = &data[at + 1];
            const char* up = row ? line - width - 1 : nullptr;
            for (std::size_t x = 0; x < width && filter; ++x) {
                const int a = x >= bpp ? byte(line[x - bpp]) : 0, b = up ? byte(up[x]) : 0, c = up && x >= bpp ? byte(up[x - bpp]) : 0;
                const int pa = std::abs(b - c), pb = std::abs(a - c), pc = std::abs(a + b - 2 * c);
                const int add = filter == 1 ? a : filter == 2 ? b : filter == 3 ? (a + b) / 2 : pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                line[x] = static_cast<char>(byte(line[x]) + add);
            }
            for (int col = 0; col < columns(p); ++col) {
                int v[4] = {}, whole[4] = {};  // in 8 bits, and as in the file
                for (int ch = 0; ch < channels; ++ch) {
                    const std::size_t n = static_cast<std::size_t>(col) * static_cast<std::size_t>(channels) + static_cast<std::size_t>(ch);
                    if (bits == 16) {
                        whole[ch] = byte(line[2 * n]) << 8 | byte(line[2 * n + 1]);
                        v[ch] = whole[ch] >> 8;
                    } else if (bits == 8) {
                        v[ch] = whole[ch] = byte(line[n]);
                    } else {
                        const int most = (1 << bits) - 1, each = 8 / bits;
                        whole[ch] = byte(line[n / static_cast<std::size_t>(each)]) >> (8 - bits * (static_cast<int>(n % static_cast<std::size_t>(each)) + 1)) & most;
                        v[ch] = whole[ch] * 255 / most;
                    }
                }
                int r = v[0], g = v[0], b = v[0], a = 255;
                if (color == 3) {
                    const std::size_t entry = static_cast<std::size_t>(whole[0]);
                    if (3 * entry + 2 >= palette.size()) return bad(kBroken);
                    r = byte(palette[3 * entry]), g = byte(palette[3 * entry + 1]), b = byte(palette[3 * entry + 2]);
                    if (entry < clear.size()) a = byte(clear[entry]);
                } else if (channels >= 3) {
                    g = v[1], b = v[2];
                    if (channels == 4) a = v[3];
                    else if (clear.size() == 6 && whole[0] == clear_at(0) && whole[1] == clear_at(1) && whole[2] == clear_at(2)) a = 0;
                } else if (channels == 2) {
                    a = v[1];
                } else if (clear.size() == 2 && whole[0] == clear_at(0)) {
                    a = 0;
                }
                const std::size_t x = static_cast<std::size_t>(p.x) + static_cast<std::size_t>(col) * static_cast<std::size_t>(p.dx),
                                  y = static_cast<std::size_t>(p.y) + static_cast<std::size_t>(row) * static_cast<std::size_t>(p.dy);
                out.argb[y * w + x] = static_cast<std::uint32_t>(a) << 24 | static_cast<std::uint32_t>(r << 16 | g << 8 | b);
            }
        }
    }
    return true;
}

namespace {

struct Color {
    float v[3] = {0, 0, 0};
};

float distance(const Color& a, const Color& b) {
    float sum = 0;
    for (int i = 0; i < 3; ++i) sum += (a.v[i] - b.v[i]) * (a.v[i] - b.v[i]);
    return sum;
}

std::size_t nearest(const std::vector<Color>& palette, const Color& c) {
    std::size_t best = 0;
    for (std::size_t i = 1; i < palette.size(); ++i) {
        if (distance(palette[i], c) < distance(palette[best], c)) best = i;
    }
    return best;
}

int rounded(float v) { return static_cast<int>(std::clamp(std::lround(v), 0L, 255L)); }
std::uint32_t packed_color(const Color& c) {
    return static_cast<std::uint32_t>(rounded(c.v[0]) << 16 | rounded(c.v[1]) << 8 | rounded(c.v[2]));
}
Color color_of(std::uint32_t rgb) {
    return Color{{static_cast<float>(rgb >> 16 & 255), static_cast<float>(rgb >> 8 & 255), static_cast<float>(rgb & 255)}};
}

struct Dot {
    bool on = false;  // not see-through
    Color color;
};

// The picture in w x h dots: each one the average of what is under it.
std::vector<Dot> scaled(const Pixels& p, int w, int h, int inner_w, int inner_h) {
    std::vector<Dot> dots(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    const double sx = static_cast<double>(p.w) / inner_w, sy = static_cast<double>(p.h) / inner_h;
    for (int y = 0; y < inner_h; ++y) {
        const double top = y * sy, bottom = std::min<double>(p.h, top + sy);
        for (int x = 0; x < inner_w; ++x) {
            const double left = x * sx, right = std::min<double>(p.w, left + sx);
            double sum[3] = {}, alpha = 0, area = 0;
            for (int yy = static_cast<int>(top); yy < p.h && yy < bottom; ++yy) {
                const double tall = std::min(bottom, yy + 1.0) - std::max<double>(top, yy);
                for (int xx = static_cast<int>(left); xx < p.w && xx < right; ++xx) {
                    const double part = tall * (std::min(right, xx + 1.0) - std::max<double>(left, xx));
                    const std::uint32_t c = p.argb[static_cast<std::size_t>(yy) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(xx)];
                    const double a = part * (c >> 24) / 255;
                    for (int i = 0; i < 3; ++i) sum[i] += a * (c >> (16 - 8 * i) & 255);
                    alpha += a;
                    area += part;
                }
            }
            Dot& d = dots[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)];
            d.on = area > 0 && alpha * 2 >= area;
            for (int i = 0; i < 3 && d.on; ++i) d.color.v[i] = static_cast<float>(sum[i] / alpha);
        }
    }
    return dots;
}

struct Pair {
    Color ground, color;  // the same for a block of one color
};

// Splits the eight dots in two groups, each painted with its average: of the
// 128 ways, the one with the least error, which is the one whose averages
// keep the most of the sum of squares.
Pair split(const Dot* dots) {
    Color all;
    for (int d = 0; d < 8; ++d) {
        for (int i = 0; i < 3; ++i) all.v[i] += dots[d].color.v[i];
    }
    float best = 0;
    unsigned chosen = 0;
    Color part, kept;
    int n = 0, kept_n = 0;
    for (int i = 0; i < 3; ++i) best += all.v[i] * all.v[i] / 8;
    best += 0.01f;  // a block of one color stays so
    for (unsigned step = 1; step < 128; ++step) {
        // Gray code: from one split to the next, one dot changes sides.
        int bit = 0;
        while (!(step >> bit & 1)) ++bit;
        const unsigned mask = step ^ step >> 1;
        const bool in = (mask >> bit & 1) != 0;
        n += in ? 1 : -1;
        float kept_sum = 0;
        for (int i = 0; i < 3; ++i) {
            part.v[i] += in ? dots[bit].color.v[i] : -dots[bit].color.v[i];
            const float rest = all.v[i] - part.v[i];
            kept_sum += part.v[i] * part.v[i] / static_cast<float>(n) + rest * rest / static_cast<float>(8 - n);
        }
        if (kept_sum > best) best = kept_sum, chosen = mask, kept = part, kept_n = n;
    }
    Pair p;
    for (int i = 0; i < 3; ++i) {
        p.ground.v[i] = (all.v[i] - kept.v[i]) / static_cast<float>(8 - kept_n);
        p.color.v[i] = chosen ? kept.v[i] / static_cast<float>(kept_n) : p.ground.v[i];
    }
    return p;
}

// The color of a block with see-through dots, which has only one: that of the
// dot nearest to all the others. An average would blur the outline of a
// drawing, where two colors meet at the edge.
Color middle(const Dot* dots) {
    float least = 1e30f;
    Color best;
    for (int d = 0; d < 8; ++d) {
        float sum = 0;
        for (int e = 0; e < 8; ++e) sum += dots[e].on ? std::sqrt(distance(dots[d].color, dots[e].color)) : 0;
        if (dots[d].on && sum < least) least = sum, best = dots[d].color;
    }
    return best;
}

struct Weighted {
    Color color;
    float weight = 0;
};

// At most `count` colors for all of them: boxes cut in two at the middle, the
// one with the most error first, and then moved to the center of the colors
// that are nearest to each (k-means).
std::vector<Color> make_palette(const std::map<std::uint32_t, float>& used, std::size_t count) {
    std::vector<Color> palette;
    if (used.size() <= count) {
        for (const auto& c : used) palette.push_back(color_of(c.first));
        return palette;
    }
    // Colors that look the same are one: at most 32 shades of each channel.
    std::vector<Weighted> all;
    {
        std::vector<Weighted> shades(32768);
        for (const auto& [rgb, weight] : used) {
            Weighted& s = shades[(rgb >> 19 & 31) << 10 | (rgb >> 11 & 31) << 5 | (rgb >> 3 & 31)];
            const Color c = color_of(rgb);
            for (int i = 0; i < 3; ++i) s.color.v[i] += c.v[i] * weight;
            s.weight += weight;
        }
        for (Weighted& s : shades) {
            if (s.weight <= 0) continue;
            for (float& v : s.color.v) v /= s.weight;
            all.push_back(s);
        }
    }
    struct Box {
        std::size_t first, last;
        int axis;
        float error;
        Color center;
    };
    const auto measure = [&](std::size_t first, std::size_t last) {
        Box b{first, last, 0, 0, {}};
        float weight = 0, spread[3] = {};
        for (std::size_t k = first; k < last; ++k) {
            weight += all[k].weight;
            for (int i = 0; i < 3; ++i) b.center.v[i] += all[k].color.v[i] * all[k].weight;
        }
        for (float& v : b.center.v) v /= weight;
        for (std::size_t k = first; k < last; ++k) {
            for (int i = 0; i < 3; ++i) spread[i] += (all[k].color.v[i] - b.center.v[i]) * (all[k].color.v[i] - b.center.v[i]) * all[k].weight;
        }
        b.axis = static_cast<int>(std::max_element(spread, spread + 3) - spread);
        b.error = last - first > 1 ? spread[b.axis] : 0;
        return b;
    };
    std::vector<Box> boxes{measure(0, all.size())};
    while (boxes.size() < count) {
        const auto worst = std::max_element(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) { return a.error < b.error; });
        if (worst->error <= 0) break;
        const Box box = *worst;
        const auto begin = all.begin() + static_cast<std::ptrdiff_t>(box.first), end = all.begin() + static_cast<std::ptrdiff_t>(box.last);
        std::sort(begin, end, [&](const Weighted& a, const Weighted& b) { return a.color.v[box.axis] < b.color.v[box.axis]; });
        std::size_t cut = box.first + 1;
        while (cut + 1 < box.last && all[cut].color.v[box.axis] < box.center.v[box.axis]) ++cut;
        *worst = measure(box.first, cut);
        boxes.push_back(measure(cut, box.last));
    }
    for (const Box& b : boxes) palette.push_back(b.center);
    for (int round = 0; round < 12; ++round) {
        std::vector<Weighted> sums(palette.size());
        for (const Weighted& c : all) {
            Weighted& s = sums[nearest(palette, c.color)];
            for (int i = 0; i < 3; ++i) s.color.v[i] += c.color.v[i] * c.weight;
            s.weight += c.weight;
        }
        for (std::size_t k = 0; k < palette.size(); ++k) {
            for (int i = 0; i < 3 && sums[k].weight > 0; ++i) palette[k].v[i] = sums[k].color.v[i] / sums[k].weight;
        }
    }
    for (Color& c : palette) c = color_of(packed_color(c));
    return palette;
}

// The text that image.New reads. False if a row of letters says "asciiend",
// which would end the block of text.
bool write_picture(const Picture& p, std::string& out) {
    out = std::to_string(p.w) + " " + std::to_string(p.h) + " " + std::to_string(p.frames) + "\n";
    for (std::size_t i = 0; i < p.colors(); ++i) {
        const Rgb c = p.color(i);
        out += '#';
        for (const int v : {int(c.r), int(c.g), int(c.b)}) out += {"0123456789abcdef"[v >> 4], "0123456789abcdef"[v & 15]};
    }
    out += "\n";
    const std::size_t w = static_cast<std::size_t>(p.w), whole = w * static_cast<std::size_t>(p.h);
    for (std::size_t first = 0; first < p.blocks.size() / 3; first += w) {
        if (first >= whole && p.blocks.compare(3 * first, 3 * w, p.blocks, 3 * (first - whole), 3 * w) == 0) {
            out += "=\n";
            continue;
        }
        for (std::size_t x = 0; x < w; ++x) utf8_append(out, 0x2800u + p.block(first + x).dots);
        for (const bool ground : {false, true}) {
            std::string letters;
            for (std::size_t x = 0; x < w; ++x) {
                const Picture::Block b = p.block(first + x);
                const std::uint8_t c = ground ? b.bg : b.color;
                letters += c == Picture::kClear ? '.' : Picture::kLetters[c];
            }
            if (letters.compare(0, 8, "asciiend") == 0) return false;
            out += "\n" + letters;
        }
        out += "\n";
    }
    return true;
}

} // namespace

bool convert_images(const std::vector<Pixels>& frames, const ImageOptions& options, std::string& script, std::string& error) {
    const auto bad = [&](const std::string& why) {
        error = why;
        return false;
    };
    script.clear();
    if (frames.empty()) return bad("falta a imagem");
    if (options.width < 0 || options.width > Picture::kMaxSide) {
        return bad("a largura vai de 1 a " + std::to_string(Picture::kMaxSide) + " caracteres");
    }
    if (options.colors < 2 || options.colors > Picture::kMaxColors) {
        return bad("o número de cores vai de 2 a " + std::to_string(Picture::kMaxColors));
    }
    const int pw = frames[0].w, ph = frames[0].h;
    for (const Pixels& f : frames) {
        if (f.w != pw || f.h != ph) return bad("todas as imagens de uma sequência precisam ter o mesmo tamanho");
    }
    if (pw < 1 || ph < 1) return bad("a imagem está vazia");

    // Dots: as many as pixels, or 2 for each character asked for.
    Picture p;
    p.frames = static_cast<int>(frames.size());
    int inner_w = pw, inner_h = ph;
    if (options.width && options.width != (pw + 1) / 2) {  // the picture's own width leaves it as it is
        inner_w = 2 * options.width;
        inner_h = static_cast<int>(std::min(1e6, std::max(1.0, static_cast<double>(ph) * inner_w / pw / 4 + 0.5))) * 4;
    }
    p.w = (inner_w + 1) / 2;
    p.h = (inner_h + 3) / 4;
    if (p.w > Picture::kMaxSide || p.h > Picture::kMaxSide) {
        return bad("a imagem daria " + std::to_string(p.w) + "x" + std::to_string(p.h) + " caracteres, e o máximo é " +
                   std::to_string(Picture::kMaxSide) + "x" + std::to_string(Picture::kMaxSide) + ": escolha uma largura menor");
    }
    const std::size_t each = static_cast<std::size_t>(p.w) * static_cast<std::size_t>(p.h), total = each * frames.size();
    if (total > Picture::kMaxBlocks) return bad("são quadros demais para esse tamanho: escolha uma largura menor");

    // The two colors of each block, and how many dots each color has.
    std::vector<Dot> dots(total * 8);
    std::vector<Pair> pairs(total);
    std::map<std::uint32_t, float> used;
    for (std::size_t f = 0; f < frames.size(); ++f) {
        const std::vector<Dot> flat = scaled(frames[f], p.w * 2, p.h * 4, inner_w, inner_h);
        for (std::size_t k = 0; k < each; ++k) {
            const std::size_t n = f * each + k, w = static_cast<std::size_t>(p.w);
            Dot* block = &dots[n * 8];
            int on = 0;
            for (int y = 0; y < 4; ++y) {
                for (int x = 0; x < 2; ++x) {
                    const Dot& d = flat[(k / w * 4 + static_cast<std::size_t>(y)) * w * 2 + k % w * 2 + static_cast<std::size_t>(x)];
                    block[y == 3 ? 6 + x : 3 * x + y] = d;  // the order of braille: see block_dot
                    on += d.on;
                }
            }
            if (!on) continue;
            if (on == 8) {
                pairs[n] = split(block);
            } else {
                pairs[n].ground = pairs[n].color = middle(block);
            }
            for (int d = 0; d < 8; ++d) {
                if (!block[d].on) continue;
                const Pair& two = pairs[n];
                used[packed_color(distance(block[d].color, two.color) < distance(block[d].color, two.ground) ? two.color : two.ground)] += 1;
            }
        }
    }
    const std::vector<Color> palette = make_palette(used, static_cast<std::size_t>(options.colors));

    // Now with the colors of the palette, each dot takes the nearest of its two.
    std::vector<Picture::Block> blocks(total);
    std::vector<std::size_t> uses(palette.size());
    for (std::size_t n = 0; n < total; ++n) {
        const Dot* block = &dots[n * 8];
        Picture::Block& b = blocks[n];
        unsigned on = 0;
        for (unsigned d = 0; d < 8; ++d) on |= block[d].on ? 1u << d : 0;
        if (!on) continue;
        const std::size_t ground = nearest(palette, pairs[n].ground), color = nearest(palette, pairs[n].color);
        if (on != 255) {
            b.dots = static_cast<std::uint8_t>(on);
            b.color = static_cast<std::uint8_t>(color);
            uses[color] += 4;
            continue;
        }
        unsigned mask = 0;
        int count = 0;
        for (int d = 0; d < 8 && ground != color; ++d) {
            if (distance(block[d].color, palette[color]) < distance(block[d].color, palette[ground])) mask |= 1u << d, ++count;
        }
        const bool swap = count > 4;  // the background is the color of the most dots
        b.dots = static_cast<std::uint8_t>(swap ? ~mask : mask);
        b.bg = static_cast<std::uint8_t>(swap ? color : ground);
        if (b.dots) b.color = static_cast<std::uint8_t>(swap ? ground : color);
        uses[ground] += static_cast<std::size_t>(8 - count);
        uses[color] += static_cast<std::size_t>(count);
    }

    // The most used colors first, and none that is not used.
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < palette.size(); ++i) {
        if (uses[i]) order.push_back(i);
    }
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return uses[a] != uses[b] ? uses[a] > uses[b] : a < b; });
    if (order.empty()) order.push_back(0);
    std::string text;
    for (bool done = false; !done;) {
        Picture named = p;
        std::array<std::uint8_t, 256> letter;
        letter.fill(Picture::kClear);
        for (std::size_t i = 0; i < order.size(); ++i) {
            const std::uint32_t c = palette.empty() ? 0 : packed_color(palette[order[i]]);
            for (const int shift : {16, 8, 0}) named.palette += static_cast<char>(c >> shift & 255);
            letter[order[i]] = static_cast<std::uint8_t>(i);
        }
        for (const Picture::Block& b : blocks) {
            for (const std::uint8_t v : {b.dots, letter[b.color], letter[b.bg]}) named.blocks += static_cast<char>(v);
        }
        done = write_picture(named, text);
        std::rotate(order.begin(), order.begin() + 1, order.end());  // other letters, for the next try
    }

    const std::string& name = options.name;
    script = "// " + name + ": " + std::to_string(p.w) + "x" + std::to_string(p.h) + " caracteres" +
             (p.frames > 1 ? ", " + std::to_string(p.frames) + " quadros" : "") + ". " + kImageMark + ". Para usar:\n//   var " + name +
             " = import " + name + "\n//   " + name + ".Draw(10, 5" + (p.frames > 1 ? ", time / 6" : "") + ")\nvar imagem = image.New(ascii\n" +
             text + "asciiend)\nvar w = imagem.w\nvar h = imagem.h\nvar frames = imagem.frames\n\nfunc Draw(x, y, quadro)\n  imagem.Draw(x, y, quadro)\n";
    return true;
}

std::string image_name(const std::string& file, bool sequence) {
    std::string name = file.substr(file.find_last_of("/\\") + 1);
    name = name.substr(0, name.rfind('.'));
    std::string out;
    for (const char c : name) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (letter) out += c;
        else if (!out.empty() && out.back() != '_') out += '_';
    }
    while (!out.empty() && (out.back() == '_' || (sequence && out.back() >= '0' && out.back() <= '9'))) out.pop_back();
    if (out.empty()) return "imagem";
    if (out[0] >= '0' && out[0] <= '9') out = "imagem_" + out;
    return out;
}

bool preview_image(const std::string& script, Pixels& out, std::string& error) {
    static const std::string kStart = "image.New(ascii\n";
    const std::size_t start = script.find(kStart), end = script.find("\nasciiend", start == std::string::npos ? 0 : start);
    if (start == std::string::npos || end == std::string::npos) {
        error = "o arquivo não tem uma imagem";
        return false;
    }
    Picture p;
    if (!read_picture(script.substr(start + kStart.size(), end - start - kStart.size()), p, error)) return false;
    out.w = p.w * 2;
    out.h = p.h * 4;
    out.argb.assign(static_cast<std::size_t>(out.w) * static_cast<std::size_t>(out.h), 0);
    for (int y = 0; y < out.h; ++y) {
        for (int x = 0; x < out.w; ++x) {
            const Picture::Block b = p.block(static_cast<std::size_t>(y / 4) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(x / 2));
            const std::uint8_t c = block_dot(kBlocks + b.dots, x % 2, y % 4) ? b.color : b.bg;
            if (c == Picture::kClear) continue;
            const Rgb rgb = p.color(c);
            out.argb[static_cast<std::size_t>(y) * static_cast<std::size_t>(out.w) + static_cast<std::size_t>(x)] =
                0xff000000u | static_cast<std::uint32_t>(rgb.r << 16 | rgb.g << 8 | rgb.b);
        }
    }
    return true;
}

} // namespace stone
