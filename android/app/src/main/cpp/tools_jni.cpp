// The IDE's side of the bridge (NativeTools.kt): the console, packages,
// `mindstone build` and the checks of the editor. Games do not have it.
#include <jni.h>

#include <sstream>
#include <string>
#include <vector>

#include "jni_engine.hpp"
#include "stone/bundle.hpp"
#include "stone/image_convert.hpp"
#include "stone/lua_bridge.hpp"
#include "stone/packages.hpp"
#include "stone/parser.hpp"
#include "stone/repl.hpp"
#include "stone/source.hpp"

extern "C" {

// The StoneScript console (stone::Repl) for the IDE.
JNIEXPORT jlong JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_replCreate(JNIEnv* env, jclass,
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

JNIEXPORT void JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_replDestroy(JNIEnv*, jclass, jlong handle) {
    delete reinterpret_cast<stone::Repl*>(handle);
}

// {output, command, argument, next prompt}
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_replFeed(JNIEnv* env, jclass,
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

JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_replHelp(JNIEnv* env, jclass) {
    return to_jstring(env, stone::Repl::help());
}

// `mindstone pkg ARGS` from the IDE's terminal; downloads go through
// fetcher.fetch(url): ByteArray, which throws on errors. Returns
// {exit status, output, errors}. Runs on a background thread.
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_pkg(JNIEnv* env, jclass,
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
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_build(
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

// `mindstone image`, from pixels that Android read. Returns {script, error}.
JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_convertImages(
    JNIEnv* env, jclass, jobjectArray frames, jint width, jint height, jstring name, jint chars) {
    std::string script, error;
    try {
        std::vector<stone::Pixels> all(static_cast<std::size_t>(env->GetArrayLength(frames)));
        for (std::size_t i = 0; i < all.size(); ++i) {
            auto pixels = static_cast<jintArray>(env->GetObjectArrayElement(frames, static_cast<jsize>(i)));
            const jsize n = env->GetArrayLength(pixels);
            if (n != width * height) return nullptr;
            all[i].w = width;
            all[i].h = height;
            all[i].argb.resize(static_cast<std::size_t>(n));
            env->GetIntArrayRegion(pixels, 0, n, reinterpret_cast<jint*>(all[i].argb.data()));
            env->DeleteLocalRef(pixels);
        }
        stone::ImageOptions o;
        o.name = to_utf8(env, name);
        o.width = chars;
        stone::convert_images(all, o, script, error);
    } catch (const std::exception& ex) {
        error = ex.what();
    }
    jobjectArray result = env->NewObjectArray(2, env->FindClass("java/lang/String"), nullptr);
    env->SetObjectArrayElement(result, 0, to_jstring(env, error.empty() ? script : ""));
    env->SetObjectArrayElement(result, 1, to_jstring(env, error));
    return result;
}

// What a script made from a picture shows: {width, height, then a pixel for
// each dot}, or null if it has no picture.
JNIEXPORT jintArray JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_previewImage(JNIEnv* env, jclass,
                                                                                           jstring script) {
    stone::Pixels p;
    std::string error;
    if (!stone::preview_image(to_utf8(env, script), p, error)) return nullptr;
    const jint size[2] = {p.w, p.h};
    jintArray out = env->NewIntArray(static_cast<jsize>(2 + p.argb.size()));
    env->SetIntArrayRegion(out, 0, 2, size);
    env->SetIntArrayRegion(out, 2, static_cast<jsize>(p.argb.size()), reinterpret_cast<const jint*>(p.argb.data()));
    return out;
}

// Syntax check of a Lua module for the editor, in the same format as check().
JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_checkLua(JNIEnv* env, jclass,
                                                                                     jstring source) {
    return to_jstring(env, stone::lua_syntax_errors(to_utf8(env, source)));
}

// Syntax check for the editor: one "line\tcol\tmessage" per error.
JNIEXPORT jstring JNICALL Java_io_github_alerrandrov_mindstone_NativeTools_check(JNIEnv* env, jclass,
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
