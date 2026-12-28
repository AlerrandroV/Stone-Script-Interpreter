#!/usr/bin/env python3
"""Makes the PNGs that test_image reads, one of each kind, and what another
reader (Pillow) sees in them: name, size and the pixels as AARRGGBB."""
import pathlib, struct, zlib
from PIL import Image

HERE = pathlib.Path(__file__).parent
W, H = 9, 7
ADAM7 = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def rows(sample, bits, channels, xs, ys):
    """Packs the samples and filters each row, a different way each time."""
    out, before = b"", None
    bpp = max(1, bits * channels // 8)
    for n, y in enumerate(ys):
        value = "".join(format(v, f"0{bits}b") for x in xs for v in sample(x, y))
        value += "0" * (-len(value) % 8)
        line = bytes(int(value[i:i + 8], 2) for i in range(0, len(value), 8))
        up = before or bytes(len(line))
        kind = n % 5
        got = bytearray()
        for i, v in enumerate(line):
            a = line[i - bpp] if i >= bpp else 0
            b = up[i]
            c = up[i - bpp] if i >= bpp else 0
            p = a + b - c
            paeth = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
            got.append((v - [0, a, b, (a + b) // 2, paeth][kind]) & 255)
        out += bytes([kind]) + bytes(got)
        before = line
    return out


def png(name, color, bits, sample, extra=b"", interlaced=False):
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color]
    if interlaced:
        data = b"".join(rows(sample, bits, channels, range(x0, W, dx), range(y0, H, dy))
                        for x0, y0, dx, dy in ADAM7 if x0 < W and y0 < H)
    else:
        data = rows(sample, bits, channels, range(W), range(H))
    packed = zlib.compress(data, 9)
    (HERE / name).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, bits, color, 0, 0, interlaced)) + extra
                              + chunk(b"IDAT", packed[:20]) + chunk(b"IDAT", packed[20:]) + chunk(b"IEND", b""))


def rgb(x, y):
    return (x * 28, y * 36, (x * y * 5) % 256)


palette = chunk(b"PLTE", bytes(v for i in range(16) for v in (i * 17, 255 - i * 9, i * i)))
png("rgb.png", 2, 8, rgb)
png("rgba.png", 6, 8, lambda x, y: rgb(x, y) + ((x * 31 + y) % 256,))
png("rgba-entrelacado.png", 6, 8, lambda x, y: rgb(x, y) + ((x * 31 + y) % 256,), interlaced=True)
png("rgb16.png", 2, 16, lambda x, y: tuple(v * 257 for v in rgb(x, y)))
png("cinza.png", 0, 8, lambda x, y: (x * 20 + y,))
png("cinza-alfa.png", 4, 8, lambda x, y: (x * 20 + y, y * 40))
png("preto-e-branco.png", 0, 1, lambda x, y: ((x + y) % 2,))
png("paleta4.png", 3, 4, lambda x, y: ((x + y) % 16,), palette + chunk(b"tRNS", bytes([0, 90, 200])))
png("paleta2-entrelacado.png", 3, 2, lambda x, y: ((x + y) % 4,), palette, interlaced=True)
png("cor-transparente.png", 2, 8, lambda x, y: (1, 2, 3) if x == y else rgb(x, y), chunk(b"tRNS", struct.pack(">HHH", 1, 2, 3)))

lines = []
for f in sorted(HERE.glob("*.png")):
    im = Image.open(f)
    if im.mode in ("1", "L", "LA", "P", "RGB", "RGBA"):
        im = im.convert("RGBA")
    lines.append(f"{f.name} {im.width} {im.height} " + " ".join("%02x%02x%02x%02x" % (a, r, g, b) for r, g, b, a in im.getdata()))
(HERE / "esperado.txt").write_text("\n".join(lines) + "\n")
