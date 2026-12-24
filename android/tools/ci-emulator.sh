#!/bin/sh
# What the workflow runs on each emulator, from android/. Everything runs
# even after a failure, so one run shows all that is wrong. ../tests-failed
# says that the emulator worked and some test did not pass.
failed() { touch ../tests-failed; }

# leaveApksInstalledAfterRun keeps the app, and so its screenshots, after the tests.
./gradlew --no-daemon connectedDebugAndroidTest \
    -Pandroid.injected.androidTest.leaveApksInstalledAfterRun=true || failed
sh tools/collect-screenshots.sh .. || failed
sh tools/test-game-apk.sh ../game-apk ../game.apk io.github.mindstone.game.teste_android \
    ../game2.apk io.github.mindstone.game.outro_jogo || failed
sh tools/test-built-game.sh ../game-apk ../screenshots/gerado-1.apk ../screenshots/gerado-2.apk || failed
rm -f ../screenshots/gerado-*.apk
# A PC opens the key's copy as android/README.md says. A key made for the test.
openssl pkcs12 -in ../screenshots/chave-de-teste.p12 -passin pass:senha-boa-1 -nodes -legacy 2>&1 \
    | grep -q "BEGIN PRIVATE KEY" || { echo "::error::openssl did not open the key's copy"; failed; }
rm -f ../screenshots/chave-de-teste.p12
adb logcat -d > ../logcat.txt || true
test ! -f ../tests-failed
