// Sounds made of numbers and WAV files (SPEC 14.3).
#include "stone/audio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "stone/value.hpp"

#ifdef _MSC_VER
#pragma fp_contract(off)
#endif

namespace stone {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kRate = 44100;
constexpr double kLevel = 0.8;                 // of generated sounds
constexpr std::size_t kRamp = kRate / 500;     // 2 ms: a wave cut in the middle clicks

double unit(double v) {
    if (!(v == v)) return 0;  // NaN
    return std::min(1.0, std::max(-1.0, v));
}

// The value in the scale of `bits`, as a whole number for 8 and 16.
double scaled(double v, int bits) {
    v = unit(v);
    if (bits == 8) return std::min(255.0, std::floor(v * 128 + 128.5));
    if (bits == 16) return std::min(32767.0, std::floor(v * 32768 + 0.5));
    return v;
}

double unscaled(double v, int bits) {
    if (!(v == v)) return 0;
    if (bits == 8) return unit((v - 128) / 128);
    if (bits == 16) return unit(v / 32768);
    return unit(v);
}

std::size_t frame_at(double seconds) { return static_cast<std::size_t>(std::floor(seconds * kRate + 0.5)); }

std::uint32_t get_le(const std::string& b, std::size_t at, int bytes) {
    std::uint32_t v = 0;
    for (int i = bytes - 1; i >= 0; --i) v = v << 8 | static_cast<unsigned char>(b[at + static_cast<std::size_t>(i)]);
    return v;
}

void put_le(std::string& out, std::uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) out += static_cast<char>((v >> (8 * i)) & 255);
}

} // namespace

bool wave_named(const std::string& name, Wave& out) {
    static const char* const names[] = {"square", "triangle", "saw", "sine", "noise"};
    const std::string n = to_lower_ascii(name);
    for (int i = 0; i < 5; ++i) {
        if (n != names[i]) continue;
        out = static_cast<Wave>(i);
        return true;
    }
    return false;
}

double wave_at(Wave wave, double phase) {
    switch (wave) {
        case Wave::Square: return phase < 0.5 ? 1 : -1;
        case Wave::Triangle: return phase < 0.25 ? 4 * phase : phase < 0.75 ? 2 - 4 * phase : 4 * phase - 4;
        case Wave::Saw: return phase < 0.5 ? 2 * phase : 2 * phase - 2;
        default: return std::sin(2 * kPi * phase);
    }
}

Sound make_frequencies(Wave wave, const std::vector<double>& hz, double seconds_each) {
    Sound s;
    s.data.resize(frame_at(static_cast<double>(hz.size()) * seconds_each));
    double phase = 0;  // at the start of this frequency, so that the wave goes on
    std::uint32_t shift = 0x7FFF;  // the 15-bit register of old sound chips
    double steps = 0;
    for (std::size_t n = 0; n < hz.size(); ++n) {
        const std::size_t from = frame_at(static_cast<double>(n) * seconds_each);
        const std::size_t to = std::min(s.data.size(), frame_at(static_cast<double>(n + 1) * seconds_each));
        if (hz[n] <= 0) continue;
        const bool starts = n == 0 || hz[n - 1] <= 0, ends = n + 1 == hz.size() || hz[n + 1] <= 0;
        const double step = hz[n] / kRate;
        for (std::size_t i = from; i < to; ++i) {
            double v;
            if (wave == Wave::Noise) {
                for (steps += step * 16; steps >= 1; --steps) {
                    shift = shift >> 1 | ((shift ^ shift >> 1) & 1) << 14;
                }
                v = shift & 1 ? 1 : -1;
            } else {
                const double p = phase + static_cast<double>(i - from) * step;
                v = wave_at(wave, p - std::floor(p));
            }
            if (starts && i - from < kRamp) v *= static_cast<double>(i - from) / kRamp;
            if (ends && to - 1 - i < kRamp) v *= static_cast<double>(to - 1 - i) / kRamp;
            s.data[i] = static_cast<float>(v * kLevel);
        }
        phase += static_cast<double>(to > from ? to - from : 0) * step;
        phase -= std::floor(phase);
    }
    return s;
}

Sound from_samples(const std::vector<double>& samples, int rate, int bits) {
    Sound s;
    s.rate = rate;
    s.bits = bits;
    s.data.reserve(samples.size());
    for (double v : samples) s.data.push_back(static_cast<float>(unscaled(v, bits)));
    return s;
}

std::vector<double> to_samples(const Sound& sound) {
    std::vector<double> out;
    out.reserve(sound.data.size());
    for (float v : sound.data) out.push_back(scaled(static_cast<double>(v), sound.bits));
    return out;
}

Sound convert(const Sound& sound, int bits, int rate) {
    Sound s;
    s.rate = rate;
    s.bits = bits;
    s.channels = sound.channels;
    const std::size_t ch = static_cast<std::size_t>(sound.channels), have = sound.frames();
    if (have == 0) return s;
    const std::size_t frames =
        std::max<std::size_t>(1, static_cast<std::size_t>(std::floor(static_cast<double>(have) * rate / sound.rate + 0.5)));
    s.data.resize(frames * ch);
    for (std::size_t i = 0; i < frames; ++i) {
        const double at = static_cast<double>(i) * sound.rate / rate;
        const std::size_t a = std::min(have - 1, static_cast<std::size_t>(at)), b = std::min(have - 1, a + 1);
        const double t = std::min(1.0, at - static_cast<double>(a));
        for (std::size_t c = 0; c < ch; ++c) {
            const double x = static_cast<double>(sound.data[a * ch + c]), y = static_cast<double>(sound.data[b * ch + c]);
            s.data[i * ch + c] = static_cast<float>(unscaled(scaled(x + (y - x) * t, bits), bits));
        }
    }
    return s;
}

bool read_wav(const std::string& b, Sound& out, std::string& error) {
    if (b.size() < 12 || b.compare(0, 4, "RIFF") != 0 || b.compare(8, 4, "WAVE") != 0) {
        error = "it is not a WAV file";
        return false;
    }
    error = "the WAV file is damaged";
    std::uint32_t format = 0, channels = 0, rate = 0, bits = 0;
    for (std::size_t at = 12; b.size() - at >= 8;) {
        const std::size_t size = get_le(b, at + 4, 4), body = at + 8;
        if (size > b.size() - body) return false;
        if (b.compare(at, 4, "fmt ") == 0) {
            if (size < 16) return false;
            format = get_le(b, body, 2);
            channels = get_le(b, body + 2, 2);
            rate = get_le(b, body + 4, 4);
            bits = get_le(b, body + 14, 2);
            if (format == 0xFFFE && size >= 26) format = get_le(b, body + 24, 2);  // the "extensible" header
        } else if (b.compare(at, 4, "data") == 0) {
            if (format == 0) return false;
            const bool whole = format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
            if (!whole && !(format == 3 && bits == 32)) {
                error = "only WAV of 8, 16, 24 or 32 bits without compression is supported";
                return false;
            }
            if (channels != 1 && channels != 2) {
                error = "only mono and stereo WAV files are supported";
                return false;
            }
            if (rate < 1000 || rate > 192000) {
                error = "the WAV file has a sample rate out of 1000 to 192000";
                return false;
            }
            const std::size_t width = bits / 8;
            const std::size_t count = size / (width * channels) * channels;
            if (count == 0) {
                error = "the WAV file has no sound";
                return false;
            }
            if (count > Sound::kMaxSamples) {
                error = "the sound is longer than 64 MB";
                return false;
            }
            Sound s;
            s.rate = static_cast<int>(rate);
            s.channels = static_cast<int>(channels);
            s.bits = bits == 24 ? 32 : static_cast<int>(bits);
            s.data.resize(count);
            for (std::size_t i = 0; i < count; ++i) {
                const std::uint32_t raw = get_le(b, body + i * width, static_cast<int>(width));
                if (format == 3) {
                    float f;
                    std::memcpy(&f, &raw, 4);
                    s.data[i] = static_cast<float>(unit(static_cast<double>(f)));
                } else if (width == 1) {
                    s.data[i] = static_cast<float>((static_cast<double>(raw) - 128) / 128);
                } else {
                    // The top bit of the sample is worth -1.
                    const std::uint32_t top = 1u << (bits - 1);
                    const double v = static_cast<double>(raw & (top - 1)) - static_cast<double>(raw & top);
                    s.data[i] = static_cast<float>(v / static_cast<double>(top));
                }
            }
            out = std::move(s);
            error.clear();
            return true;
        }
        at = std::min(b.size(), body + size + (size & 1));
    }
    return false;
}

std::string write_wav(const Sound& s) {
    const std::uint32_t width = static_cast<std::uint32_t>(s.bits / 8), ch = static_cast<std::uint32_t>(s.channels);
    const std::uint32_t size = static_cast<std::uint32_t>(s.data.size()) * width;
    std::string out;
    out.reserve(size + 45);
    out += "RIFF";
    put_le(out, 36 + size + (size & 1), 4);
    out += "WAVEfmt ";
    put_le(out, 16, 4);
    put_le(out, s.bits == 32 ? 3 : 1, 2);
    put_le(out, ch, 2);
    put_le(out, static_cast<std::uint32_t>(s.rate), 4);
    put_le(out, static_cast<std::uint32_t>(s.rate) * ch * width, 4);
    put_le(out, ch * width, 2);
    put_le(out, static_cast<std::uint32_t>(s.bits), 2);
    out += "data";
    put_le(out, size, 4);
    for (float v : s.data) {
        std::uint32_t raw;
        if (s.bits == 32) {
            std::memcpy(&raw, &v, 4);
        } else {
            raw = static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled(static_cast<double>(v), s.bits)));
        }
        put_le(out, raw, static_cast<int>(width));
    }
    if (size & 1) out += '\0';
    return out;
}

} // namespace stone
