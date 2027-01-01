#pragma once
#include <map>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace stone {

// A game packed into an executable by `mindstone build`. The runtime binary
// is copied unchanged and the bundle is appended after it:
//
//   [runtime][payload][u64 payload size][8-byte magic "MSBUNDL1"]
//
// payload = "MSPK" u32 version, u32 count, then count entries of
//           u32 name size, name, u32 data size, data   (little endian)
//
// The runtime reads its own file at startup; if the magic is there it runs
// the bundled game instead of the console. Nothing is compiled, so a game for
// any system can be built from any other, given that system's runtime.
struct Bundle {
    std::string name;  // shown as the game's title and used for its storage folder
    std::string main;  // path of the main script inside `files`
    std::string mode = "window";  // "window", "terminal" or "text": how the game opens
    std::map<std::string, std::string> files;  // path relative to the main script's folder -> text

    // A name safe for a folder: letters, digits, '-', '_' and '.'.
    std::string storage_id() const;
};

// Serialized payload and trailer, ready to append to a runtime binary.
std::string encode_bundle(const Bundle& b);

// Reads the bundle at the end of a file's bytes. False if there is none;
// `error` is set only when one is there but damaged.
bool decode_bundle(const std::string& bytes, Bundle& out, std::string& error);
// Same, reading only the end of the file at `path`.
bool read_bundle_from_file(const std::string& path, Bundle& out, std::string& error);

// The bytes of a runtime binary without any bundle already appended to it.
std::string strip_bundle(const std::string& bytes);

// Text present in every runtime that can run bundles: `mindstone build`
// refuses a runtime without it (an older mindstone would ignore the game and
// open the console).
extern const char kBundleRuntimeTag[];

// The running program's own executable, or "" if it cannot be found.
std::string self_executable_path(const char* argv0);

// For a program in an app bundle (X.app/Contents/MacOS/prog): the path of
// X.app/Contents/Resources/game.msb if it exists, else "".
std::string app_bundle_game_path(const std::string& executable);

// "Linux x86-64", "macOS arm64", "Windows x86-64"... from the file's header,
// or "" if it does not look like an executable.
std::string describe_executable(const std::string& bytes);

// `mindstone build`: collects the main script and every script it imports
// (import/new, searched like the runtime does), then writes the game.
struct BuildOptions {
    std::string script;                     // main .ss file
    std::string root;                       // the project's folder, above the script's; default: the script's folder
    std::string output;                     // default: the script's name next to it
    std::string name;                       // default: the script's file name without extension
    std::string runtime;                    // default: this mindstone
    bool terminal = false;
    bool text = false;  // a program without a screen, which runs once: also terminal                  // the game runs in the terminal instead of a window
    bool app = false;                       // make a .app even for a runtime that is not macOS
    std::vector<std::string> search_paths;  // -I folders
    std::vector<std::string> add;           // --add: files or folders for file.Read
    // Android (the runtime is the mindstone APK):
    std::string key;                        // PEM with the signing key and certificate
    std::string default_key;                // used without --key; created if missing
    std::string package;                    // default: io.github.mindstone.game.<name>
    long version_code = -1;                 // default: the runtime's
    std::string version_name;               // default: the runtime's
    std::string icon;                       // a square PNG file; default: the runtime's icon
};

// What is wrong in a script. A warning does not stop the build.
struct BuildProblem {
    std::string file;  // relative to the project's folder
    int line = 0;      // 0 if not known
    int col = 0;
    std::string message;
    bool warning = false;
};

// The same that is written to `out` and `err`, for a program to use.
struct BuildResult {
    std::string output;
    std::string network;       // where the game uses `http`, as "main.ss:3"; "" if it does not
    std::string package;       // Android only, like the versions
    std::string version_name;
    long version_code = 0;
    std::vector<BuildProblem> problems;
};
int build_game(const BuildOptions& opts, const char* argv0, std::ostream& out, std::ostream& err,
               BuildResult* result = nullptr);

} // namespace stone
