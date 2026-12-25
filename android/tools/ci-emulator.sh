#!/bin/sh
# What the workflow runs on each emulator, from android/. Everything runs
# even after a failure, so one run shows all that is wrong. ../tests-failed
# says that the emulator worked and some test did not pass.
failed() { touch ../tests-failed; }

# Written as it happens: a run that hangs still tells in which test it was.
adb logcat > ../logcat.txt 2>/dev/null &
logcat=$!

# leaveApksInstalledAfterRun keeps the app, and so its screenshots, after the tests.
# They take under 20 minutes; a hung one must not use up the whole job.
code=0
# QUIT makes Java say what each thread was doing. Only :app has tests; :game
# is not even installable by itself.
timeout -s QUIT -k 60 25m ./gradlew --no-daemon :app:connectedDebugAndroidTest \
    -Pandroid.injected.androidTest.leaveApksInstalledAfterRun=true || code=$?
if [ $code != 0 ]; then failed; fi
if [ $code = 124 ] || [ $code = 137 ]; then
    echo "::error::the UI tests did not finish; last one: $(grep 'TestRunner: started' ../logcat.txt | tail -1)"
    mkdir -p ../screenshots
    timeout 30 adb exec-out screencap -p > ../screenshots/travou.png || true
fi
sh tools/collect-screenshots.sh .. || failed
sh tools/test-game-apk.sh ../game-apk ../game.apk io.github.mindstone.game.teste_android "Teste Android" \
    ../game2.apk io.github.mindstone.game.outro_jogo "Outro jogo" || failed
sh tools/test-built-game.sh ../game-apk ../screenshots/gerado-1.apk ../screenshots/gerado-2.apk || failed
rm -f ../screenshots/gerado-*.apk
echo "=== Back in a game made before its fix (should fail on Android 12 and later)"
if sh tools/test-game-apk.sh ../game-apk/sem-correcao ../unfixed.apk io.github.mindstone.game.sem_correcao "Sem correcao"; then
    echo "=== before the fix: passed"
else
    echo "=== before the fix: failed"
fi
adb uninstall io.github.mindstone.game.sem_correcao || true
echo "=== update of a game made by 0.1.0.59"
sh tools/test-built-game.sh ../game-apk/antigo ../old1.apk ../old2.apk || failed
# A PC opens the key's copy as android/README.md says. A key made for the test.
openssl pkcs12 -in ../screenshots/chave-de-teste.p12 -passin pass:senha-boa-1 -nodes -legacy 2>&1 \
    | grep -q "BEGIN PRIVATE KEY" || { echo "::error::openssl did not open the key's copy"; failed; }
rm -f ../screenshots/chave-de-teste.p12
# git itself finds nothing wrong in a history made by the app.
app_git() { git -c safe.directory='*' -C ../screenshots/projeto-com-git "$@"; }
if ! app_git fsck --strict || [ -n "$(app_git status --porcelain)" ] || [ "$(app_git log --oneline | wc -l)" != 3 ]; then
    echo "::error::the history made by the app is not as expected"
    app_git status --short || true
    app_git log --oneline || true
    failed
fi
rm -rf ../screenshots/projeto-com-git
kill $logcat || true
test ! -f ../tests-failed
