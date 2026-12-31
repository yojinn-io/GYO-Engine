"""Build a compiler-free graph to verify source-presence changes and deployment."""
from pathlib import Path
import json
import os
import shutil
import subprocess
import sys
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build"))
from workspace import TemporaryDirectory


@unittest.skipUnless(shutil.which("cmake") and shutil.which("ninja"), "CMake and Ninja are required")
class ContentLifecycleTests(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory(prefix="gyo-content-lifecycle-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.source, self.binary = self.root / "source", self.root / "build"
        self.output, self.preview, self.installed = (self.root / name for name in ("products", "preview", "installed"))
        (self.source / "build/cmake").mkdir(parents=True)
        for relative in ("build/cmake/GyoContent.cmake", "build/assemble_runtime.py", "build/content_contract.py",
                         "build/asset_processing.py", "build/workspace.py"):
            if (ROOT / relative).is_file():
                shutil.copy2(ROOT / relative, self.source / relative)
        (self.source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.30)\nproject(ContentLifecycle NONE)\n'
            'set(GYO_REPOSITORY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")\n'
            f'set(GYO_OUTPUT_ROOT "{self.output.as_posix()}")\n'
            'if(OUTPUT)\n    set(GYO_OUTPUT_ROOT "${OUTPUT}")\nendif()\n'
            'include(build/cmake/GyoContent.cmake)\n'
            'add_custom_target(game ALL)\ngyo_attach_content(game sample)\n'
            'add_custom_target(preview ALL)\n'
            f'gyo_stage_game_content(preview sample "{self.preview.as_posix()}")\n'
            'gyo_finalize_content()\n', encoding="utf-8")
        self.assets = self.source / "assets/sample"

    def run_command(self, *command, success=True):
        result = subprocess.run([str(value) for value in command], capture_output=True,
                                text=True, encoding="utf-8", errors="replace", timeout=60)
        if success:
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)

    def prepare_assets(self):
        self.assets.mkdir(parents=True, exist_ok=True)
        (self.assets / "content.json").write_text(json.dumps({
            "version": 1, "catalogs": ["catalog.json"]}))
        (self.assets / "catalog.json").write_text(json.dumps({
            "version": 1, "assets": [{"id": "sample", "type": "text", "path": "data.txt"}]}))
        (self.assets / "data.txt").write_text("current")

    def test_removing_and_adding_asset_root_updates_build_install_and_preview(self):
        self.prepare_assets()
        self.run_command("cmake", "-S", self.source, "-B", self.binary, "-G", "Ninja")
        self.run_command("cmake", "--build", self.binary)
        self.run_command("cmake", "--install", self.binary, "--component", "sample", "--prefix", self.installed)
        stages = (self.output / "sample", self.preview, self.installed)
        for stage in stages:
            self.assertTrue((stage / "bin/assets/sample/data.txt").is_file())
            other = stage / "bin/assets/other/keep.txt"
            other.parent.mkdir(parents=True)
            other.write_text("keep")
        shutil.rmtree(self.assets)
        self.run_command("cmake", "--build", self.binary)
        self.run_command("cmake", "--install", self.binary, "--component", "sample", "--prefix", self.installed)
        for stage in stages:
            self.assertFalse((stage / "bin/assets/sample").exists(), str(stage))
            self.assertEqual((stage / "bin/assets/other/keep.txt").read_text(), "keep")

        # The root reappears without a descriptor: building must reconfigure and fail.
        self.assets.mkdir()
        self.run_command("cmake", "--build", self.binary, success=False)
        self.prepare_assets()
        self.run_command("cmake", "--build", self.binary)
        for stage in (self.output / "sample", self.preview):
            self.assertEqual((stage / "bin/assets/sample/data.txt").read_text(), "current")
        (self.assets / "data.txt").write_text("changed without CMake reload")
        self.run_command("cmake", "--build", self.binary)
        self.assertEqual((self.output / "sample/bin/assets/sample/data.txt").read_text(), "changed without CMake reload")

    def test_assetless_product_can_build_then_acquire_content_without_reload(self):
        self.run_command("cmake", "-S", self.source, "-B", self.binary, "-G", "Ninja")
        self.run_command("cmake", "--build", self.binary)
        self.run_command("cmake", "--install", self.binary, "--component", "sample", "--prefix", self.installed)
        self.prepare_assets()
        self.run_command("cmake", "--build", self.binary)
        self.assertTrue((self.output / "sample/bin/assets/sample/data.txt").is_file())

    def prepare_clips(self, folder):
        folder.mkdir(parents=True)
        (folder / "content.json").write_text(json.dumps({"version": 1, "catalogs": ["catalog.json"]}))
        (folder / "catalog.json").write_text(json.dumps({"version": 1, "assets": [
            {"id": "sample.walk", "type": "model", "path": "walk.fbx", "settings": {"meshes": False, "textures": False}}]}))
        (folder / "walk.fbx").write_text("walk")

    def test_private_animations_of_a_product_that_come_after_the_configuration_are_carried(self):
        self.prepare_assets()
        shutil.copytree(self.assets, self.assets.with_name("other"))
        lists = self.source / "CMakeLists.txt"
        lists.write_text(lists.read_text().replace(
            "gyo_attach_content(game sample)\n",
            "gyo_attach_content(game sample)\nadd_custom_target(second ALL)\ngyo_attach_content(second other)\n"))
        # Wherever they are: names that a pattern, a string and a path of CMake's could each take for something else.
        names = ["with [a] space"] if os.name == "nt" else ["with [a] space", 'back\\slash "${HOME}"']
        for index, name in enumerate(names):
            with self.subTest(name):
                pack, binary, output = self.root / name, self.root / f"build-{index}", self.root / f"products-{index}"
                self.prepare_clips(pack / "sample")
                self.run_command("cmake", "-S", self.source, "-B", binary, "-G", "Ninja", f"-DGYO_PRIVATE_ASSETS={pack}", f"-DOUTPUT={output}")
                self.run_command("cmake", "--build", binary)
                self.assertTrue((output / "sample/bin/assets/sample/walk.fbx").is_file())
                bake = json.loads((binary / "content/sample/bake.json").read_text(encoding="utf-8"))
                self.assertEqual(Path(bake["private_assets"]), pack / "sample")
                self.assertFalse((output / "other/bin/assets/other/walk.fbx").exists())
                self.prepare_clips(pack / "other")
                self.run_command("cmake", "--build", binary)
                self.assertTrue((output / "other/bin/assets/other/walk.fbx").is_file())

    def test_private_animations_are_in_the_products_own_stage_alone_and_leave_with_the_option(self):
        self.prepare_assets()
        # Where the preset 'private' looks for them: beside the content of the products.
        clips = self.source / "assets/private/sample"
        self.prepare_clips(clips)
        public = {name: (self.assets / name).read_bytes() for name in ("content.json", "catalog.json", "data.txt")}

        def deployed(stage):
            return {path.name: path.read_bytes() for path in (stage / "bin/assets/sample").iterdir()}

        self.run_command("cmake", "-S", self.source, "-B", self.binary, "-G", "Ninja",
                         f"-DGYO_PRIVATE_ASSETS={clips.parent}")
        self.run_command("cmake", "--build", self.binary)
        self.run_command("cmake", "--install", self.binary, "--component", "sample", "--prefix", self.installed)
        carried = deployed(self.output / "sample")
        self.assertEqual(set(carried), {*public, "walk.fbx", "private_assets.json"})
        # Who reads the sources, not this output, is told where they are.
        bake = json.loads((self.binary / "content/sample/bake.json").read_text(encoding="utf-8"))
        self.assertEqual(Path(bake["private_assets"]), clips)
        self.assertEqual(deployed(self.preview), public)
        self.assertEqual(deployed(self.installed), public)
        # A build without them, of the same sources and with an output of its own: neither takes the other's files.
        plain = self.root / "plain"
        self.run_command("cmake", "-S", self.source, "-B", plain, "-G", "Ninja", f"-DOUTPUT={self.root / 'plain-products'}")
        self.run_command("cmake", "--build", plain)
        self.assertEqual(deployed(self.root / "plain-products/sample"), public)
        self.assertNotIn("private_assets", json.loads((plain / "content/sample/bake.json").read_text(encoding="utf-8")))
        self.assertEqual(deployed(self.output / "sample"), carried)
        (clips / "walk.fbx").unlink()
        self.run_command("cmake", "--build", self.binary, success=False)
        self.assertEqual(deployed(self.output / "sample"), carried)
        # The folder is watched: that it is gone is seen without another configuration.
        clips.rename(clips.with_name("elsewhere"))
        gone = subprocess.run(["cmake", "--build", str(self.binary)], capture_output=True, text=True, encoding="utf-8",
                              errors="replace", timeout=60)
        self.assertIn("has no folder of a product", " ".join((gone.stdout + gone.stderr).split()))
        self.assertNotEqual(gone.returncode, 0)
        self.run_command("cmake", "-DGYO_PRIVATE_ASSETS=", self.binary)
        self.run_command("cmake", "--build", self.binary)
        self.assertEqual(deployed(self.output / "sample"), public)

    def test_private_animations_that_cannot_be_carried_stop_the_configuration(self):
        self.prepare_assets()
        private = self.root / "private"
        for folder in ("whole/sample", "bare/sample", "other/elsewhere"):
            (private / folder).mkdir(parents=True)
        (private / "whole/sample/content.json").write_text(json.dumps({"version": 1, "catalogs": []}))
        common = self.source / "build/target"
        cases = (("bare", [], "has no content.json"), ("other", [], "has no folder of a product"), ("absent", [], "is not a folder"),
                 ("whole", ["-DBUILD_TESTING=ON"], "set BUILD_TESTING=OFF"),
                 ("whole", ["-DGYO_ENABLE_PACKAGING=ON"], "set GYO_ENABLE_PACKAGING=OFF"),
                 ("whole", [f"-DOUTPUT={common}"], f"set GYO_OUTPUT_ROOT={common.as_posix()}-private"),
                 ("whole", [f"-DOUTPUT={common}/../target/"], "needs an output of its own"),
                 ("whole", [], None))
        for index, (folder, options, stopped) in enumerate(cases):
            with self.subTest(folder=folder, options=options):
                self.configure_private(index, private / folder, options, stopped)
        with self.subTest(folder="relative"):
            self.configure_private("relative", "private/whole", [], "is not an absolute path")

    def configure_private(self, name, folder, options, stopped):
        result = subprocess.run(["cmake", "-S", str(self.source), "-B", str(self.root / f"configured-{name}"), "-G", "Ninja",
                                 f"-DGYO_PRIVATE_ASSETS={folder}", *options], capture_output=True, text=True,
                                encoding="utf-8", errors="replace", timeout=60, cwd=self.root)
        said = " ".join((result.stdout + result.stderr).split())
        self.assertEqual(result.returncode == 0, stopped is None, said)
        self.assertIn(stopped or "", said)

    def test_a_processed_entry_reaches_build_install_and_preview_and_only_its_change_runs_again(self):
        # P-6 of the asset processing declaration: the product carries the unit registering the processor.
        processor = self.source / "upper_processor.py"
        shutil.copy2(ROOT / "tests/common/assembly/fixtures/upper_processor.py", processor)
        lists = self.source / "CMakeLists.txt"
        self.assertIn("gyo_finalize_content()\n", lists.read_text())
        lists.write_text(lists.read_text().replace(
            "gyo_finalize_content()\n",
            "set_property(TARGET game PROPERTY GYO_PRODUCT_UNITS gpu)\n"
            "find_package(Python3 REQUIRED COMPONENTS Interpreter)\n"
            "gyo_register_content_processor(NAME test.upper VERSION 1 UNIT gpu TYPE text FROM src TO txt\n"
            f'    COMMAND "${{Python3_EXECUTABLE}}" -B "{processor.as_posix()}")\n'
            "gyo_finalize_content()\n"), encoding="utf-8")
        self.prepare_assets()
        catalog = {"version": 1, "assets": [{"id": "sample", "type": "text", "path": "data.txt"},
                                            {"id": "sample.loud", "type": "text", "path": "loud.src"}]}
        (self.assets / "catalog.json").write_text(json.dumps(catalog))
        (self.assets / "loud.src").write_text("quiet")
        runs = self.root / "runs.txt"
        environment = mock.patch.dict(os.environ, {"GYO_TEST_PROCESSOR_RUNS": str(runs)})
        environment.start()
        self.addCleanup(environment.stop)
        self.run_command("cmake", "-S", self.source, "-B", self.binary, "-G", "Ninja")
        self.run_command("cmake", "--build", self.binary)
        self.run_command("cmake", "--install", self.binary, "--component", "sample", "--prefix", self.installed)
        for stage in (self.output / "sample", self.preview, self.installed):
            root = stage / "bin/assets/sample"
            self.assertEqual((root / "loud.src").read_text(), "QUIET", str(stage))
            self.assertEqual(json.loads((root / "catalog.json").read_text())["assets"][1]["format"], "txt")
            self.assertEqual((root / "data.txt").read_text(), "current")
        self.assertEqual(len(runs.read_text().splitlines()), 1, "build, preview and install share one result")
        (self.assets / "data.txt").write_text("changed")
        self.run_command("cmake", "--build", self.binary)
        self.assertEqual(len(runs.read_text().splitlines()), 1, "a copied entry's change runs no processor")
        (self.assets / "loud.src").write_text("louder")
        self.run_command("cmake", "--build", self.binary)
        self.assertEqual(len(runs.read_text().splitlines()), 2)
        self.assertEqual((self.output / "sample/bin/assets/sample/loud.src").read_text(), "LOUDER")

    def test_invalid_existing_content_preserves_every_successful_stage(self):
        self.prepare_assets()
        self.run_command("cmake", "-S", self.source, "-B", self.binary, "-G", "Ninja")
        self.run_command("cmake", "--build", self.binary)
        self.run_command("cmake", "--install", self.binary, "--component", "sample", "--prefix", self.installed)
        stages = (self.output / "sample", self.preview, self.installed)

        def snapshot(stage):
            root = stage / "bin/assets/sample"
            return {path.relative_to(root).as_posix(): path.read_bytes()
                    for path in root.rglob("*") if path.is_file()}

        previous = [snapshot(stage) for stage in stages]
        for invalid in ("missing descriptor", "invalid catalog"):
            with self.subTest(invalid=invalid):
                self.prepare_assets()
                (self.assets / "data.txt").write_text("must not be deployed")
                if invalid == "missing descriptor":
                    (self.assets / "content.json").unlink()
                else:
                    (self.assets / "catalog.json").write_text('{"version":1,"assets":[0]}')
                self.run_command("cmake", "--build", self.binary, success=False)
                self.run_command("cmake", "--install", self.binary, "--component", "sample",
                                 "--prefix", self.installed, success=False)
                self.assertEqual([snapshot(stage) for stage in stages], previous)


if __name__ == "__main__":
    unittest.main()
