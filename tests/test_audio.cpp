// Sounds, the mixer and the `audio` library (SPEC 14.3).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "stone/audio.hpp"

using namespace stone;

namespace {

bool near(double a, double b, double e) { return std::fabs(a - b) <= e; }

int rising(const Sound& s, std::size_t from = 0) {
    int n = 0;
    for (std::size_t i = from + 1; i < s.data.size(); ++i) n += s.data[i - 1] < 0 && s.data[i] >= 0;
    return n;
}

float peak(const Sound& s, std::size_t from = 0, std::size_t to = Sound::kMaxSamples) {
    float top = 0;
    for (std::size_t i = from; i < std::min(to, s.data.size()); ++i) top = std::max(top, std::fabs(s.data[i]));
    return top;
}

void waves() {
    const Sound square = make_frequencies(Wave::Square, {441}, 0.1);
    CHECK_EQ(square.frames(), 4410u);
    CHECK_EQ(square.rate, 44100);
    CHECK_EQ(square.bits, 16);
    CHECK_EQ(square.channels, 1);
    CHECK(near(square.seconds(), 0.1, 1e-9));
    for (int period = 1; period < 43; ++period) {  // away from the ramps
        int up = 0;
        for (int i = 0; i < 100; ++i) up += square.data[static_cast<std::size_t>(period * 100 + i)] > 0;
        CHECK_EQ(up, 50);
    }
    CHECK(near(rising(make_frequencies(Wave::Sine, {440}, 1)), 440, 1));
    CHECK(near(rising(make_frequencies(Wave::Triangle, {440}, 1)), 440, 1));
    CHECK(near(rising(make_frequencies(Wave::Saw, {440}, 1)), 440, 1));

    const Sound rest = make_frequencies(Wave::Sine, {440, 0, 880}, 0.1);
    CHECK_EQ(rest.frames(), 13230u);
    CHECK_EQ(peak(rest, 4410, 8820), 0.0f);
    CHECK(peak(rest, 0, 4410) > 0.5f && peak(rest, 8820) > 0.5f);
    for (std::size_t i = 1; i < rest.data.size(); ++i) {
        if (std::fabs(rest.data[i] - rest.data[i - 1]) > 0.15f) {
            CHECK(!"the sine jumps");
            break;
        }
    }
    for (Wave w : {Wave::Square, Wave::Triangle, Wave::Saw, Wave::Sine, Wave::Noise}) {
        const Sound s = make_frequencies(w, {500, 700}, 0.05);
        CHECK(std::fabs(s.data.front()) < 0.02f && std::fabs(s.data.back()) < 0.02f);
        CHECK(peak(s) > 0.3f && peak(s) <= 1.0f);
    }
    // Shorter than its own ramps, and a third of a frame at a time.
    CHECK(peak(make_frequencies(Wave::Square, {500}, 0.001)) <= 1.0f);
    CHECK_EQ(make_frequencies(Wave::Square, std::vector<double>(3, 100.0), 1.0 / 44100 / 3).frames(), 1u);

    Wave w;
    CHECK(wave_named("NOISE", w) && w == Wave::Noise);
    CHECK(!wave_named("flute", w));
}

void samples() {
    const auto same = [](const std::vector<double>& v, int bits) { return to_samples(from_samples(v, 8000, bits)) == v; };
    CHECK(same({0, 1, 127, 128, 255}, 8));
    CHECK(same({-32768, -1, 0, 1, 32767}, 16));
    CHECK(same({-1, -0.5, 0, 0.25, 1}, 32));
    // Out of range is the nearest end, as in a real converter.
    CHECK(to_samples(from_samples({-5, 300, std::nan("")}, 8000, 8)) == (std::vector<double>{0, 255, 128}));

    const Sound s = make_frequencies(Wave::Sine, {440}, 0.1);
    const Sound eight = convert(s, 8, 44100);
    CHECK_EQ(eight.bits, 8);
    const Sound back = convert(eight, 16, 44100);
    CHECK_EQ(back.frames(), s.frames());
    for (std::size_t i = 0; i < s.data.size(); ++i) {
        if (!near(back.data[i], s.data[i], 1.0 / 128)) {
            CHECK(!"8 bits lost too much");
            break;
        }
    }
    const Sound half = convert(s, 16, 22050);
    CHECK_EQ(half.frames(), 2205u);
    CHECK_EQ(half.rate, 22050);
    CHECK(near(rising(half), rising(s), 1));
}

std::string le(std::uint32_t v, int bytes) {
    std::string s;
    for (int i = 0; i < bytes; ++i) s += static_cast<char>((v >> (8 * i)) & 255);
    return s;
}

std::string wav(int format, int channels, int rate, int bits, const std::string& data, std::uint32_t claimed) {
    return "RIFF" + le(static_cast<std::uint32_t>(36 + data.size()), 4) + "WAVEfmt " + le(16, 4) +
           le(static_cast<std::uint32_t>(format), 2) + le(static_cast<std::uint32_t>(channels), 2) +
           le(static_cast<std::uint32_t>(rate), 4) + le(static_cast<std::uint32_t>(rate * channels * bits / 8), 4) +
           le(static_cast<std::uint32_t>(channels * bits / 8), 2) + le(static_cast<std::uint32_t>(bits), 2) + "data" +
           le(claimed, 4) + data;
}

bool refused(const std::string& bytes) {
    Sound s;
    std::string error;
    return !read_wav(bytes, s, error) && !error.empty();
}

void wav_files() {
    std::string error;
    for (int bits : {8, 16, 32}) {
        for (int channels : {1, 2}) {
            Sound s = from_samples(bits == 8 ? std::vector<double>{0, 100, 200, 255} : bits == 16
                                       ? std::vector<double>{-32768, 7, 500, 32767} : std::vector<double>{-1, 0.125, 0.5, 1},
                                   22050, bits);
            s.channels = channels;
            Sound got;
            CHECK(read_wav(write_wav(s), got, error));
            CHECK(got.data == s.data);
            CHECK_EQ(got.bits, bits);
            CHECK_EQ(got.channels, channels);
            CHECK_EQ(got.rate, 22050);
        }
    }
    // An odd number of bytes is padded, and other chunks are skipped.
    const std::string odd = write_wav(from_samples({1, 2, 3}, 8000, 8));
    CHECK_EQ(odd.size() % 2, 0u);
    const std::string data = le(0x400000, 3) + le(0xC00000, 3);  // half up, half down
    const std::string deep = wav(1, 1, 8000, 24, data, 6);
    Sound s;
    CHECK(read_wav(deep.substr(0, 12) + "LIST" + le(3, 4) + "abc" + std::string(1, '\0') + deep.substr(12), s, error));
    CHECK(s.data == (std::vector<float>{0.5f, -0.5f}));
    CHECK_EQ(s.bits, 32);

    const std::string good = wav(1, 1, 8000, 16, std::string(40, 'x'), 40);
    CHECK(!refused(good));
    for (std::size_t n = 0; n <= 60; ++n) {
        if (!refused(good.substr(0, n))) CHECK_EQ(n, 999u);
    }
    CHECK(refused(wav(1, 1, 8000, 16, std::string(40, 'x'), 0xFFFFFFFFu)));
    CHECK(refused(wav(1, 0, 8000, 16, std::string(40, 'x'), 40)));
    CHECK(refused(wav(1, 6, 8000, 16, std::string(48, 'x'), 48)));
    CHECK(refused(wav(1, 1, 0, 16, std::string(40, 'x'), 40)));
    CHECK(refused(wav(85, 1, 8000, 16, std::string(40, 'x'), 40)));  // MP3
    CHECK(refused(wav(1, 1, 8000, 12, std::string(40, 'x'), 40)));
    CHECK(refused(wav(1, 1, 8000, 16, "", 0)));
    CHECK(read_wav(wav(3, 1, 8000, 32, le(0x7FC00000, 4) + le(0x7F000000, 4), 8), s, error));  // NaN and 1.7e38
    CHECK(s.data == (std::vector<float>{0.0f, 1.0f}));
}

} // namespace

int main() {
    waves();
    samples();
    wav_files();
    return finish("audio");
}
