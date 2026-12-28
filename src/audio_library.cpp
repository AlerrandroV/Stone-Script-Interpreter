// The `audio` global: sounds for StoneScript and Lua (SPEC 14.3).
//
// `audio` and each sound are a table of plain functions, and messages are
// printf formats: with a std::function and joined strings for each one, this
// file alone made the Android app 250 KB bigger.
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <memory>

#include "stone/audio.hpp"
#include "stone/interpreter.hpp"
#include "stone/natives.hpp"
#include "stone/runtime.hpp"

namespace fs = std::filesystem;

namespace stone {

bool audio_path_ok(const std::string& path) {
    if (path.empty() || path[0] == '/' || path.find_first_of("\\:") != std::string::npos) return false;
    for (std::size_t at = 0; at <= path.size();) {
        const std::size_t end = std::min(path.size(), path.find('/', at));
        if (path.compare(at, end - at, "..") == 0) return false;
        at = end + 1;
    }
    return true;
}

std::string audio_file_in(const std::string& dir, const std::string& path) {
    std::error_code ec;
    const std::string base = fs::weakly_canonical(dir.empty() ? "." : dir, ec).string();
    if (ec) return "";
    const std::string file = fs::canonical(base + "/" + path, ec).string();
    if (ec || !fs::is_regular_file(file, ec)) return "";
    // Inside the folder: not where a link in it leads.
    const auto slash = [](char c) { return c == '/' || c == static_cast<char>(fs::path::preferred_separator); };
    const std::size_t n = base.size();
    const bool inside = file.size() > n && file.compare(0, n, base) == 0 && (slash(file[n]) || (n > 0 && slash(base[n - 1])));
    return inside ? file : "";
}

namespace {

using Args = std::vector<Value>;

const char* const kTooLong = " over 16 million samples (about 3 minutes of stereo at 44100 Hz)";

struct NamedSynth {
    std::string name;  // lower case
    Synth synth;
};

struct LoadedSound {
    std::string file;
    std::weak_ptr<const Sound> sound;  // while a script holds it
};

struct Library {
    Runtime* rt = nullptr;  // owns the interpreter, and so this
    std::shared_ptr<Mixer> mixer;
    int next_source = 1;
    std::vector<NamedSynth> synths;
    std::vector<LoadedSound> loaded;
};

struct TableObject;

// One call from a script.
struct Call {
    Interpreter& in;
    const std::shared_ptr<Library>& lib;
    TableObject& self;
    Args& a;
    SourceLoc loc;
    const char* name;  // "audio.Tone"

    [[noreturn]] void fail(const char* format, ...) const {
        char text[512];
        va_list args;
        va_start(args, format);
        std::vsnprintf(text, sizeof(text), format, args);
        va_end(args);
        in.fail(loc, std::string(name) + text);
    }
    double number(const Value& v) const { return arg_number(in, v, name, loc); }
    double number(const Value& v, double low, double high) const {
        const double d = number(v);
        if (!(d >= low && d <= high)) fail(" expects a number from %g to %g, got %g", low, high, d);
        return d;
    }
    double hertz(double hz) const {
        if (!(hz >= 0 && hz <= 22050)) fail(" expects frequencies from 0 to 22050 Hz, got %g", hz);
        return hz;
    }
    // The time of each of `count` parts of a sound.
    double seconds(const Value& v, std::size_t count) const {
        const double s = number(v), all = s * static_cast<double>(count);
        if (!(s > 0 && all <= 60)) fail(" makes sounds of up to 60 seconds, got %g", all);
        return s;
    }
    int bits(const Value& v) const {
        const double b = number(v);
        if (b != 8 && b != 16 && b != 32) fail(" expects 8, 16 or 32 bits, got %g", b);
        return static_cast<int>(b);
    }
    int rate(const Value& v) const { return static_cast<int>(number(v, 1000, 192000)); }
    Wave wave(std::size_t i) const {
        Wave w = Wave::Square;
        if (i >= a.size()) return w;
        const std::string text = arg_text(in, a[i]);
        if (!wave_named(text, w)) fail(" does not know the wave '%s' (square, triangle, saw, sine or noise)", text.c_str());
        return w;
    }
    int note(const Value& v) const {
        const Value p = in.primitive_of(v);
        const std::string text = in.to_text(p);
        int midi = 0;
        if (p.is_number()) {
            const double d = p.as_double();
            if (d >= kLowestNote && d <= kHighestNote && d == std::floor(d)) return static_cast<int>(d);
        } else if (note_number(text, midi)) {
            return midi;
        }
        fail(" expects notes from C0 to B8 (\"A4\", \"C#5\") or 12 to 119, got '%s'", text.c_str());
    }
    const std::vector<Value>& items(const Value& v) const {
        const auto& all = arg_array(in, v, name, loc).items;
        if (all.empty()) fail(": the array is empty");
        return all;
    }
    std::vector<double> numbers(const Value& v) const {
        std::vector<double> out;
        for (const Value& item : items(v)) {
            const Value p = in.primitive_of(item);
            if (!p.is_number()) fail(" expects an array of numbers, got one with %s", in.type_of(item).c_str());
            out.push_back(p.as_double());
        }
        return out;
    }
    const Synth& synth(std::size_t i) const {
        const std::string text = i < a.size() ? to_lower_ascii(arg_text(in, a[i])) : "chip";
        if (const Synth* s = builtin_synth(text)) return *s;
        for (const NamedSynth& s : lib->synths) {
            if (s.name == text) return s.synth;
        }
        fail(" does not know the timbre '%s' (chip, lead, bass, pluck, pad, bell or one from audio.AddSynth)", text.c_str());
    }
    Value sound(Sound s) const;
    Value sound(std::shared_ptr<const Sound> s) const;
};

struct Method {
    const char* name;  // with what comes before the dot
    std::size_t least, most;
    Value (*run)(const Call&);
};

// An object whose methods are in a table. Names in any case, like the other
// host objects.
struct TableObject : Object {
    std::shared_ptr<Library> lib;
    const Method* methods;  // ends in a null name

    TableObject(std::shared_ptr<Library> l, const Method* m) : lib(std::move(l)), methods(m) {}

    const Method* find(const std::string& name) const {
        const std::string low = to_lower_ascii(name);
        for (const Method* m = methods; m->name; ++m) {
            if (to_lower_ascii(short_name(*m)) == low) return m;
        }
        return nullptr;
    }
    static const char* short_name(const Method& m) { return m.name + 6; }  // "audio." or "sound."

    bool get_member(Interpreter&, const std::string& name, Value& out, SourceLoc) override {
        if (property(to_lower_ascii(name), out)) return true;
        const Method* m = find(name);
        if (!m) return false;
        auto self = std::static_pointer_cast<TableObject>(shared_from_this());
        out = Value::object(std::make_shared<NativeFunction>(m->name, [self, m](Interpreter& in, Args& a, SourceLoc loc) {
            // Lua's sound:Play() passes the sound itself.
            if (!a.empty() && a[0].is_object() && a[0].as_object() == self) a.erase(a.begin());
            return self->run(*m, in, a, loc);
        }));
        return true;
    }
    bool set_member(Interpreter& in, const std::string& name, const Value& v, SourceLoc loc) override {
        Args none;
        const std::string low = to_lower_ascii(name), full = std::string(methods->name, 6) + low;
        return assign(Call{in, lib, *this, none, loc, full.c_str()}, low, v);
    }
    bool call_method(Interpreter& in, const std::string& name, Args& a, Value& out, SourceLoc loc) override {
        const Method* m = find(name);
        if (m) out = run(*m, in, a, loc);
        return m != nullptr;
    }
    std::string to_text(Interpreter&) override { return std::string(methods->name, 5); }

    // Names in lower case.
    virtual bool property(const std::string& name, Value& out) = 0;
    virtual bool assign(const Call& c, const std::string& name, const Value& v) = 0;

private:
    Value run(const Method& m, Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, m.least, m.most, m.name, loc);
        return m.run(Call{in, lib, *this, a, loc, m.name});
    }
};

// 0.1 kept as a float is 0.10000000149: shown as it was written.
Value shown(float v) { return Value::number(std::round(static_cast<double>(v) * 1e6) / 1e6); }

// ----------------------------------------------------------------- files

// Loose scripts share one storage folder, so each folder of scripts has its
// own sounds there; a project or a packaged game has a storage folder of its own.
std::string save_folder(const Interpreter& in) {
    const auto& o = in.options();
    if (o.storage_dir.empty()) return "";
    std::string dir = o.storage_dir + "/audio";
    if (o.files || !o.storage_base.empty()) return dir;
    // The folder's whole path as a number (FNV-1a): it may be long or have accents.
    std::uint64_t h = 14695981039346656037u;
    for (char c : in.main_dir()) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211u;
    char name[24];
    std::snprintf(name, sizeof(name), "/_%016llx", static_cast<unsigned long long>(h));
    return dir + name;
}

Value load(const Call& c) {
    const std::string path = arg_text(c.in, c.a[0]);
    if (!audio_path_ok(path)) c.fail(" expects the path of a file inside the project, got '%s'", path.c_str());
    std::string file, bytes;
    const std::string* data = nullptr;
    const auto files = c.in.options().files;
    for (const std::string& dir : c.in.search_dirs()) {
        file = files ? dir + path : audio_file_in(dir, path);
        if (files) {
            const auto it = files->find(file.substr(std::string(Interpreter::kBundlePrefix).size()));
            if (it != files->end()) data = &it->second;
            else file.clear();
        }
        if (!file.empty()) break;
    }
    if (file.empty()) {
        const std::string saved = save_folder(c.in);
        if (!saved.empty()) file = audio_file_in(saved, path);
    }
    if (file.empty()) c.fail(": '%s' not found", path.c_str());

    auto& loaded = c.lib->loaded;
    for (std::size_t i = loaded.size(); i-- > 0;) {
        if (auto sound = loaded[i].sound.lock()) {
            if (loaded[i].file == file) return c.sound(std::move(sound));
        } else {
            loaded.erase(loaded.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }
    if (!data) {
        std::error_code ec;
        const auto size = fs::file_size(file, ec);
        if (ec || size > 4 * Sound::kMaxSamples + 4096) c.fail(": '%s' has%s", path.c_str(), kTooLong);
        bytes.resize(static_cast<std::size_t>(size));
        std::FILE* f = std::fopen(file.c_str(), "rb");
        const std::size_t got = f ? std::fread(&bytes[0], 1, bytes.size(), f) : 0;
        if (f) std::fclose(f);
        bytes.resize(got);
        data = &bytes;
    }
    Sound s;
    std::string error;
    if (!read_wav(*data, s, error)) c.fail(": '%s': %s", path.c_str(), error.c_str());
    auto sound = std::make_shared<const Sound>(std::move(s));
    loaded.push_back({file, sound});
    return c.sound(std::move(sound));
}

// Only a plain name, in the game's own folder: a game writes nowhere else.
std::string plain_name(const Call& c, std::size_t i) {
    const std::string name = arg_text(c.in, c.a[i]);
    bool good = name.size() > 4 && name.size() <= 100 && name[0] != '.' && to_lower_ascii(name.substr(name.size() - 4)) == ".wav";
    for (char ch : name) good = good && ch != '/' && ch != '\\' && ch != ':' && static_cast<unsigned char>(ch) >= 32;
    if (!good) c.fail(" expects a plain name ending in .wav, got '%s'", name.c_str());
    return name;
}

void forget(const Call& c, const std::string& file) {
    for (LoadedSound& l : c.lib->loaded) {
        if (l.file == file) l.sound.reset();
    }
}

void save(const Call& c, const Sound& sound) {
    const std::string name = plain_name(c, 0);
    const std::string dir = save_folder(c.in), path = dir + "/" + name, aside = path + ".tmp";
    if (dir.empty()) c.fail(": this game has no folder for its data");
    std::error_code ec;
    fs::create_directories(dir, ec);
    const std::string bytes = write_wav(sound);
    std::FILE* f = std::fopen(aside.c_str(), "wb");
    bool ok = f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f && std::fclose(f) != 0) ok = false;
    if (ok) fs::rename(aside, path, ec);
    if (!ok || ec) {
        fs::remove(aside, ec);
        c.fail(": could not write '%s'", name.c_str());
    }
    forget(c, audio_file_in(dir, name));
}

// The file of a saved sound; "" if there is none.
std::string saved_file(const Call& c, const std::string& name) {
    const std::string dir = save_folder(c.in);
    return dir.empty() ? "" : audio_file_in(dir, name);
}

Value saved_names(const Call& c) {
    std::vector<std::string> names;
    const std::string dir = save_folder(c.in);
    std::error_code ec;
    if (!dir.empty()) {
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = it->path().filename().string();
            std::error_code no_file;
            if (name.size() > 4 && name[0] != '.' && to_lower_ascii(name.substr(name.size() - 4)) == ".wav" && it->is_regular_file(no_file)) {
                names.push_back(name);
            }
        }
    }
    std::sort(names.begin(), names.end());
    auto array = std::make_shared<ArrayObject>();
    for (std::string& name : names) array->items.push_back(Value::string(std::move(name)));
    return Value::object(array);
}

Value rename_saved(const Call& c) {
    const std::string from = plain_name(c, 0), to = plain_name(c, 1), file = saved_file(c, from);
    if (file.empty() || from == to) return Value::boolean(false);
    std::error_code ec;
    const std::string target = save_folder(c.in) + "/" + to;
    // Where capitals do not matter, "a.wav" may become "A.wav".
    if (fs::exists(fs::symlink_status(target, ec)) && !fs::equivalent(file, target, ec)) return Value::boolean(false);
    fs::rename(file, target, ec);
    if (!ec) forget(c, file);
    return Value::boolean(!ec);
}

Value delete_saved(const Call& c) {
    const std::string file = saved_file(c, plain_name(c, 0));
    std::error_code ec;
    if (file.empty() || !fs::remove(file, ec) || ec) return Value::boolean(false);
    forget(c, file);
    return Value::boolean(true);
}

// -------------------------------------------------------------- one sound

struct SoundObject : TableObject {
    std::shared_ptr<const Sound> sound;
    Mixer::Settings settings;
    int source;

    SoundObject(const std::shared_ptr<Library>& l, std::shared_ptr<const Sound> s);

    bool property(const std::string& n, Value& out) override {
        if (n == "playing") out = Value::boolean(lib->mixer->playing(source));
        else if (n == "volume") out = shown(settings.volume);
        else if (n == "pan") out = shown(settings.pan);
        else if (n == "pitch") out = shown(settings.pitch);
        else if (n == "loop") out = Value::boolean(settings.loop);
        else if (n == "length") out = Value::number(sound->seconds());
        else if (n == "rate") out = Value::integer(sound->rate);
        else if (n == "bits") out = Value::integer(sound->bits);
        else if (n == "channels") out = Value::integer(sound->channels);
        else return false;
        return true;
    }
    bool assign(const Call& c, const std::string& n, const Value& v) override {
        if (n == "volume") settings.volume = static_cast<float>(c.number(v, 0, 1));
        else if (n == "pan") settings.pan = static_cast<float>(c.number(v, -1, 1));
        else if (n == "pitch") settings.pitch = static_cast<float>(c.number(v, 0.1, 10));
        else if (n == "loop") settings.loop = c.in.truthy(v);
        else return false;
        lib->mixer->change(source, settings);
        return true;
    }
};

SoundObject& self(const Call& c) { return static_cast<SoundObject&>(c.self); }

const Method kSoundMethods[] = {
    {"sound.Play", 0, 0, [](const Call& c) {
        c.lib->mixer->play(self(c).source, self(c).sound, self(c).settings);
        return Value::null();
    }},
    {"sound.Stop", 0, 0, [](const Call& c) {
        c.lib->mixer->stop(self(c).source);
        return Value::null();
    }},
    {"sound.Samples", 0, 0, [](const Call& c) {
        const Sound& s = *self(c).sound;
        auto array = std::make_shared<ArrayObject>();
        array->items.reserve(s.data.size());
        for (double v : to_samples(s)) {
            array->items.push_back(s.bits == 32 ? Value::number(v) : Value::integer(static_cast<std::int32_t>(v)));
        }
        return Value::object(array);
    }},
    {"sound.Convert", 1, 2, [](const Call& c) {
        const Sound& s = *self(c).sound;
        const int bits = c.bits(c.a[0]), rate = c.a.size() == 2 ? c.rate(c.a[1]) : s.rate;
        if (static_cast<double>(s.data.size()) * rate / s.rate > static_cast<double>(Sound::kMaxSamples)) {
            c.fail(": the sound would have%s", kTooLong);
        }
        return c.sound(convert(s, bits, rate));
    }},
    {"sound.Save", 1, 1, [](const Call& c) {
        save(c, *self(c).sound);
        return Value::null();
    }},
    {"sound.Export", 1, 1, [](const Call& c) {
        const std::string name = plain_name(c, 0);
        return Value::boolean(c.lib->rt->export_file(name, write_wav(*self(c).sound)));
    }},
    {nullptr, 0, 0, nullptr},
};

SoundObject::SoundObject(const std::shared_ptr<Library>& l, std::shared_ptr<const Sound> s)
    : TableObject(l, kSoundMethods), sound(std::move(s)), source(l->next_source++) {}

Value Call::sound(std::shared_ptr<const Sound> s) const {
    return Value::object(std::make_shared<SoundObject>(lib, std::move(s)));
}
Value Call::sound(Sound s) const { return sound(std::make_shared<const Sound>(std::move(s))); }

// ----------------------------------------------------------------- audio

Value mix(const Call& c) {
    std::vector<MixPart> parts;
    for (const Value& item : c.items(c.a[0])) {
        const Value p = c.in.primitive_of(item);
        const auto* list = p.is_object() ? dynamic_cast<const ArrayObject*>(p.as_object().get()) : nullptr;
        const std::size_t n = list ? list->items.size() : 0;
        const auto* sound = n > 0 && list->items[0].is_object() ? dynamic_cast<const SoundObject*>(list->items[0].as_object().get()) : nullptr;
        if (!sound || n < 2 || n > 3) c.fail(" expects items like [sound, start] or [sound, start, seconds]");
        MixPart part{sound->sound, sound->settings, c.number(list->items[1], 0, kLongestMix), -1};
        if (n == 3) part.seconds = c.number(list->items[2], 0, kLongestMix);
        else if (part.settings.loop) c.fail(" needs to know how long a sound in a loop plays");
        const double whole = part.sound->seconds() / static_cast<double>(part.settings.pitch);
        const double length = part.seconds < 0 ? whole : part.settings.loop ? part.seconds : std::min(whole, part.seconds);
        if (part.start + length > kLongestMix) c.fail(" makes sounds of up to %g seconds, got %g", kLongestMix, part.start + length);
        parts.push_back(std::move(part));
    }
    return c.sound(mix_sounds(parts));
}

const Method kAudioMethods[] = {
    {"audio.Tone", 3, 3, [](const Call& c) {
        return c.sound(make_frequencies(c.wave(0), {c.hertz(c.number(c.a[1]))}, c.seconds(c.a[2], 1)));
    }},
    {"audio.Frequencies", 2, 3, [](const Call& c) {
        const std::vector<double> hz = c.numbers(c.a[0]);
        for (double v : hz) c.hertz(v);
        return c.sound(make_frequencies(c.wave(2), hz, c.seconds(c.a[1], hz.size())));
    }},
    {"audio.Digits", 3, 4, [](const Call& c) {
        const std::string digits = arg_text(c.in, c.a[0]);
        const double base = c.number(c.a[1]);
        std::vector<double> hz;
        for (char d : digits) {
            if (d < '0' || d > '9') break;
            hz.push_back(c.hertz((d - '0') * base));
        }
        if (hz.empty() || hz.size() != digits.size()) c.fail(" expects only digits, got '%s'", digits.c_str());
        return c.sound(make_frequencies(c.wave(3), hz, c.seconds(c.a[2], hz.size())));
    }},
    {"audio.FromSamples", 3, 3, [](const Call& c) {
        const int rate = c.rate(c.a[1]), bits = c.bits(c.a[2]);
        const std::vector<double> v = c.numbers(c.a[0]);
        if (v.size() > Sound::kMaxSamples) c.fail(": the sound has%s", kTooLong);
        return c.sound(from_samples(v, rate, bits));
    }},
    {"audio.Note", 2, 3, [](const Call& c) {
        return c.sound(make_notes({{c.note(c.a[0])}}, c.seconds(c.a[1], 1), c.synth(2)));
    }},
    {"audio.Notes", 2, 3, [](const Call& c) {
        const std::vector<Value>& list = c.items(c.a[0]);
        std::vector<std::vector<int>> steps(list.size());
        for (std::size_t i = 0; i < list.size(); ++i) {
            const Value p = c.in.primitive_of(list[i]);
            if (p.is_number() && p.as_double() == 0) continue;
            if (!p.is_object() && c.in.to_text(p) == "-") {
                if (i == 0) c.fail(" expects a note before the first \"-\"");
                steps[i].push_back(kHoldNote);
                continue;
            }
            if (!p.is_object()) {
                steps[i].push_back(c.note(p));
                continue;
            }
            const auto& chord = arg_array(c.in, p, c.name, c.loc).items;
            if (chord.empty() || chord.size() > 8) c.fail(" expects chords of 1 to 8 notes, got %d", static_cast<int>(chord.size()));
            for (const Value& n : chord) steps[i].push_back(c.note(n));
        }
        return c.sound(make_notes(steps, c.seconds(c.a[1], steps.size()), c.synth(2)));
    }},
    {"audio.NoteHz", 1, 1, [](const Call& c) { return Value::number(note_hz(c.note(c.a[0]))); }},
    {"audio.AddSynth", 6, 6, [](const Call& c) {
        const std::string name = to_lower_ascii(arg_text(c.in, c.a[0]));
        if (name.empty() || builtin_synth(name)) c.fail(" needs a name of its own, got '%s'", name.c_str());
        const Synth s{c.wave(1), c.number(c.a[2], 0, 60), c.number(c.a[3], 0, 60), c.number(c.a[4], 0, 1), c.number(c.a[5], 0, 60)};
        for (NamedSynth& known : c.lib->synths) {
            if (known.name != name) continue;
            known.synth = s;
            return Value::null();
        }
        c.lib->synths.push_back({name, s});
        return Value::null();
    }},
    {"audio.Load", 1, 1, load},
    {"audio.Mix", 1, 1, mix},
    {"audio.Files", 0, 0, saved_names},
    {"audio.Rename", 2, 2, rename_saved},
    {"audio.Delete", 1, 1, delete_saved},
    {"audio.Stop", 0, 0, [](const Call& c) {
        c.lib->mixer->stop_all();
        return Value::null();
    }},
    {nullptr, 0, 0, nullptr},
};

struct AudioObject : TableObject {
    Runtime& rt;  // owns the interpreter, and so this

    AudioObject(Runtime& r, const std::shared_ptr<Library>& l) : TableObject(l, kAudioMethods), rt(r) {}

    bool property(const std::string& n, Value& out) override {
        if (n == "available") out = Value::boolean(rt.audio_output() != Runtime::AudioOutput::None);
        else if (n == "volume") out = shown(lib->mixer->volume());
        else return false;
        return true;
    }
    bool assign(const Call& c, const std::string& n, const Value& v) override {
        if (n != "volume") return false;
        lib->mixer->set_volume(static_cast<float>(c.number(v, 0, 1)));
        return true;
    }
};

} // namespace

void register_audio(Runtime& rt, const std::shared_ptr<Mixer>& mixer) {
    auto lib = std::make_shared<Library>();
    lib->rt = &rt;
    lib->mixer = mixer;
    rt.interpreter().set_global("audio", Value::object(std::make_shared<AudioObject>(rt, lib)));
}

} // namespace stone
