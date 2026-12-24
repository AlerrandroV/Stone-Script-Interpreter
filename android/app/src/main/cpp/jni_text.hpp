// Text between Java and C++.
#pragma once
#include <jni.h>

#include <string>
#include <vector>

#include "stone/value.hpp"

// JNI's "modified UTF-8" encodes characters outside the BMP differently from
// real UTF-8, so text goes through UTF-16 instead.
inline std::string to_utf8(JNIEnv* env, jstring s) {
    if (!s) return {};
    const jsize len = env->GetStringLength(s);
    const jchar* chars = env->GetStringChars(s, nullptr);
    std::string out;
    out.reserve(static_cast<std::size_t>(len));
    for (jsize i = 0; i < len; ++i) {
        char32_t c = chars[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < len && chars[i + 1] >= 0xDC00 && chars[i + 1] <= 0xDFFF) {
            c = 0x10000 + ((c - 0xD800) << 10) + (chars[i + 1] - 0xDC00);
            ++i;
        }
        stone::utf8_append(out, c);
    }
    env->ReleaseStringChars(s, chars);
    return out;
}

inline jstring to_jstring(JNIEnv* env, const std::string& s) {
    std::vector<jchar> utf16;
    for (char32_t c : stone::utf8_decode(s)) {
        if (c >= 0x10000) {
            c -= 0x10000;
            utf16.push_back(static_cast<jchar>(0xD800 + (c >> 10)));
            utf16.push_back(static_cast<jchar>(0xDC00 + (c & 0x3FF)));
        } else {
            utf16.push_back(static_cast<jchar>(c));
        }
    }
    return env->NewString(utf16.data(), static_cast<jsize>(utf16.size()));
}
