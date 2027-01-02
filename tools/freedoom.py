#!/usr/bin/env python3
"""Turns a map of a WAD into StoneScript modules for examples/freedoom.

    tools/freedoom.py freedoom1.wad E1M1 OUT_DIR

Written from the public description of the format. The colours that
come out are those of Freedoom's own pictures, and its palette is not copied:
see docs/superpowers/specs/2027-01-02-freedoom-design.md.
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


LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-"


def vivid(r, g, b):
    """Lighter and stronger: the game has few dots, and two colours in each letter."""
    grey = (r * 30 + g * 59 + b * 11) / 100
    out = []
    for c in (r, g, b):
        v = min(1, (max(0, grey + (c - grey) * 1.4) / 255) ** 0.7 * 1.25)
        out.append(255 * (v * 0.4 + v * v * (3 - 2 * v) * 0.6))  # the middle spreads to both ends
    return tuple(out)


def shrink(columns, colours, w, h):
    """The colour of each point of a w x h version, row by row."""
    sw, sh = len(columns), len(columns[0])
    out = []
    for y in range(h):
        for x in range(w):
            spot = [columns[i][j] for i in range(x * sw // w, max((x + 1) * sw // w, x * sw // w + 1))
                    for j in range(y * sh // h, max((y + 1) * sh // h, y * sh // h + 1))]
            spot = [colours[v] for v in spot if v is not None] or [(0, 0, 0)]
            out.append(tuple(int(sum(c[i] for c in spot) / len(spot)) & 0xF8 for i in range(3)))
    return out


def common(count, size):
    """The colours that stand for all: the widest group is cut in two at its middle, until there are enough."""
    def width(group):
        return max((max(c[i] for c in group) - min(c[i] for c in group), i) for i in range(3))

    groups = [sorted(count)]
    while len(groups) < size:
        widest = max(groups, key=lambda g: width(g)[0] * sum(count[c] for c in g) ** 0.3)
        reach, axis = width(widest)
        if not reach:
            break
        widest.sort(key=lambda c: (c[axis], c))
        half, seen, at = sum(count[c] for c in widest) / 2, 0, 0
        while at < len(widest) - 1 and seen < half:
            seen += count[widest[at]]
            at += 1
        groups.remove(widest)
        groups += [widest[:at], widest[at:]]
    return [tuple(round(sum(c[i] * count[c] for c in g) / sum(count[c] for c in g)) for i in range(3)) for g in groups]


def nearest(colours, c):
    return min(range(len(colours)), key=lambda i: sum((a - b) ** 2 for a, b in zip(colours[i], c)))


def image(levels, palette, near):
    """[w, h, its colours, rows...], in three sizes: whole, half and a quarter."""
    count = {}
    for _, _, points in levels:
        for c in points:
            count[near[c]] = count.get(near[c], 0) + 1
    kept = sorted(count, key=lambda n: (-count[n], n))[:len(LETTERS)]
    letter = {n: LETTERS[nearest([palette[k] for k in kept], palette[n])] for n in count}
    lines = ", ".join(rows("".join(letter[near[c]] for c in points), w) for w, _, points in levels)
    return "[%d, %d, [%s], %s]" % (levels[0][0], levels[0][1], ", ".join(map(str, kept)), lines)


def rows(values, w):
    """In short texts: StoneScript counts letters from the start of a text."""
    return ", ".join('"%s"' % values[i:i + w] for i in range(0, len(values), w))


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

    pictures = [(compose(wad, known[name]), known[name][0] // 2, known[name][1] // 2) for name in walls]
    for name in flats:
        raw = wad.get(name)
        pictures.append(([[raw[y * 64 + x] for y in range(64)] for x in range(64)], 32, 32))
    pictures = [[(w, h, shrink(columns, colours, w, h)) for w, h in ((max(w >> n, 1), max(h >> n, 1)) for n in range(3))]
                for columns, w, h in pictures]
    count = {}
    for levels in pictures:
        for _, _, points in levels:
            for c in points:
                count[c] = count.get(c, 0) + 1
    palette = common(count, 256)
    near = {c: nearest(palette, c) for c in count}

    art = "// Texturas do Freedoom. As cores são as das imagens dele. Ver LICENCA.txt.\n"
    art += "var CORES = [%s]\n" % ", ".join('"#%02x%02x%02x"' % c for c in palette)
    art += "var PAREDES = []\nvar PISOS = []\n"
    for i, levels in enumerate(pictures):
        art += "%s.Add(%s)\n" % ("PAREDES" if i < len(walls) else "PISOS", image(levels, palette, near))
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
