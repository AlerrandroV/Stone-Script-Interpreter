// What both sides of the bridge need: the player and the IDE's tools.
#pragma once
#include <string>
#include <vector>

#include "jni_text.hpp"
#include "stone/diagnostic.hpp"
#include "stone/runtime.hpp"

// Where the scripts of a project find modules and keep their storage.
// storage_base may be null: see Interpreter::Options::storage_base.
inline stone::Runtime::Options project_options(JNIEnv* env, jstring project_dir, jstring storage_dir,
                                               jstring storage_base, jstring global_packages) {
    stone::Runtime::Options o;
    const std::string project = to_utf8(env, project_dir);
    o.search_paths = {project, project + "/packages", to_utf8(env, global_packages)};
    o.storage_dir = to_utf8(env, storage_dir);
    if (storage_base) o.storage_base = to_utf8(env, storage_base);
    o.os = "Android";
    o.mobile = true;
    return o;
}

inline std::vector<std::string> to_strings(JNIEnv* env, jobjectArray list) {
    std::vector<std::string> out;
    for (jsize i = 0, n = env->GetArrayLength(list); i < n; ++i) {
        auto item = static_cast<jstring>(env->GetObjectArrayElement(list, i));
        out.push_back(to_utf8(env, item));
        env->DeleteLocalRef(item);
    }
    return out;
}

// One "line\tcol\tmessage" per error; see parseDiagnostics in ScreenTools.kt.
inline std::string format_diagnostics(const stone::Diagnostics& d) {
    std::string out;
    for (const auto& item : d.items()) {
        out += std::to_string(item.loc.line) + "\t" + std::to_string(item.loc.col) + "\t" + item.message + "\n";
    }
    return out;
}
