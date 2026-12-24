// JNI bridge between GitEngine.kt and the history of projects
// (stone/git.hpp). A library of its own: `mindstone build` leaves it out of
// games. Every function returns {error or "", results...}, all text.
#include <jni.h>

#include <string>
#include <vector>

#include "jni_text.hpp"
#include "stone/git.hpp"

using namespace stone;
using Strings = std::vector<std::string>;

namespace {

jobjectArray to_array(JNIEnv* env, bool ok, const std::string& error, const Strings& results) {
    const jsize n = ok ? static_cast<jsize>(results.size()) : 0;
    jobjectArray out = env->NewObjectArray(n + 1, env->FindClass("java/lang/String"), nullptr);
    for (jsize i = 0; out && i <= n; ++i) {
        jstring s = to_jstring(env, i ? results[static_cast<std::size_t>(i - 1)] : ok ? "" : error);
        env->SetObjectArrayElement(out, i, s);
        env->DeleteLocalRef(s);
    }
    return out;
}

Strings to_strings(const std::vector<git::Change>& list) {
    Strings out;
    for (const auto& c : list) out.push_back(c.kind + c.path);
    return out;
}

}  // namespace

#define GIT_JNI(name) extern "C" JNIEXPORT jobjectArray JNICALL Java_io_github_alerrandrov_mindstone_GitEngine_##name

GIT_JNI(nativeCreate)(JNIEnv* env, jclass, jstring dir) {
    std::string error;
    const bool ok = git::create(to_utf8(env, dir), error);
    return to_array(env, ok, error, {});
}

GIT_JNI(nativeChanges)(JNIEnv* env, jclass, jstring dir) {
    std::string error;
    std::vector<git::Change> list;
    const bool ok = git::changes(to_utf8(env, dir), list, error);
    return to_array(env, ok, error, to_strings(list));
}

GIT_JNI(nativeCommit)(JNIEnv* env, jclass, jstring dir, jobjectArray paths, jstring message, jstring name, jstring email) {
    Strings list;
    for (jsize i = 0; i < env->GetArrayLength(paths); ++i) {
        auto path = static_cast<jstring>(env->GetObjectArrayElement(paths, i));
        list.push_back(to_utf8(env, path));
        env->DeleteLocalRef(path);
    }
    std::string error, id;
    const bool ok = git::commit(to_utf8(env, dir), list, to_utf8(env, message), {to_utf8(env, name), to_utf8(env, email)}, id, error);
    return to_array(env, ok, error, {id});
}

// Six for each version: id, author, email, message, time, offset.
GIT_JNI(nativeLog)(JNIEnv* env, jclass, jstring dir, jstring after, jint limit) {
    std::string error;
    std::vector<git::Version> list;
    const bool ok = git::log(to_utf8(env, dir), to_utf8(env, after), limit, list, error);
    Strings out;
    for (const auto& v : list) {
        out.insert(out.end(), {v.id, v.author, v.email, v.message, std::to_string(v.time), std::to_string(v.offset)});
    }
    return to_array(env, ok, error, out);
}

// "binary", "cut" or "", then the lines as "KIND OLD NEW TEXT".
GIT_JNI(nativeDiff)(JNIEnv* env, jclass, jstring dir, jstring version, jstring path) {
    std::string error;
    git::Diff d;
    const bool ok = git::diff(to_utf8(env, dir), to_utf8(env, version), to_utf8(env, path), d, error);
    Strings out{d.binary ? "binary" : d.cut ? "cut" : ""};
    for (const auto& l : d.lines) {
        out.push_back(std::string(1, l.kind == ' ' ? '=' : l.kind) + " " + std::to_string(l.old_line) + " " +
                      std::to_string(l.new_line) + " " + l.text);
    }
    return to_array(env, ok, error, out);
}

GIT_JNI(nativeVersionChanges)(JNIEnv* env, jclass, jstring dir, jstring version) {
    std::string error;
    std::vector<git::Change> list;
    const bool ok = git::version_changes(to_utf8(env, dir), to_utf8(env, version), list, error);
    return to_array(env, ok, error, to_strings(list));
}

GIT_JNI(nativeDiscard)(JNIEnv* env, jclass, jstring dir, jstring path) {
    std::string error;
    const bool ok = git::discard(to_utf8(env, dir), to_utf8(env, path), error);
    return to_array(env, ok, error, {});
}

// The text, or nothing when the file is not there.
GIT_JNI(nativeFileAt)(JNIEnv* env, jclass, jstring dir, jstring version, jstring path) {
    std::string error, text;
    bool exists = false;
    const bool ok = git::file_at(to_utf8(env, dir), to_utf8(env, version), to_utf8(env, path), exists, text, error);
    return to_array(env, ok, error, exists ? Strings{text} : Strings{});
}

GIT_JNI(nativeGoBack)(JNIEnv* env, jclass, jstring dir, jstring version, jstring own, jstring text, jstring message, jstring name,
                      jstring email) {
    std::string error, id;
    const git::Own file{to_utf8(env, own), text != nullptr, text ? to_utf8(env, text) : ""};
    const bool ok = git::go_back(to_utf8(env, dir), to_utf8(env, version), file, to_utf8(env, message),
                                 {to_utf8(env, name), to_utf8(env, email)}, id, error);
    return to_array(env, ok, error, {id});
}
