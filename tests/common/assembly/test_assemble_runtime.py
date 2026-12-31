"""Exercise content staging independently of CMake and CI."""
import json
from pathlib import Path
import re
import shutil
import sys
import unittest
from unittest import mock
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build"))
from workspace import TemporaryDirectory
import assemble_runtime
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

    # Private animations: a content root of their own beside the public one.
    def pack(self, *entries, files=None, catalogs=("asset_catalog.json",)):
        root = self.root / "pack"
        shutil.rmtree(root, ignore_errors=True)
        root.mkdir()
        for path in files if files is not None else [entry["path"] for entry in entries]:
            (root / path).parent.mkdir(parents=True, exist_ok=True)
            (root / path).write_text("clip")
        # Last: on a file system that takes two cases for one name, a clip may have been written there.
        (root / "content.json").write_text(json.dumps({"version": 1, "catalogs": list(catalogs)}))
        for name in catalogs:
            (root / name).write_text(json.dumps({"version": 1, "assets": list(entries)}))
        return root

    @staticmethod
    def clip(name="idle", path=None, **members):
        return {"id": f"clip.{name}", "type": "model", "path": path or f"clips/{name}.fbx",
                "settings": {"meshes": False, "textures": False}, **members}

    def deployed(self, private=None):
        self.write_documents()
        assemble("sample", self.stage, self.assets, private=private)
        root = self.stage / "bin/assets/sample"
        return {path.relative_to(root).as_posix(): path.read_bytes() for path in root.rglob("*") if path.is_file()}

    def test_private_animations_join_the_catalog_of_their_name_and_nothing_public_changes(self):
        public = self.deployed()
        self.assertEqual(set(public), {"content.json", "asset_catalog.json", "data.txt"})
        both = self.deployed(self.pack(self.clip("walk"), self.clip("idle"), files=["clips/walk.fbx", "clips/idle.fbx", "walk.blend"]))
        self.assertEqual(set(both), {*public, "clips/walk.fbx", "clips/idle.fbx", "private_assets.json"})
        self.assertEqual({name: both[name] for name in ("content.json", "data.txt")},
                         {name: public[name] for name in ("content.json", "data.txt")})
        self.assertEqual(json.loads(both["asset_catalog.json"]),
                         {"version": 1, "assets": [*self.catalog["assets"], self.clip("walk"), self.clip("idle")]})
        marker = json.loads(both["private_assets.json"])
        self.assertEqual(marker["version"], 1)
        self.assertRegex(marker["code"], "^[0-9a-f]{8}$")
        self.assertEqual(self.deployed(), public)

    def test_the_private_code_follows_what_is_in_and_not_its_order(self):
        def code(root):
            return json.loads(self.deployed(root)["private_assets.json"])["code"]
        walk, idle = self.clip("walk"), self.clip("idle")
        first = code(self.pack(walk, idle))
        self.assertEqual(code(self.pack(idle, walk)), first)
        elsewhere = self.root / "elsewhere"
        self.pack(walk, idle).rename(elsewhere)
        self.assertEqual(code(elsewhere), first)
        self.assertNotEqual(code(self.pack(walk)), first)
        self.assertNotEqual(code(self.pack(walk, {**idle, "settings": {**idle["settings"], "scale": 2}})), first)
        changed = self.pack(walk, idle)
        (changed / walk["path"]).write_text("another clip")
        self.assertNotEqual(code(changed), first)

    def test_private_content_that_is_not_animations_of_its_own_is_refused_by_name(self):
        self.catalog["assets"].append({"id": "body", "type": "text", "path": "characters/Body.txt"})
        (self.assets / "characters").mkdir()
        (self.assets / "characters/Body.txt").write_text("body")
        before = self.deployed()
        clip = self.clip
        cases = {
            "a picture": ([clip(type="texture")], {}, "clips/idle.fbx"),
            "with its meshes": ([clip(settings={"textures": False})], {}, "clips/idle.fbx"),
            "with its textures": ([clip(settings={"meshes": False, "textures": True})], {}, "clips/idle.fbx"),
            "a public id": ([clip(id="fixture")], {}, "fixture"),
            "a public path": ([clip(path="data.txt")], {}, "data.txt"),
            "a public path in another case": ([clip(path="Data.txt")], {}, "Data.txt"),
            "a public path in capitals in another case": ([clip(path="characters/body.txt")], {}, "characters/body.txt"),
            "a public folder in another case": ([clip(path="Characters/idle.fbx")], {}, "Characters/idle.fbx"),
            "a file where a folder is": ([clip(path="characters")], {}, "characters"),
            "a folder where a file is": ([clip(path="data.txt/idle.fbx")], {}, "data.txt/idle.fbx"),
            "two paths in two cases": ([clip(id="clip.other", path="clips/Idle.fbx"), clip()], {}, "clips/Idle.fbx"),
            "one path twice": ([clip(), clip(id="clip.other")], {}, "clips/idle.fbx"),
            "a catalog's path": ([clip(path="Asset_catalog.json")], {}, "Asset_catalog.json"),
            "the descriptor's path": ([clip(path="Content.json")], {}, "Content.json"),
            "the marker's path": ([clip(path="private_assets.json")], {}, "private_assets.json"),
            "nothing": ([], {}, "pack"),
            # Said as where it was looked for, not as the catalog has it.
            "an absent file": ([clip()], {"files": []}, str(Path("pack/clips/idle.fbx"))),
            "a catalog the public content has not": ([clip()], {"catalogs": ("clips.json",)}, "clips.json"),
        }
        for what, (entries, options, named) in cases.items():
            with self.subTest(what), self.assertRaisesRegex(ValueError, re.escape(named)):
                self.deployed(self.pack(*entries, **options))
        self.assertEqual(self.deployed(), before)
        with self.assertRaisesRegex(ValueError, "private assets require a content descriptor"):
            assemble("sample", self.stage, None, private=self.pack(clip()))

    def test_private_animations_that_are_deployed_in_part_are_marked(self):
        written = []

        def cut_short(target, data):
            if target.suffix == ".fbx":
                raise OSError("the disk is full")
            written.append(target.name)

        with mock.patch.object(assemble_runtime, "replace_file", cut_short), self.assertRaises(OSError):
            self.deployed(self.pack(self.clip()))
        self.assertIn("private_assets.json", written)

    def test_the_marker_of_private_animations_is_no_public_file(self):
        for path in ("private_assets.json/data.txt", "Private_assets.json"):
            self.catalog["assets"][0]["path"] = path
            (self.assets / path).parent.mkdir(exist_ok=True)
            (self.assets / path).write_text("{}")
            with self.subTest(path), self.assertRaisesRegex(ValueError, "private_assets.json is"):
                self.run_assembly()
            shutil.rmtree(self.assets / "private_assets.json", ignore_errors=True)

    def test_a_file_whose_name_changes_only_its_case_is_deployed_by_its_new_name(self):
        for names in (["clips/walk.fbx", "clips/Walk.fbx"], ["clips/Walk.fbx", "Clips/Walk.fbx"], ["clips/old.fbx", "Clips/new.fbx"]):
            for path in names:
                files = self.deployed(self.pack(self.clip(path=path)))
                with self.subTest(names=names, path=path):
                    self.assertEqual(set(files), {"content.json", "asset_catalog.json", "data.txt", "private_assets.json", path})


if __name__ == "__main__":
    unittest.main()
