"""cvtt.texture's command line (asset processing's contract, version 2): the tool writes a KTX 2.0 file for an entry
to compress, creates --keep for one to keep, and for a failure prints why and writes neither.

    python3 -B test_texture_tool.py <gyo_cvtt_texture_tool> <a 16 by 8 PNG> <a 6 by 8 PNG>
"""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

TOOL, PNG_16X8, PNG_6X8 = (Path(argument) for argument in sys.argv[1:4])
KTX2_IDENTIFIER = b"\xabKTX 20\xbb\r\n\x1a\n"


class TextureToolTests(unittest.TestCase):
    def run_tool(self, source, settings):
        work = Path(self.work.name)
        (work / "settings.json").write_text(json.dumps(settings), encoding="utf-8")
        paths = {name: work / name for name in ("output", "output-settings.json", "dependencies.json", "keep")}
        done = subprocess.run([str(TOOL), "--process", "--input", str(source), "--settings", str(work / "settings.json"),
                               "--output", str(paths["output"]), "--output-settings", str(paths["output-settings.json"]),
                               "--dependencies", str(paths["dependencies.json"]), "--keep", str(paths["keep"])],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        return done, paths

    def setUp(self):
        self.work = tempfile.TemporaryDirectory(prefix="gyo-cvtt-tool-")
        self.addCleanup(self.work.cleanup)

    def test_an_entry_to_compress_is_written_as_ktx2(self):
        done, paths = self.run_tool(PNG_16X8, {"compress": True, "mipmaps": True})
        self.assertEqual(done.returncode, 0, done.stdout)
        self.assertEqual(paths["output"].read_bytes()[:12], KTX2_IDENTIFIER)
        for name in ("keep", "output-settings.json", "dependencies.json"):
            self.assertFalse(paths[name].exists(), name)

    def test_an_entry_to_keep_creates_keep(self):
        done, paths = self.run_tool(PNG_16X8, {"colorSpace": "linear"})
        self.assertEqual(done.returncode, 0, done.stdout)
        self.assertTrue(paths["keep"].exists())
        self.assertFalse(paths["output"].exists())

    def test_a_failure_says_why_and_writes_nothing(self):
        done, paths = self.run_tool(PNG_6X8, {"compress": True})
        self.assertEqual(done.returncode, 1)
        self.assertIn(b"NotWholeBlocks", done.stdout)
        self.assertIn(b"6x8", done.stdout)
        self.assertFalse(paths["output"].exists())
        self.assertFalse(paths["keep"].exists())

    def test_an_unknown_argument_is_refused(self):
        done = subprocess.run([str(TOOL), "--process", "--quality", "9"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              timeout=60)
        self.assertEqual(done.returncode, 1)
        self.assertIn(b"unknown argument --quality", done.stdout)


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1])
