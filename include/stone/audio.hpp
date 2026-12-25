#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace stone {

// A sound in memory (SPEC 14.3). Samples go from -1 to 1 whatever `bits` is:
// `bits` says how fine they are, and the scale of to_samples and write_wav.
struct Sound {
    static constexpr std::size_t kMaxSamples = 16 * 1024 * 1024;  // 64 MB
    std::vector<float> data;  // left and right alternate when stereo
    int rate = 44100;
    int bits = 16;  // 8, 16 or 32
    int channels = 1;

    std::size_t frames() const { return data.size() / static_cast<std::size_t>(channels); }
    double seconds() const { return static_cast<double>(frames()) / rate; }
};

enum class Wave { Square, Triangle, Saw, Sine, Noise };
bool wave_named(const std::string& name, Wave& out);  // case does not matter
double wave_at(Wave wave, double phase);              // phase in cycles, 0 to 1; not for Noise

// Each number is a frequency in Hz that lasts `seconds_each`; 0 is a rest.
Sound make_frequencies(Wave wave, const std::vector<double>& hz, double seconds_each);

// The numbers are the wave itself: 0 to 255 (8 bits), -32768 to 32767 (16) or
// -1 to 1 (32). Out of range counts as the nearest end.
Sound from_samples(const std::vector<double>& samples, int rate, int bits);
std::vector<double> to_samples(const Sound& sound);
Sound convert(const Sound& sound, int bits, int rate);

// WAV files: whole numbers of 8, 16, 24 and 32 bits, and 32-bit floats.
bool read_wav(const std::string& bytes, Sound& out, std::string& error);
std::string write_wav(const Sound& sound);  // 32 bits as floats

} // namespace stone
