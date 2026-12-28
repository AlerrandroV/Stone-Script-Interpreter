// Pictures: the text of image.New, how it is drawn, and `mindstone image`.
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

#include "check.hpp"
#include "stone/image.hpp"
#include "stone/image_convert.hpp"
#include "stone/runtime.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

std::string read_file(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), {});
}

struct Game {
    std::unique_ptr<Runtime> rt;
    std::string error;

    explicit Game(const std::string& src, int steps = 1) {
        rt = std::make_unique<Runtime>(Runtime::Options{});
        Diagnostics d("x.ss");
        if (!rt->load_text("x.ss", "config.width = 12\nconfig.height = 5\n" + src, d)) {
            error = "syntax: " + d.items().front().message;
            return;
        }
        for (int i = 0; i < steps; ++i) rt->step();
        error = rt->last_error();
    }
    const Cell& at(int x, int y) { return rt->screen().at(x, y); }
};

const Rgb kRed{255, 0, 0}, kBlue{0, 0, 255};

// 2x1 characters in two frames: the first has the four dots of the top over
// blue and a whole red block; in the second, a see-through block with one dot.
const std::string kSmall = "2 1 2\n#ff0000#0000ff\n⠛⠀\nA.\nBA\n⠀⢀\n.B\n..\n";

std::string script(const std::string& picture, const std::string& rest) {
    return "var i = image.New(ascii\n" + picture + "asciiend)\n" + rest;
}

void dots() {
    // The order of braille: 1 2 3 down the left, 4 5 6 down the right, 7 8 below.
    const auto shape = [](unsigned bits) {
        std::string s;
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 2; ++x) s += block_dot(kBlocks + bits, x, y) ? '#' : '.';
            s += '/';
        }
        return s;
    };
    CHECK_EQ(shape(0x1b), "##/##/../../");  // 11011000, a square at the top
    CHECK_EQ(shape(0x36), "../##/##/../");  // 01101100, in the middle
    CHECK_EQ(shape(0xe4), "../../##/##/");  // 00100111, at the bottom
    CHECK_EQ(shape(0xff), "##/##/##/##/");
    CHECK(is_block(kBlocks) && is_block(kBlocks + 255) && !is_block(kBlocks + 256) && !is_block(U'⣿'));
    CHECK(shown_as_text(kBlocks + 0x1b) == U'⠛' && shown_as_text(kBlocks) == U' ' && shown_as_text(U'x') == U'x');
}

void drawing() {
    Game g(script(kSmall, "i.Draw(3, 2)\n"));
    CHECK_EQ(g.error, "");
    CHECK(g.at(3, 2).ch == kBlocks + 0x1b && g.at(3, 2).fg == kRed && g.at(3, 2).has_bg && g.at(3, 2).bg == kBlue);
    CHECK(g.at(4, 2).ch == U' ' && g.at(4, 2).has_bg && g.at(4, 2).bg == kRed);
    CHECK(!g.at(5, 2).has_bg && !g.at(3, 1).has_bg);
    CHECK(g.rt->screen().text().find("⠛") != std::string::npos);  // braille where there is only text

    // A see-through block keeps what is behind it, and an empty one all of it.
    Game over("draw.Box(0, 0, 12, 5, #00ff00, 7)\ndraw.Bg(0, 0, #00ff00, 12, 5)\n" + script(kSmall, "i.Draw(0, 0, 1)\n"));
    CHECK_EQ(over.error, "");
    CHECK(over.at(0, 0).ch == U'█');
    CHECK(over.at(1, 0).ch == kBlocks + 0x80 && over.at(1, 0).fg == kBlue && over.at(1, 0).bg == Rgb({0, 255, 0}));

    // Any frame number is one of them; anywhere, or partly, off the screen.
    for (const auto& [frame, dots] : std::vector<std::pair<std::string, char32_t>>{
             {"0", kBlocks + 0x1b}, {"2", kBlocks + 0x1b}, {"-2", kBlocks + 0x1b}, {"1", U' '}, {"-1", U' '}, {"1.9", U' '}, {"4 / 2", kBlocks + 0x1b}}) {
        Game f(script(kSmall, "i.Draw(0, 0, " + frame + ")\n"));
        CHECK_EQ(f.error, "");
        CHECK(f.at(0, 0).ch == dots);
    }
    Game off(script(kSmall, "i.Draw(-1, 0)\ni.Draw(11, 4)\ni.Draw(50, 50)\ni.Draw(-9, -9)\ni.Draw(2000000000, 0)\ni.Draw(-2147483647, -2147483647)\n"));
    CHECK_EQ(off.error, "");
    CHECK(off.at(0, 0).bg == kRed && off.at(11, 4).ch == kBlocks + 0x1b);

    Game says(script(kSmall, ">`0,0,@i.w@ @i.h@ @i.frames@ @draw.GetSymbol(0, 3)@\ni.Draw(0, 3)\n"), 2);
    CHECK_EQ(says.error, "");
    CHECK(says.rt->screen().text().find("2 1 2 ⠛") == 0);
    // The function alone, after the picture has no other name.
    Game loose("var f\n" + script(kSmall, "f = i.Draw\ni = 0\nf(0, 0)\n"));
    CHECK_EQ(loose.error, "");
    CHECK(loose.at(0, 0).ch == kBlocks + 0x1b);
    Game lua("var m = lua.Eval(\"stone.image.New('1 1 1\\n#ff0000\\n⠀\\n.\\nA'):Draw(0, 0)\")\n");
    CHECK_EQ(lua.error, "");
}

void bad_text() {
    const auto refuses = [](const std::string& text, const std::string& why) {
        Picture p;
        std::string error;
        const bool ok = read_picture(text, p, error);
        if (ok || error.find(why) == std::string::npos) {
            std::cerr << "  got: " << error << "\n";
            return false;
        }
        return true;
    };
    CHECK(refuses("", "line 1"));
    CHECK(refuses("2 1", "line 1"));
    CHECK(refuses("0 1 1\n#ff0000", "line 1"));
    CHECK(refuses("501 1 1\n#ff0000", "line 1"));
    CHECK(refuses("500 500 5\n#ff0000", "line 1"));  // too many blocks
    CHECK(refuses("2 1 1\nred\n", "line 2"));
    CHECK(refuses("2 1 1\n#ff00\n", "line 2"));
    CHECK(refuses("2 1 1\n#ff0000\n⠛\nAA\nAA", "line 3"));         // one character missing
    CHECK(refuses("2 1 1\n#ff0000\n⠛x\nAA\nAA", "line 3"));
    CHECK(refuses("2 1 1\n#ff0000\n⠛⠛\nA\nAA", "line 4"));
    CHECK(refuses("2 1 1\n#ff0000\n⠛⠛\nAA\nAB", "line 5"));       // B is not in the palette
    CHECK(refuses("2 1 1\n#ff0000\n⠛⠛\nAA\nA-", "line 5"));
    CHECK(refuses("2 1 1\n#ff0000\n⠛⠛\nAA", "line 5"));
    CHECK(refuses("2 1 1\n#ff0000\n=", "line 3"));                  // nothing before to repeat
    CHECK(refuses("2 1 1\n#ff0000\n⠛⠛\nAA\nAA\n⠛⠛", "line 6"));  // more than it says
    Picture p;
    std::string error;
    CHECK(read_picture("2 1 2\r\n#ff0000\r\n⠛⠛\r\nAA\r\nAA\r\n=\r\n\r\n", p, error) && p.blocks.size() == 12 && p.block(3).dots == 0x1b);
    Game g("image.New(\"2 1\")\n");
    CHECK(g.error.find("image.New: line 1") != std::string::npos);
    CHECK(Game("image.New()\n").error.find("image.New") != std::string::npos);
    CHECK(Game(script(kSmall, "i.Draw(1)\n")).error.find("image.Draw") != std::string::npos);
    CHECK(Game(script(kSmall, "i.Draw(1, \"a\")\n")).error.find("image.Draw") != std::string::npos);
}

void png_files() {
    const fs::path dir = fs::path(MINDSTONE_SOURCE_DIR) / "tests" / "image";
    std::istringstream list(read_file(dir / "esperado.txt"));
    int read = 0;
    for (std::string line; std::getline(list, line);) {
        std::istringstream in(line);
        std::string name, error;
        Pixels want, got;
        in >> name >> want.w >> want.h >> std::hex;
        for (std::uint32_t v; in >> v;) want.argb.push_back(v);
        const std::string bytes = read_file(dir / name);
        const bool same = read_png(bytes, got, error) && got.w == want.w && got.h == want.h && got.argb == want.argb;
        if (!same) CHECK_EQ(name, "read wrong " + error);
        ++read;
        // Cut anywhere, or with any byte changed, it is refused or read: no crash.
        for (std::size_t cut = 0; cut < bytes.size(); ++cut) CHECK(!read_png(bytes.substr(0, cut), got, error) || cut > bytes.size() - 13);
        for (std::size_t at = 8; at < bytes.size(); ++at) {
            std::string other = bytes;
            other[at] = static_cast<char>(other[at] ^ 0x15);
            read_png(other, got, error);
        }
    }
    CHECK_EQ(read, 10);
    Pixels p;
    std::string error;
    CHECK(!read_png("GIF89a", p, error) && error.find("PNG") != std::string::npos);
}

Pixels drawn(const std::vector<std::string>& rows) {
    Pixels p;
    p.h = static_cast<int>(rows.size());
    p.w = static_cast<int>(rows[0].size());
    for (const std::string& r : rows) {
        for (char c : r) p.argb.push_back(c == 'r' ? 0xffff0000u : c == 'b' ? 0xff0000ffu : c == 'g' ? 0xff00ff00u : c == 'w' ? 0xffffffffu : 0u);
    }
    return p;
}

// The pixels that a script shows.
Pixels shown(const std::vector<Pixels>& frames, const ImageOptions& o = {}) {
    std::string text, error;
    Pixels p;
    if (!convert_images(frames, o, text, error) || !preview_image(text, p, error)) CHECK_EQ("no error", error);
    return p;
}

void converting() {
    // A drawing of up to two colors a block comes out exactly as it is.
    const Pixels small = drawn({"rrbb", "rrbb", "bbbb", "bbbb"});
    std::string text, error;
    ImageOptions o;
    o.name = "caixa";
    CHECK(convert_images({small}, o, text, error));
    CHECK(text.find("2 1 1\n#") != std::string::npos && text.find("caixa.Draw(") != std::string::npos);
    CHECK(shown({small}).argb == small.argb);

    // The color of the most dots is the background.
    const Pixels one = drawn({"rb", "bb", "bb", "bb"});
    CHECK(convert_images({one}, o, text, error));
    CHECK(text.find("#0000ff") != std::string::npos && text.find("⠁") != std::string::npos);

    // See-through dots stay so, and the sizes that are not whole blocks too.
    const Pixels hole = drawn({" r ", "rrr", " r "});
    const Pixels seen = shown({hole});
    CHECK(seen.w == 4 && seen.h == 4);
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            const std::uint32_t want = x < 3 && y < 3 ? hole.argb[static_cast<std::size_t>(y * 3 + x)] : 0;
            CHECK_EQ(seen.argb[static_cast<std::size_t>(y * 4 + x)], want);
        }
    }
    // There is one color for the dots of such a block: one of its own, not a
    // mixture, or the outline of a drawing would be blurred.
    const Pixels edge = shown({drawn({" r", "rr", "rb", "rb"})});
    CHECK(edge.argb[0] == 0 && edge.argb[1] == 0xffff0000u && edge.argb[7] == 0xffff0000u);
    CHECK(shown({drawn({"  ", "  "})}).argb == std::vector<std::uint32_t>(8, 0));

    // Three colors in a block: the two groups with the least error.
    Pixels three;
    three.w = 2, three.h = 4;
    three.argb = {0xff000000, 0xff000000, 0xff000000, 0xff000000, 0xffff0000, 0xffff0000, 0xfff00000, 0xfff00000};
    const Pixels two = shown({three});
    CHECK_EQ(two.argb[0], 0xff000000u);
    CHECK(two.argb[4] == two.argb[7] && (two.argb[4] >> 16 & 255) > 240);

    // --width: a wide picture gets so many characters, in proportion.
    Pixels big;
    big.w = 400, big.h = 200;
    big.argb.assign(80000, 0xff336699);
    o.width = 20;
    const Pixels less = shown({big}, o);
    CHECK(less.w == 40 && less.h == 20 && less.argb == std::vector<std::uint32_t>(800, 0xff336699));
    // The width that it already has changes nothing, not even the height.
    ImageOptions own;
    own.width = 2;
    CHECK(shown({hole}, own).argb == seen.argb);
    o.width = 0;

    // A photo has more colors than there are letters.
    Pixels photo;
    photo.w = 96, photo.h = 64;
    for (int y = 0; y < photo.h; ++y) {
        for (int x = 0; x < photo.w; ++x) {
            const auto r = static_cast<std::uint32_t>(128 + 100 * std::sin(x / 9.0)), g = static_cast<std::uint32_t>(y * 3), b = static_cast<std::uint32_t>(x + y);
            photo.argb.push_back(0xff000000u | r << 16 | g << 8 | b);
        }
    }
    const auto error_of = [&](int colors) {
        ImageOptions few;
        few.colors = colors;
        const Pixels p = shown({photo}, few);
        double sum = 0;
        for (std::size_t i = 0; i < p.argb.size(); ++i) {
            for (int s : {0, 8, 16}) {
                const double d = static_cast<double>(p.argb[i] >> s & 255) - static_cast<double>(photo.argb[i] >> s & 255);
                sum += d * d;
            }
        }
        return std::sqrt(sum / static_cast<double>(3 * p.argb.size()));
    };
    CHECK(error_of(63) < 10);
    CHECK(error_of(8) > error_of(63) && error_of(8) < 45);

    // A sequence shares the palette and does not repeat equal rows.
    Pixels a = drawn({"rr", "rr", "rr", "rr", "bb", "bb", "bb", "bb"}), b = a;
    for (std::size_t i = 0; i < 8; ++i) b.argb[i] = 0xff00ff00;
    CHECK(convert_images({a, b}, o, text, error));
    CHECK(text.find("1 2 2\n") != std::string::npos && text.find("\n=\n") != std::string::npos);

    CHECK(!convert_images({}, o, text, error));
    CHECK(!convert_images({a, one}, o, text, error) && error.find("tamanho") != std::string::npos);
    Pixels huge;
    huge.w = 1200, huge.h = 4;
    huge.argb.assign(4800, 0);
    CHECK(!convert_images({huge}, o, text, error) && error.find("largura") != std::string::npos);
    o.width = 501;
    CHECK(!convert_images({small}, o, text, error));
    o.width = 0, o.colors = 1;
    CHECK(!convert_images({small}, o, text, error));
}

void names() {
    CHECK_EQ(image_name("fotos/Foto (1).png", false), "Foto_1");
    CHECK_EQ(image_name("C:\\x\\andar-01.png", true), "andar");
    CHECK_EQ(image_name("coração.png", false), "cora_o");
    CHECK_EQ(image_name("123.png", true), "imagem");
    CHECK_EQ(image_name("123.png", false), "imagem_123");
}

// A row of colors that says "asciiend" would end the text there.
void ascii_end() {
    // The letters go by use: here color k is on more dots than color k + 1.
    std::vector<int> blocks;
    for (const char c : std::string("asciiendAAAAAAAA")) blocks.push_back(static_cast<int>(std::string(Picture::kLetters).find(c)));
    for (int k = 0; k < Picture::kMaxColors; ++k) blocks.insert(blocks.end(), static_cast<std::size_t>(2 * (63 - k)), k);
    Pixels p;
    p.w = 32, p.h = static_cast<int>(blocks.size()) / 16 * 4;
    for (int y = 0; y < p.h; ++y) {
        for (int x = 0; x < p.w; ++x) {
            const int k = blocks[static_cast<std::size_t>(y / 4 * 16 + x / 2)];
            p.argb.push_back(0xff000000u | static_cast<std::uint32_t>(k * 4 << 8 | (62 - k)));
        }
    }
    CHECK(shown({p}).argb == p.argb);
}

// The script that is written runs, as a module and with both ways to draw.
void scripts() {
    const fs::path dir = make_temp_dir("mindstone-image");
    std::string text, error;
    ImageOptions o;
    o.name = "heroi";
    CHECK(convert_images({drawn({"rr", "rb", "bb", "bb"}), drawn({"bb", "bb", "bb", "bb"})}, o, text, error));
    std::ofstream(dir / "heroi.ss", std::ios::binary) << text;
    std::ofstream(dir / "main.ss") << "var heroi = import heroi\nheroi.Draw(1, 1)\nheroi.Draw(4, 1, time / 6)\n>`0,3,@heroi.w@ @heroi.h@ @heroi.frames@\n";
    Runtime rt(Runtime::Options{});
    Diagnostics d("main.ss");
    CHECK(rt.load_file((dir / "main.ss").string(), d));
    rt.step();
    CHECK_EQ(rt.last_error(), "");
    CHECK(is_block(rt.screen().at(1, 1).ch) && is_block(rt.screen().at(4, 1).ch));
    CHECK(rt.screen().text().find("1 1 2") != std::string::npos);
    for (int i = 0; i < 6; ++i) rt.step();
    CHECK(is_block(rt.screen().at(1, 1).ch) && rt.screen().at(4, 1).ch == U' ' && rt.screen().at(4, 1).bg == kBlue);
    fs::remove_all(dir);
}

// The window's picture of quadrados.ss: dots fill their place in a picture,
// and stay round in a text.
void screenshot(const std::string& file) {
    const std::string b = read_file(file);
    const auto le = [&](std::size_t at, int n) {
        std::uint32_t v = 0;
        for (int i = n; i-- > 0;) v = v << 8 | static_cast<unsigned char>(b[at + static_cast<std::size_t>(i)]);
        return v;
    };
    CHECK(b.size() > 54 && b[0] == 'B' && b[1] == 'M');
    if (b.size() < 54) return;
    const int w = static_cast<int>(le(18, 4)), h = static_cast<int>(le(22, 4)), bytes = static_cast<int>(le(28, 2)) / 8;
    const int stride = (w * bytes + 3) / 4 * 4, k = w / 80;
    CHECK(k >= 1 && w == 80 * k && std::abs(h) == 80 * k && bytes >= 3);
    if (k < 1 || bytes < 3 || w != 80 * k || std::abs(h) != 80 * k) return;
    int wrong = 0, text = 0;
    for (int y = 0; y < 32; ++y) {  // the picture, and the row of the text
        for (int x = 0; x < 80; ++x) {
            const int row = h > 0 ? h - 1 - y * k : y * k;
            const std::uint32_t c = le(le(10, 4) + static_cast<std::size_t>(row * stride + x * k * bytes), 3);
            const std::uint32_t want = y < 16 && x < 8 ? (y < 8 ? 0xff0000 : 0x0000ff) : y < 4 && x >= 8 && x < 12 ? 0xff0000 : 0;
            if (y < 16) wrong += c != want;
            else text += c == 0xff0000;
        }
    }
    CHECK_EQ(wrong, 0);
    CHECK(text > 0 && text < 40);  // the square has 64
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--screenshot") {
        screenshot(argv[2]);
        return finish("image");
    }
    dots();
    drawing();
    bad_text();
    png_files();
    converting();
    names();
    ascii_end();
    scripts();
    return finish("image");
}
