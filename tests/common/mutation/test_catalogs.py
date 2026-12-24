"""catalogs.py: what a catalog is and what the tools that read catalogs share."""
import subprocess
import tempfile
import unittest
from pathlib import Path

import catalogs


class Catalogs(unittest.TestCase):
    def test_a_catalog_is_named_as_one_wherever_it_lies(self):
        for path in ("tests/common/mutation/runner_mutations.json", "docs/a/scripts/mutations.json",
                     "x/net_mutations.json"):
            self.assertTrue(catalogs.is_catalog(path), path)
        for path in ("tests/common/mutation/select.json", "mutations/readme.md", "mutations.json.bak"):
            self.assertFalse(catalogs.is_catalog(path), path)

    def test_the_catalogs_of_a_commit_and_the_builds_they_ask_for(self):
        with tempfile.TemporaryDirectory() as directory:
            def git(*arguments):
                subprocess.run(["git", "-C", directory, *arguments], check=True, stdout=subprocess.DEVNULL)
            git("init", "-q")
            (Path(directory) / "a").mkdir()
            (Path(directory) / "a" / "x_mutations.json").write_text('{"build": "asan", "mutants": [{"id": "m"}]}')
            (Path(directory) / "a" / "mutations_notes.json").write_text('{"notes": []}')
            git("add", "-A")
            git("-c", "user.name=t", "-c", "user.email=t@example.com", "commit", "-q", "-m", "c")
            found, builds = catalogs.catalogs_at("HEAD", builds=True, root=Path(directory))
        self.assertEqual(found, {"a/x_mutations.json": [{"id": "m"}]})
        self.assertEqual(builds, {"a/x_mutations.json": "asan"})

    def test_a_catalog_whose_mutants_name_no_target_and_no_command_has_a_runner_of_its_own(self):
        self.assertTrue(catalogs.own_runner([{"id": "z", "file": "f"}]))
        self.assertFalse(catalogs.own_runner([{"id": "z", "file": "f"}, {"id": "y", "target": "t"}]))
        self.assertFalse(catalogs.own_runner([]))


class CaseFilters(unittest.TestCase):
    def test_filters_split_at_unescaped_commas(self):
        self.assertEqual(catalogs.doctest_filters("a\\,b,c,\\x,,"), ["a,b", "c", "\\x"])
        self.assertEqual(catalogs.doctest_filters_of(["-s", "-tc=a\\,b,c*", "--test-case=d"]), ["a,b", "c*", "d"])

    def test_no_filter_is_every_case(self):
        self.assertIsNone(catalogs.doctest_filters_of(["-s"]))
        self.assertIsNone(catalogs.doctest_filters_of(["-tc="]))


class DefaultBaseRef(unittest.TestCase):
    def test_no_default_branch_of_origin_stops_the_plan(self):
        with tempfile.TemporaryDirectory() as directory:
            subprocess.run(["git", "init", "-q", directory], check=True)
            with self.assertRaises(SystemExit) as stopped:
                catalogs.default_base_ref(Path(directory))
        self.assertIn("--base-ref", str(stopped.exception))

    def test_the_default_branch_of_origin_is_read_from_origin_head(self):
        with tempfile.TemporaryDirectory() as directory:
            def git(*arguments):
                subprocess.run(["git", "-C", directory, *arguments], check=True, stdout=subprocess.DEVNULL)
            git("init", "-q")
            git("-c", "user.name=t", "-c", "user.email=t@example.com", "commit", "-q", "--allow-empty", "-m", "c")
            git("update-ref", "refs/remotes/origin/trunk", "HEAD")
            git("symbolic-ref", "refs/remotes/origin/HEAD", "refs/remotes/origin/trunk")
            self.assertEqual(catalogs.default_base_ref(Path(directory)), "origin/trunk")


if __name__ == "__main__":
    unittest.main()
