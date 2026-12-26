// JNI bridge between GitEngine.kt and the history of projects
// (stone/git.hpp). A library of its own: `mindstone build` leaves it out of
// games. Every function returns {error or "", results...}, all text.
#include <jni.h>

#include <algorithm>
#include <cstdint>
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

// "binary", "cut" or "", then the lines as "KIND OLD NEW TEXT".
Strings to_strings(const git::Diff& d) {
    Strings out{d.binary ? "binary" : d.cut ? "cut" : ""};
    for (const auto& l : d.lines) {
        out.push_back(std::string(1, l.kind == ' ' ? '=' : l.kind) + " " + std::to_string(l.old_line) + " " +
                      std::to_string(l.new_line) + " " + l.text);
    }
    return out;
}

Strings to_strings(JNIEnv* env, jobjectArray list) {
    Strings out;
    for (jsize i = 0; i < env->GetArrayLength(list); ++i) {
        auto s = static_cast<jstring>(env->GetObjectArrayElement(list, i));
        out.push_back(to_utf8(env, s));
        env->DeleteLocalRef(s);
    }
    return out;
}

// A null text is a file that is not there.
git::Own to_own(JNIEnv* env, jstring path, jstring text) { return {to_utf8(env, path), text != nullptr, to_utf8(env, text)}; }

// Whether the call to Java before this threw something. No other call may be
// made until it is cleared, so every one of them is followed by this.
bool threw(JNIEnv* env, std::string* error = nullptr) {
    const jthrowable ex = env->ExceptionOccurred();
    if (!ex) return false;
    env->ExceptionClear();
    if (error) {
        jclass cls = env->FindClass("java/lang/Throwable");
        auto message = static_cast<jstring>(env->CallObjectMethod(ex, env->GetMethodID(cls, "getMessage", "()Ljava/lang/String;")));
        if (env->ExceptionCheck()) env->ExceptionClear(), message = nullptr;
        *error = message ? to_utf8(env, message) : "A conexão com o GitHub falhou";
        if (message) env->DeleteLocalRef(message);
        env->DeleteLocalRef(cls);
    }
    env->DeleteLocalRef(ex);
    return true;
}

// GitHubConnection.kt, which has the access to the account; it never comes here.
class JavaHttp : public git::Http {
public:
    JavaHttp(JNIEnv* env, jobject connection) : env_(env), connection_(connection) {
        jclass cls = env->GetObjectClass(connection);
        open_ = env->GetMethodID(cls, "open", "(Ljava/lang/String;Ljava/lang/String;)V");
        write_ = env->GetMethodID(cls, "write", "([B)V");
        read_ = env->GetMethodID(cls, "read", "([B)I");
        close_ = env->GetMethodID(cls, "close", "()V");
        env->DeleteLocalRef(cls);
    }

    bool open(const std::string& url, const std::string& type, std::string& error) override {
        jstring jurl = to_jstring(env_, url), jtype = to_jstring(env_, type);
        env_->CallVoidMethod(connection_, open_, jurl, jtype);
        const bool ok = !threw(env_, &error);
        env_->DeleteLocalRef(jurl);
        env_->DeleteLocalRef(jtype);
        return ok;
    }

    bool write(const char* data, std::size_t size, std::string& error) override {
        while (size) {
            const jsize n = static_cast<jsize>(std::min(size, kPiece));
            jbyteArray piece = env_->NewByteArray(n);
            if (!piece) {
                threw(env_, &error);
                return false;
            }
            env_->SetByteArrayRegion(piece, 0, n, reinterpret_cast<const jbyte*>(data));
            env_->CallVoidMethod(connection_, write_, piece);
            const bool failed = threw(env_, &error);
            env_->DeleteLocalRef(piece);
            if (failed) return false;
            data += n;
            size -= static_cast<std::size_t>(n);
        }
        return true;
    }

    long read(char* data, std::size_t size, std::string& error) override {
        jbyteArray piece = env_->NewByteArray(static_cast<jsize>(std::min(size, kPiece)));
        if (!piece) return threw(env_, &error), -1;
        const jint n = env_->CallIntMethod(connection_, read_, piece);
        const bool failed = threw(env_, &error);
        if (!failed) env_->GetByteArrayRegion(piece, 0, n, reinterpret_cast<jbyte*>(data));
        env_->DeleteLocalRef(piece);
        return failed ? -1 : n;
    }

    void close() override {
        env_->CallVoidMethod(connection_, close_);
        threw(env_);
    }

private:
    static constexpr std::size_t kPiece = 64 * 1024;
    JNIEnv* env_;
    jobject connection_;
    jmethodID open_, write_, read_, close_;
};

git::Progress to_progress(JNIEnv* env, jobject progress) {
    jclass cls = env->GetObjectClass(progress);
    const jmethodID update = env->GetMethodID(cls, "update", "(JJ)Z");
    env->DeleteLocalRef(cls);
    return [env, progress, update](std::int64_t done, std::int64_t total) {
        const bool goes_on = env->CallBooleanMethod(progress, update, static_cast<jlong>(done), static_cast<jlong>(total));
        return !threw(env) && goes_on;
    };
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
    const Strings list = to_strings(env, paths);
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

GIT_JNI(nativeDiff)(JNIEnv* env, jclass, jstring dir, jstring version, jstring path) {
    std::string error;
    git::Diff d;
    const bool ok = git::diff(to_utf8(env, dir), to_utf8(env, version), to_utf8(env, path), d, error);
    return to_array(env, ok, error, to_strings(d));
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
    const bool ok = git::go_back(to_utf8(env, dir), to_utf8(env, version), to_own(env, own, text), to_utf8(env, message),
                                 {to_utf8(env, name), to_utf8(env, email)}, id, error);
    return to_array(env, ok, error, {id});
}

GIT_JNI(nativeSetRemote)(JNIEnv* env, jclass, jstring dir, jstring url) {
    std::string error;
    const bool ok = git::set_remote(to_utf8(env, dir), to_utf8(env, url), error);
    return to_array(env, ok, error, {});
}

// The address, or ""; how many versions to send and to receive; the branch and the last version there.
GIT_JNI(nativeRemote)(JNIEnv* env, jclass, jstring dir) {
    std::string error;
    git::Remote r;
    const bool ok = git::remote(to_utf8(env, dir), r, error);
    return to_array(env, ok, error, {r.url, std::to_string(r.to_send), std::to_string(r.to_receive), r.branch, r.last});
}

GIT_JNI(nativeFetch)(JNIEnv* env, jclass, jstring dir, jobject connection, jobject progress) {
    std::string error;
    JavaHttp http(env, connection);
    const bool ok = git::fetch(to_utf8(env, dir), http, to_progress(env, progress), error);
    return to_array(env, ok, error, {});
}

GIT_JNI(nativePush)(JNIEnv* env, jclass, jstring dir, jobject connection, jobject progress) {
    std::string error;
    JavaHttp http(env, connection);
    const bool ok = git::push(to_utf8(env, dir), http, to_progress(env, progress), error);
    return to_array(env, ok, error, {});
}

GIT_JNI(nativeClone)(JNIEnv* env, jclass, jstring dir, jstring url, jobject connection, jobject progress) {
    std::string error;
    JavaHttp http(env, connection);
    const bool ok = git::clone(to_utf8(env, dir), to_utf8(env, url), http, to_progress(env, progress), error);
    return to_array(env, ok, error, {});
}

// The three texts, each after "1"; "0" where the file is not.
GIT_JNI(nativeSides)(JNIEnv* env, jclass, jstring dir, jstring path) {
    std::string error;
    git::Sides s;
    const bool ok = git::sides(to_utf8(env, dir), to_utf8(env, path), s, error);
    Strings out;
    for (const git::Own* own : {&s.before, &s.here, &s.there}) out.push_back(own->exists ? "1" + own->text : "0");
    return to_array(env, ok, error, out);
}

// What needs a choice: two letters, here and there, and the path.
GIT_JNI(nativeReceive)(JNIEnv* env, jclass, jstring dir, jobjectArray ours, jobjectArray theirs, jstring own, jstring before,
                       jstring here, jstring there, jstring name, jstring email) {
    std::vector<git::Choice> choices;
    for (const auto& path : to_strings(env, ours)) choices.push_back({path, false});
    for (const auto& path : to_strings(env, theirs)) choices.push_back({path, true});
    std::string error;
    std::vector<git::Conflict> conflicts;
    const git::Sides sides{to_own(env, own, before), to_own(env, own, here), to_own(env, own, there)};
    const bool ok = git::receive(to_utf8(env, dir), choices, sides, {to_utf8(env, name), to_utf8(env, email)}, conflicts, error);
    Strings out;
    for (const auto& c : conflicts) out.push_back(std::string{c.here, c.there} + c.path);
    return to_array(env, ok, error, out);
}

GIT_JNI(nativeCompare)(JNIEnv* env, jclass, jstring dir, jstring path) {
    std::string error;
    git::Diff d;
    const bool ok = git::compare(to_utf8(env, dir), to_utf8(env, path), d, error);
    return to_array(env, ok, error, to_strings(d));
}
