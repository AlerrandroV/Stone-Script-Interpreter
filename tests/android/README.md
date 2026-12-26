`runtime.apk` is a stand-in for the mindstone APK in the `mindstone build`
tests: the compiled manifest of the app, some files that only the IDE uses,
and in `assets/mindstone-game.apk` the app that becomes the games, with its
real manifest and icon and fake engines that say which one they are. It does
not run on a device; the Android workflow tests the real APK on emulators.

`make_runtime.py app-debug.apk game-release-unsigned.apk` makes it again when
a manifest changes.

`runtime-59.apk` is one like the 0.1.0.59, from before games had an app of
their own: the whole IDE became the game. `runtime-0.2.apk` is from before
games could have their own icon. Both must keep working.
