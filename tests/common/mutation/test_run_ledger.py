"""run_mutations: every mutant run leaves one ledger line, the killing doctest test cases are read from the run's
output, and the ledger counts without deciding anything (v8-arch-gyo2-harness-mutation-ledger 4.1, 4.2)."""
import contextlib
import datetime
import io
import json
import os
import subprocess
import sys
import tempfile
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

    def test_the_next_command_runs_only_when_the_first_passed(self):
        ran = []
        outcomes = {"one": ("passed", "1", 1.0), "two": ("failed", "2", 2.0), "three": ("passed", "3", 4.0)}

        def timed(command, timeout):
            ran.append(command[0])
            return outcomes[command[0]]

        with mock.patch.object(run_mutations, "timed", timed):
            result = run_mutations.check({"id": "m", "command": ["one"], "then": [["two"], ["three"]]}, Path("."),
                                         "cmake")
        self.assertEqual(ran, ["one", "two"])
        self.assertEqual(result, run_mutations.Check("failed", "2", 0.0, 3.0))

    def test_a_check_that_runs_more_commands_has_a_baseline_of_its_own(self):
        one = {"id": "a", "command": ["x"]}
        self.assertNotEqual(run_mutations.check_key(one), run_mutations.check_key({**one, "then": [["y"]]}))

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


class CleanCheckout(unittest.TestCase):
    """The runner in a repository of its own: a result is the head's only when the checkout was the head's."""

    CHECK = """import pathlib, subprocess, sys
LEFT = 0
MOVED = 0
FAILS = 0
if LEFT:
    pathlib.Path("left.txt").write_text("")
if MOVED:
    subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "--allow-empty", "-m", "2"],
                   check=True)
sys.exit("wrong" if FAILS or LEFT or MOVED else 0)
"""

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.out = Path(directory.name) / "out"
        self.root = Path(directory.name) / "repository"
        self.root.mkdir()
        (self.root / "check.py").write_text(self.CHECK, encoding="utf-8")
        (self.root / ".gitignore").write_text("build/\n", encoding="utf-8")
        (self.root / "build").mkdir()
        (self.root / "build" / "CMakeCache.txt").write_text("", encoding="utf-8")
        for arguments in (["init", "-q"], ["add", "-A"],
                          ["-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "-m", "1"]):
            subprocess.run(["git", "-C", str(self.root), *arguments], check=True)

    def clean(self, *names, status=0, **others):
        """[clean] of the ledger lines of one mutant per name, which sets that variable of check.py to 1, and of one
        per keyword with those fields instead; the runner's exit status is `status`."""
        mutants = [{"id": n, "file": "check.py", "find": f"{n} = 0", "replace": f"{n} = 1", "expect": "wrong",
                    "command": ["{python}", "check.py"], **others.get(n, {})} for n in (*names, *others)]
        self.out.mkdir(exist_ok=True)
        (self.out / "mutations.json").write_text(json.dumps({"mutants": mutants}), encoding="utf-8")
        ledger, text = self.out / "l.jsonl", io.StringIO()
        ledger.unlink(missing_ok=True)
        with mock.patch.object(run_mutations, "REPOSITORY", self.root), redirect_stdout(text), \
                mock.patch.object(sys, "argv", ["run_mutations.py", "--build-dir", "build", "--catalog",
                                                str(self.out / "mutations.json"), "--ledger", str(ledger)]):
            self.assertEqual(run_mutations.main(), status)
        self.text = text.getvalue()
        return [line.get("clean", "no such field") for line in records(ledger)]

    def test_a_result_of_the_committed_head_is_clean(self):
        self.assertEqual(self.clean("FAILS"), [True])
        self.assertNotIn("uncommitted", self.text)
        self.assertNotIn("not known to be", self.text)

    def test_an_uncommitted_change_is_not_clean(self):
        (self.root / "check.py").write_text(self.CHECK + "# more\n", encoding="utf-8")
        self.assertEqual(self.clean("FAILS"), [False])
        self.assertIn("uncommitted", self.text)

    def test_a_file_not_added_is_not_clean(self):
        (self.root / "new.py").write_text("", encoding="utf-8")
        self.assertEqual(self.clean("FAILS"), [False])

    def test_a_change_made_during_the_run_is_not_clean(self):
        # The change comes while LEFT is checked: neither its result nor a later one is the head's.
        self.assertEqual(self.clean("FAILS", "LEFT", "FAILS"), [True, False, False])
        self.assertIn("2 of the results are not known to be of a clean checkout", self.text)

    def test_a_head_that_moved_during_the_run_is_not_clean(self):
        self.assertEqual(self.clean("FAILS", "MOVED", "FAILS"), [True, False, False])

    def test_a_mutant_that_was_not_run_says_the_checkout_was_not_clean_too(self):
        (self.root / "new.py").write_text("", encoding="utf-8")
        stale = {"find": "nowhere"}
        elsewhere = {"platforms": ["no-such-platform"]}
        self.assertEqual(self.clean("FAILS", FAILS_=stale, status=1), [False, False])
        self.assertEqual(self.clean("FAILS", FAILS_=elsewhere), [False, False])

    def test_without_git_it_is_not_known(self):
        with mock.patch.object(run_mutations, "git_line", lambda *a: None):
            self.assertEqual(self.clean("FAILS"), [None])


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

    def run_main(self, catalog, *arguments, chosen=None):
        """Run the runner on a catalog of two mutants (a and b); `chosen`, a selection file's content, is written
        out and named for "{selection}" in the arguments."""
        mutants = [{"id": "a", "file": "tests/common/mutation/README.md", "find": "\u0000none\u0000", "replace": "",
                    "expect": ".", "command": ["{python}", "-c", ""]},
                   {"id": "b", "file": "tests/common/mutation/README.md", "find": "\u0000none\u0000", "replace": "",
                    "expect": ".", "command": ["{python}", "-c", ""]}]
        with tempfile.TemporaryDirectory() as root:
            build, path, ledger = Path(root) / "build", Path(root) / "mutations.json", Path(root) / "l.jsonl"
            build.mkdir()
            (build / "CMakeCache.txt").write_text("", encoding="utf-8")
            path.write_text(json.dumps({**catalog, "mutants": mutants}), encoding="utf-8")
            selection_file = Path(root) / "selection.json"
            selection_file.write_text(json.dumps(chosen or {}), encoding="utf-8")
            arguments = [str(selection_file) if a == "{selection}" else a for a in arguments]
            out = io.StringIO()
            with mock.patch.object(sys, "argv", ["run_mutations.py", "--build-dir", str(build), "--catalog",
                                                 str(path), "--ledger", str(ledger), *arguments]), \
                    redirect_stdout(out):
                status = run_mutations.main()
            return status, (records(ledger) if ledger.exists() else []), out.getvalue()

    def test_no_check_writes_python_bytecode(self):
        # A .pyc of a mutant put back within its second at its length would be read by the next check.
        with mock.patch.dict(os.environ, {"PYTHONDONTWRITEBYTECODE": ""}):
            self.run_main({})
            self.assertEqual(os.environ["PYTHONDONTWRITEBYTECODE"], "1")

    def test_a_catalog_with_a_name_is_recorded_under_it(self):
        _, lines, _ = self.run_main({"name": "auto"})
        self.assertEqual({line["catalog"] for line in lines}, {"auto"})

    def test_a_selection_file_runs_what_it_chose_for_this_catalog_and_nothing_is_selected_again(self):
        chosen = self.chosen({"auto": ["b"], "other/mutations.json": ["a"]})
        status, lines, out = self.run_main({"name": "auto"}, "--selection", "{selection}", chosen=chosen)
        self.assertEqual([line["id"] for line in lines], ["b"])
        self.assertIn("b: selected (auto: f.cpp:3 relational)", out)

    @staticmethod
    def chosen(run, head=None):
        """A selection file's content, made at this checkout's head: `run`, a reason for each."""
        return {"base": "b" * 40, "head": head or run_mutations.git_line("rev-parse", "HEAD"), "run": run,
                "reasons": [{"catalog": c, "id": i, "value": ["auto: f.cpp:3 relational"]}
                            for c, ids in run.items() for i in ids]}

    def assert_refused(self, why, *arguments, chosen=None):
        status, lines, out = self.run_main({"name": "auto"}, *arguments, chosen=chosen)
        self.assertEqual((status, lines), (2, []))
        self.assertIn(why, out)

    def test_a_selection_of_another_head_is_refused(self):
        self.assert_refused("made at hhhhhhhhh", "--selection", "{selection}",
                            chosen=self.chosen({"auto": ["b"]}, "h" * 40))

    def test_a_selected_mutant_the_catalog_does_not_have_is_refused(self):
        self.assert_refused("has no mutant gone", "--selection", "{selection}",
                            chosen=self.chosen({"auto": ["b", "gone"]}))

    def test_a_catalog_the_selection_does_not_name_is_refused(self):
        self.assert_refused("does not name auto", "--selection", "{selection}",
                            chosen=self.chosen({"other/mutations.json": ["a"]}))

    def test_an_only_the_catalog_does_not_have_is_refused(self):
        self.assert_refused("has no mutant gone", "--only", "a", "gone")

    def test_a_catalog_whose_mutants_were_all_cut_runs_none_and_says_so(self):
        chosen = {**self.chosen({"auto": ["b"]}), "run": {}}
        status, lines, out = self.run_main({"name": "auto"}, "--selection", "{selection}", chosen=chosen)
        self.assertEqual((status, lines), (0, []))
        self.assertIn("none of auto to run", out)

    def test_a_selection_file_and_only_do_not_go_together(self):
        with redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()), \
                self.assertRaises(SystemExit):
            self.run_main({}, "--selection", "{selection}", "--only", "a")


if __name__ == "__main__":
    unittest.main()
