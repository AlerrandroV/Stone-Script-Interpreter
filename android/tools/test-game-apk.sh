#!/bin/sh
# Installs a game made with `mindstone build` (from tests/bundle/main.ss) on
# the running emulator and checks that the app opens straight into the game
# and runs it: the script saves "rodou" in its storage on every frame.
# Usage: test-game-apk.sh game.apk package output-folder
set -u
apk=$1
pkg=$2
out=$3
mkdir -p "$out"

adb install -r "$apk" || exit 1
adb shell am start -W -n "$pkg/io.github.alerrandrov.mindstone.MainActivity" || exit 1

ran=0
for _ in $(seq 1 30); do
    if adb shell run-as "$pkg" cat files/storage/bundle__main.ss.txt 2>/dev/null | grep -q rodou; then
        ran=1
        break
    fi
    sleep 1
done
adb exec-out screencap -p > "$out/game-apk.png" || true
adb shell dumpsys activity activities > "$out/activities.txt" || true
adb uninstall "$pkg" > /dev/null || true

if [ "$ran" != 1 ]; then
    echo "::error::the game APK did not run its script (see $out)"
    exit 1
fi
if ! grep -q "$pkg/io.github.alerrandrov.mindstone.GameActivity" "$out/activities.txt"; then
    echo "::error::the game APK did not open the game (see $out/activities.txt)"
    exit 1
fi
echo "game APK ran on the emulator"
