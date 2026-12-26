"""Asset processing in assembly: a catalog entry's source deployed as its processor made it (AS-14)."""
import io
import json
import os
from pathlib import Path
import sys
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build"))
from workspace import TemporaryDirectory
import assemble_runtime
from assemble_runtime import assemble, replace_file
from asset_processing import load_processor_table

PROCESSOR = Path(__file__).resolve().parent / "fixtures" / "upper_processor.py"


class AssetProcessingTests(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory(prefix="gyo-asset-processing-")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.assets = self.root / "source"
        (self.assets / "text").mkdir(parents=True)
        self.stage, self.cache, self.runs = self.root / "stage", self.root / "cache", self.root / "runs.txt"
        self.output = self.stage / "bin/assets/sample"
        patcher = mock.patch.dict(os.environ, {"GYO_TEST_PROCESSOR_RUNS": str(self.runs)})
        patcher.start()
        self.addCleanup(patcher.stop)
        self.content = {"version": 1, "catalogs": ["catalog.json"]}
        self.catalog = {"version": 1, "assets": [
            {"id": "sample.hello", "type": "text", "path": "text/hello.src", "settings": {"include": "tail.inc"}},
            {"id": "sample.plain", "type": "text", "path": "text/plain.txt"}]}
        (self.assets / "text/hello.src").write_text("hello ")
        (self.assets / "text/tail.inc").write_text("tail")
        (self.assets / "text/plain.txt").write_text("plain")
        # A copy, so that changing the processor's file changes no file of the repository.
        self.program = self.root / "upper_processor.py"
        self.program.write_text(PROCESSOR.read_text())
        self.processor = {"name": "test.upper", "version": 1, "type": "text", "from": "src", "to": "txt",
                          "command": [sys.executable, "-B", str(self.program)]}
        self.required = []

    def run_assembly(self):
        (self.assets / "content.json").write_text(json.dumps(self.content))
        (self.assets / "catalog.json").write_text(json.dumps(self.catalog))
        table = self.root / "processors.json"
        table.write_text(json.dumps({"version": 2, "processors": [self.processor], "required": self.required}))
        assemble("sample", self.stage, self.assets, processors=table, cache=self.cache)
        return json.loads((self.output / "catalog.json").read_text())

    def run_count(self):
        return len(self.runs.read_text().splitlines()) if self.runs.exists() else 0

    def snapshot(self):
        return {path.relative_to(self.output).as_posix(): path.read_bytes()
                for path in self.output.rglob("*") if path.is_file()}

    # P-1: what is deployed.
    def test_a_processed_entry_is_deployed_at_its_path_with_the_output_format_and_settings(self):
        deployed = self.run_assembly()
        self.assertEqual((self.output / "text/hello.src").read_bytes(), b"HELLO tail")
        hello, plain = deployed["assets"]
        self.assertEqual(hello, {"id": "sample.hello", "type": "text", "path": "text/hello.src",
                                 "settings": {"from": {"include": "tail.inc"}}, "format": "txt"})
        self.assertEqual(plain, self.catalog["assets"][1])
        self.assertEqual((self.output / "text/plain.txt").read_text(), "plain")
        self.assertFalse((self.output / "text/tail.inc").exists(), "a file no entry lists is not deployed")
        self.assertEqual(json.loads((self.output / "content.json").read_text()), self.content)

    def test_without_output_settings_the_deployed_entry_has_none(self):
        self.catalog["assets"][0]["settings"] = {"no_output_settings": True}
        hello = self.run_assembly()["assets"][0]
        self.assertNotIn("settings", hello)
        self.assertEqual(hello["format"], "txt")

    def test_an_entry_without_a_processor_is_copied_and_its_catalog_kept_as_written(self):
        self.processor["from"] = "other"
        self.run_assembly()
        self.assertEqual((self.output / "text/hello.src").read_text(), "hello ")
        self.assertEqual((self.output / "catalog.json").read_text(), json.dumps(self.catalog))
        self.assertEqual(self.run_count(), 0)

    def test_the_format_written_chooses_the_processor_over_the_extension(self):
        self.catalog["assets"][1]["format"] = "src"
        deployed = self.run_assembly()
        self.assertEqual((self.output / "text/plain.txt").read_text(), "PLAIN")
        self.assertEqual(deployed["assets"][1]["format"], "txt")

    # P-2: when processing runs again.
    def test_an_unchanged_source_is_not_processed_again(self):
        self.run_assembly()
        self.run_assembly()
        self.assertEqual(self.run_count(), 1)
        self.stage.joinpath("bin").rename(self.root / "elsewhere")
        self.run_assembly()
        self.assertEqual(self.run_count(), 1, "a new stage is filled from the cache")
        self.assertEqual((self.output / "text/hello.src").read_bytes(), b"HELLO tail")

    def test_each_input_of_a_result_makes_it_run_again_once(self):
        changes = {
            "a byte of the source": lambda: (self.assets / "text/hello.src").write_text("hellO "),
            "the settings": lambda: self.catalog["assets"][0]["settings"].update({"extra": 1}),
            "a file the processor read": lambda: (self.assets / "text/tail.inc").write_text("TAIL"),
            "the processor's version": lambda: self.processor.update({"version": 2}),
            "the processor's command": lambda: self.processor.update({"command": [sys.executable, str(self.program)]}),
            "a file the command names": lambda: self.program.write_text(self.program.read_text() + "\n"),
        }
        self.run_assembly()
        for name, change in changes.items():
            with self.subTest(change=name):
                before = self.run_count()
                change()
                self.run_assembly()
                self.assertEqual(self.run_count(), before + 1)
                self.run_assembly()
                self.assertEqual(self.run_count(), before + 1)

    def test_a_damaged_cache_is_processed_again_without_an_error(self):
        self.run_assembly()
        for record in self.cache.rglob("record.json"):
            record.write_text("not json")
        self.run_assembly()
        self.assertEqual(self.run_count(), 2)

    # P-3: failures leave the earlier stage as it was.
    def assert_fails_and_keeps_stage(self, pattern):
        before = self.snapshot()
        with self.assertRaisesRegex(ValueError, pattern):
            self.run_assembly()
        self.assertEqual(self.snapshot(), before)

    def test_a_failing_processor_fails_assembly_with_its_output_as_it_was(self):
        self.run_assembly()
        self.catalog["assets"][0]["settings"] = {"fail": True}
        self.assert_fails_and_keeps_stage(r"(?s)text/hello\.src \(ids sample\.hello; processor test\.upper\) failed "
                                          r"with exit status 3.*processor stdout: line 1 is wrong.*"
                                          r"processor stderr: details")
        self.assertEqual([path for path in self.cache.iterdir() if path.name.startswith(".work-")], [])

    def test_settings_are_compared_in_their_written_form(self):
        # true and 1 are equal in Python but not as JSON: the processor would see different settings.
        self.catalog["assets"][0]["settings"] = {"flag": True}
        self.catalog["assets"].append(dict(self.catalog["assets"][0], id="sample.again", settings={"flag": 1}))
        with self.assertRaisesRegex(ValueError, "sample.hello and sample.again process text/hello.src"):
            self.run_assembly()

    def test_a_processor_that_succeeds_has_its_output_shown(self):
        self.catalog["assets"][0]["settings"] = {"warn": True}
        with mock.patch("sys.stdout", new_callable=io.StringIO) as shown:
            self.run_assembly()
        self.assertIn("processor warning: kept going", shown.getvalue())

    def test_without_a_cache_a_processed_result_lives_until_it_is_deployed(self):
        (self.assets / "content.json").write_text(json.dumps(self.content))
        (self.assets / "catalog.json").write_text(json.dumps(self.catalog))
        table = self.root / "processors.json"
        table.write_text(json.dumps({"version": 2, "processors": [self.processor]}))
        assemble("sample", self.stage, self.assets, processors=table)
        self.assertEqual((self.output / "text/hello.src").read_bytes(), b"HELLO tail")

    def test_two_ids_processing_one_source_need_the_same_settings(self):
        self.run_assembly()
        same = dict(self.catalog["assets"][0], id="sample.again")
        self.catalog["assets"].append(same)
        before = self.run_count()
        self.run_assembly()
        self.assertEqual(self.run_count(), before, "one source with the same settings is one result")
        same["settings"] = {"include": "tail.inc", "extra": 1}
        self.assert_fails_and_keeps_stage("sample.hello and sample.again process text/hello.src")

    def test_one_source_cannot_be_both_processed_and_copied(self):
        self.run_assembly()
        self.catalog["assets"].append({"id": "sample.raw", "type": "binary", "path": "text/hello.src"})
        self.assert_fails_and_keeps_stage("sample.raw deploys text/hello.src as it is")

    def test_a_processed_path_cannot_be_a_catalog_file(self):
        self.run_assembly()
        self.catalog["assets"].append({"id": "sample.catalog", "type": "text", "path": "catalog.json", "format": "src"})
        self.assert_fails_and_keeps_stage("Processed asset path catalog.json is also a catalog file")

    def test_what_the_processor_writes_is_checked(self):
        self.run_assembly()
        for setting, pattern in (("no_output", "without writing --output"),
                                 ("bad_output_settings", "--output-settings that is not a JSON object"),
                                 ("missing_input", "named a --dependencies file that is absent")):
            with self.subTest(setting=setting):
                self.catalog["assets"][0]["settings"] = {setting: True}
                self.assert_fails_and_keeps_stage(pattern)

    # P-5 (command line contract version 2): a processor may keep the source as it is.
    def test_a_kept_entry_is_deployed_as_its_source_with_its_entry_as_written(self):
        self.catalog["assets"][0]["settings"] = {"keep": True}
        deployed = self.run_assembly()
        self.assertEqual((self.output / "text/hello.src").read_bytes(), b"hello ")
        self.assertEqual(deployed["assets"][0], self.catalog["assets"][0], "format and settings stay as written")
        self.assertEqual((self.output / "catalog.json").read_text(), json.dumps(self.catalog),
                         "a catalog with only kept entries is copied as it is")
        # Beside a processed entry the catalog is written again, and the kept entry still stays as written.
        self.catalog["assets"][1]["format"] = "src"
        deployed = self.run_assembly()
        self.assertEqual(deployed["assets"][0], self.catalog["assets"][0])
        self.assertEqual((self.output / "text/hello.src").read_bytes(), b"hello ")
        self.assertEqual(deployed["assets"][1]["format"], "txt")
        self.assertEqual((self.output / "text/plain.txt").read_text(), "PLAIN")

    def test_a_kept_result_is_cached_and_runs_again_when_its_source_changes(self):
        self.catalog["assets"][0]["settings"] = {"keep": True}
        self.run_assembly()
        self.run_assembly()
        self.assertEqual(self.run_count(), 1)
        (self.assets / "text/hello.src").write_text("hellO ")
        self.run_assembly()
        self.assertEqual(self.run_count(), 2)
        self.assertEqual((self.output / "text/hello.src").read_bytes(), b"hellO ")
        # Processing it after all replaces the kept result.
        self.catalog["assets"][0]["settings"] = {"include": "tail.inc"}
        self.run_assembly()
        self.assertEqual((self.output / "text/hello.src").read_bytes(), b"HELLO tail")

    def test_keep_is_one_answer_of_two(self):
        self.run_assembly()
        for setting, pattern in (("keep_and_output", "both writing --output and creating --keep"),
                                 ("no_output", "without writing --output or creating --keep"),
                                 ("keep_and_output_settings", "created --keep and wrote --output-settings")):
            with self.subTest(setting=setting):
                self.catalog["assets"][0]["settings"] = {setting: True}
                self.assert_fails_and_keeps_stage(pattern)

    def test_a_required_format_without_a_processor_fails_assembly(self):
        self.required = [{"type": "text", "from": "src"}]
        self.run_assembly()
        self.processor["from"] = "other"
        self.assert_fails_and_keeps_stage("Product sample: id sample.hello is text/src, which must be processed")

    def test_a_processor_table_has_one_processor_per_type_and_format(self):
        rows = {"version": 2, "processors": [self.processor, dict(self.processor, name="test.second")]}
        with self.assertRaisesRegex(ValueError, "already has processor test.upper"):
            load_processor_table(rows)

    def test_a_processor_table_names_the_field_it_refuses(self):
        for change, pattern in (({"version": 1}, "version is not 2"), ({"processors": {}}, "processors is not an array"),
                                ({"required": [{"type": "text", "from": "Bad"}]}, r"required\[0\]\.from"),
                                ({"processors": [dict(self.processor, to="TXT")]}, r"processors\[0\]\.to"),
                                ({"processors": [dict(self.processor, command=[])]}, r"processors\[0\]\.command")):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, pattern):
                load_processor_table({"version": 2, "processors": [], **change})

    def test_a_processor_that_is_not_there_fails_assembly(self):
        self.processor["command"] = [str(self.root / "absent-program")]
        with self.assertRaisesRegex(ValueError, "Processor executable not found"):
            self.run_assembly()

    # P-4: a reader of the stage never sees part of a file.
    def test_files_are_replaced_by_renaming_a_whole_file_beside_them(self):
        target = self.root / "replaced.bin"
        target.write_bytes(b"old")
        renames = []
        real = os.replace

        def record(source, destination):
            renames.append((Path(source), Path(destination)))
            self.assertEqual(Path(source).read_bytes(), b"new", "the file is whole before it is renamed")
            real(source, destination)
        with mock.patch.object(assemble_runtime.os, "replace", record):
            replace_file(target, b"new")
        self.assertEqual(renames[0][0].parent, target.parent)
        self.assertEqual(renames[0][1], target)
        self.assertEqual(target.read_bytes(), b"new")

        def fail(source, destination):
            raise OSError("rename refused")
        with mock.patch.object(assemble_runtime.os, "replace", fail), self.assertRaises(OSError):
            replace_file(target, b"newer")
        self.assertEqual(target.read_bytes(), b"new")
        self.assertEqual(sorted(path.name for path in self.root.iterdir() if path.name.startswith(".replaced")), [])


    # AB-bake: the report of what each deployed file became (assemble_runtime.py --report).
    def run_reported(self, success=True):
        (self.assets / "content.json").write_text(json.dumps(self.content))
        (self.assets / "catalog.json").write_text(json.dumps(self.catalog))
        table = self.root / "processors.json"
        table.write_text(json.dumps({"version": 2, "processors": [self.processor], "required": self.required}))
        report = self.root / "content/report.json"
        arguments = ["--product", "sample", "--stage", str(self.stage), "--assets", str(self.assets),
                     "--processors", str(table), "--cache", str(self.cache), "--report", str(report)]
        with mock.patch.object(sys, "argv", ["assemble_runtime.py", *arguments]), \
                mock.patch("sys.stdout", io.StringIO()), mock.patch("sys.stderr", io.StringIO()):
            if success:
                assemble_runtime.main()
            else:
                with self.assertRaises(SystemExit) as exited:
                    assemble_runtime.main()
                self.assertEqual(exited.exception.code, 1)
        return json.loads(report.read_text(encoding="utf-8"))

    def test_the_report_names_what_each_deployed_file_became(self):
        first = self.run_reported()
        self.assertEqual({key: first[key] for key in ("version", "product", "succeeded", "failure")},
                         {"version": 1, "product": "sample", "succeeded": True, "failure": None})
        self.assertEqual(first["entries"], [
            {"path": "text/hello.src", "ids": ["sample.hello"], "result": "processed", "processor": "test.upper",
             "cached": False},
            {"path": "text/plain.txt", "ids": ["sample.plain"], "result": "copied", "processor": None}])
        again = self.run_reported()
        self.assertEqual(again["entries"][0]["result"], "cached")
        self.assertTrue(again["entries"][0]["cached"])
        self.assertEqual(again["entries"][1], first["entries"][1])

    def test_the_report_tells_a_kept_entry_and_whether_the_cache_answered(self):
        self.catalog["assets"][0]["settings"] = {"keep": True}
        for cached in (False, True):
            with self.subTest(cached=cached):
                entry = self.run_reported()["entries"][0]
                self.assertEqual((entry["result"], entry["processor"], entry["cached"]), ("kept", "test.upper", cached))

    def test_the_report_of_a_failing_processor_names_it_with_its_output(self):
        self.catalog["assets"][0]["settings"] = {"fail": True}
        report = self.run_reported(success=False)
        self.assertFalse(report["succeeded"])
        self.assertEqual(report["entries"], [])
        failure = report["failure"]
        self.assertEqual({key: failure[key] for key in ("path", "ids", "processor", "problem")},
                         {"path": "text/hello.src", "ids": ["sample.hello"], "processor": "test.upper",
                          "problem": "failed with exit status 3"})
        self.assertRegex(failure["log"], r"(?s)processor stdout: line 1 is wrong.*processor stderr: details")

    def test_the_report_of_a_failure_before_processing_names_no_file(self):
        self.catalog["assets"].append({"id": "sample.plain", "type": "text", "path": "text/plain.txt"})
        failure = self.run_reported(success=False)["failure"]
        self.assertEqual((failure["path"], failure["ids"], failure["processor"]), (None, None, None))
        self.assertIn("sample.plain", failure["problem"])

    def test_the_report_of_an_earlier_run_is_gone_before_assembly_starts(self):
        report = self.root / "content/report.json"
        report.parent.mkdir(parents=True)
        report.write_text('{"version": 1, "succeeded": true}')
        seen = []

        def assemble_checked(*arguments, **keywords):
            seen.append(report.exists())
            raise ValueError("stopped here")
        with mock.patch.object(assemble_runtime, "assemble", assemble_checked):
            failed = self.run_reported(success=False)
        self.assertEqual(seen, [False])
        self.assertEqual(failed["failure"]["problem"], "stopped here")


if __name__ == "__main__":
    unittest.main()
