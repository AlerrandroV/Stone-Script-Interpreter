#!/bin/sh
# Checks the app that `mindstone build` turns into games: only the player,
# with two engines for each processor, and what an installed game needs to
# keep working when a newer one takes its place.
# Usage: check-game-base.sh base.apk ABI [ABI...]
set -u
apk=$1
shift
: "${ANDROID_HOME:?}"
[ -f "$apk" ] || { echo "check-game-base: $apk does not exist"; exit 1; }
aapt2="$(ls -d "$ANDROID_HOME"/build-tools/*/ | sort -V | tail -n1)aapt2"
nm="$(ls -d "$ANDROID_HOME"/ndk/*/ | sort -V | tail -n1)toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failed=0
fail() {
    echo "check-game-base: $1"
    failed=1
}

"$aapt2" dump badging "$apk" > "$work/badging" || fail "aapt2 cannot read it"
"$aapt2" dump xmltree --file AndroidManifest.xml "$apk" > "$work/manifest"
# aapt2's badging only lists activities, and this is another name of one.
sed -n '/E: activity-alias/,$p' "$work/manifest" > "$work/alias"
{ grep -q 'name(0x01010003)="io.github.alerrandrov.mindstone.MainActivity"' "$work/alias" &&
    grep -q 'targetActivity(0x01010202)="io.github.alerrandrov.mindstone.GameActivity"' "$work/alias" &&
    grep -q '"android.intent.category.LAUNCHER"' "$work/alias"; } ||
    fail "the launcher does not open MainActivity, so icons of installed games would disappear"
grep -q "minSdkVersion:'24'" "$work/badging" || fail "minSdk is not 24"
grep -q "targetSdkVersion:'36'" "$work/badging" || fail "targetSdk is not 36"
[ "$(grep "uses-permission" "$work/badging")" = "uses-permission: name='android.permission.INTERNET'" ] ||
    fail "it asks for more or less than the internet"
grep -q "extractNativeLibs(0x[0-9a-f]*)=true" "$work/manifest" || fail "extractNativeLibs is not true"
grep -q '"mindstone.game_icon"' "$work/manifest" || fail "no place for the game's icon"

unzip -Z1 "$apk" | sort > "$work/files"
for abi in "$@"; do
    echo "lib/$abi/libmindstone_jni.so"
    echo "lib/$abi/libmindstone_lua.so"
done | sort > "$work/libs"
grep '^lib/' "$work/files" | diff "$work/libs" - > "$work/diff" || { fail "not the expected engines:"; cat "$work/diff"; }
if grep -E '^kotlin/|^DebugProbesKt|androidx|^assets/' "$work/files" | grep -vx 'assets/mindstone-runtime.txt'; then
    fail "files that a game does not use"
fi
grep -qx 'assets/mindstone-runtime.txt' "$work/files" || fail "no assets/mindstone-runtime.txt"
unzip -q "$apk" 'lib/*' 'res/*' -d "$work/x"
grep -rlq mindstone-game-icon-v1 "$work/x/res" || fail "the icon's picture has no mark"
for lib in "$work"/x/lib/*/*.so; do
    name=${lib#"$work"/x/}
    "$nm" -D --defined-only "$lib" > "$work/exports" || fail "llvm-nm cannot read $name"
    if grep -v ' T Java_io_github_alerrandrov_mindstone_NativeEngine_' "$work/exports"; then
        fail "$name exports more than the bridge"
    fi
    # The function every game starts with.
    grep -q 'NativeEngine_createBundle$' "$work/exports" || fail "$name does not export the bridge"
    case $name in
        *_jni.so) ! grep -aq 'attempt to compare two' "$lib" || fail "$name has Lua inside" ;;
        *_lua.so) grep -aq 'attempt to compare two' "$lib" || fail "$name has no Lua" ;;
    esac
    ! grep -aq 'mindstone build:' "$lib" || fail "$name has the packer inside"
done
[ "$failed" = 0 ] && echo "check-game-base: ok, $(stat -c %s "$apk") bytes"
exit "$failed"
