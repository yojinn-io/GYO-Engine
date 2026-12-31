"""tools/pack_editor.py on small packages, in a repository of their own."""

import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "build")]
import pack_editor
from workspace import TemporaryDirectory

LARGE = b"as it is\r\nfrom the server"
POINTER = b"version https://git-lfs.github.com/spec/v1\noid sha256:" + hashlib.sha256(LARGE).hexdigest().encode() + b"\nsize 25\n"
CONTENT = {
    "content.json": b'{"version": 1, "catalogs": ["asset_catalog.json"]}\n',
    "asset_catalog.json": b'{"version": 1, "assets": [{"id": "sky", "type": "image", "path": "sky.ibl"}, {"id": "map", "type": "text", "path": "map.json"}]}\n',
    "map.json": b'{\n  "id": "map"\n}\n',
    "sky.ibl": b"how it is made",
    "large.bin": POINTER,
}
# As a Windows checkout and the build leave them.
DEPLOYED = {
    **CONTENT,
    "asset_catalog.json": CONTENT["asset_catalog.json"].replace(b'"sky.ibl"', b'"sky.ibl", "format": "ktx2"'),
    "map.json": CONTENT["map.json"].replace(b"\n", b"\r\n"),
    "sky.ibl": b"made of it",
    "large.bin": LARGE,
}


class PackEditorTests(unittest.TestCase):
    def setUp(self):
        workspace = TemporaryDirectory()
        self.addCleanup(workspace.cleanup)
        self.root = Path(workspace.name)
        self.repository, self.output = self.root / "repository", self.root / "output"
        for path, data in {**{f"assets/sample/{name}": data for name, data in CONTENT.items()},
                           "assets/sample/maps-src/town.gox": b"voxels", "assets/sample/LICENSES/sources.json": b"{}\n",
                           "games/sample/editor/description.json": b'{"content": "../../assets/sample"}\n'}.items():
            (self.repository / path).parent.mkdir(parents=True, exist_ok=True)
            (self.repository / path).write_bytes(data)
        self.git("init", "-q")
        self.git("add", ".")
        self.git("-c", "user.name=a", "-c", "user.email=a@example.invalid", "commit", "-q", "-m", "content")
        self.commit = self.git("rev-parse", "HEAD")
        here = patch.object(pack_editor, "ROOT", self.repository)
        here.start()
        self.addCleanup(here.stop)
        self.tools = self.package("toolchain", {"editor.main": "bin/gyo_editor.exe", "audio_editor.main": "bin/gyo_audio.exe"},
                                  {**self.notice("toolchain"), "bin/SDL3.dll": b"the tools'"})
        self.game = self.package("sample", self.PROGRAMS, self.deployed())

    PROGRAMS = {"sample.main": "bin/sample.exe", "sample.inspect": "bin/sample-inspect.exe"}

    def git(self, *arguments):
        return subprocess.run(["git", "-C", str(self.repository), "-c", "core.autocrlf=false", *arguments],
                              check=True, capture_output=True, text=True).stdout.strip()

    @staticmethod
    def notice(product):
        return {f"share/gyo/products/{product}/THIRD_PARTY_NOTICES.txt": product.encode()}

    def deployed(self, **changed):
        return {"bin/SDL3.dll": b"the game's", **self.notice("sample"), **{f"bin/assets/sample/{name}": data for name, data in {**DEPLOYED, **changed}.items()}}

    def package(self, product, programs, files, commit=None):
        kind = "toolchain" if product == "toolchain" else "game"
        manifest = {"schema_version": 4, "product": product, "kind": kind, "platform": "windows-x64", "configuration": "Release",
                    "executables": {name: {"owner": name.split(".")[0], "role": name.split(".")[1], "path": path, "runtime_dependencies": []}
                                    for name, path in programs.items()},
                    "required_files": [], "native_files": ["bin/SDL3.dll"], "checks": []}
        metadata = {"source_revision": commit or self.commit, "product": product, "platform": "windows-x64"}
        files = {**files, **{path: path.encode() for path in programs.values()}, "build_metadata.json": json.dumps(metadata).encode(),
                 f"share/gyo/products/{product}/manifest.json": json.dumps(manifest).encode()}
        archive = self.root / f"{product}-{len(list(self.root.iterdir()))}.tar.gz"
        with tarfile.open(archive, "w:gz") as members:
            for path, data in files.items():
                member = tarfile.TarInfo(f"gyo-{product}/{path}")
                member.size, member.mode = len(data), 0o644
                members.addfile(member, io.BytesIO(data))
        return archive

    def refused(self, why, tools=None, game=None):
        before = sorted(self.output.iterdir()) if self.output.exists() else []
        with self.assertRaisesRegex(pack_editor.PackError, why):
            pack_editor.pack(tools or self.tools, game or self.game, self.output)
        self.assertEqual(sorted(self.output.iterdir()) if self.output.exists() else [], before)

    def test_one_folder_with_the_editor_the_game_and_the_content_as_committed(self):
        made = pack_editor.pack(self.tools, self.game, self.output)
        self.assertEqual(made.name, f"gyo-editor-windows-x64-{self.commit[:9]}.zip")
        with zipfile.ZipFile(made) as archive:
            files = {name.removeprefix("gyo-editor/"): archive.read(name) for name in archive.namelist()}
        content = "bin/assets/sample/"
        self.assertEqual(files[content + "map.json"], CONTENT["map.json"])
        self.assertEqual(files[content + "sky.ibl"], DEPLOYED["sky.ibl"])
        self.assertEqual(files[content + "large.bin"], LARGE)
        self.assertEqual(files[content + "maps-src/town.gox"], b"voxels")
        self.assertEqual(files[content + "LICENSES/sources.json"], b"{}\n")
        self.assertEqual(json.loads(files[content + "_editor/version.json"])["source_revision"], self.commit)
        self.assertEqual(files["bin/SDL3.dll"], b"the game's")
        for product in ("toolchain", "sample"):
            self.assertEqual(files[f"share/gyo/products/{product}/THIRD_PARTY_NOTICES.txt"], product.encode())
        self.assertIn(b"\r\ngyo_editor.exe open games/sample\r\nif not \"%errorlevel%\"==\"0\" pause\r\n", files["Editor.cmd"])
        self.assertNotIn("bin/gyo_audio.exe", files)
        bake = json.loads(files["bin/build/target/_build/pack/content/sample/bake.json"])
        self.assertEqual(bake["programs"]["inspect"], "../../../../../../sample-inspect.exe")

        record = json.loads(made.with_suffix(".record.json").read_bytes())
        listed = {one["path"]: one for one in record["files"]}
        self.assertEqual(set(listed), {path.removeprefix("bin/assets/") for path in files if path.startswith(content)} - {"sample/_editor/version.json"})
        self.assertEqual(listed["sample/map.json"]["sha256"], hashlib.sha256(CONTENT["map.json"]).hexdigest())
        self.assertEqual([path for path, one in listed.items() if one.get("processed")], ["sample/sky.ibl"])
        self.refused("there already")

    def test_packages_that_do_not_go_together_make_nothing(self):
        other = "b" * 40
        self.refused("one commit", game=self.package("sample", self.PROGRAMS, self.deployed(), other))
        self.refused("git ls-tree", self.package("toolchain", {"editor.main": "bin/gyo_editor.exe"}, {}, other),
                     self.package("sample", self.PROGRAMS, self.deployed(), other))
        self.refused("no program sample.inspect", game=self.package("sample", {"sample.main": "bin/sample.exe"}, self.deployed()))

    def test_without_the_licenses_nothing_is_made(self):
        self.refused("licenses", self.package("toolchain", {"editor.main": "bin/gyo_editor.exe"}, {}))

    def test_content_that_is_not_the_commits_makes_nothing(self):
        self.refused("map.json", game=self.package("sample", self.PROGRAMS, self.deployed(**{"map.json": b"{}"})))
        # Said to be made by the build, and as it was.
        self.refused("sky.ibl", game=self.package("sample", self.PROGRAMS, self.deployed(**{"sky.ibl": CONTENT["sky.ibl"]})))
        self.refused("catalog", game=self.package("sample", self.PROGRAMS, self.deployed(**{
            "asset_catalog.json": DEPLOYED["asset_catalog.json"].replace(b'"id": "map"', b'"id": "other"')})))


if __name__ == "__main__":
    unittest.main()
