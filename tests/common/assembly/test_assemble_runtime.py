"""Exercise content staging independently of CMake and CI."""
import json
from pathlib import Path
import sys
import unittest
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build"))
from workspace import TemporaryDirectory
from assemble_runtime import assemble

class AssemblyTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.assets = self.root / "source"
        self.assets.mkdir()
        self.stage = self.root / "stage"
        self.content = {"version":1,"catalogs":["asset_catalog.json"]}
        self.catalog = {"version":1,"assets":[{"id":"fixture","type":"text","path":"data.txt"}]}
        (self.assets / "data.txt").write_text("first")
        self.write_documents()
    def write_documents(self):
        (self.assets / "content.json").write_text(json.dumps(self.content))
        (self.assets / "asset_catalog.json").write_text(json.dumps(self.catalog))
    def run_assembly(self):
        self.write_documents()
        assemble("sample", self.stage, self.assets)
        return self.stage / "bin/assets/sample"
    def test_catalog_driven_copy_and_updates_do_not_require_compilation(self):
        (self.assets / "private-source.blend").write_text("not runtime")
        output = self.run_assembly()
        self.assertEqual((output / "data.txt").read_text(), "first")
        self.assertFalse((output / "private-source.blend").exists())
        (self.assets / "data.txt").write_text("second")
        self.run_assembly()
        self.assertEqual((output / "data.txt").read_text(), "second")
    def test_removed_catalog_entry_prunes_stale_files_and_preserves_other_products(self):
        output = self.run_assembly()
        other = self.stage / "bin/assets/other/keep.txt"
        other.parent.mkdir(parents=True)
        other.write_text("keep")
        self.catalog["assets"] = []
        self.run_assembly()
        self.assertFalse((output / "data.txt").exists())
        self.assertEqual(other.read_text(), "keep")
    def test_missing_source_fails_even_if_stale_copy_exists(self):
        self.run_assembly()
        (self.assets / "data.txt").unlink()
        with self.assertRaisesRegex(ValueError, "absent"):
            self.run_assembly()
    def test_members_content_json_does_not_know_are_kept_as_written(self):
        # As the C++ catalog (asset.zh-Hant.md, section 3): kept, not read. master's shader_bundles is one.
        self.content["shader_bundles"] = [{"name":"builtin","source":"../../engine/source.json","path":"shaders/builtin"}]
        output = self.run_assembly()
        self.assertEqual(json.loads((output / "content.json").read_text()), self.content)
        self.assertFalse((output / "shaders").exists())
    def test_content_cannot_escape_its_game_root(self):
        self.catalog["assets"][0]["path"] = "../outside.txt"
        with self.assertRaises(ValueError):
            self.run_assembly()
    def test_catalog_requires_runtime_identity_and_type(self):
        for field in ("id", "type"):
            original = self.catalog["assets"][0].pop(field)
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.run_assembly()
            self.catalog["assets"][0][field] = original

    def test_catalog_identity_is_unique_across_all_declared_catalogs(self):
        self.content["catalogs"].append("second.json")
        (self.assets / "second.json").write_text(json.dumps(self.catalog), encoding="utf-8")
        with self.assertRaises(ValueError):
            self.run_assembly()

    def test_content_schema_matches_runtime(self):
        original = dict(self.content)
        for change in ({"version":True}, {"catalogs":["asset_catalog.json", "asset_catalog.json"]}):
            self.content = {**original, **change}
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.run_assembly()
        self.content = dict(original)
        del self.content["catalogs"]
        with self.assertRaises(ValueError):
            self.run_assembly()


if __name__ == "__main__":
    unittest.main()
