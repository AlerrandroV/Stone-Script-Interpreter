#!/usr/bin/env bash
# Checks the project: what to run before sending a change. The CI runs the
# same tidy and android.
#
#   tools/check.sh                all of it
#   tools/check.sh core           builds the engine and runs its tests
#   tools/check.sh tidy           looks for defects in the engine's code (.clang-tidy)
#   tools/check.sh android        lint and unit tests of the app; skipped without the Android SDK
#
# CLANG_TIDY names another clang-tidy, which has to be version 18.
set -euo pipefail

root="$(CDPATH="" cd -- "$(dirname "$0")/.." && pwd)"
cd "$root"
jobs="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)"

core() {
    # A build that is already there keeps its options.
    [ -f build/CMakeCache.txt ] || cmake -S . -B build -DMINDSTONE_WINDOW=OFF
    cmake --build build -j "$jobs"
    ctest --test-dir build -j "$jobs" --output-on-failure --no-tests=error
}

# Other versions have other rules, and would find other things.
tidy() {
    local tool="${CLANG_TIDY:-}" version
    if [ -z "$tool" ]; then
        tool="$(command -v clang-tidy-18 || command -v clang-tidy || true)"
        [ -n "$tool" ] || { echo "tidy: falta o clang-tidy 18 (no Ubuntu 24.04: sudo apt install clang-tidy)" >&2; return 1; }
    fi
    version="$("$tool" --version | sed -n 's/.*version \([0-9][0-9]*\).*/\1/p' | head -n 1)"
    [ "$version" = 18 ] || { echo "tidy: precisa do clang-tidy 18, e $tool é o ${version:-?}" >&2; return 1; }
    cmake -S . -B build-tidy -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DMINDSTONE_WINDOW=OFF -DMINDSTONE_BUILD_GIT=ON > /dev/null
    # The browser's runner needs Emscripten, so it is not in this list.
    local files
    files="$(sed -n 's/^ *"file": "\(.*\/src\/[a-z0-9_]*\.cpp\)".*/\1/p' build-tidy/compile_commands.json | grep -F "$root/src/" | sort -u | tr '\n' '\0' | xargs -0 ls -S)"
    [ -n "$files" ] || { echo "tidy: nenhum arquivo para analisar" >&2; return 1; }
    # The largest first, so that none is left alone at the end.
    printf '%s\n' "$files" | tr '\n' '\0' | xargs -0 -P "$jobs" -n 1 "$tool" -p build-tidy --quiet
    echo "tidy: $(printf '%s\n' "$files" | wc -l) arquivos sem avisos"
}

android() {
    if [ -z "${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}" ] && ! grep -qs '^sdk.dir=' android/local.properties; then
        echo "android: pulado, porque não há Android SDK (defina ANDROID_HOME)"
        return
    fi
    (cd android && ./gradlew :app:lintDebug testDebugUnitTest)
}

[ $# -gt 0 ] || set -- core tidy android
for part in "$@"; do
    case "$part" in
        core | tidy | android) ;;
        *) sed -n '2,/^set /{/^#/s/^# \{0,1\}//p;}' "$0" >&2; exit 2 ;;
    esac
done
for part in "$@"; do
    echo "== $part"
    "$part"
done
