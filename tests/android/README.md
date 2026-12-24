`runtime.apk` is a stand-in for the mindstone APK in the `mindstone build`
tests: the compiled AndroidManifest.xml of the app's debug build, a fake
native library and dex, the runtime marker and an old v1 signature that the
build must drop. It does not run on a device; the Android workflow tests the
real APK on emulators.

`make_runtime.py app-debug.apk` makes it again when the app's manifest
changes. `runtime-0.2.apk` is one from before games could have their own
icon.
