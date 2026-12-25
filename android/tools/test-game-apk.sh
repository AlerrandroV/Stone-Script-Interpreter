#!/bin/sh
# Installs games made with `mindstone build` (from tests/bundle*/main.ss) on
# the running emulator, all at once and beside the IDE, and checks that each
# app opens straight into its game and runs it: the script saves "rodou" in
# its storage on every frame. A game must not create the IDE's projects, and
# Back must close it, so that opening it again starts it over: Android 12 and
# later would leave it stopped behind the home screen.
# Usage: test-game-apk.sh output-folder game.apk package [game.apk package...]
set -u
out=$1
shift
ide=io.github.alerrandrov.mindstone.debug
mkdir -p "$out"
failed=0

fail() {
    echo "::error::$1 (see $out)"
    failed=1
}

adb shell pm list packages | tr -d '\r' | grep -qx "package:$ide" || fail "the IDE is not installed beside the games"

packages=
while [ $# -ge 2 ]; do
    adb install -r "$1" || fail "$2 did not install"
    packages="$packages $2"
    shift 2
done

for pkg in $packages; do
    # As the home screen does it: Android treats Back differently then.
    adb shell am start -W -a android.intent.action.MAIN -c android.intent.category.LAUNCHER \
        -n "$pkg/io.github.alerrandrov.mindstone.MainActivity" || fail "$pkg did not start"
    ran=0
    for _ in $(seq 1 30); do
        if adb shell run-as "$pkg" cat files/storage/bundle__main.ss.txt 2>/dev/null | grep -q rodou; then
            ran=1
            break
        fi
        sleep 1
    done
    adb exec-out screencap -p > "$out/$pkg.png" || true
    adb shell dumpsys activity activities > "$out/$pkg-activities.txt" || true
    adb shell run-as "$pkg" ls files | tr -d '\r' > "$out/$pkg-files.txt" || true
    [ "$ran" = 1 ] || fail "$pkg did not run its script"
    grep -q "$pkg/io.github.alerrandrov.mindstone.GameActivity" "$out/$pkg-activities.txt" || fail "$pkg did not open the game"
    if grep -qx projects "$out/$pkg-files.txt"; then fail "$pkg created the IDE's projects"; fi
    adb shell input keyevent KEYCODE_BACK
    closed=0
    for _ in $(seq 1 10); do
        sleep 1
        adb shell dumpsys activity activities > "$out/$pkg-after-back.txt" || true
        if ! grep -q "Hist .*$pkg/io.github.alerrandrov.mindstone" "$out/$pkg-after-back.txt"; then
            closed=1
            break
        fi
    done
    [ "$closed" = 1 ] || fail "Back did not close $pkg"
done

for pkg in $packages; do
    adb uninstall "$pkg" > /dev/null || true
done
[ "$failed" = 0 ] && echo "the game APKs ran on the emulator:$packages"
exit "$failed"
