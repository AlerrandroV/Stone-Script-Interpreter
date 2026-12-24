#!/usr/bin/env python3
"""Makes runtime.apk (see README.md) from the app's debug APK: make_runtime.py app-debug.apk"""
import pathlib
import sys
import zipfile

app = zipfile.ZipFile(sys.argv[1])
out = pathlib.Path(__file__).with_name("runtime.apk")
old = zipfile.ZipFile(out)
kept = {n: old.read(n) for n in ("classes.dex", "lib/x86_64/libfake.so", "resources.arsc",
                                 "META-INF/MANIFEST.MF", "META-INF/CERT.RSA")}
icon = next(n for n in app.namelist() if n.startswith("res/") and b"mindstone-game-icon-v1" in app.read(n))
files = {
    "AndroidManifest.xml": app.read("AndroidManifest.xml"),
    "classes.dex": kept["classes.dex"],
    "lib/x86_64/libfake.so": kept["lib/x86_64/libfake.so"],
    "lib/x86_64/libmindstone_jni.so": b"o motor\n",
    "lib/x86_64/libmindstone_git.so": b"o historico dos projetos\n",
    "resources.arsc": kept["resources.arsc"],
    icon: app.read(icon),
    "assets/mindstone-runtime.txt": app.read("assets/mindstone-runtime.txt"),
    "assets/examples/hello.ss": b">exemplo do IDE\n",
    "assets/mindstone-web.html": b"base da pagina web\n",
    "assets/licenses/libgit2.txt": b"licenca\n",
    "META-INF/MANIFEST.MF": kept["META-INF/MANIFEST.MF"],
    "META-INF/CERT.RSA": kept["META-INF/CERT.RSA"],
}
with zipfile.ZipFile(out, "w") as z:
    for name, data in files.items():
        info = zipfile.ZipInfo(name, (1981, 1, 1, 1, 1, 2))
        info.compress_type = zipfile.ZIP_STORED if name.startswith(("lib/", "res/", "resources")) else zipfile.ZIP_DEFLATED
        z.writestr(info, data)
print(out, out.stat().st_size)
