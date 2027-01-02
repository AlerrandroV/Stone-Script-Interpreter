"""tools/freedoom.py, with a small WAD made here."""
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
    head = struct.pack("<4h", 2, 4, 0, 0)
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
        # Each picture at half its size, from dark (a) to light (p), and yellow (5).
        lines = [line for line in self.art.splitlines() if "Add" in line]
        self.assertEqual(len(lines), 3)
        self.assertEqual(lines[1], 'PAREDES.Add([2, 2, 5, "aa", "pp"])')
        self.assertRegex(lines[2], r'^PISOS.Add\(\[32, 32, \d, ("[a-p]{32}", ){31}"[a-p]{32}"\]\)$')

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
