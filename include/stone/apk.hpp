#pragma once
#include <string>

#include "stone/crypto.hpp"

// Android games for `mindstone build`: the mindstone app (an APK) is the
// runtime. The game goes into assets/game.msb, the manifest gets the game's
// name and its own package (so several games install side by side), and the
// APK is aligned and signed again (APK Signature Scheme v2). No Android SDK,
// Java or zip library is needed.
namespace stone {

// Entry in every mindstone APK that can run a game from assets/game.msb.
extern const char kApkRuntimeMarker[];

// A ZIP file with an AndroidManifest.xml in it.
bool looks_like_apk(const std::string& bytes);
// The runtime APK has kApkRuntimeMarker.
bool apk_can_run_games(const std::string& apk);

// "io.github.mindstone.game.<name>", the name lowercased, without accents,
// other characters as '_'.
std::string default_android_package(const std::string& name);
// Two or more dot-separated parts, each a letter then letters, digits or '_'.
bool valid_android_package(const std::string& package);

struct ApkRequest {
    std::string runtime;       // the mindstone APK's bytes
    std::string game;          // encode_bundle() output: becomes assets/game.msb
    std::string label;         // the name under the icon
    std::string package;       // applicationId of the new app
    long version_code = -1;    // -1: keep the runtime's
    std::string version_name;  // "": keep the runtime's
    std::string icon;          // a square PNG's bytes; "": keep the runtime's icon
    crypto::SigningKey key;
};

struct ApkResult {
    std::string apk;  // the signed APK's bytes
    long version_code = 0;
    std::string version_name;
    int min_sdk = 0;
};

bool make_apk(const ApkRequest& req, ApkResult& out, std::string& error);

} // namespace stone
