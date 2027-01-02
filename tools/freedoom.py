#!/usr/bin/env python3
"""Turns a map of a WAD into StoneScript modules for examples/freedoom.

    tools/freedoom.py freedoom1.wad E1M1 OUT_DIR

Written from the public description of the format. The colours that
come out are those of Freedoom's own pictures, and its palette is not copied:
see docs/superpowers/specs/2027-01-02-freedoom-design.md.
"""
import math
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


def vivid(r, g, b):
    """Lighter and stronger: the game has few dots, and two colours in each letter."""
    grey = (r * 30 + g * 59 + b * 11) / 100
    out = []
    for c in (r, g, b):
        v = min(1, (max(0, grey + (c - grey) * 1.4) / 255) ** 0.7 * 1.25)
        out.append(255 * (v * 0.4 + v * v * (3 - 2 * v) * 0.6))  # the middle spreads to both ends
    return tuple(out)


def main_colour(columns, colours):
    """What most of a picture is: the mean of what is close to its middle tone."""
    def light(c):
        return c[0] * 30 + c[1] * 59 + c[2] * 11

    points = sorted((colours[v] for column in columns for v in column if v is not None), key=light) or [(0, 0, 0)]
    base = points[len(points) // 2]
    near = [c for c in points if max(abs(x - y) for x, y in zip(c, base)) < 50]
    return "#%02x%02x%02x" % tuple(round(sum(c[i] for c in near) / len(near)) for i in range(3))


# How the game draws a wall, by the start of the texture's name; the others are slabs of concrete.
KINDS = (("BIGDOOR DOOR1 DOOR3 EXITDOOR AQDOOR", "porta"), ("SW1 SW2", "botao"),
         ("LITE AQLITE COMPLIT EXITSIGN DOORBLU", "luz"), ("CRAT", "caixa"),
         ("MC AQTILE BROWN1 STONE BRICK", "tijolo"), ("METAL AQMETL AQSUPP SHAWN COMP AQCOMP AQPANL DOORSTOP DOORTRAK PLAT", "metal"),
         ("ASHWALL SP_ROCK ZIMMER CEILVINE A-MUD NUKE SFALL WFALL SKY STEP", "liso"))


def kind(name):
    return next((k for starts, k in KINDS if name.startswith(tuple(starts.split()))), "bloco")


def numbers(name, rows):
    return "var %s = [%s]\n" % (name, ", ".join(str(v) for row in rows for v in row))


def export(wad, level):
    """The two modules: the map and the pictures it uses."""
    colours = [vivid(*c) for c in struct.iter_unpack("3B", wad.get("PLAYPAL")[:768])]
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

    art = "// As paredes e os pisos: a cor principal de cada textura do Freedoom, e como o jogo a desenha.\n"
    art += "// Ver LICENCA.txt.\nvar PAREDES = [%s]\n" % ", ".join(
        '["%s", "%s", %d, %d]' % (main_colour(compose(wad, known[name]), colours), kind(name), *known[name][:2]) for name in walls)
    art += "var PISOS = [%s]\n" % ", ".join('"%s"' % main_colour([wad.get(name)], colours) for name in flats)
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
