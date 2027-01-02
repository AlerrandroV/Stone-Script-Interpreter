// The game player's side of the bridge (NativeEngine.kt): one running
// script. In the IDE and in every game made with it.
#include <jni.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "jni_engine.hpp"
#include "stone/bundle.hpp"
#include "stone/color.hpp"
#include "stone/interpreter.hpp"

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

// The Kotlin side of a program without a screen: see TextScreen. Called only
// from create and step, so always on a thread of Java's.
class TextScreen {
public:
    TextScreen(JNIEnv* env, jobject screen) : screen_(env->NewGlobalRef(screen)) {
        env->GetJavaVM(&vm_);
        const jclass cls = env->GetObjectClass(screen);
        print_ = env->GetMethodID(cls, "print", "(Ljava/lang/String;)V");
        ask_ = env->GetMethodID(cls, "ask", "(Ljava/lang/String;)Ljava/lang/String;");
        env->DeleteLocalRef(cls);
    }
    ~TextScreen() { env()->DeleteGlobalRef(screen_); }
    TextScreen(const TextScreen&) = delete;
    TextScreen& operator=(const TextScreen&) = delete;

    void print(const std::string& line) {
        JNIEnv* e = env();
        const jstring text = to_jstring(e, line + "\n");
        e->CallVoidMethod(screen_, print_, text);
        if (e->ExceptionCheck()) e->ExceptionClear();
        e->DeleteLocalRef(text);
    }

    bool ask(const std::string& question, std::string& line) {
        JNIEnv* e = env();
        const jstring text = to_jstring(e, question);
        auto answer = static_cast<jstring>(e->CallObjectMethod(screen_, ask_, text));
        if (e->ExceptionCheck()) e->ExceptionClear(), answer = nullptr;
        e->DeleteLocalRef(text);
        if (!answer) return false;
        line = to_utf8(e, answer);
        e->DeleteLocalRef(answer);
        return true;
    }

private:
    JNIEnv* env() const {
        JNIEnv* e = nullptr;
        vm_->GetEnv(reinterpret_cast<void**>(&e), JNI_VERSION_1_6);
        return e;
    }

    JavaVM* vm_ = nullptr;
    jobject screen_;
    jmethodID print_ = nullptr;
    jmethodID ask_ = nullptr;
};

Engine* engine(jlong handle) { return reinterpret_cast<Engine*>(handle); }

jint argb(stone::Rgb c) {
    return static_cast<jint>(0xFF000000u | (static_cast<unsigned>(c.r) << 16) | (static_cast<unsigned>(c.g) << 8) | c.b);
}

// What every game has here, run by the IDE or built.
void prepare(stone::Runtime& rt) {
    rt.set_audio_output(stone::Runtime::AudioOutput::Waiting);
    rt.keys().set_precise(true);  // touch and gamepads report releases
    rt.set_clipboard(true);
    rt.set_export(true);
    rt.set_network(true);
}

// Indexes for configInt (keep in sync with NativeEngine.kt).
enum ConfigKey { kFps = 0, kWidth = 1, kHeight = 2, kVertical = 3, kBorder = 4 };

} // namespace

extern "C" {

JNIEXPORT jlong JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_create(JNIEnv* env, jclass, jstring path,
                                                                                   jstring project_dir,
                                                                                   jstring storage_dir,
                                                                                   jstring storage_base,
                                                                                   jstring global_packages,
                                                                                   jobjectArray args, jstring files_dir,
                                                                                   jobject text_screen) {
    auto* e = new Engine;
    try {
        stone::Runtime::Options o = project_options(env, project_dir, storage_dir, storage_base, global_packages);
        o.args = to_strings(env, args);
        if (files_dir) o.files_dir = to_utf8(env, files_dir);
        if (text_screen) {
            auto screen = std::make_shared<TextScreen>(env, text_screen);
            o.text_out = [screen](const std::string& line) { screen->print(line); };
            o.text_in = [screen](const std::string& question, std::string& line) { return screen->ask(question, line); };
        }
        e->rt = std::make_unique<stone::Runtime>(o);
        prepare(*e->rt);
        if (text_screen) {  // nobody is there to copy or to choose where a file goes
            e->rt->set_clipboard(false);
            e->rt->set_export(false);
        }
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
        prepare(*e->rt);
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
                                                                             jshortArray out, jint rate) {
    std::int16_t piece[2 * 256];
    const jsize size = env->GetArrayLength(out);
    for (jsize at = 0; at + 1 < size;) {
        const jsize n = std::min<jsize>(size - at, 2 * 256) & ~1;
        engine(handle)->rt->mixer().mix(piece, static_cast<std::size_t>(n / 2), rate);
        env->SetShortArrayRegion(out, at, n, piece);
        at += n;
    }
}

// The network. Without the mutex, as for the sound: the queue has its own, and
// a script stuck in a frame must not hold the answers' threads.
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_takeHttp(JNIEnv* env, jclass, jlong handle) {
    stone::HttpRequest q;
    const auto& rt = engine(handle)->rt;
    if (!rt || !rt->http()->take(q)) return nullptr;
    std::vector<std::string> words{std::to_string(q.id), q.method, q.url};
    for (const auto& [name, value] : q.headers) {
        words.push_back(name);
        words.push_back(value);
    }
    const jobjectArray texts = env->NewObjectArray(static_cast<jsize>(words.size()), env->FindClass("java/lang/String"), nullptr);
    for (std::size_t i = 0; i < words.size(); ++i) {
        const jstring word = to_jstring(env, words[i]);
        env->SetObjectArrayElement(texts, static_cast<jsize>(i), word);
        env->DeleteLocalRef(word);
    }
    const jsize size = static_cast<jsize>(q.body.size());
    const jbyteArray body = env->NewByteArray(size);
    if (!body) return nullptr;
    env->SetByteArrayRegion(body, 0, size, reinterpret_cast<const jbyte*>(q.body.data()));
    const jobjectArray out = env->NewObjectArray(2, env->FindClass("java/lang/Object"), nullptr);
    env->SetObjectArrayElement(out, 0, texts);
    env->SetObjectArrayElement(out, 1, body);
    return out;
}

JNIEXPORT jintArray JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_cancelledHttp(JNIEnv* env, jclass, jlong handle) {
    const auto& rt = engine(handle)->rt;
    const std::vector<int> ids = rt ? rt->http()->take_cancelled() : std::vector<int>();
    const jintArray out = env->NewIntArray(static_cast<jsize>(ids.size()));
    if (out) env->SetIntArrayRegion(out, 0, static_cast<jsize>(ids.size()), ids.data());
    return out;
}

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_finishHttp(JNIEnv* env, jclass, jlong handle, jint id,
                                                                                    jint status, jobjectArray headers,
                                                                                    jbyteArray body, jstring error) {
    stone::HttpResponse r;
    r.status = status;
    r.error = to_utf8(env, error);
    const auto word = [&](jsize i) {
        const auto s = static_cast<jstring>(env->GetObjectArrayElement(headers, i));
        const std::string text = to_utf8(env, s);
        env->DeleteLocalRef(s);
        return text;
    };
    for (jsize i = 0; i + 1 < env->GetArrayLength(headers); i += 2) r.headers.emplace_back(word(i), word(i + 1));
    r.body.resize(static_cast<std::size_t>(env->GetArrayLength(body)));
    env->GetByteArrayRegion(body, 0, static_cast<jsize>(r.body.size()), reinterpret_cast<jbyte*>(&r.body[0]));
    engine(handle)->rt->http()->finish(id, std::move(r));
}

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_lastError(JNIEnv* env, jclass,
                                                                                      jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    return to_jstring(env, e->rt->last_error());
}

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_copied(JNIEnv* env, jclass, jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    std::string text;
    return e->rt && e->rt->take_copied(text) ? to_jstring(env, text) : nullptr;
}

// Writes the file to `path`, where the app takes it from once the user says
// where it goes, and returns its name.
JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_exported(JNIEnv* env, jclass, jlong handle,
                                                                                     jstring path) {
    Engine* e = engine(handle);
    std::string name, bytes;
    {
        std::lock_guard<std::mutex> lock(e->mutex);
        if (!e->rt || !e->rt->take_export(name, bytes)) return nullptr;
    }
    std::FILE* f = std::fopen(to_utf8(env, path).c_str(), "wb");
    bool ok = f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f && std::fclose(f) != 0) ok = false;
    return to_jstring(env, ok ? name : "");
}

JNIEXPORT jboolean JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_typing(JNIEnv*, jclass, jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    return e->rt && e->rt->ui().field_focused() ? JNI_TRUE : JNI_FALSE;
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
JNIEXPORT jboolean JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_httpIdle(JNIEnv*, jclass, jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    return !e->rt || e->rt->http()->idle() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeEngine_errors(JNIEnv* env, jclass, jlong handle) {
    Engine* e = engine(handle);
    std::lock_guard<std::mutex> lock(e->mutex);
    std::string out;
    if (e->rt) {
        for (const auto& err : e->rt->errors()) out += err + "\n";
    }
    return to_jstring(env, out);
}

} // extern "C"
