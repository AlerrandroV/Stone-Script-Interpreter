#!/usr/bin/env python3
"""Makes runtime.apk (see README.md): make_runtime.py app-debug.apk game-release-unsigned.apk"""
import io
import pathlib
import sys
import zipfile


def write(out, files):
    with zipfile.ZipFile(out, "w") as z:
        for name, data in files.items():
            info = zipfile.ZipInfo(name, (1981, 1, 1, 1, 1, 2))
            stored = name.startswith(("res/", "resources")) or name.endswith("git.so")
            info.compress_type = zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED
            z.writestr(info, data)


app, game = (zipfile.ZipFile(p) for p in sys.argv[1:3])
icon = next(n for n in game.namelist() if n.startswith("res/") and b"mindstone-game-icon-v1" in game.read(n))
base = io.BytesIO()
write(base, {
    "AndroidManifest.xml": game.read("AndroidManifest.xml"),
    "classes.dex": b"dex do jogo\n",
    "lib/arm64-v8a/libmindstone_jni.so": b"arm64 sem Lua\n" * 9,
    "lib/arm64-v8a/libmindstone_lua.so": b"arm64 com Lua\n" * 9,
    "lib/armeabi-v7a/libmindstone_jni.so": b"arm sem Lua\n" * 9,
    "lib/armeabi-v7a/libmindstone_lua.so": b"arm com Lua\n" * 9,
    "resources.arsc": game.read("resources.arsc"),
    icon: game.read(icon),
    "assets/mindstone-runtime.txt": game.read("assets/mindstone-runtime.txt"),
})
out = pathlib.Path(__file__).with_name("runtime.apk")
write(out, {
    "AndroidManifest.xml": app.read("AndroidManifest.xml"),
    "classes.dex": b"dex da IDE\n",
    "lib/arm64-v8a/libmindstone_jni.so": b"o motor da IDE\n",
    "lib/arm64-v8a/libmindstone_git.so": b"o historico dos projetos\n",
    "assets/examples/hello.ss": b">exemplo do IDE\n",
    "assets/mindstone-web.html": b"base da pagina web\n",
    "assets/mindstone-game.apk": base.getvalue(),
})
print(out, out.stat().st_size)
