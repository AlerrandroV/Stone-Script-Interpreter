#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace stone {

// A sound in memory (SPEC 14.3). Samples go from -1 to 1 whatever `bits` is:
// `bits` says how fine they are, and the scale of to_samples and write_wav.
struct Sound {
    static constexpr std::size_t kMaxSamples = std::size_t{16} * 1024 * 1024;  // 64 MB of memory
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

// An electronic timbre. Times are in seconds; `sustain` is a level, 0 to 1.
struct Synth {
    Wave wave;
    double attack, decay, sustain, release;
    double detune = 0;  // cents between the middle and the outer voices
    int voices = 1;
    double sub = 0;     // level of a sine one octave below
    double cutoff = 0;  // Hz where a low-pass filter starts, closing with the decay; 0: none
    double fm = 0;      // how metallic the start is, fading with the decay
};
const Synth* builtin_synth(const std::string& name);  // null if there is none

// Notes by MIDI number: 60 is C4 and 69 is A4, 440 Hz.
constexpr int kLowestNote = 12, kHighestNote = 119;  // C0 to B8
bool note_number(const std::string& name, int& midi);  // "A4", "C#5", "Bb3"
double note_hz(double midi);
// Each step is a chord that lasts `seconds_each`, or a rest if empty. A step
// with only kHoldNote makes the one before it last longer.
constexpr int kHoldNote = -1;
Sound make_notes(const std::vector<std::vector<int>>& steps, double seconds_each, const Synth& synth);

// What audio.Load accepts, also for `mindstone build`: a relative path with no
// way out of the folder it is looked up in.
bool audio_path_ok(const std::string& path);
// The file at dir/path; empty if there is none, or if a link leads out of dir.
std::string audio_file_in(const std::string& dir, const std::string& path);

// Mixes what is playing. The script plays and stops sounds while the
// system's sound thread calls mix().
class Mixer {
public:
    static constexpr int kRate = 44100, kVoices = 32;
    struct Settings {
        float volume = 1, pan = 0, pitch = 1;
        bool loop = false;
    };

    // Every play is a voice of its own; `source` names them all. When 32 are
    // playing, the oldest one that is not in a loop gives its place.
    void play(int source, std::shared_ptr<const Sound> sound, Settings settings);
    void change(int source, Settings settings);
    void stop(int source);
    void stop_all();
    bool playing(int source) const;
    int voices() const;
    bool idle() const;  // nothing playing, not even fading out
    void set_volume(float volume);
    float volume() const;
    bool used() const;  // something has played, so the system's output is worth opening

    // Stereo, left and right alternate; `rate` is that of whoever plays it.
    void mix(std::int16_t* out, std::size_t frames, int rate = kRate);

private:
    struct Voice {
        int source;
        std::shared_ptr<const Sound> sound;
        Settings settings;
        double at = 0;               // frame of the sound
        float left = -1, right = 0;  // gains now; -1 before the first mix
        bool stopping = false;
    };
    mutable std::mutex mutex_;
    std::vector<Voice> voices_;  // oldest first
    // Ended sounds, freed by the script's thread: freeing may be slow.
    std::vector<std::shared_ptr<const Sound>> ended_;
    float volume_ = 1;
    bool used_ = false;

    int count() const;
    void release(std::vector<Voice>& from, std::size_t index);
};

// One of the sounds of audio.Mix: when it starts and, unless negative, how
// long it plays, in seconds.
struct MixPart {
    std::shared_ptr<const Sound> sound;
    Mixer::Settings settings;
    double start = 0, seconds = -1;
};
constexpr double kLongestMix = 180;  // seconds
// All of them as the mixer plays them, in 16 bits; mono if both sides are the same.
Sound mix_sounds(const std::vector<MixPart>& parts);

} // namespace stone
