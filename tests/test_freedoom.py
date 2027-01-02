"""tools/freedoom.py, with a small WAD made here."""
import re
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import freedoom  # noqa: E402


def name(text):
    return text.encode().ljust(8, b"\0")


def patch():
    """2 x 4: the first column goes from dark to light, and the second a hole in the middle."""
    columns = [bytes([0, 4, 0, 1, 1, 2, 2, 0, 255]), bytes([0, 1, 0, 2, 0, 3, 1, 0, 2, 0, 255])]
    at = 8 + 4 * len(columns)
    head = struct.pack("<4h", 2, 4, 1, 3)
    for column in columns:
        head += struct.pack("<I", at)
        at += len(column)
    return head + b"".join(columns)


def texture(text, patches):
    return struct.pack("<8sihhih", name(text), 0, 4, 4, 0, len(patches)) + b"".join(
        struct.pack("<5h", x, y, which, 1, 0) for x, y, which in patches)


def wad(**changes):
    sky, wall = texture("SKY1", [(0, 0, 0)]), texture("WALL", [(0, 0, 0), (2, 0, 0)])
    lumps = {
        "PLAYPAL": bytes([0, 0, 0, 90, 60, 30, 200, 130, 60]) + bytes(768 - 9),
        "PNAMES": struct.pack("<i", 1) + name("patch"),
        "TEXTURE1": struct.pack("<3i", 2, 12, 12 + len(sky)) + sky + wall,
        "PATCH": patch(),
        "FLOOR": bytes([1, 2] * 2048),
        "E1M1": b"",
        "THINGS": struct.pack("<5h", 10, -20, 90, 1, 7),
        "LINEDEFS": struct.pack("<7h", 0, 1, 1, 0, 0, 0, -1),
        "SIDEDEFS": struct.pack("<2h8s8s8sh", 3, 4, name("-"), name("-"), name("wall"), 0),
        "VERTEXES": struct.pack("<4h", 0, 0, 64, -32768),
        "SEGS": struct.pack("<6h", 0, 1, 0, 0, 0, 0),
        "SSECTORS": struct.pack("<2H", 1, 0),
        "NODES": struct.pack("<12h2H", *range(12), 32768, 32769),
        "SECTORS": struct.pack("<2h8s8s3h", 0, 128, name("FLOOR"), name("F_SKY1"), 160, 0, 5),
    } | changes
    body, entries = b"", b""
    for key, data in lumps.items():
        entries += struct.pack("<ii8s", 12 + len(body), len(data), name(key))
        body += data
    return struct.pack("<4sii", b"IWAD", len(lumps), 12 + len(body)) + body + entries


class Convert(unittest.TestCase):
    def setUp(self):
        self.map, self.art = freedoom.export(freedoom.Wad(wad()), "E1M1")

    def test_map(self):
        self.assertIn("var VERTICES = [0, 0, 64, -32768]\n", self.map)
        self.assertIn("var COISAS = [10, -20, 90, 1, 7]\n", self.map)
        self.assertIn("var CEU = 0\n", self.map)
        self.assertIn("var LADOS = [3, 4, -1, -1, 1, 0]\n", self.map)  # WALL is the second picture
        self.assertIn("var SETORES = [0, 128, 0, -1, 160, 0, 5]\n", self.map)  # the sky has no flat
        self.assertIn("32768, 32769]\n", self.map)  # the leaves keep their high bit

    def test_art(self):
        lines = self.art.splitlines()
        colours = re.findall(r"#[0-9a-f]{6}", next(line for line in lines if line.startswith("var CORES")))
        lines = [line for line in lines if "Add" in line]
        self.assertEqual(len(lines), 3)
        # Half of its size, then half of that twice: two rows, one and one.
        size, kept, points = re.fullmatch(r"PAREDES\.Add\(\[(2, 2), \[([\d, ]+)\], (.*)\]\)", lines[1]).groups()
        self.assertEqual([len(t) for t in re.findall(r'"([^"]*)"', points)], [2, 2, 1, 1])
        kept = [colours[int(n)] for n in kept.split(", ")]
        top, bottom = (kept[freedoom.LETTERS.index(t[0])] for t in re.findall(r'"([^"]*)"', points)[:2])
        self.assertLess(int(top[1:3], 16), int(bottom[1:3], 16))  # from dark to light
        self.assertGreater(int(bottom[1:3], 16), int(bottom[5:7], 16))  # and brown stays brown
        self.assertEqual(len(re.findall(r'"([^"]*)"', lines[2])), 32 + 16 + 8)

    def test_simple_walls(self):
        grey, light, red = (80, 80, 80), (96, 96, 96), (200, 0, 0)
        points = [light if (x + y) % 3 == 0 else grey for y in range(16) for x in range(16)]
        points[5 * 16 + 5] = red  # a grain
        for y in range(8, 14):
            points[y * 16 + 2:y * 16 + 12] = [red] * 10  # and a mark
        flat = freedoom.simple(points, 16, 16)
        self.assertEqual(len(set(flat)), 2)
        self.assertEqual(flat[11 * 16 + 6], red)
        self.assertEqual(flat[5 * 16 + 5], flat[0])

    def test_figures(self):
        colours = [(10, 10, 10), (100, 0, 0), (200, 200, 0)]
        name, w, h, left, top, points = freedoom.figure(freedoom.Wad(wad(TROOA2A8=patch())), "TROOA2", colours, 1)
        self.assertEqual((name, w, h, left, top), ("TROOA2", 2, 4, 1, 3))
        self.assertEqual(points, [(100, 0, 0), (200, 200, 0), (100, 0, 0), None, (200, 200, 0), None, (200, 200, 0), (200, 200, 0)])
        half = freedoom.figure(freedoom.Wad(wad(TROOA2A8=patch())), "TROOA2", colours, 0.5)
        self.assertEqual(half[1:3], (1, 2))
        self.assertIsNone(freedoom.figure(freedoom.Wad(wad()), "TROOA2", colours, 1))
        art = freedoom.export(freedoom.Wad(wad(POSSA1=patch())), "E1M1")[1]
        self.assertRegex(art, r'FIGURAS\.Add\(\["POSSA1", 1, 2, 0, 2, \[[\d, ]+\], "."(, "."){1}\]\)')

    def test_common_colours(self):
        count = {(0, 0, 0): 5, (8, 0, 0): 1, (248, 248, 248): 4, (248, 0, 0): 2}
        self.assertEqual(sorted(freedoom.common(count, 9)), sorted(count))  # never more than there are
        self.assertEqual(sorted(freedoom.common(count, 3)), [(1, 0, 0), (248, 0, 0), (248, 248, 248)])

    def test_picture_with_a_hole(self):
        self.assertEqual(freedoom.picture(patch()), [[1, 1, 2, 2], [2, None, None, 2]])

    def test_writes_modules(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "a.wad"
            source.write_bytes(wad())
            freedoom.main([str(source), "e1m1", folder + "/out"])
            self.assertEqual(sorted(p.name for p in (Path(folder) / "out").iterdir()), ["arte.ss", "mapa.ss"])

    def test_refuses_another_file(self):
        with self.assertRaisesRegex(ValueError, "not a WAD"):
            freedoom.Wad(b"PK\3\4" + bytes(20))


if __name__ == "__main__":
    unittest.main()
