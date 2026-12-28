// Sounds, the mixer and the `audio` library (SPEC 14.3).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "stone/audio.hpp"
#include "stone/runtime.hpp"

using namespace stone;
namespace fs = std::filesystem;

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

    // At another rate the sound lasts the same: half a second is 24000 frames at 48000 Hz.
    m.play(1, flat(0.5f, 22050), {});
    std::vector<std::int16_t> other(2 * 30000);
    m.mix(other.data(), 30000, 48000);
    CHECK(around(std::count_if(other.begin(), other.end(), [](std::int16_t s) { return s != 0; }) / 2, 24000));
    CHECK(!m.playing(1));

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

// A game in its own folder, with a folder for its saves.
struct Game {
    fs::path root = make_temp_dir("mindstone-audio"), dir = root / "jogo", saves = root / "dados";
    std::unique_ptr<Runtime> rt;

    Game() { fs::create_directory(dir); }
    ~Game() { fs::remove_all(root); }

    // The first error of the run, or "".
    std::string run(const std::string& src, long frames = 1, bool storage = true) {
        std::ofstream(dir / "main.ss") << src;
        Runtime::Options o;
        if (storage) o.storage_dir = saves.string();
        o.storage_base = dir.string();
        rt = std::make_unique<Runtime>(o);
        rt->set_audio_output(Runtime::AudioOutput::On);
        Diagnostics d("main.ss");
        if (!rt->load_file((dir / "main.ss").string(), d)) return "syntax: " + d.items().front().message;
        for (long i = 0; i < frames; ++i) rt->step();
        return rt->errors().empty() ? "" : rt->errors().front();
    }
    std::string show(const std::string& expr) {
        const std::string error = run("var v = " + expr + "\n>`0,0,@v@");
        std::string text = error.empty() ? rt->screen().text() : "ERROR: " + error;
        while (!text.empty() && text.back() == '\n') text.pop_back();
        return text;
    }
    // The expression fails, naming the function and saying `why`.
    bool refuses(const std::string& expr, const std::string& why) {
        const std::string got = show(expr);
        if (got.rfind("ERROR: ", 0) == 0 && got.find(expr.substr(0, expr.find('('))) != std::string::npos &&
            got.find(why) != std::string::npos) {
            return true;
        }
        std::cerr << "  " << expr << " gave: " << got << '\n';
        return false;
    }
};

void library() {
    Game g;
    CHECK_EQ(g.show("audio.Tone(\"sine\", 440, 0.5).length"), "0.5");
    CHECK_EQ(g.show("audio.Tone(\"sine\", 440, 0.5).bits"), "16");
    CHECK_EQ(g.show("audio.Tone(\"sine\", 440, 0.5).rate"), "44100");
    CHECK_EQ(g.show("audio.Tone(\"sine\", 440, 0.5).channels"), "1");
    CHECK_EQ(g.show("audio.available"), "true");
    CHECK_EQ(g.show("audio.NoteHz(\"A4\")"), "440");
    CHECK_EQ(g.show("audio.Digits(\"007\", 100, 0.1).length"), "0.3");
    CHECK_EQ(g.show("audio.Notes([\"C4\", 0, [\"C4\", \"E4\", 67]], 0.2, \"lead\").length"), "0.6");
    CHECK_EQ(g.show("audio.FromSamples([0, 128, 255], 8000, 8).Samples()"), g.show("[0, 128, 255]"));
    CHECK_EQ(g.show("audio.FromSamples([0, 128, 255], 8000, 8).Convert(16).bits"), "16");
    CHECK_EQ(g.show("audio.FromSamples([0, 128, 255, 9], 8000, 8).Convert(16, 4000).Samples().Count()"), "2");
    const auto same = [&](const std::string& a, const std::string& b) {
        return g.run("var a = " + a + ".Samples()\nvar b = " + b + ".Samples()\nvar n = 0\nfor i = 0..a.Count() - 1\n"
                     "  ?a[i] ! b[i]\n    n++\n?a.Count() ! b.Count() | n > 0 | a.Count() = 0\n  >`0,0,differ") == "" &&
               g.rt->screen().text().find("differ") == std::string::npos;
    };
    CHECK(same("audio.Digits(314, 100, 0.01)", "audio.Frequencies([300, 100, 400], 0.01)"));
    CHECK(!same("audio.Digits(315, 100, 0.01)", "audio.Frequencies([300, 100, 400], 0.01)"));
    CHECK(same("audio.Note(69, 0.02)", "audio.Note(\"a4\", 0.02, \"CHIP\")"));
    CHECK(same("audio.Tone(\"square\", 440, 0.02)", "audio.Frequencies([440], 0.02)"));
    CHECK_EQ(g.run("audio.AddSynth(\"Meu\", \"saw\", 0.01, 0.1, 0.5, 0.1)\naudio.Note(\"C4\", 1, \"meu\").Play()"), "");
    CHECK_EQ(g.rt->mixer().voices(), 1);

    // From Lua: methods with ':', properties and lists.
    CHECK_EQ(g.run("lua.Run(\"som = stone.audio.Tone('sine', 440, 1) som.volume = 0.5 som.loop = true som:Play()\")\n"
                   ">`0,0,@lua.Eval(\"som.playing\")@ @lua.Eval(\"som.volume\")@ @lua.Eval(\"som.loop\")@"), "");
    CHECK(g.rt->screen().text().find("true 0.5 true") != std::string::npos);
    CHECK_EQ(g.show("lua.Eval(\"stone.audio.Notes({'C4', 0, {'C4', 'E4'}}, 0.5).length\")"), "1.5");
    CHECK_EQ(g.show("lua.Eval(\"stone.audio.FromSamples({1, 2, 3}, 8000, 8):Samples()\")"), g.show("[1, 2, 3]"));
    CHECK_EQ(g.show("lua.Eval(\"select(2, pcall(stone.audio.Frequencies, {}, 1)):match('empty')\")"), "empty");

    // Properties reach what is playing.
    CHECK_EQ(g.run("var s = audio.Tone(\"saw\", 200, 1)\ns.volume = 0.5\ns.pan = -1\ns.pitch = 2\ns.loop = true\n"
                   "?loc.begin\n  s.Play()\naudio.volume = 0.25\n>`0,0,@s.playing@ @s.volume@ @s.pan@ @s.pitch@ @s.loop@ @audio.volume@"),
             "");
    CHECK(g.rt->screen().text().find("true 0.5 -1 2 true 0.25") != std::string::npos);
    const std::vector<int> v = mixed(g.rt->mixer(), 100000);
    CHECK(v[199998] != 0 || v[199990] != 0);  // still there after its 1 s
    CHECK(std::all_of(v.begin(), v.end(), [&](const int& x) { return (&x - v.data()) % 2 == 0 || x == 0; }));
    CHECK_EQ(g.run("var s = audio.Tone(\"saw\", 200, 1)\ns.Play()\ns.Stop()\n>`0,0,@s.playing@"), "");
    CHECK(g.rt->screen().text().find("false") != std::string::npos);
    CHECK_EQ(g.run("audio.Tone(\"saw\", 200, 1).Play()\naudio.Stop()"), "");
    CHECK_EQ(g.rt->mixer().voices(), 0);

    CHECK(g.refuses("audio.Tone(\"flute\", 440, 1)", "flute"));
    CHECK(g.refuses("audio.Tone(\"sine\", -1, 1)", "22050"));
    CHECK(g.refuses("audio.Tone(\"sine\", 30000, 1)", "22050"));
    CHECK(g.refuses("audio.Tone(\"sine\", 440, 61)", "60"));
    CHECK(g.refuses("audio.Tone(\"sine\", 440, 0)", "60"));
    CHECK(g.refuses("audio.Tone(\"sine\", \"a\", 1)", "number"));
    CHECK(g.refuses("audio.Frequencies([], 1)", "empty"));
    CHECK(g.refuses("audio.Frequencies(440, 1)", "array"));
    CHECK(g.refuses("audio.Frequencies([1, \"b\"], 1)", "numbers"));
    CHECK(g.refuses("audio.Frequencies([440, 440], 31)", "60"));
    CHECK(g.refuses("audio.Digits(\"3x\", 100, 1)", "digits"));
    CHECK(g.refuses("audio.Digits(-5, 100, 1)", "digits"));
    CHECK(g.refuses("audio.Digits(\"\", 100, 1)", "digits"));
    CHECK(g.refuses("audio.Digits(9, 3000, 1)", "22050"));
    CHECK(g.refuses("audio.FromSamples([1], 8000, 12)", "8, 16 or 32"));
    CHECK(g.refuses("audio.FromSamples([1], 10, 8)", "1000"));
    CHECK(g.refuses("audio.FromSamples([], 8000, 8)", "empty"));
    CHECK(g.refuses("audio.Note(\"H4\", 1)", "H4"));
    CHECK(g.refuses("audio.Note(200, 1)", "200"));
    CHECK(g.refuses("audio.Note(\"C4\", 1, \"flute\")", "flute"));
    CHECK(g.refuses("audio.Notes([[]], 1)", "8"));
    // "-" holds the note, chord or rest before it.
    CHECK_EQ(g.show("audio.Notes([\"C4\", \"-\", 0, \"-\", [\"C4\", \"E4\"], \"-\"], 0.01).Samples()"),
             g.show("audio.Notes([\"C4\", 0, [\"C4\", \"E4\"]], 0.02).Samples()"));
    CHECK_EQ(g.show("audio.Notes([\"C4\", \"-\", \"-\"], 0.01).length"), "0.03");
    CHECK(g.refuses("audio.Notes([\"-\", \"C4\"], 1)", "before"));
    CHECK(g.refuses("audio.Notes([[\"C4\", \"-\"]], 1)", "note"));
    CHECK(g.refuses("audio.Notes([[60, 61, 62, 63, 64, 65, 66, 67, 68]], 1)", "8"));
    CHECK(g.refuses("audio.AddSynth(\"chip\", \"saw\", 0, 0, 1, 0)", "chip"));
    CHECK(g.refuses("audio.AddSynth(\"a\", \"saw\", -1, 0, 1, 0)", "0 to 60"));
    CHECK(g.refuses("audio.AddSynth(\"a\", \"saw\", 0, 0, 2, 0)", "0 to 1"));
    for (const char* bad : {"volume = 2", "volume = -1", "pan = 2", "pitch = 0", "pitch = 11"}) {
        const std::string error = g.run(std::string("var s = audio.Tone(\"saw\", 200, 1)\ns.") + bad);
        CHECK(error.find(std::string(bad).substr(0, std::string(bad).find(' '))) != std::string::npos);
    }
    CHECK(g.run("audio.volume = 3").find("audio.volume") != std::string::npos);
    CHECK_EQ(g.run("?audio.Tone(\"saw\", 200, 1).lenght = 1\n  >x") == "", false);

    // Without an output the game runs the same: sounds still end.
    CHECK_EQ(g.run(""), "");
    g.rt->set_audio_output(Runtime::AudioOutput::None);
    g.rt->mixer().play(1, flat(0.5f, 4410), {});
    for (int i = 0; i < 2; ++i) g.rt->step();
    CHECK(g.rt->mixer().playing(1));
    for (int i = 0; i < 3; ++i) g.rt->step();
    CHECK(!g.rt->mixer().playing(1));
}

void files() {
    Game g;
    const auto put = [](const fs::path& p, const std::string& bytes) {
        fs::create_directories(p.parent_path());
        std::ofstream(p, std::ios::binary) << bytes;
    };
    const std::string tone = write_wav(from_samples({1, 2, 3, 4}, 8000, 8));
    put(g.dir / "sons" / "a.wav", tone);
    put(g.dir / "lib" / "b.wav", tone);
    put(g.dir / "lib" / "m.ss", "func Len()\n  return audio.Load(\"b.wav\").Samples()\n");
    put(g.dir / "texto.wav", "isto não é um wav");
    put(g.root / "fora.wav", tone);
    CHECK_EQ(g.show("audio.Load(\"sons/a.wav\").Samples()"), g.show("[1, 2, 3, 4]"));
    CHECK_EQ(g.run("var m = import lib/m\nvar v = m.Len()\n>`0,0,@v@"), "");
    CHECK(g.rt->screen().text().find("4") != std::string::npos);
    for (const std::string bad : {"../fora.wav", "sons/../../fora.wav", "sons\\..\\..\\fora.wav"}) {
        CHECK(g.refuses("audio.Load(\"" + bad + "\")", "inside"));
    }
    CHECK(g.refuses("audio.Load(\"" + (g.root / "fora.wav").generic_string() + "\")", "inside"));
    CHECK(g.refuses("audio.Load(\"C:fora.wav\")", "inside"));
    CHECK(g.refuses("audio.Load(\"falta.wav\")", "falta.wav"));
    CHECK(g.refuses("audio.Load(\"sons\")", "sons"));
    CHECK(g.refuses("audio.Load(\"\")", "inside"));
    CHECK(g.refuses("audio.Load(\"texto.wav\")", "WAV"));
    std::error_code ec;
    fs::create_symlink(g.root / "fora.wav", g.dir / "link.wav", ec);
    if (!ec) CHECK(g.refuses("audio.Load(\"link.wav\")", "link.wav"));

    CHECK_EQ(g.run("audio.FromSamples([5, 6], 8000, 8).Save(\"x.wav\")\nvar v = audio.Load(\"x.wav\").Samples()\n>`0,0,@v@"), "");
    const std::string first = g.rt->screen().text();
    CHECK_EQ(first, g.show("[5, 6]") + "\n");
    // Saving again replaces the sound that Load gives.
    CHECK_EQ(g.run("audio.FromSamples([7, 8], 8000, 8).Save(\"x.wav\")\nvar v = audio.Load(\"x.wav\").Samples()\n>`0,0,@v@"), "");
    CHECK(g.rt->screen().text() != first);
    CHECK(fs::is_regular_file(g.saves / "audio" / "x.wav"));
    CHECK(!fs::exists(g.dir / "x.wav"));
    const std::string s = "audio.Tone(\"saw\", 200, 0.1).Save(\"";
    for (const std::string bad : {"a/b.wav", "..", "", "a\\b.wav", ".x.wav", "C:x.wav", "script.ss", "a"}) {
        const std::string error = g.run(s + bad + "\")");
        if (error.find("Save") == std::string::npos) CHECK_EQ(bad, "refused, but got: " + error);
    }
    int saved = 0;
    for (const auto& e : fs::recursive_directory_iterator(g.root)) saved += e.path().filename() == "b.wav" || e.path().extension() == ".tmp";
    CHECK_EQ(saved, 1);
    CHECK(g.run(s + "x.wav\")", 1, false).find("Save") != std::string::npos);  // nowhere to save
}

// Loose scripts share a storage folder, but not their sounds.
void save_folders() {
    Game g;
    const auto run_in = [&](const std::string& folder, const std::string& src) -> std::string {
        fs::create_directories(g.root / folder);
        std::ofstream(g.root / folder / "main.ss") << src;
        Runtime::Options o;
        o.storage_dir = g.saves.string();
        Runtime rt(o);
        Diagnostics d("main.ss");
        if (!rt.load_file((g.root / folder / "main.ss").string(), d)) return "syntax";
        rt.step();
        return rt.errors().empty() ? "" : rt.errors().front();
    };
    const std::string save = "audio.Tone(\"saw\", 200, 0.1).Save(\"x.wav\")", load = "audio.Load(\"x.wav\")";
    CHECK_EQ(run_in("\u00e9", save), "");
    CHECK_EQ(run_in("\u00e9", load), "");
    CHECK(run_in("\u00e3", load).find("not found") != std::string::npos);
    std::string deep = "a";
    for (int i = 0; i < 12; ++i) deep += "/pasta-de-nome-comprido-" + std::to_string(i);
#ifndef _WIN32  // where the whole path has its own limit
    CHECK_EQ(run_in(deep, save), "");
    CHECK_EQ(run_in(deep, load), "");
#endif
}

// audio.Mix: what the mixer would play, as one sound.
void mixing() {
    const auto part = [](std::shared_ptr<const Sound> s, double start, double seconds = -1, Mixer::Settings how = {}) {
        return MixPart{std::move(s), how, start, seconds};
    };
    const auto at = [](const Sound& s, double seconds, int side = 0) {
        return static_cast<double>(s.data.at(static_cast<std::size_t>(seconds * s.rate) * static_cast<std::size_t>(s.channels) + static_cast<std::size_t>(side)));
    };
    const Sound tone = make_frequencies(Wave::Sine, {440}, 0.5);
    const Sound alone = mix_sounds({part(std::make_shared<Sound>(tone), 0)});
    CHECK_EQ(alone.channels, 1);
    CHECK_EQ(alone.rate, 44100);
    CHECK_EQ(alone.bits, 16);
    CHECK(alone.frames() >= tone.frames() && alone.frames() < tone.frames() + 200);
    double worst = 0;
    for (std::size_t i = 0; i < tone.frames(); ++i) worst = std::max(worst, static_cast<double>(std::fabs(alone.data[i] - tone.data[i])));
    CHECK(worst < 0.0002);

    // In any order; a length cuts it, and one that is too long does not.
    const auto low = flat(0.25f, 44100), high = flat(0.5f, 44100);
    const Sound two = mix_sounds({part(high, 1.5, 0.25), part(low, 0.5, 9)});
    CHECK_EQ(two.channels, 1);
    CHECK_EQ(at(two, 0.4), 0);
    CHECK(std::fabs(at(two, 1.0) - 0.25) < 0.001);
    CHECK(std::fabs(at(two, 1.6) - 0.5) < 0.001);
    CHECK(two.seconds() > 1.74 && two.seconds() < 1.77);
    CHECK(std::fabs(at(mix_sounds({part(high, 0), part(low, 0.5)}), 0.7) - 0.75) < 0.001);

    // Volume, side and speed are the sound's; a loop lasts as long as asked.
    Mixer::Settings how;
    how.volume = 0.5f;
    how.pan = -1;
    how.loop = true;
    const Sound left = mix_sounds({part(high, 0, 3, how)});
    CHECK_EQ(left.channels, 2);
    CHECK(std::fabs(at(left, 2.5, 0) - 0.25) < 0.001);
    CHECK_EQ(at(left, 2.5, 1), 0);
    CHECK(left.seconds() > 2.99 && left.seconds() < 3.02);

    Game g;
    const std::string s = "var s = audio.Tone(\"saw\", 200, 0.5)\n";
    CHECK_EQ(g.run(s + "var v = math.RoundToInt(audio.Mix([[s, 0], [s, 1, 0.25]]).length * 100)\n>`0,0,@v@"), "");
    CHECK(g.rt->screen().text().find("125") != std::string::npos);
    CHECK_EQ(g.run("var s = audio.Tone(\"saw\", 200, 0.5)\nvar m = lua.Eval(\"stone.audio.Mix({{stone.s, 0}}).length\")\n"), "");
    for (const std::string bad : {"[]", "[s]", "[[s]]", "[[s, 0, 1, 2]]", "[[1, 0]]", "[[audio, 0]]", "[[s, -1]]", "[[s, 0, -1]]", "[[s, 200]]", "[[s, 0], [s, 179.9]]", "[[s, \"a\"]]"}) {
        const std::string error = g.run(s + "audio.Mix(" + bad + ")");
        if (error.find("audio.Mix") == std::string::npos) CHECK_EQ(bad, "refused, but got: " + error);
    }
    CHECK(g.run(s + "s.loop = true\naudio.Mix([[s, 0]])").find("loop") != std::string::npos);
    CHECK_EQ(g.run(s + "s.loop = true\naudio.Mix([[s, 0, 2]])"), "");
}

// The sounds that a game saved, and taking one out of it.
void saved_sounds() {
    Game g;
    const std::string make = "audio.FromSamples([5, 6], 8000, 8).Save(\"";
    CHECK_EQ(g.show("audio.Files()"), g.show("[]"));
    CHECK_EQ(g.run(make + "b.wav\")\n" + make + "S\u00e3o Jo\u00e3o.WAV\")\n" + make + "a.wav\")"), "");
    std::ofstream(g.saves / "audio" / "outro.txt") << "x";
    fs::create_directories(g.saves / "audio" / "pasta.wav");
    CHECK_EQ(g.show("audio.Files()"), g.show("[\"S\u00e3o Jo\u00e3o.WAV\", \"a.wav\", \"b.wav\"]"));
    CHECK_EQ(g.show("audio.Rename(\"a.wav\", \"b.wav\")"), "false");  // never over another
    CHECK_EQ(g.show("audio.Rename(\"falta.wav\", \"c.wav\")"), "false");
    CHECK_EQ(g.show("audio.Rename(\"a.wav\", \"a.wav\")"), "false");
    CHECK_EQ(g.show("audio.Rename(\"a.wav\", \"c.wav\")"), "true");
    CHECK_EQ(g.show("audio.Load(\"c.wav\").Samples()"), g.show("[5, 6]"));
    // A script holding the sound does not keep its old name alive.
    CHECK_EQ(g.run("var x = audio.Load(\"c.wav\")\naudio.Rename(\"c.wav\", \"d.wav\")\naudio.FromSamples([9], 8000, 8).Save(\"c.wav\")\n"
                   "var v = audio.Load(\"c.wav\").Samples()\n>`0,0,@v@"), "");
    CHECK_EQ(g.rt->screen().text(), g.show("[9]") + "\n");
    CHECK_EQ(g.show("audio.Delete(\"d.wav\")"), "true");
    CHECK_EQ(g.show("audio.Delete(\"d.wav\")"), "false");
    CHECK_EQ(g.show("audio.Delete(\"pasta.wav\")"), "false");
    CHECK_EQ(g.show("audio.Files()"), g.show("[\"S\u00e3o Jo\u00e3o.WAV\", \"b.wav\", \"c.wav\"]"));
    for (const std::string call : {"audio.Delete(\"../b.wav\")", "audio.Rename(\"b.wav\", \"x/y.wav\")", "audio.Rename(\"../b.wav\", \"y.wav\")", "audio.Rename(\"b.wav\", \"y.ss\")"}) {
        CHECK(g.refuses(call, "plain name"));
    }
    CHECK_EQ(g.run("var n = audio.Files().Count()\n?audio.Delete(\"b.wav\")\n  n = 9\n>`0,0,@n@", 1, false), "");  // no folder
    CHECK_EQ(g.rt->screen().text(), "0\n");

    // The host opens its own screen to choose where the file goes.
    const std::string give = "var ok = audio.FromSamples([5, 6], 8000, 8).Export(\"m\u00fasica.wav\")\n>`0,0,@ok@";
    std::string name, bytes;
    CHECK_EQ(g.run(give), "");
    CHECK_EQ(g.rt->screen().text(), "false\n");
    CHECK(!g.rt->take_export(name, bytes));
    g.rt->set_export(true);
    g.rt->step();
    CHECK_EQ(g.rt->screen().text(), "false\n");  // a var keeps its first value
    Runtime::Options o;
    Runtime rt(o);
    rt.set_export(true);
    Diagnostics d("x");
    CHECK(rt.load_text("x.ss", give, d));
    rt.step();
    CHECK_EQ(rt.screen().text(), "true\n");
    CHECK(rt.take_export(name, bytes));
    CHECK_EQ(name, "m\u00fasica.wav");
    CHECK(bytes == write_wav(from_samples({5, 6}, 8000, 8)));
    CHECK(!rt.take_export(name, bytes));
    CHECK(g.run("audio.Tone(\"saw\", 200, 0.1).Export(\"a/b.wav\")").find("sound.Export expects a plain name") != std::string::npos);
}

void too_long() {
    std::string wav = write_wav(from_samples({1, 2}, 8000, 8));
    const std::uint32_t size = static_cast<std::uint32_t>(Sound::kMaxSamples) + 1;
    wav.resize(44 + size, '\x40');
    for (int i = 0; i < 4; ++i) {
        wav[40 + i] = static_cast<char>(size >> (8 * i));
        wav[4 + i] = static_cast<char>((size + 36) >> (8 * i));
    }
    Sound s;
    std::string error;
    CHECK(!read_wav(wav, s, error));
    CHECK(error.find("16 million samples") != std::string::npos);  // 16 MB of file: not "64 MB"
}

} // namespace

int main() {
    waves();
    samples();
    wav_files();
    mixer();
    two_threads();
    notes();
    library();
    files();
    save_folders();
    mixing();
    saved_sounds();
    too_long();
    return finish("audio");
}
