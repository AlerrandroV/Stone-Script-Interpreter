// Sounds, the mixer and the `audio` library (SPEC 14.3).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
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

std::shared_ptr<const Sound> flat(float level, std::size_t frames, int rate = 44100) {
    Sound s;
    s.rate = rate;
    s.data.assign(frames, level);
    return std::make_shared<const Sound>(std::move(s));
}

std::vector<int> mixed(Mixer& m, std::size_t frames) {
    std::vector<std::int16_t> v(frames * 2, 99);
    m.mix(v.data(), frames);
    return std::vector<int>(v.begin(), v.end());
}

bool around(int value, int want) { return std::abs(value - want) <= 1; }

// How many frames are not silence.
int heard(Mixer& m, std::size_t frames) {
    const std::vector<int> v = mixed(m, frames);
    int n = 0;
    for (std::size_t i = 0; i < v.size(); i += 2) n += v[i] != 0;
    return n;
}

void mixer() {
    Mixer m;
    CHECK(!m.used());
    CHECK_EQ(heard(m, 1000), 0);
    m.play(1, flat(0.5f, 1000), {});
    CHECK(m.used() && m.playing(1) && !m.playing(2));
    std::vector<int> v = mixed(m, 1500);
    CHECK(around(v[0], 16383) && around(v[1], 16383) && around(v[1998], 16383) && around(v[1999], 16383));
    CHECK(v[2000] == 0 && v[2999] == 0);
    CHECK(!m.playing(1));

    Mixer::Settings left;
    left.volume = 0.5f;
    left.pan = -1;
    m.set_volume(0.5f);
    m.play(1, flat(0.8f, 1000), left);
    v = mixed(m, 1000);
    CHECK(around(v[500], 6553) && v[501] == 0);
    m.set_volume(1);

    Mixer::Settings fast;
    fast.pitch = 2;
    m.play(1, flat(0.5f, 1000), fast);
    CHECK(around(heard(m, 3000), 500));
    m.play(1, flat(0.5f, 1000, 22050), {});
    CHECK(around(heard(m, 3000), 2000));

    Mixer::Settings loop;
    loop.loop = true;
    m.play(1, flat(0.5f, 100), loop);
    CHECK_EQ(heard(m, 1050), 1050);
    m.play(2, flat(0.1f, 1, 192000), [] { Mixer::Settings s; s.loop = true; s.pitch = 10; return s; }());  // a single sample
    CHECK_EQ(heard(m, 1050), 1050);
    // A change of volume and a stop reach what is playing, in 2 ms and with no click.
    Mixer::Settings quiet = loop;
    quiet.volume = 0;
    m.stop(2);
    CHECK(!m.playing(2) && m.playing(1));
    m.change(1, quiet);
    v = mixed(m, 1000);
    for (std::size_t i = 2; i < v.size(); i += 2) {
        if (std::abs(v[i] - v[i - 2]) > 400) {
            CHECK(!"click");
            break;
        }
    }
    CHECK_EQ(v[400], 0);
    m.stop_all();
    CHECK(!m.playing(1));
    heard(m, 1000);
    CHECK_EQ(heard(m, 100), 0);

    for (int i = 0; i < 4; ++i) m.play(1, flat(0.9f, 100), {});
    v = mixed(m, 100);
    CHECK_EQ(v[50], 32767);
    for (int i = 0; i < 4; ++i) m.play(1, flat(-0.9f, 100), {});
    v = mixed(m, 100);
    CHECK_EQ(v[50], -32768);

    // At most 32: the oldest gives its place, but not the ones in a loop.
    std::weak_ptr<const Sound> first;
    {
        auto s = flat(0.01f, 100000);
        first = s;
        m.play(7, s, {});
    }
    for (int i = 0; i < 10000; ++i) m.play(8, flat(0.01f, 100), {});
    CHECK_EQ(m.voices(), 32);
    CHECK(!m.playing(7));
    heard(m, 1000);
    CHECK_EQ(m.voices(), 0);
    CHECK(first.expired());
    for (int i = 0; i < 40; ++i) m.play(100 + i, flat(0.01f, 100), loop);
    CHECK_EQ(m.voices(), 32);
    CHECK(m.playing(131) && !m.playing(132));
    m.play(9, flat(0.5f, 100), {});
    CHECK(!m.playing(9));
}

// The sound thread mixes while the script plays, changes and stops.
void two_threads() {
    Mixer m;
    std::atomic<bool> stop{false};
    std::thread sound([&] {
        std::vector<std::int16_t> out(512);
        while (!stop) m.mix(out.data(), 256);
    });
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    for (int i = 0; std::chrono::steady_clock::now() < end; ++i) {
        Mixer::Settings s;
        s.volume = static_cast<float>(i % 10) / 10;
        s.loop = i % 3 == 0;
        m.play(i % 5, flat(0.1f, 300), s);
        m.change(i % 5, s);
        m.set_volume(s.volume);
        if (i % 7 == 0) m.stop(i % 5);
        if (i % 101 == 0) m.stop_all();
        CHECK(m.voices() <= Mixer::kVoices);
    }
    stop = true;
    sound.join();
}

int note(const std::string& name) {
    int midi = -1;
    return note_number(name, midi) ? midi : -1;
}

void notes() {
    CHECK_EQ(note("A4"), 69);
    CHECK_EQ(note("C4"), 60);
    CHECK_EQ(note("c#5"), 73);
    CHECK_EQ(note("Bb3"), 58);
    CHECK_EQ(note("bb3"), 58);
    CHECK_EQ(note("C0"), 12);
    CHECK_EQ(note("B8"), 119);
    for (const char* bad : {"H4", "A", "A9", "Cb0", "B#8", "", "A4x", "4", "#4", "A##4", "A-1"}) CHECK_EQ(note(bad), -1);
    CHECK(near(note_hz(69), 440, 1e-9));
    CHECK(near(note_hz(60), 261.6256, 1e-4));

    CHECK(builtin_synth("flute") == nullptr);
    std::vector<Sound> all;
    for (const char* name : {"chip", "lead", "bass", "pluck", "pad", "bell"}) {
        const Synth* synth = builtin_synth(name);
        CHECK(synth != nullptr);
        if (!synth) return;
        const Sound s = make_notes({{69}}, 0.5, *synth);
        CHECK_EQ(s.frames(), 22050u);
        CHECK(std::fabs(s.data.front()) < 0.02f && std::fabs(s.data.back()) < 0.02f);
        if (!(peak(s) > 0.2f && peak(s) <= 1.0f)) CHECK_EQ(std::string(name), "between 0.2 and 1");
        // It rings: not a click followed by silence, and no jump to the end.
        CHECK(peak(s, 4000, 9000) > 0.02f);
        for (const Sound& other : all) CHECK(other.data != s.data);
        all.push_back(s);
        // The longest attack and release still fit in a short note.
        const Sound tune = make_notes({{60}, {64}, {67}}, 0.2, *synth);
        CHECK_EQ(tune.frames(), 26460u);
        for (std::size_t edge : {std::size_t{8820}, std::size_t{17640}}) {
            CHECK(std::fabs(tune.data[edge - 1]) < 0.02f && std::fabs(tune.data[edge]) < 0.02f);
        }
        CHECK(peak(tune, 9500, 17000) > 0.05f);
        const Sound chord = make_notes({{60, 62, 64, 65, 67, 69, 71, 72}, {}, {60}}, 0.1, *synth);
        CHECK(peak(chord) <= 1.0f && peak(chord) > 0.1f);
        CHECK_EQ(peak(chord, 4410, 8820), 0.0f);
        CHECK(make_notes({{119}}, 0.0001, *synth).frames() == 4u);
    }
    Synth pure{Wave::Sine, 0.005, 0, 1, 0.005};
    CHECK(near(rising(make_notes({{69}}, 1, pure)), 440, 1));
    Synth noise{Wave::Noise, 0.005, 0.1, 0.5, 0.005};
    CHECK(peak(make_notes({{69}}, 0.1, noise)) > 0.2f);
}

} // namespace

int main() {
    waves();
    samples();
    wav_files();
    mixer();
    two_threads();
    notes();
    return finish("audio");
}
