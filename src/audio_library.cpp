// The `audio` global: sounds for StoneScript and Lua (SPEC 14.3).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>

#include "stone/audio.hpp"
#include "stone/interpreter.hpp"
#include "stone/natives.hpp"
#include "stone/runtime.hpp"

namespace fs = std::filesystem;

namespace stone {

namespace {

using Args = std::vector<Value>;
constexpr double kMaxSeconds = 60, kMaxHz = 22050;

struct Library {
    std::shared_ptr<Mixer> mixer;
    int next_source = 1;
    std::map<std::string, Synth> synths;                       // lower-case names
    std::map<std::string, std::weak_ptr<const Sound>> loaded;  // by path, while a script holds them
    std::string save_dir;                                      // empty: nowhere to save (see save_folder)
};

[[noreturn]] void refuse(Interpreter& in, SourceLoc loc, const char* name, const std::string& why) {
    in.fail(loc, std::string(name) + why);
}

double number_in(Interpreter& in, const Value& v, double low, double high, const char* name, SourceLoc loc) {
    const double d = arg_number(in, v, name, loc);
    if (!(d >= low && d <= high)) {
        refuse(in, loc, name, " expects a number from " + format_float(low) + " to " + format_float(high) + ", got " + format_float(d));
    }
    return d;
}

double hertz(Interpreter& in, double hz, const char* name, SourceLoc loc) {
    if (!(hz >= 0 && hz <= kMaxHz)) refuse(in, loc, name, " expects frequencies from 0 to 22050 Hz, got " + format_float(hz));
    return hz;
}

// The time of each of `count` parts of a sound.
double seconds(Interpreter& in, const Value& v, std::size_t count, const char* name, SourceLoc loc) {
    const double s = arg_number(in, v, name, loc);
    if (!(s > 0 && s * static_cast<double>(count) <= kMaxSeconds)) {
        refuse(in, loc, name, " makes sounds of up to 60 seconds, got " + format_float(s * static_cast<double>(count)));
    }
    return s;
}

int bits_of(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    const double b = arg_number(in, v, name, loc);
    if (b != 8 && b != 16 && b != 32) refuse(in, loc, name, " expects 8, 16 or 32 bits, got " + format_float(b));
    return static_cast<int>(b);
}

int rate_of(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    return static_cast<int>(number_in(in, v, 1000, 192000, name, loc));
}

Wave wave_of(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    const std::string wave = arg_text(in, v);
    Wave w = Wave::Square;
    if (!wave_named(wave, w)) refuse(in, loc, name, " does not know the wave '" + wave + "' (square, triangle, saw, sine or noise)");
    return w;
}

int note_of(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    const Value p = in.primitive_of(v);
    int midi = 0;
    if (p.is_number()) {
        const double d = p.as_double();
        if (d >= kLowestNote && d <= kHighestNote && d == std::floor(d)) return static_cast<int>(d);
    } else if (note_number(in.to_text(p), midi)) {
        return midi;
    }
    refuse(in, loc, name, " expects notes from C0 to B8 (\"A4\", \"C#5\") or 12 to 119, got '" + in.to_text(p) + "'");
}

std::vector<double> numbers(Interpreter& in, const Value& v, const char* name, SourceLoc loc) {
    std::vector<double> out;
    for (const Value& item : arg_array(in, v, name, loc).items) {
        const Value p = in.primitive_of(item);
        if (!p.is_number()) refuse(in, loc, name, " expects an array of numbers, got one with " + in.type_of(item));
        out.push_back(p.as_double());
    }
    if (out.empty()) refuse(in, loc, name, ": the array is empty");
    return out;
}

// Loose scripts share one storage folder, so each folder of scripts has its
// own sounds there; a project or a packaged game has a storage folder of its own.
std::string save_folder(const Interpreter& in) {
    const auto& o = in.options();
    if (o.storage_dir.empty()) return "";
    std::string dir = (fs::path(o.storage_dir) / "audio").string();
    if (o.files || !o.storage_base.empty()) return dir;
    std::string sub;
    for (char c : in.main_dir()) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
        sub += ok ? c : '_';
    }
    return (fs::path(dir) / ("_" + sub)).string();
}

// -------------------------------------------------------------- one sound

struct SoundObject : Object {
    std::shared_ptr<Library> lib;
    std::shared_ptr<const Sound> sound;
    Mixer::Settings settings;
    int source;

    SoundObject(std::shared_ptr<Library> l, Sound s)
        : lib(std::move(l)), sound(std::make_shared<const Sound>(std::move(s))), source(lib->next_source++) {}
    SoundObject(std::shared_ptr<Library> l, std::shared_ptr<const Sound> s)
        : lib(std::move(l)), sound(std::move(s)), source(lib->next_source++) {}

    std::string to_text(Interpreter&) override { return "sound"; }

    bool get_member(Interpreter&, const std::string& name, Value& out, SourceLoc) override {
        const std::string n = to_lower_ascii(name);
        if (n == "playing") out = Value::boolean(lib->mixer->playing(source));
        else if (n == "volume") out = Value::number(shown(settings.volume));
        else if (n == "pan") out = Value::number(shown(settings.pan));
        else if (n == "pitch") out = Value::number(shown(settings.pitch));
        else if (n == "loop") out = Value::boolean(settings.loop);
        else if (n == "length") out = Value::number(sound->seconds());
        else if (n == "rate") out = Value::integer(sound->rate);
        else if (n == "bits") out = Value::integer(sound->bits);
        else if (n == "channels") out = Value::integer(sound->channels);
        else if (n == "play" || n == "stop" || n == "samples" || n == "convert" || n == "save") {
            // As a value: button.SetPressed(sound.Play).
            auto self = std::static_pointer_cast<SoundObject>(shared_from_this());
            out = Value::object(std::make_shared<NativeFunction>("sound." + name, [self, name](Interpreter& in, Args& a, SourceLoc loc) {
                // Lua's sound:Play() passes the sound itself.
                if (!a.empty() && a[0].is_object() && a[0].as_object() == self) a.erase(a.begin());
                Value v;
                self->call_method(in, name, a, v, loc);
                return v;
            }));
        } else {
            return false;
        }
        return true;
    }

    bool set_member(Interpreter& in, const std::string& name, const Value& v, SourceLoc loc) override {
        const std::string n = to_lower_ascii(name);
        if (n == "volume") settings.volume = static_cast<float>(number_in(in, v, 0, 1, "sound.volume", loc));
        else if (n == "pan") settings.pan = static_cast<float>(number_in(in, v, -1, 1, "sound.pan", loc));
        else if (n == "pitch") settings.pitch = static_cast<float>(number_in(in, v, 0.1, 10, "sound.pitch", loc));
        else if (n == "loop") settings.loop = in.truthy(v);
        else return false;
        lib->mixer->change(source, settings);
        return true;
    }

    bool call_method(Interpreter& in, const std::string& name, Args& a, Value& out, SourceLoc loc) override {
        const std::string n = to_lower_ascii(name);
        out = Value::null();
        if (n == "play") {
            check_arity(in, a, 0, 0, "sound.Play", loc);
            lib->mixer->play(source, sound, settings);
        } else if (n == "stop") {
            check_arity(in, a, 0, 0, "sound.Stop", loc);
            lib->mixer->stop(source);
        } else if (n == "samples") {
            check_arity(in, a, 0, 0, "sound.Samples", loc);
            auto array = std::make_shared<ArrayObject>();
            array->items.reserve(sound->data.size());
            for (double v : to_samples(*sound)) {
                array->items.push_back(sound->bits == 32 ? Value::number(v) : Value::integer(static_cast<std::int32_t>(v)));
            }
            out = Value::object(array);
        } else if (n == "convert") {
            check_arity(in, a, 1, 2, "sound.Convert", loc);
            const int bits = bits_of(in, a[0], "sound.Convert", loc);
            const int rate = a.size() == 2 ? rate_of(in, a[1], "sound.Convert", loc) : sound->rate;
            if (static_cast<double>(sound->data.size()) * rate / sound->rate > static_cast<double>(Sound::kMaxSamples)) {
                refuse(in, loc, "sound.Convert", ": the sound would be longer than 64 MB");
            }
            out = Value::object(std::make_shared<SoundObject>(lib, convert(*sound, bits, rate)));
        } else if (n == "save") {
            check_arity(in, a, 1, 1, "sound.Save", loc);
            save(in, arg_text(in, a[0]), loc);
        } else {
            return false;
        }
        return true;
    }

private:
    // 0.1 kept as a float is 0.10000000149: shown as it was written.
    static double shown(float v) { return std::round(static_cast<double>(v) * 1e6) / 1e6; }

    // Only a plain name, in the game's own folder: a game writes nowhere else.
    void save(Interpreter& in, const std::string& name, SourceLoc loc) const {
        bool good = name.size() > 4 && name.size() <= 100 && name[0] != '.' && to_lower_ascii(name.substr(name.size() - 4)) == ".wav";
        for (char c : name) good = good && c != '/' && c != '\\' && c != ':' && static_cast<unsigned char>(c) >= 32;
        if (!good) refuse(in, loc, "sound.Save", " expects a plain name ending in .wav, got '" + name + "'");
        if (lib->save_dir.empty()) lib->save_dir = save_folder(in);
        if (lib->save_dir.empty()) refuse(in, loc, "sound.Save", ": this game has no folder for its data");
        std::error_code ec;
        const fs::path dir = fs::path(lib->save_dir), path = dir / fs::path(name), aside = dir / fs::path(name + ".tmp");
        fs::create_directories(dir, ec);
        const std::string bytes = write_wav(*sound);
        std::FILE* f = std::fopen(aside.string().c_str(), "wb");
        bool ok = f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
        if (f && std::fclose(f) != 0) ok = false;
        if (ok) fs::rename(aside, path, ec);
        if (!ok || ec) {
            fs::remove(aside, ec);
            refuse(in, loc, "sound.Save", ": could not write '" + name + "'");
        }
        lib->loaded.erase(path.string());
    }
};

Value sound_value(const std::shared_ptr<Library>& lib, Sound s) {
    return Value::object(std::make_shared<SoundObject>(lib, std::move(s)));
}

// ----------------------------------------------------------------- files

// Relative, with no way out of the folder it is looked up in.
bool stays_inside(const std::string& path) {
    if (path.empty() || path[0] == '/' || path.find_first_of("\\:") != std::string::npos) return false;
    for (std::size_t at = 0; at <= path.size();) {
        const std::size_t end = std::min(path.size(), path.find('/', at));
        if (path.compare(at, end - at, "..") == 0) return false;
        at = end + 1;
    }
    return true;
}

// The file at dir/path; empty if there is none, or if a link leads out of dir.
fs::path file_in(const std::string& dir, const std::string& path) {
    std::error_code ec;
    const fs::path base = fs::weakly_canonical(dir.empty() ? fs::path(".") : fs::path(dir), ec);
    if (ec) return {};
    const fs::path file = fs::canonical(base / fs::path(path), ec);
    if (ec || !fs::is_regular_file(file, ec)) return {};
    const auto [a, b] = std::mismatch(base.begin(), base.end(), file.begin(), file.end());
    return a == base.end() || (a->empty() && std::next(a) == base.end()) ? file : fs::path();
}

Value load(const std::shared_ptr<Library>& lib, Interpreter& in, const std::string& path, SourceLoc loc) {
    constexpr const char* name = "audio.Load";
    if (!stays_inside(path)) refuse(in, loc, name, " expects the path of a file inside the project, got '" + path + "'");
    std::string key, bytes;
    const std::string* packed = nullptr;
    const auto files = in.options().files;
    if (files) {
        for (const std::string& dir : in.search_dirs()) {
            const auto it = files->find((dir + path).substr(std::string(Interpreter::kBundlePrefix).size()));
            if (it == files->end()) continue;
            key = dir + path;
            packed = &it->second;
            break;
        }
    }
    fs::path file;
    if (!packed) {
        std::vector<std::string> dirs;
        if (!files) dirs = in.search_dirs();
        for (std::size_t i = 0; i < dirs.size() && file.empty(); ++i) file = file_in(dirs[i], path);
        if (file.empty() && !lib->save_dir.empty()) file = file_in(lib->save_dir, path);
        if (file.empty()) refuse(in, loc, name, ": '" + path + "' not found");
        key = file.string();
    }
    auto& known = lib->loaded[key];
    if (auto sound = known.lock()) return Value::object(std::make_shared<SoundObject>(lib, sound));
    if (!packed) {
        std::error_code ec;
        const auto size = fs::file_size(file, ec);
        if (ec || size > 4 * Sound::kMaxSamples + 4096) refuse(in, loc, name, ": '" + path + "' is longer than 64 MB");
        bytes.resize(static_cast<std::size_t>(size));
        std::FILE* f = std::fopen(key.c_str(), "rb");
        const std::size_t got = f ? std::fread(&bytes[0], 1, bytes.size(), f) : 0;
        if (f) std::fclose(f);
        bytes.resize(got);
    }
    Sound s;
    std::string error;
    if (!read_wav(packed ? *packed : bytes, s, error)) refuse(in, loc, name, ": '" + path + "': " + error);
    auto object = std::make_shared<SoundObject>(lib, std::move(s));
    known = object->sound;
    return Value::object(object);
}

} // namespace

void register_audio(Runtime& rt, const std::shared_ptr<Mixer>& mixer) {
    auto lib = std::make_shared<Library>();
    lib->mixer = mixer;
    auto m = std::make_shared<HostObject>("audio");
    using Make = Sound (*)(Interpreter&, Library&, Args&, SourceLoc);
    // Functions that make a sound: "audio.Name", with the arguments they take.
    const auto maker = [&](const char* name, std::size_t least, std::size_t most, Make make) {
        m->method(name + 6, [lib, name, least, most, make](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, least, most, name, loc);
            return sound_value(lib, make(in, *lib, a, loc));
        });
    };
    static const auto synth_of = [](Interpreter& in, Library& lib, const Args& a, const char* name, SourceLoc loc) {
        const std::string synth = a.size() > 2 ? arg_text(in, a[2]) : "chip";
        if (const Synth* s = builtin_synth(synth)) return *s;
        const auto it = lib.synths.find(to_lower_ascii(synth));
        if (it == lib.synths.end()) {
            refuse(in, loc, name, " does not know the timbre '" + synth + "' (chip, lead, bass, pluck, pad, bell or one from audio.AddSynth)");
        }
        return it->second;
    };

    maker("audio.Tone", 3, 3, [](Interpreter& in, Library&, Args& a, SourceLoc loc) {
        constexpr const char* name = "audio.Tone";
        const Wave w = wave_of(in, a[0], name, loc);
        const double hz = hertz(in, arg_number(in, a[1], name, loc), name, loc);
        return make_frequencies(w, {hz}, seconds(in, a[2], 1, name, loc));
    });
    maker("audio.Frequencies", 2, 3, [](Interpreter& in, Library&, Args& a, SourceLoc loc) {
        constexpr const char* name = "audio.Frequencies";
        const std::vector<double> hz = numbers(in, a[0], name, loc);
        for (double v : hz) hertz(in, v, name, loc);
        const Wave w = a.size() > 2 ? wave_of(in, a[2], name, loc) : Wave::Square;
        return make_frequencies(w, hz, seconds(in, a[1], hz.size(), name, loc));
    });
    maker("audio.Digits", 3, 4, [](Interpreter& in, Library&, Args& a, SourceLoc loc) {
        constexpr const char* name = "audio.Digits";
        const std::string digits = arg_text(in, a[0]);
        const double base = arg_number(in, a[1], name, loc);
        std::vector<double> hz;
        for (char c : digits) {
            if (c < '0' || c > '9') break;
            hz.push_back(hertz(in, (c - '0') * base, name, loc));
        }
        if (hz.empty() || hz.size() != digits.size()) refuse(in, loc, name, " expects only digits, got '" + digits + "'");
        const Wave w = a.size() > 3 ? wave_of(in, a[3], name, loc) : Wave::Square;
        return make_frequencies(w, hz, seconds(in, a[2], hz.size(), name, loc));
    });
    maker("audio.FromSamples", 3, 3, [](Interpreter& in, Library&, Args& a, SourceLoc loc) {
        constexpr const char* name = "audio.FromSamples";
        const int rate = rate_of(in, a[1], name, loc), bits = bits_of(in, a[2], name, loc);
        const std::vector<double> v = numbers(in, a[0], name, loc);
        if (v.size() > Sound::kMaxSamples) refuse(in, loc, name, ": the sound is longer than 64 MB");
        return from_samples(v, rate, bits);
    });
    maker("audio.Note", 2, 3, [](Interpreter& in, Library& lib, Args& a, SourceLoc loc) {
        constexpr const char* name = "audio.Note";
        const int midi = note_of(in, a[0], name, loc);
        return make_notes({{midi}}, seconds(in, a[1], 1, name, loc), synth_of(in, lib, a, name, loc));
    });
    maker("audio.Notes", 2, 3, [](Interpreter& in, Library& lib, Args& a, SourceLoc loc) {
        constexpr const char* name = "audio.Notes";
        std::vector<std::vector<int>> steps;
        for (const Value& item : arg_array(in, a[0], name, loc).items) {
            steps.emplace_back();
            const Value p = in.primitive_of(item);
            if (p.is_number() && p.as_double() == 0) continue;
            if (!p.is_object()) {
                steps.back().push_back(note_of(in, p, name, loc));
                continue;
            }
            const auto& chord = arg_array(in, item, name, loc).items;
            if (chord.empty() || chord.size() > 8) refuse(in, loc, name, " expects chords of 1 to 8 notes, got " + std::to_string(chord.size()));
            for (const Value& n : chord) steps.back().push_back(note_of(in, n, name, loc));
        }
        if (steps.empty()) refuse(in, loc, name, ": the array is empty");
        return make_notes(steps, seconds(in, a[1], steps.size(), name, loc), synth_of(in, lib, a, name, loc));
    });

    m->method("NoteHz", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "audio.NoteHz", loc);
        return Value::number(note_hz(note_of(in, a[0], "audio.NoteHz", loc)));
    });
    m->method("AddSynth", [lib](Interpreter& in, Args& a, SourceLoc loc) {
        constexpr const char* name = "audio.AddSynth";
        check_arity(in, a, 6, 6, name, loc);
        const std::string synth = to_lower_ascii(arg_text(in, a[0]));
        if (synth.empty() || builtin_synth(synth)) refuse(in, loc, name, " needs a name of its own, got '" + synth + "'");
        Synth s{wave_of(in, a[1], name, loc), number_in(in, a[2], 0, 60, name, loc), number_in(in, a[3], 0, 60, name, loc),
                number_in(in, a[4], 0, 1, name, loc), number_in(in, a[5], 0, 60, name, loc)};
        lib->synths[synth] = s;
        return Value::null();
    });
    m->method("Load", [lib](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "audio.Load", loc);
        if (lib->save_dir.empty()) lib->save_dir = save_folder(in);
        return load(lib, in, arg_text(in, a[0]), loc);
    });
    m->method("Stop", [lib](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 0, 0, "audio.Stop", loc);
        lib->mixer->stop_all();
        return Value::null();
    });
    m->getter("available", [&rt] { return Value::boolean(rt.audio_output() != Runtime::AudioOutput::None); });
    m->getter("volume", [lib] { return Value::number(std::round(static_cast<double>(lib->mixer->volume()) * 1e6) / 1e6); });
    m->setter("volume", [lib](Interpreter& in, const Value& v, SourceLoc loc) {
        lib->mixer->set_volume(static_cast<float>(number_in(in, v, 0, 1, "audio.volume", loc)));
    });
    rt.interpreter().set_global("audio", Value::object(m));
}

} // namespace stone
