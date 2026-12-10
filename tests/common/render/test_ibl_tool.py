"""render.ibl's command line (asset processing's contract, version 2): the tool bakes a recipe's map of the sky beside
it into a KTX 2.0 file and lists the sky as a dependency; for a failure it prints why and writes nothing; --keep is
never made.

    python3 -B test_ibl_tool.py <gyo_ibl_tool>
"""
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

TOOL = Path(sys.argv[1])
KTX2_IDENTIFIER = b"\xabKTX 20\xbb\r\n\x1a\n"


def write_hdr(path, width, height, colour):
    """A flat (not run-length) Radiance HDR file of one colour."""
    largest = max(colour)
    mantissa, exponent = math.frexp(largest)
    scale = mantissa * 256.0 / largest
    texel = bytes(int(c * scale) for c in colour) + bytes([exponent + 128])
    header = f"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y {height} +X {width}\n".encode("ascii")
    path.write_bytes(header + texel * (width * height))


class IblToolTests(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.TemporaryDirectory(prefix="gyo-ibl-tool-")
        self.addCleanup(self.work.cleanup)
        self.root = Path(self.work.name)
        (self.root / "sky").mkdir()
        write_hdr(self.root / "sky" / "sky.hdr", 32, 16, (0.5, 1.0, 2.0))

    def run_tool(self, recipe):
        source = self.root / "sky" / "sky_map.ibl"
        source.write_text(json.dumps(recipe), encoding="utf-8")
        (self.root / "settings.json").write_text("{}", encoding="utf-8")
        paths = {name: self.root / name for name in ("output", "output-settings.json", "dependencies.json", "keep")}
        done = subprocess.run([str(TOOL), "--process", "--input", str(source), "--settings", str(self.root / "settings.json"),
                               "--output", str(paths["output"]), "--output-settings", str(paths["output-settings.json"]),
                               "--dependencies", str(paths["dependencies.json"]), "--keep", str(paths["keep"])],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        return done, paths

    def test_a_recipe_is_baked_into_a_cube_and_its_sky_is_a_dependency(self):
        done, paths = self.run_tool({"source": "sky.hdr", "map": "specular"})
        self.assertEqual(done.returncode, 0, done.stdout)
        ktx2 = paths["output"].read_bytes()
        self.assertEqual(ktx2[:12], KTX2_IDENTIFIER)
        vk_format, _, width, height, _, layers, faces, levels = struct.unpack_from("<8I", ktx2, 12)
        self.assertEqual((vk_format, width, height, layers, faces, levels), (97, 8, 8, 0, 6, 4))
        dependencies = json.loads(paths["dependencies.json"].read_text(encoding="utf-8"))
        self.assertEqual(dependencies["version"], 1)
        self.assertEqual([Path(f).resolve() for f in dependencies["files"]], [(self.root / "sky" / "sky.hdr").resolve()])
        for name in ("keep", "output-settings.json"):
            self.assertFalse(paths[name].exists(), name)

    def test_a_failure_says_why_and_writes_nothing(self):
        done, paths = self.run_tool({"source": "sky.hdr", "map": "sky", "size": 12})
        self.assertEqual(done.returncode, 1)
        self.assertIn(b"NotPowerOfTwo", done.stdout)
        done, paths = self.run_tool({"source": "missing.hdr", "map": "sky"})
        self.assertEqual(done.returncode, 1)
        self.assertIn(b"missing.hdr", done.stdout)
        done, paths = self.run_tool({"source": "sky.hdr", "map": "glossy"})
        self.assertEqual(done.returncode, 1)
        self.assertIn(b"BadRecipe", done.stdout)
        for name in ("output", "keep", "dependencies.json"):
            self.assertFalse(paths[name].exists(), name)


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1])
