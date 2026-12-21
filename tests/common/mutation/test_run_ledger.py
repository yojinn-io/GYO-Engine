"""run_mutations: every mutant run leaves one ledger line, the killing doctest test cases are read from the run's
output, and the ledger counts without deciding anything (v8-arch-gyo2-harness-mutation-ledger 4.1, 4.2)."""
import contextlib
import datetime
import io
import json
import os
import sys
import tempfile
import types
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

import run_mutations

SEPARATOR = "=" * 79

# The shape of doctest's console report (doctest.h ConsoleReporter::logTestStart, log_assert, log_message,
# test_case_exception, test_case_end).
FAILED_CHECK = f"""{SEPARATOR}
tests/common/kernel/WorldTests.cpp:120:
TEST CASE:  world: a despawned entity is gone
  after a flush

tests/common/kernel/WorldTests.cpp:131: ERROR: CHECK( world.Contains(entity) == false ) is NOT correct!
  values: CHECK( true == false )

"""
ONLY_A_MESSAGE = f"""{SEPARATOR}
tests/common/kernel/WorldTests.cpp:200:
TEST CASE:  world: a report that only logs

tests/common/kernel/WorldTests.cpp:204: MESSAGE: ERROR: this text is a message, not a failure

"""
CRASHED = f"""{SEPARATOR}
tests/common/net/ReplicationTests.cpp:40:
TEST CASE:  replication: a resync clears the ledger

tests/common/net/ReplicationTests.cpp:40: FATAL ERROR: test case CRASHED: SIGSEGV - Segmentation violation signal

"""
TIMED_OUT = f"""{SEPARATOR}
tests/common/os/ClockTests.cpp:10:
TEST CASE:  clock: a slow case

Test case exceeded time limit of 1.000000!
"""
FAILED_AS_EXPECTED = f"""{SEPARATOR}
tests/common/os/ClockTests.cpp:20:
TEST CASE:  clock: a case that may fail

Failed as expected so marking it as not failed
"""
SUMMARY = f"""{SEPARATOR}
[doctest] test cases:  5 |  1 passed |  4 failed | 0 skipped
[doctest] assertions: 9 |  5 passed |  4 failed |
[doctest] Status: FAILURE!
"""


class FailedCases(unittest.TestCase):
    def test_a_failed_check_a_crash_and_a_time_out_name_their_test_case(self):
        output = FAILED_CHECK + ONLY_A_MESSAGE + CRASHED + TIMED_OUT + FAILED_AS_EXPECTED + SUMMARY
        self.assertEqual(run_mutations.failed_cases(output), [
            "clock: a slow case", "replication: a resync clears the ledger", "world: a despawned entity is gone"])

    def test_a_case_that_failed_as_it_was_marked_to_did_not_fail(self):
        # should_fail, may_fail and expected_failures: the case's asserts fail, then test_case_end marks it as not
        # failed; with subcases the mark can come in a block of its own.
        for mark in ("Failed as expected so marking it as not failed",
                     "Allowed to fail so marking it as not failed",
                     "Failed exactly 1 times as expected so marking it as not failed!"):
            with self.subTest(mark=mark):
                one_block = FAILED_CHECK + mark + "\n"
                apart = FAILED_CHECK + FAILED_CHECK.split("\n\n")[0] + "\n\n" + mark + "\n"
                for output in (one_block, apart):
                    self.assertEqual(run_mutations.failed_cases(output + SUMMARY), [])

    def test_a_case_that_only_logged_a_message_did_not_fail(self):
        self.assertEqual(run_mutations.failed_cases(ONLY_A_MESSAGE + SUMMARY), [])

    def test_each_case_once_and_subcases_are_not_names_of_their_own(self):
        self.assertEqual(run_mutations.failed_cases(FAILED_CHECK + FAILED_CHECK), ["world: a despawned entity is gone"])

    def test_colours_do_not_hide_a_failure(self):
        coloured = FAILED_CHECK.replace("TEST CASE:  ", "\x1b[0;33mTEST CASE:  \x1b[0m").replace(
            " ERROR: ", " \x1b[0;31mERROR: \x1b[0m")
        self.assertEqual(run_mutations.failed_cases(coloured), ["world: a despawned entity is gone"])

    def test_msvc_style_lines_count(self):
        output = FAILED_CHECK.replace("WorldTests.cpp:131: ERROR", "WorldTests.cpp(131): ERROR")
        self.assertEqual(run_mutations.failed_cases(output), ["world: a despawned entity is gone"])


class CheckSeconds(unittest.TestCase):
    def test_a_command_without_a_target_has_no_build_seconds(self):
        mutant = {"id": "m", "command": ["{python}", "-c", "import time; time.sleep(0.05)"]}
        result = run_mutations.check(mutant, Path("."), "cmake")
        self.assertEqual(result.status, "passed")
        self.assertEqual(result.build_seconds, 0.0)
        self.assertGreaterEqual(result.test_seconds, 0.05)

    def test_a_target_build_and_its_test_are_timed_apart(self):
        steps = iter([("passed", "built", 3.0), ("failed", "tested", 7.0)])
        with mock.patch.object(run_mutations, "timed", lambda command, timeout: next(steps)):
            result = run_mutations.check({"id": "m", "target": "t", "command": ["x"]}, Path("."), "cmake")
        self.assertEqual(result, run_mutations.Check("failed", "tested", 3.0, 7.0))

    def test_a_failed_build_has_no_test_seconds(self):
        with mock.patch.object(run_mutations, "timed", lambda command, timeout: ("failed", "no", 2.0)):
            result = run_mutations.check({"id": "m", "target": "t"}, Path("."), "cmake")
        self.assertEqual(result, run_mutations.Check("build_failed", "no", 2.0, 0.0))


def records(path):
    return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]


class LedgerLines(unittest.TestCase):
    COMMON = {"head": "a" * 40, "catalog": "c.json", "catalog_sha256": "b" * 64, "build": "test",
              "platform": "macos-arm64"}

    def test_a_killed_doctest_mutant_names_its_killers_and_its_seconds(self):
        with tempfile.TemporaryDirectory() as root:
            ledger = run_mutations.Ledger(Path(root) / "deep" / "l.jsonl", self.COMMON)
            ledger.write({"id": "m", "file": "f.cpp", "target": "t"}, "killed",
                         run_mutations.Check("failed", FAILED_CHECK + ONLY_A_MESSAGE, 4.5, 1.25))
            [line] = records(Path(root) / "deep" / "l.jsonl")
        self.assertEqual({k: line[k] for k in self.COMMON}, self.COMMON)
        self.assertEqual((line["id"], line["file"], line["outcome"]), ("m", "f.cpp", "killed"))
        self.assertEqual(line["killed_by"], ["world: a despawned entity is gone"])
        self.assertEqual((line["build_seconds"], line["test_seconds"]), (4.5, 1.25))
        self.assertEqual((line["operator"], line["line_sha"]), (None, None))
        datetime.datetime.strptime(line["time"], "%Y-%m-%dT%H:%M:%S.%fZ")

    def test_only_a_killed_doctest_mutant_has_killers(self):
        result = run_mutations.Check("failed", FAILED_CHECK)
        with tempfile.TemporaryDirectory() as root:
            ledger = run_mutations.Ledger(Path(root) / "l.jsonl", self.COMMON)
            ledger.write({"id": "survived", "target": "t"}, "wrong_failure", result)
            ledger.write({"id": "command", "target": "t", "command": ["x"]}, "killed", result)
            ledger.write({"id": "build", "target": "t", "expect_build_failure": True}, "killed", result)
            lines = records(Path(root) / "l.jsonl")
        self.assertEqual([line["killed_by"] for line in lines], [[], [], []])

    def test_a_generated_mutant_keeps_its_operator_and_line(self):
        with tempfile.TemporaryDirectory() as root:
            ledger = run_mutations.Ledger(Path(root) / "l.jsonl", self.COMMON)
            ledger.write({"id": "auto:f.cpp:0123456789ab:relational", "file": "f.cpp", "target": "t",
                          "operator": "relational", "line_sha": "c" * 64}, "survived")
            [line] = records(Path(root) / "l.jsonl")
        self.assertEqual((line["operator"], line["line_sha"]), ("relational", "c" * 64))

    def test_a_ledger_that_cannot_be_written_warns_once_and_decides_nothing(self):
        with tempfile.TemporaryDirectory() as root:
            blocker = Path(root) / "file"
            blocker.write_text("", encoding="utf-8")
            ledger = run_mutations.Ledger(blocker / "l.jsonl", self.COMMON)
            out = io.StringIO()
            with redirect_stdout(out):
                ledger.write({"id": "a"}, "killed")
                ledger.write({"id": "b"}, "killed")
        self.assertEqual(out.getvalue().count("ledger: cannot write"), 1)


class DefaultLedger(unittest.TestCase):
    NOW = datetime.datetime(2026, 12, 21, 3, 4, 5, tzinfo=datetime.timezone.utc)

    def place(self, branch):
        answers = {"--git-common-dir": "/checkout/.git", "HEAD": branch}
        with mock.patch.object(run_mutations, "git_line", lambda *a: answers[a[-1]]):
            return run_mutations.default_ledger("0123456789abcdef", self.NOW)

    def test_it_is_in_the_main_checkout_under_the_branch(self):
        self.assertEqual(self.place("claude/harness-mutation-ledger"), Path(
            "/checkout/build/evidence/mutation-history/claude/harness-mutation-ledger/20261221T030405Z-012345678.jsonl"))

    def test_a_detached_head_is_kept_apart(self):
        self.assertEqual(self.place("HEAD").parent.name, "detached")

    def test_outside_a_checkout_there_is_none(self):
        with mock.patch.object(run_mutations, "git_line", lambda *a: None):
            self.assertIsNone(run_mutations.default_ledger("0", self.NOW))


class WithoutGit(unittest.TestCase):
    def test_no_git_is_no_line_not_a_crash(self):
        with mock.patch.object(run_mutations.subprocess, "run", side_effect=FileNotFoundError("git")):
            self.assertIsNone(run_mutations.git_line("rev-parse", "HEAD"))


class PlatformName(unittest.TestCase):
    def test_the_os_and_the_machine(self):
        for system, machine, name in (("linux", "x86_64", "linux-x64"), ("darwin", "arm64", "macos-arm64"),
                                      ("win32", "AMD64", "windows-x64"), ("linux", "aarch64", "linux-arm64")):
            with mock.patch.object(sys, "platform", system), \
                    mock.patch.object(run_mutations.platform, "machine", lambda m=machine: m):
                self.assertEqual(run_mutations.platform_name(), name)


class MainWritesTheLedger(unittest.TestCase):
    def test_every_mutant_run_is_one_line_with_the_runners_own_outcome(self):
        passes = ["{python}", "-c", ""]
        mutants = [
            {"id": "gone", "file": "tests/common/mutation/README.md", "find": "\u0000none\u0000", "replace": "",
             "expect": ".", "command": passes},
            {"id": "skipped", "file": "tests/common/mutation/README.md", "find": "x", "replace": "y", "expect": ".",
             "command": passes, "platforms": ["no-such-platform"]}]
        with tempfile.TemporaryDirectory() as root:
            build, path, ledger = Path(root) / "build", Path(root) / "mutations.json", Path(root) / "l.jsonl"
            build.mkdir()
            (build / "CMakeCache.txt").write_text("", encoding="utf-8")
            path.write_text(json.dumps({"mutants": mutants}), encoding="utf-8")
            out = io.StringIO()
            with mock.patch.object(sys, "argv", ["run_mutations.py", "--build-dir", str(build), "--catalog",
                                                 str(path), "--ledger", str(ledger)]), \
                    mock.patch.dict(os.environ, {}, clear=False), redirect_stdout(out):
                status = run_mutations.main()
            lines = records(ledger)
        self.assertEqual(status, 1)
        self.assertIn("gone: stale", out.getvalue())
        self.assertEqual({line["id"]: line["outcome"] for line in lines}, {"skipped": "skipped", "gone": "stale"})
        self.assertTrue(all(line["catalog"] == path.as_posix() and len(line["catalog_sha256"]) == 64
                            and line["build"] == "test" for line in lines))

    def run_main(self, catalog, *arguments, picked=None):
        mutants = [{"id": "a", "file": "tests/common/mutation/README.md", "find": "\u0000none\u0000", "replace": "",
                    "expect": ".", "command": ["{python}", "-c", ""]},
                   {"id": "b", "file": "tests/common/mutation/README.md", "find": "\u0000none\u0000", "replace": "",
                    "expect": ".", "command": ["{python}", "-c", ""]}]
        with tempfile.TemporaryDirectory() as root:
            build, path, ledger = Path(root) / "build", Path(root) / "mutations.json", Path(root) / "l.jsonl"
            build.mkdir()
            (build / "CMakeCache.txt").write_text("", encoding="utf-8")
            path.write_text(json.dumps({**catalog, "mutants": mutants}), encoding="utf-8")
            out = io.StringIO()
            with mock.patch.object(sys, "argv", ["run_mutations.py", "--build-dir", str(build), "--catalog",
                                                 str(path), "--ledger", str(ledger), *arguments]), \
                    mock.patch.object(run_mutations, "changed_since", return_value=picked) as selecting, \
                    redirect_stdout(out):
                status = run_mutations.main()
            return status, (records(ledger) if ledger.exists() else []), selecting

    def test_a_catalog_with_a_name_is_recorded_under_it(self):
        _, lines, _ = self.run_main({"name": "auto"})
        self.assertEqual({line["catalog"] for line in lines}, {"auto"})

    def test_changed_since_runs_what_the_selection_picks_for_this_catalog(self):
        status, lines, selecting = self.run_main({"name": "auto"}, "--changed-since", "abc", "--clause", "d 1",
                                                 picked={"b": ["line: f.cpp:3"]})
        self.assertEqual([line["id"] for line in lines], ["b"])
        args, build, head, name = selecting.call_args.args
        self.assertEqual((args.changed_since, args.clause, name), ("abc", ["d 1"], "auto"))

    def test_a_selection_that_cannot_be_made_is_a_baseline_error(self):
        status, lines, _ = self.run_main({}, "--changed-since", "abc", picked=None)
        self.assertEqual((status, lines), (2, []))

    def test_changed_since_and_only_do_not_go_together(self):
        with redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()), \
                self.assertRaises(SystemExit):
            self.run_main({}, "--changed-since", "abc", "--only", "a")


class ChangedSince(unittest.TestCase):
    def test_the_catalogs_ids_come_with_their_reasons(self):
        chosen = types.SimpleNamespace(run={"auto": ["g"], "c.json": ["x"]},
                                       reasons={("auto", "g"): ["auto: f.cpp:3 relational"], ("c.json", "x"): ["t"]},
                                       summary=lambda: ["change: 2 to run"])
        args = types.SimpleNamespace(changed_since="HEAD", cmake="cmake", clause=[], no_reuse=False)
        with mock.patch.object(run_mutations.selection, "read_model"), \
                mock.patch.object(run_mutations.selection, "select", return_value=chosen) as selecting, \
                redirect_stdout(io.StringIO()) as out:
            picked = run_mutations.changed_since(args, Path("b"), "h" * 40, "auto")
        self.assertEqual(picked, {"g": ["auto: f.cpp:3 relational"]})
        self.assertIn("g: selected (auto: f.cpp:3 relational)", out.getvalue())
        self.assertTrue(selecting.call_args.kwargs["reuse"])

    def test_what_cannot_be_resolved_is_printed_and_nothing_is_picked(self):
        args = types.SimpleNamespace(changed_since="HEAD", cmake="cmake", clause=[], no_reuse=True)
        with mock.patch.object(run_mutations.selection, "read_model",
                               side_effect=run_mutations.selection.Unresolved(["not at the head"])), \
                redirect_stdout(io.StringIO()) as out:
            self.assertIsNone(run_mutations.changed_since(args, Path("b"), "h" * 40, "auto"))
        self.assertIn("not at the head", out.getvalue())


if __name__ == "__main__":
    unittest.main()
