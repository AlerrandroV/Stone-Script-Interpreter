#!/bin/sh
# Installs a game made inside the app (GameBuilderTest.versionsForTheWorkflow)
# on the running emulator, then its next version over it: Android must take
# it as an update, and the game must still find what it had stored.
# Usage: test-built-game.sh output-folder version1.apk version2.apk
set -u
out=$1
pkg=io.github.mindstone.game.jogo_do_celular
mkdir -p "$out"

# Opens the game and waits for a line in its storage.
stores() {
    adb shell am start -S -W -n "$pkg/io.github.alerrandrov.mindstone.MainActivity" || return 1
    for _ in $(seq 1 30); do
        adb shell run-as "$pkg" cat files/storage/bundle__main.ss.txt 2>/dev/null | tr -d '\r' > "$out/dados.txt"
        if grep -q "$1" "$out/dados.txt" && grep -q "$2" "$out/dados.txt"; then return 0; fi
        sleep 1
    done
    return 1
}

fail() {
    echo "::error::$1 (see $out)"
    cat "$out/dados.txt" 2>/dev/null
    adb uninstall "$pkg" > /dev/null
    exit 1
}

adb install "$2" || fail "the game made in the app did not install"
stores dado 41 || fail "the first version did not run"
adb install -r "$3" || fail "the second version did not install over the first"
stores lido 42 || fail "the second version did not find what the first one stored"
grep -q dado "$out/dados.txt" || fail "the update lost data"
adb uninstall "$pkg" > /dev/null
echo "the game made in the app was installed, updated and kept its data"
