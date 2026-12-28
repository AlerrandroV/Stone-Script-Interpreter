#!/bin/sh
# Installs games made with `mindstone build` (from tests/bundle*/main.ss) on
# the running emulator, all at once and beside the IDE, and checks that each
# app opens straight into its game and runs it: the script saves "rodou" in
# its storage on every frame. A game must not create the IDE's projects nor,
# since these do not use `http`, ask for the internet, and
# Back must close it, so that opening it again starts it over: Android 12 and
# later would leave it stopped behind the home screen.
# There the game is opened by its icon, because Android only does that to what
# the home screen opened; `am start` does not count, whatever its arguments.
# Usage: test-game-apk.sh output-folder game.apk package name [game.apk package name...]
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

sdk=$(adb shell getprop ro.build.version.sdk | tr -d '\r')

# Prints the middle of what the screen shows with this text.
place_of() {
    adb shell uiautomator dump /sdcard/screen.xml > /dev/null 2>&1
    adb exec-out cat /sdcard/screen.xml > "$out/screen.xml"
    python3 -I - "$1" "$out/screen.xml" <<'PY'
import sys, xml.etree.ElementTree as tree
try:
    nodes = tree.parse(sys.argv[2]).iter("node")
except tree.ParseError:
    nodes = []
for n in nodes:
    if sys.argv[1] in (n.get("text"), n.get("content-desc")):
        a, b = n.get("bounds")[1:-1].split("][")
        (x1, y1), (x2, y2) = (map(int, p.split(",")) for p in (a, b))
        print((x1 + x2) // 2, (y1 + y2) // 2)
        break
PY
}

# open_by_icon name: from the home screen, in the list of all apps.
open_by_icon() {
    adb shell input keyevent KEYCODE_HOME
    sleep 2
    for _ in 1 2 3 4 5; do
        adb shell input swipe 540 1900 540 600 300
        sleep 2
        place=$(place_of "$1")
        if [ -n "$place" ]; then
            adb shell input tap $place
            return 0
        fi
    done
    return 1
}

packages=
: > "$out/names.txt"
while [ $# -ge 3 ]; do
    adb install -r "$1" || fail "$2 did not install"
    packages="$packages $2"
    echo "$2 $3" >> "$out/names.txt"
    shift 3
done

for pkg in $packages; do
    if [ "$sdk" -ge 31 ]; then
        name=$(sed -n "s/^$pkg //p" "$out/names.txt")
        open_by_icon "$name" || {
            adb exec-out screencap -p > "$out/$pkg-icon.png" || true
            fail "the icon of $name is not in the list of apps"
        }
    else
        adb shell am start -W -n "$pkg/io.github.alerrandrov.mindstone.MainActivity" || fail "$pkg did not start"
    fi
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
    if adb shell dumpsys package "$pkg" | grep -q android.permission.INTERNET; then fail "$pkg asks for the internet and does not use it"; fi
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
