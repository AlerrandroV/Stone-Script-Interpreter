// Electronic notes: oscillators shaped by an envelope (SPEC 14.3).
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "stone/audio.hpp"
#include "stone/value.hpp"

namespace stone {

namespace {

constexpr double kTau = 6.28318530717958647692;
constexpr int kRate = 44100;
constexpr double kLevel = 0.8;
constexpr double kFmRatio = 3.5;       // not a whole number: that is what sounds like metal
constexpr double kClosedCutoff = 400;  // Hz

struct NamedSynth {
    const char* name;
    Synth synth;
};

const NamedSynth kSynths[] = {
    {"chip", {Wave::Square, 0.002, 0.05, 0.6, 0.05, 0, 1, 0, 0, 0}},
    {"lead", {Wave::Saw, 0.01, 0.1, 0.7, 0.1, 6, 2, 0, 0, 0}},
    {"bass", {Wave::Square, 0.005, 0.15, 0.6, 0.08, 0, 1, 0.5, 0, 0}},
    {"pluck", {Wave::Saw, 0.002, 0.25, 0, 0.05, 0, 1, 0, 8000, 0}},
    {"pad", {Wave::Triangle, 0.3, 0.2, 0.8, 0.5, 8, 3, 0, 0, 0}},
    {"bell", {Wave::Sine, 0.002, 1.2, 0, 0.1, 0, 1, 0, 0, 3}},
};

std::size_t frame_at(double seconds) { return static_cast<std::size_t>(std::floor(seconds * kRate + 0.5)); }
double turn(double cycles) { return cycles - std::floor(cycles); }

// The note's shape in frames, squeezed to fit in its time.
struct Envelope {
    double attack, decay, hold, release, sustain;

    Envelope(const Synth& s, double frames) : sustain(s.sustain) {
        release = std::min(s.release * kRate, frames / 2);
        hold = frames - release;
        const double both = (s.attack + s.decay) * kRate, k = both > hold ? hold / both : 1;
        attack = s.attack * kRate * k;
        decay = s.decay * kRate * k;
    }
    // How much of the decay is still to come: 1 at the start, then 0.
    double fall(double i) const {
        if (i <= attack) return 1;
        const double left = decay > 0 ? 1 - (i - attack) / decay : 0;
        return left > 0 ? left * left : 0;
    }
    double body(double i) const { return i < attack ? i / attack : sustain + (1 - sustain) * fall(i); }
    double at(double i, double last) const {
        const double v = i < hold ? body(i) : body(hold);
        // Both ends touch zero, whatever the times say.
        return v * std::min(1.0, i / 32) * std::min(1.0, (last - i) / std::max(32.0, release));
    }
};

void add_note(float* out, std::size_t frames, double hz, double level, const Synth& s) {
    const Envelope env(s, static_cast<double>(frames));
    const double step = hz / kRate;
    std::uint32_t shift = 0x7FFF;
    double steps = 0, low = 0;
    double ratio[3] = {1, 1, 1};
    const int voices = std::min(3, std::max(1, s.voices));
    for (int v = 0; voices > 1 && v < voices; ++v) {
        ratio[v] = std::pow(2, s.detune * (2.0 * v / (voices - 1) - 1) / 1200);
    }
    for (std::size_t n = 0; n < frames; ++n) {
        const double i = static_cast<double>(n), cycles = i * step;
        double x = 0;
        if (s.wave == Wave::Noise) {
            for (steps += step * 16; steps >= 1; --steps) shift = shift >> 1 | ((shift ^ shift >> 1) & 1) << 14;
            x = shift & 1 ? 1 : -1;
        } else if (s.fm > 0) {
            x = std::sin(kTau * turn(cycles) + s.fm * env.fall(i) * std::sin(kTau * turn(cycles * kFmRatio)));
        } else {
            for (int v = 0; v < voices; ++v) x += wave_at(s.wave, turn(cycles * ratio[v]));
            x /= voices;
        }
        if (s.sub > 0) x = (x + s.sub * std::sin(kTau * turn(cycles / 2))) / (1 + s.sub);
        if (s.cutoff > 0) {
            const double cut = kClosedCutoff + (s.cutoff - kClosedCutoff) * env.fall(i);
            low += (x - low) * (1 - std::exp(-kTau * cut / kRate));
            x = low;
        }
        out[n] += static_cast<float>(x * level * env.at(i, static_cast<double>(frames - 1)));
    }
}

} // namespace

const Synth* builtin_synth(const std::string& name) {
    const std::string n = to_lower_ascii(name);
    for (const NamedSynth& s : kSynths) {
        if (n == s.name) return &s.synth;
    }
    return nullptr;
}

bool note_number(const std::string& name, int& midi) {
    static const int steps[] = {9, 11, 0, 2, 4, 5, 7};  // A to G, above C
    const std::string n = to_lower_ascii(name);
    if (n.size() < 2 || n.size() > 3 || n[0] < 'a' || n[0] > 'g') return false;
    int value = steps[n[0] - 'a'];
    if (n.size() == 3) {
        if (n[1] != '#' && n[1] != 'b') return false;
        value += n[1] == '#' ? 1 : -1;
    }
    const char octave = n.back();
    if (octave < '0' || octave > '8') return false;
    value += 12 * (octave - '0' + 1);
    if (value < kLowestNote || value > kHighestNote) return false;
    midi = value;
    return true;
}

double note_hz(double midi) { return 440 * std::pow(2, (midi - 69) / 12); }

Sound make_notes(const std::vector<std::vector<int>>& steps, double seconds_each, const Synth& synth) {
    Sound s;
    s.data.resize(frame_at(static_cast<double>(steps.size()) * seconds_each));
    for (std::size_t n = 0; n < steps.size(); ++n) {
        const std::size_t from = frame_at(static_cast<double>(n) * seconds_each);
        std::size_t next = n + 1;
        while (next < steps.size() && steps[next] == std::vector<int>{kHoldNote}) ++next;
        const std::size_t to = std::min(s.data.size(), frame_at(static_cast<double>(next) * seconds_each));
        for (int midi : steps[n]) {
            if (midi == kHoldNote) continue;
            if (to > from) add_note(&s.data[from], to - from, note_hz(midi), kLevel / static_cast<double>(steps[n].size()), synth);
        }
    }
    return s;
}

} // namespace stone
