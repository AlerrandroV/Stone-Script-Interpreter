#pragma once
#include <string>
#include <vector>

#include "stone/crypto.hpp"

// Android games for `mindstone build`. The mindstone app (an APK) carries a
// small app with only the player, made by android/game, and that one becomes
// the game: its script goes into assets/game.msb, the manifest gets the
// game's name and its own package (so several games install side by side),
// the engines it does not need are left out, and the APK is aligned and
// signed (APK Signature Scheme v2). No Android SDK, Java or zip library is
// needed. In an APK up to 0.1.0.59 there is no small app: the whole IDE
// becomes the game.
namespace stone {

// Entry in every APK that can run a game from assets/game.msb.
extern const char kApkRuntimeMarker[];
// The app of the games, inside the mindstone APK.
extern const char kApkGameBase[];

// A ZIP file with an AndroidManifest.xml in it.
bool looks_like_apk(const std::string& bytes);
// The runtime APK has kApkGameBase or kApkRuntimeMarker.
bool apk_can_run_games(const std::string& apk);

// "io.github.mindstone.game.<name>", the name lowercased, without accents,
// other characters as '_'.
std::string default_android_package(const std::string& name);
// Two or more dot-separated parts, each a letter then letters, digits or '_'.
bool valid_android_package(const std::string& package);

// "arm64, arm" as in project.cfg to Android's names for them.
bool processors_to_abis(const std::string& text, std::vector<std::string>& abis, std::string& error);
// The other way around, for people to read.
std::string abis_to_processors(const std::vector<std::string>& abis);

struct ApkRequest {
    std::string runtime;       // the mindstone APK's bytes
    std::string game;          // encode_bundle() output: becomes assets/game.msb
    std::string label;         // the name under the icon
    std::string package;       // applicationId of the new app
    long version_code = -1;    // -1: keep the runtime's
    std::string version_name;  // "": keep the runtime's
    std::string icon;          // a square PNG's bytes; "": keep the runtime's icon
    std::string lua;           // where the game uses Lua ("mapa.ss:3"); "": it does not
    std::string network;       // where it uses `http`, in the same way: without it, no permission for the internet
    std::vector<std::string> abis;  // processors, by Android's names; none: all that the runtime has
    crypto::SigningKey key;
};

struct ApkResult {
    std::string apk;  // the signed APK's bytes
    long version_code = 0;
    std::string version_name;
    int min_sdk = 0;
    std::vector<std::string> abis;
    bool chosen = false;  // the engine was chosen for this game; false with an old runtime
};

bool make_apk(const ApkRequest& req, ApkResult& out, std::string& error);

} // namespace stone
