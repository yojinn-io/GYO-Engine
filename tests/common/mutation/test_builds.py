"""run_mutations: a catalog runs only in a build directory of the build it asks for (builds.json), with that build's
environment; a mismatch is a baseline error, never survivors."""
import io
import json
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

import run_mutations

CACHE = """# This is the CMakeCache file.
//Flags used by the CXX compiler during all build types.
CMAKE_CXX_FLAGS:STRING=-fsanitize=thread
CMAKE_C_FLAGS:STRING=-fsanitize=thread
GYO_GAMES:STRING=
BUILD_TESTING:BOOL=ON
"""


class CacheEntries(unittest.TestCase):
    def test_entries_are_read_with_empty_values_and_comments_skipped(self):
        entries = run_mutations.cache_entries(CACHE)
        self.assertEqual(entries["CMAKE_CXX_FLAGS"], "-fsanitize=thread")
        self.assertEqual(entries["GYO_GAMES"], "")
        self.assertNotIn("# This is the CMakeCache file.", entries)


class BuildMismatches(unittest.TestCase):
    def test_every_cache_variable_of_the_build_must_be_as_it_says(self):
        build = {"cache": {"CMAKE_CXX_FLAGS": "-fsanitize=thread", "GYO_GAMES": ""}, "env": {}}
        self.assertEqual(run_mutations.build_mismatches(build, run_mutations.cache_entries(CACHE)), [])
        self.assertEqual(len(run_mutations.build_mismatches(build, {"GYO_GAMES": ""})), 1)
        self.assertEqual(len(run_mutations.build_mismatches(build, {"CMAKE_CXX_FLAGS": "", "GYO_GAMES": ""})), 1)

    def test_the_repository_s_builds_name_test_and_the_sanitizers(self):
        builds = json.loads(run_mutations.BUILDS.read_text(encoding="utf-8"))["builds"]
        self.assertEqual(builds["test"]["cache"], {})
        self.assertIn("-fsanitize=thread", builds["tsan"]["cache"]["CMAKE_CXX_FLAGS"])


class Main(unittest.TestCase):
    def run_catalog(self, catalog, cache):
        with tempfile.TemporaryDirectory() as root:
            build, path = Path(root) / "build", Path(root) / "mutations.json"
            build.mkdir()
            if cache is not None:
                (build / "CMakeCache.txt").write_text(cache, encoding="utf-8")
            path.write_text(json.dumps(catalog), encoding="utf-8")
            out = io.StringIO()
            ledger = Path(root) / "ledger.jsonl"
            with mock.patch.object(sys, "argv", ["run_mutations.py", "--build-dir", str(build), "--catalog", str(path),
                                                 "--ledger", str(ledger)]), \
                    mock.patch.dict(os.environ, {}, clear=False), redirect_stdout(out):
                status = run_mutations.main()
                environment = dict(os.environ)
            return status, out.getvalue(), environment

    def test_a_sanitizer_catalog_in_an_ordinary_build_is_refused_not_run(self):
        status, out, _ = self.run_catalog({"build": "tsan", "mutants": [{"id": "m"}]}, "CMAKE_CXX_FLAGS:STRING=\n")
        self.assertEqual(status, 2)
        self.assertIn("baseline build 'tsan' does not match", out)
        self.assertNotIn("m:", out)

    def test_a_build_directory_without_a_cache_is_refused_for_a_build_with_cache_variables(self):
        self.assertEqual(self.run_catalog({"build": "asan", "mutants": [{"id": "m"}]}, None)[0], 2)

    def test_an_unknown_build_is_refused(self):
        status, out, _ = self.run_catalog({"build": "msan", "mutants": []}, CACHE)
        self.assertEqual(status, 2)
        self.assertIn("'msan' is not one of builds.json", out)

    def test_a_matching_build_runs_with_its_environment(self):
        status, out, environment = self.run_catalog({"build": "tsan", "mutants": []}, CACHE)
        self.assertEqual(environment["TSAN_OPTIONS"], "ignore_interceptors_accesses=0")
        self.assertIn("0/0 killed", out)

    def test_a_catalog_without_a_build_is_the_test_build(self):
        self.assertIn("0/0 killed", self.run_catalog({"mutants": []}, "")[1])


class RunOrder(unittest.TestCase):
    """The runner restores each mutant's file and rebuilds what changed; mutants of one file in a row rebuild only
    that file's dependants once, so the runner runs a catalog file by file, each file where it first appears."""

    def test_a_catalogs_mutants_run_file_by_file_in_the_order_each_file_first_appears(self):
        command = ["{python}", "-c", ""]
        a, b = "tests/common/mutation/builds.json", "tests/common/mutation/README.md"
        mutants = [{"id": i, "file": f, "find": "\u0000no such text\u0000", "replace": "", "expect": ".",
                    "command": command} for i, f in (("a1", a), ("b1", b), ("a2", a), ("b2", b), ("a3", a))]
        status, out, _ = Main.run_catalog(self, {"mutants": mutants}, "")
        order = [line.split(":")[0] for line in out.splitlines() if line.endswith(")") and ": stale" in line]
        self.assertEqual(order, ["a1", "a2", "a3", "b1", "b2"])
        self.assertEqual(status, 1)


if __name__ == "__main__":
    unittest.main()
