"""Check the packed artwork without Blender or a game disc. Run python3 tests/test_baku.py."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/baku"))
from pack import BOUNDS, RECORD, VERTEX, pack_one  # noqa: E402


class Brushwork(unittest.TestCase):
    def packed(self, **attributes):
        vertices = [[0, 0, 0, 0, 1, 0, 127, 60, 20, .5],
                    [1, 0, 1, 0, 1, 0, 128, 62, 20],
                    [0, 1, 1, 0, 1, 0, 120, 55, 18]]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "carving.json"
            path.write_text(json.dumps(dict(vertices=vertices, faces=[[0, 1, 2]], **attributes)))
            return pack_one(path)

    def test_wood_mapping_preserves_geometry_and_paint(self):
        old = self.packed()
        packed = self.packed(grain=[[1, 0, .5], [0, 1, 1], [.25, .75, 0]])
        first = RECORD.size + BOUNDS.size
        self.assertEqual(len(old), len(packed))
        self.assertEqual(VERTEX.size, 16)
        self.assertEqual(packed[:first], old[:first])
        for i, (uv, amount) in enumerate([(0x00ff, 128), (0xff00, 255), (0xbf40, 0)]):
            offset = first + VERTEX.size * i
            plain = VERTEX.unpack_from(old, offset)
            wood = VERTEX.unpack_from(packed, offset)
            self.assertEqual((plain[3], plain[-1]), (0, 255))
            self.assertEqual((wood[3], wood[-1]), (uv, amount))
            self.assertEqual(wood[:3] + wood[4:-1], plain[:3] + plain[4:-1])
        self.assertEqual(old[-6:], packed[-6:])

    def test_grain_requires_one_valid_uv_and_strength_per_vertex(self):
        for sample in ([], [[0, 0, 1]], [[0, 0]] * 3, [[1, 1, -1]] * 3, [[1.01, 0, 1]] * 3,
                       [[0, float("nan"), 1]] * 3, [[True, 0, 1]] * 3, [None] * 3):
            with self.subTest(sample=sample), self.assertRaisesRegex(ValueError, "grain"):
                self.packed(grain=sample)


if __name__ == "__main__":
    unittest.main()
