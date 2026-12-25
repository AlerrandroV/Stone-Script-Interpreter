// JNI bridge between the Android app (NativeEngine.kt) and the interpreter.
#include <jni.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "jni_text.hpp"
#include "stone/bundle.hpp"
#include "stone/color.hpp"
#include "stone/interpreter.hpp"
#include "stone/lua_bridge.hpp"
#include "stone/parser.hpp"
#include "stone/packages.hpp"
#include "stone/repl.hpp"
#include "stone/runtime.hpp"
#include "stone/source.hpp"

namespace {

// One running script. The game thread steps it while the UI thread sends
// key presses, so every call takes the mutex.
struct Engine {
    std::mutex mutex;
    std::unique_ptr<stone::Runtime> rt;
    std::string load_errors;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    double now() const {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    }
};

Engine* engine(jlong handle) { return reinterpret_cast<Engine*>(handle); }

// Where the scripts of a project find modules and keep their storage.
// storage_base may be null: see Interpreter::Options::storage_base.
stone::Runtime::Options project_options(JNIEnv* env, jstring project_dir, jstring storage_dir, jstring storage_base,
                                        jstring global_packages) {
    stone::Runtime::Options o;
    const std::string project = to_utf8(env, project_dir);
    o.search_paths = {project, project + "/packages", to_utf8(env, global_packages)};
    o.storage_dir = to_utf8(env, storage_dir);
    if (storage_base) o.storage_base = to_utf8(env, storage_base);
    o.os = "Android";
    o.mobile = true;
    return o;
}

jint argb(stone::Rgb c) {
    return static_cast<jint>(0xFF000000u | (static_cast<unsigned>(c.r) << 16) | (static_cast<unsigned>(c.g) << 8) | c.b);
}

std::string format_diagnostics(const stone::Diagnostics& d) {
    std::string out;
    for (const auto& item : d.items()) {
        out += std::to_string(item.loc.line) + "\t" + std::to_string(item.loc.col) + "\t" + item.message + "\n";
    }
    return out;
}

// Indexes for configInt (keep in sync with NativeEngine.kt).
enum ConfigKey { kFps = 0, kWidth = 1, kHeight = 2, kVertical = 3, kBorder = 4 };

} // namespace

extern "C" {

JNIEXPORT jlong JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_create(JNIEnv* env, jclass, jstring path,
                                                                                   jstring project_dir,
                                                                                   jstring storage_dir,
                                                                                   jstring storage_base,
                                                                                   jstring global_packages) {
    auto* e = new Engine;
    try {
        e->rt = std::make_unique<stone::Runtime>(
            project_options(env, project_dir, storage_dir, storage_base, global_packages));
        e->rt->set_audio_output(stone::Runtime::AudioOutput::Waiting);
        e->rt->keys().set_precise(true);  // touch and gamepads report releases
        const std::string file = to_utf8(env, path);
        stone::Diagnostics diags(file.substr(file.find_last_of('/') + 1));
        if (!e->rt->load_file(file, diags)) e->load_errors = format_diagnostics(diags);
    } catch (const std::exception& ex) {
        e->load_errors = std::string("0\t0\t") + ex.what() + "\n";
    }
    return reinterpret_cast<jlong>(e);
}

// A game made with `mindstone build`: the bytes of assets/game.msb.
JNIEXPORT jlong JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_createBundle(JNIEnv* env, jclass,
                                                                                         jbyteArray data,
                                                                                         jstring storage_dir) {
    auto* e = new Engine;
    try {
        const jsize size = env->GetArrayLength(data);
        std::string bytes(static_cast<std::size_t>(size), '\0');
        env->GetByteArrayRegion(data, 0, size, reinterpret_cast<jbyte*>(&bytes[0]));
        stone::Bundle bundle;
        std::string error;
        if (!stone::decode_bundle(bytes, bundle, error)) {
            e->load_errors = "0\t0\t" + (error.empty() ? std::string("game.msb inválido") : error) + "\n";
            return reinterpret_cast<jlong>(e);
        }
        stone::Runtime::Options o;
        o.storage_dir = to_utf8(env, storage_dir);
        o.os = "Android";
        o.mobile = true;
        o.files = std::make_shared<const std::map<std::string, std::string>>(bundle.files);
        e->rt = std::make_unique<stone::Runtime>(o);
        e->rt->set_audio_output(stone::Runtime::AudioOutput::Waiting);
        e->rt->keys().set_precise(true);
        stone::Diagnostics diags(bundle.main);
        const std::string main = stone::Interpreter::kBundlePrefix + bundle.main;
        if (!e->rt->load_text(main, bundle.files.at(bundle.main), diags)) {
            e->load_errors = format_diagnostics(diags);
        } else if (e->rt->config().title.empty() || e->rt->config().title == bundle.main) {
            e->rt->config().title = bundle.name;
        }
    } catch (const std::exception& ex) {
        e->load_errors = std::string("0\t0\t") + ex.what() + "\n";
    }
    return reinterpret_cast<jlong>(e);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_destroy(JNIEnv*, jclass, jlong handle) {
    delete engine(handle);
}

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_loadErrors(JNIEnv* env, jclass,
                                                                                       jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    return to_jstring(env, e->load_errors);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_step(JNIEnv*, jclass, jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    if (!e->load_errors.empty()) return;
    try {
        e->rt->step();
    } catch (const std::exception&) {
        // Script errors are caught inside step(); anything else stops the game.
        e->rt->request_quit();
    }
}

// Returns [width, height, background ARGB (0 = default), 0, then for each
// cell: code point, foreground ARGB, background ARGB (0 = none)].
JNIEXPORT jintArray JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_frame(JNIEnv* env, jclass,
                                                                                    jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    const stone::Screen& s = e->rt->screen();
    const int w = s.width(), h = s.height();
    std::vector<jint> data(static_cast<std::size_t>(4 + w * h * 3));
    data[0] = w;
    data[1] = h;
    auto bg = stone::parse_rgb(e->rt->config().background);
    data[2] = bg && !e->rt->config().background.empty() ? argb(*bg) : 0;
    data[3] = 0;
    std::size_t i = 4;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const stone::Cell& c = s.at(x, y);
            data[i++] = static_cast<jint>(c.ch);
            data[i++] = argb(c.fg);
            data[i++] = c.has_bg ? argb(c.bg) : 0;
        }
    }
    jintArray out = env->NewIntArray(static_cast<jsize>(data.size()));
    env->SetIntArrayRegion(out, 0, static_cast<jsize>(data.size()), data.data());
    return out;
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_press(JNIEnv*, jclass, jlong handle,
                                                                               jint action) {
    Engine* e = engine(handle);
    if (action < 0 || action >= stone::Keys::kCount) return;
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->keys().press(action, e->now(), false);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_release(JNIEnv*, jclass, jlong handle,
                                                                                 jint action) {
    Engine* e = engine(handle);
    if (action < 0 || action >= stone::Keys::kCount) return;
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->keys().release(action);
}

// Physical keyboard and gamepads (SPEC 15.6). Names are normalized in C++.
JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_keyEvent(JNIEnv* env, jclass, jlong handle,
                                                                                  jstring name, jboolean down) {
    Engine* e = engine(handle);
    const std::string key = to_utf8(env, name);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->key_event(key, down == JNI_TRUE);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_textEvent(JNIEnv* env, jclass, jlong handle,
                                                                                   jstring text) {
    Engine* e = engine(handle);
    const std::string t = to_utf8(env, text);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->text_event(t);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_padConnected(JNIEnv* env, jclass,
                                                                                      jlong handle, jint index,
                                                                                      jboolean connected,
                                                                                      jstring name) {
    Engine* e = engine(handle);
    const std::string n = to_utf8(env, name);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->gamepad_connected(index, connected == JNI_TRUE, n);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_padButton(JNIEnv* env, jclass, jlong handle,
                                                                                   jint index, jstring name,
                                                                                   jboolean down) {
    Engine* e = engine(handle);
    const std::string button = to_utf8(env, name);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->gamepad_button(index, button, down == JNI_TRUE);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_padAxis(JNIEnv*, jclass, jlong handle,
                                                                                 jint index, jint axis, jfloat value) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->gamepad_axis(index, axis, value);
}

// Touch screen (SPEC 15.7): action 0 down, 1 move, 2 up, 3 cancel; x and y
// are screen cells.
JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_touch(JNIEnv*, jclass, jlong handle,
                                                                               jint action, jint slot, jint x,
                                                                               jint y) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->touch_event(action, slot, x, y);
}

// Mouse (SPEC 15.8): position in screen cells, buttons by name, wheel steps.
JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_mouseMove(JNIEnv*, jclass, jlong handle,
                                                                                   jint x, jint y) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->mouse_move(x, y);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_mouseButton(JNIEnv* env, jclass,
                                                                                     jlong handle, jstring name,
                                                                                     jboolean down) {
    Engine* e = engine(handle);
    const std::string button = to_utf8(env, name);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->mouse_button(button, down == JNI_TRUE);
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_mouseWheel(JNIEnv*, jclass, jlong handle,
                                                                                    jint delta) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    e->rt->mouse_wheel(delta);
}

// Sound (SPEC 14.3). The mixer has its own lock: these must not wait for the
// engine's, which a slow script holds for its whole frame.
JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_setAudioOutput(JNIEnv*, jclass, jlong handle,
                                                                                        jint output) {
    engine(handle)->rt->set_audio_output(static_cast<stone::Runtime::AudioOutput>(output));
}

JNIEXPORT jboolean JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_audioUsed(JNIEnv*, jclass,
                                                                                       jlong handle) {
    return engine(handle)->rt->mixer().used() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_mix(JNIEnv* env, jclass, jlong handle,
                                                                             jshortArray out) {
    std::int16_t piece[2 * 256];
    const jsize size = env->GetArrayLength(out);
    for (jsize at = 0; at + 1 < size;) {
        const jsize n = std::min<jsize>(size - at, 2 * 256) & ~1;
        engine(handle)->rt->mixer().mix(piece, static_cast<std::size_t>(n / 2));
        env->SetShortArrayRegion(out, at, n, piece);
        at += n;
    }
}

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_lastError(JNIEnv* env, jclass,
                                                                                      jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    return to_jstring(env, e->rt->last_error());
}

JNIEXPORT jboolean JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_quitRequested(JNIEnv*, jclass,
                                                                                           jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    return e->rt->quit_requested() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_configInt(JNIEnv*, jclass, jlong handle,
                                                                                   jint key) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    const stone::RuntimeConfig& c = e->rt->config();
    switch (key) {
        case kFps: return c.fps;
        case kWidth: return c.width;
        case kHeight: return c.height;
        case kVertical: return c.orientation == "vertical" ? 1 : 0;
        case kBorder: return c.border ? 1 : 0;
        default: return 0;
    }
}

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_title(JNIEnv* env, jclass,
                                                                                  jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    return to_jstring(env, e->rt->config().title);
}

// Every runtime error of the run, one per line, for the IDE's console.
JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_errors(JNIEnv* env, jclass, jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    std::string out;
    if (e->rt) {
        for (const auto& err : e->rt->errors()) out += err + "\n";
    }
    return to_jstring(env, out);
}

// The StoneScript console (stone::Repl) for the IDE.
JNIEXPORT jlong JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_replCreate(JNIEnv* env, jclass,
                                                                                     jstring project_dir,
                                                                                     jstring storage_dir,
                                                                                     jstring storage_base,
                                                                                     jstring global_packages) {
    try {
        return reinterpret_cast<jlong>(
            new stone::Repl(project_options(env, project_dir, storage_dir, storage_base, global_packages)));
    } catch (const std::exception&) {
        return 0;
    }
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_replDestroy(JNIEnv*, jclass, jlong handle) {
    delete reinterpret_cast<stone::Repl*>(handle);
}

// {output, command, argument, next prompt}
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_replFeed(JNIEnv* env, jclass,
                                                                                          jlong handle, jstring line) {
    auto* repl = reinterpret_cast<stone::Repl*>(handle);
    stone::Repl::Result r;
    try {
        r = repl->feed(to_utf8(env, line));
    } catch (const std::exception& ex) {
        r.output = std::string("\x1b[31merro: ") + ex.what() + "\x1b[0m\n";
    }
    jobjectArray out = env->NewObjectArray(4, env->FindClass("java/lang/String"), nullptr);
    const std::string parts[4] = {r.output, r.command, r.arg, repl->prompt()};
    for (int i = 0; i < 4; ++i) env->SetObjectArrayElement(out, i, to_jstring(env, parts[i]));
    return out;
}

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_replHelp(JNIEnv* env, jclass) {
    return to_jstring(env, stone::Repl::help());
}

// `mindstone pkg ARGS` from the IDE's terminal; downloads go through
// fetcher.fetch(url): ByteArray, which throws on errors. Returns
// {exit status, output, errors}. Runs on a background thread.
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_pkg(JNIEnv* env, jclass,
                                                                                     jobjectArray args,
                                                                                     jstring project_dir,
                                                                                     jstring global_dir,
                                                                                     jstring index_url,
                                                                                     jobject fetcher) {
    std::vector<std::string> list;
    stone::pkg::Options o;
    o.project_dir = to_utf8(env, project_dir);
    if (index_url) o.index_url = to_utf8(env, index_url);
    const jsize n = env->GetArrayLength(args);
    for (jsize i = 0; i < n; ++i) {
        auto a = static_cast<jstring>(env->GetObjectArrayElement(args, i));
        std::string s = to_utf8(env, a);
        env->DeleteLocalRef(a);
        if (s == "-g" || s == "--global") o.packages_dir = to_utf8(env, global_dir);
        else list.push_back(s);
    }
    jclass cls = env->GetObjectClass(fetcher);
    jmethodID fetch = env->GetMethodID(cls, "fetch", "(Ljava/lang/String;)[B");
    o.fetch = [env, fetcher, fetch](const std::string& url, std::string& body, std::string& error) {
        jstring jurl = to_jstring(env, url);
        auto bytes = static_cast<jbyteArray>(env->CallObjectMethod(fetcher, fetch, jurl));
        env->DeleteLocalRef(jurl);
        if (jthrowable ex = env->ExceptionOccurred()) {
            env->ExceptionClear();
            jclass tcls = env->GetObjectClass(ex);
            jmethodID msg = env->GetMethodID(tcls, "toString", "()Ljava/lang/String;");
            auto text = static_cast<jstring>(env->CallObjectMethod(ex, msg));
            if (env->ExceptionCheck()) env->ExceptionClear();
            error = text ? to_utf8(env, text) : "erro ao baixar " + url;
            return false;
        }
        if (!bytes) {
            error = "erro ao baixar " + url;
            return false;
        }
        const jsize len = env->GetArrayLength(bytes);
        body.resize(static_cast<std::size_t>(len));
        if (len > 0) env->GetByteArrayRegion(bytes, 0, len, reinterpret_cast<jbyte*>(&body[0]));
        env->DeleteLocalRef(bytes);
        return true;
    };
    std::ostringstream out, err;
    int code;
    try {
        code = stone::pkg::run_command(list, o, out, err);
    } catch (const std::exception& ex) {
        err << "mindstone pkg: " << ex.what() << "\n";
        code = 1;
    }
    jobjectArray result = env->NewObjectArray(3, env->FindClass("java/lang/String"), nullptr);
    const std::string parts[3] = {std::to_string(code), out.str(), err.str()};
    for (int i = 0; i < 3; ++i) env->SetObjectArrayElement(result, i, to_jstring(env, parts[i]));
    return result;
}

// `mindstone build`, for GameBuilder. Runs on a background thread.
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_build(
    JNIEnv* env, jclass, jstring script, jstring root, jstring runtime, jstring output, jstring name,
    jstring package_name, jint version_code, jstring version_name, jstring icon, jstring key,
    jstring global_packages) {
    std::ostringstream out, err;
    stone::BuildResult result;
    int code = 1;
    try {
        stone::BuildOptions o;
        o.script = to_utf8(env, script);
        o.root = to_utf8(env, root);
        o.runtime = to_utf8(env, runtime);
        o.output = to_utf8(env, output);
        o.name = to_utf8(env, name);
        o.package = to_utf8(env, package_name);
        o.version_code = version_code;
        o.version_name = to_utf8(env, version_name);
        if (icon) o.icon = to_utf8(env, icon);
        o.default_key = to_utf8(env, key);
        o.search_paths = {to_utf8(env, global_packages)};
        code = stone::build_game(o, "", out, err, &result);
    } catch (const std::exception& ex) {
        err << "mindstone build: " << ex.what() << "\n";
    }
    std::string problems;
    for (const auto& p : result.problems) {
        std::string message = p.message;
        for (char& c : message) {
            if (c == '\n') c = ' ';
        }
        problems += p.file + "\t" + std::to_string(p.line) + "\t" + std::to_string(p.col) + "\t" +
                    (p.warning ? "1" : "0") + "\t" + message + "\n";
    }
    jobjectArray all = env->NewObjectArray(3, env->FindClass("java/lang/String"), nullptr);
    const std::string parts[3] = {std::to_string(code), err.str(), problems};
    for (int i = 0; i < 3; ++i) env->SetObjectArrayElement(all, i, to_jstring(env, parts[i]));
    return all;
}

// Syntax check of a Lua module for the editor, in the same format as check().
JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_checkLua(JNIEnv* env, jclass,
                                                                                     jstring source) {
    return to_jstring(env, stone::lua_syntax_errors(to_utf8(env, source)));
}

// Syntax check for the editor: one "line\tcol\tmessage" per error.
JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_check(JNIEnv* env, jclass,
                                                                                  jstring source) {
    stone::Diagnostics diags("script");
    try {
        stone::parse_source(to_utf8(env, source), diags);
    } catch (const std::exception& ex) {
        return to_jstring(env, std::string("0\t0\t") + ex.what() + "\n");
    }
    return to_jstring(env, format_diagnostics(diags));
}

} // extern "C"
