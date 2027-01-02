#!/usr/bin/env python3
"""Turns a map of a WAD into StoneScript modules for examples/freedoom.

    tools/freedoom.py freedoom1.wad E1M1 OUT_DIR

Written from the public description of the format. Of the pictures only the
light of each point is kept: see docs/superpowers/specs/2027-01-02-freedoom-design.md.
"""
import struct
import sys
from pathlib import Path

LUMPS = {"THINGS": "<5h", "LINEDEFS": "<7h", "SIDEDEFS": "<2h8s8s8sh", "VERTEXES": "<2h",
         "SEGS": "<6h", "SSECTORS": "<2H", "NODES": "<12h2H", "SECTORS": "<2h8s8s3h"}


def text(raw):
    return raw.split(b"\0")[0].decode("latin1").upper()


class Wad:
    def __init__(self, data):
        self.data = data
        kind, count, start = struct.unpack_from("<4sii", data)
        if kind not in (b"IWAD", b"PWAD"):
            raise ValueError("not a WAD file")
        self.lumps = [(text(name), at, size) for at, size, name in struct.iter_unpack("<ii8s", data[start:start + 16 * count])]

    def index(self, name):
        return next(i for i in range(len(self.lumps) - 1, -1, -1) if self.lumps[i][0] == name)

    def at(self, i):
        _, at, size = self.lumps[i]
        return self.data[at:at + size]

    def get(self, name):
        return self.at(self.index(name))

    def table(self, level, name):
        i = self.index(level)
        i = next(k for k in range(i + 1, i + 11) if self.lumps[k][0] == name)
        return [tuple(text(v) if isinstance(v, bytes) else v for v in row)
                for row in struct.iter_unpack(LUMPS[name], self.at(i))]


def picture(raw):
    """Columns of palette numbers; None where there is nothing."""
    w, h, _, _ = struct.unpack_from("<4h", raw)
    columns = []
    for at in struct.unpack_from("<%dI" % w, raw, 8):
        column = [None] * h
        while raw[at] != 255:
            top, size = raw[at], raw[at + 1]
            for k in range(size):
                if top + k < h:
                    column[top + k] = raw[at + 3 + k]
            at += size + 4
        columns.append(column)
    return columns


def textures(wad):
    """Name -> (width, height, patches) of each wall picture."""
    raw = wad.get("PNAMES")
    names = [text(raw[4 + 8 * i:12 + 8 * i]) for i in range(struct.unpack_from("<i", raw)[0])]
    found = {}
    for lump in ("TEXTURE1", "TEXTURE2"):
        if not any(name == lump for name, _, _ in wad.lumps):
            continue
        raw = wad.get(lump)
        for at in struct.unpack_from("<%di" % struct.unpack_from("<i", raw)[0], raw, 4):
            name, _, w, h, _, count = struct.unpack_from("<8sihhih", raw, at)
            patches = [struct.unpack_from("<5h", raw, at + 22 + 10 * k)[:3] for k in range(count)]
            found.setdefault(text(name), (w, h, [(x, y, names[p]) for x, y, p in patches]))
    return found


def compose(wad, texture):
    w, h, patches = texture
    columns = [[None] * h for _ in range(w)]
    for x, y, name in patches:
        for i, column in enumerate(picture(wad.get(name))):
            if 0 <= x + i < w:
                for k, v in enumerate(column):
                    if v is not None and 0 <= y + k < h:
                        columns[x + i][y + k] = v
    return columns


SHADES = "abcdefghijklmnop"  # light from 0 to 15


def shrink(columns, light, w, h):
    """The light of each point of a w x h version, row by row."""
    sw, sh = len(columns), len(columns[0])
    out = []
    for y in range(h):
        for x in range(w):
            spot = [columns[i][j] for i in range(x * sw // w, max((x + 1) * sw // w, x * sw // w + 1))
                    for j in range(y * sh // h, max((y + 1) * sh // h, y * sh // h + 1))]
            spot = [light[v] for v in spot if v is not None]
            out.append(sum(spot) / len(spot) if spot else 0)
    return out


def shades(values):
    """Spreads the lights of one picture over the whole range: its drawing has to show in dots."""
    order = sorted(values)
    low, high = order[len(order) // 20], order[-1 - len(order) // 20]
    if high - low < 6:
        return SHADES[9] * len(values)
    return "".join(SHADES[max(0, min(15, round((v - low) / (high - low) * 15)))] for v in values)


def tone(columns, palette):
    """Which of the six colours of the game goes with a picture."""
    seen = [palette[v] for column in columns for v in column if v is not None] or [(0, 0, 0)]
    r, g, b = (sum(c[i] for c in seen) / len(seen) for i in range(3))
    high, low = max(r, g, b), min(r, g, b)
    if high - low < high * 0.16:
        return 0  # grey
    if high == b:
        return 3  # blue
    if high == g:
        return 2  # green
    if g < (r + b) / 2 * 0.8:
        return 4  # red
    return 5 if high > 130 else 1  # yellow, or brown


def rows(values, w):
    """In short texts: StoneScript counts letters from the start of a text."""
    return ", ".join('"%s"' % values[i:i + w] for i in range(0, len(values), w))


def numbers(name, rows):
    return "var %s = [%s]\n" % (name, ", ".join(str(v) for row in rows for v in row))


def export(wad, level):
    """The two modules: the map and the pictures it uses."""
    palette = wad.get("PLAYPAL")[:768]  # only to know how light each number is, and its tone
    palette = list(struct.iter_unpack("3B", palette))
    light = [(r * 30 + g * 59 + b * 11) / 100 for r, g, b in palette]
    sides, sectors = wad.table(level, "SIDEDEFS"), wad.table(level, "SECTORS")
    walls = sorted({name for side in sides for name in side[2:5] if name != "-"} | {"SKY1"})
    flats = sorted({name for sector in sectors for name in sector[2:4]} - {"F_SKY1"})
    wall = {name: i for i, name in enumerate(walls)} | {"-": -1}
    flat = {name: i for i, name in enumerate(flats)} | {"F_SKY1": -1}
    known = textures(wad)

    game = "// %s do Freedoom, convertida por tools/freedoom.py. Ver LICENCA.txt.\n" % level
    game += "var CEU = %d\n" % wall["SKY1"]
    game += numbers("VERTICES", wad.table(level, "VERTEXES"))
    game += numbers("LINHAS", wad.table(level, "LINEDEFS"))
    game += numbers("LADOS", [(s[0], s[1], wall[s[2]], wall[s[3]], wall[s[4]], s[5]) for s in sides])
    game += numbers("SETORES", [(s[0], s[1], flat[s[2]], flat[s[3]], s[4], s[5], s[6]) for s in sectors])
    game += numbers("SEGS", wad.table(level, "SEGS"))
    game += numbers("FOLHAS", wad.table(level, "SSECTORS"))
    game += numbers("NOS", wad.table(level, "NODES"))
    game += numbers("COISAS", wad.table(level, "THINGS"))

    art = "// Texturas do Freedoom, só a luz de cada ponto. Ver LICENCA.txt.\n"
    art += "var PAREDES = []\nvar PISOS = []\n"
    for name in walls:
        w, h, _ = known[name]
        sw, sh = max(w // 2, 1), max(h // 2, 1)
        columns = compose(wad, known[name])
        art += "PAREDES.Add([%d, %d, %d, %s])\n" % (sw, sh, tone(columns, palette), rows(shades(shrink(columns, light, sw, sh)), sw))
    for name in flats:
        raw = wad.get(name)
        columns = [[raw[y * 64 + x] for y in range(64)] for x in range(64)]
        art += "PISOS.Add([32, 32, %d, %s])\n" % (tone(columns, palette), rows(shades(shrink(columns, light, 32, 32)), 32))
    return game, art


def main(args):
    if len(args) != 3:
        sys.exit(__doc__)
    game, art = export(Wad(Path(args[0]).read_bytes()), args[1].upper())
    out = Path(args[2])
    out.mkdir(parents=True, exist_ok=True)
    (out / "mapa.ss").write_text(game, encoding="utf-8")
    (out / "arte.ss").write_text(art, encoding="utf-8")


if __name__ == "__main__":
    main(sys.argv[1:])
