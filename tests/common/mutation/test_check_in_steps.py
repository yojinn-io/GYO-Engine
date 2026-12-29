"""run_mutations: a doctest mutant any failure kills runs its file's related cases first and stops at the first
failure; only a whole run lets it survive (v8-arch-gyo2-mutation-speed 2)."""
import io
import json
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

import catalogs
import run_mutations

GENERATED = {"id": "g", "file": "a.cpp", "target": "t", "find": "1", "replace": "2", "expect": ""}


def entry(identifier="e", **fields):
    return {"id": identifier, "file": "a.cpp", "target": "t", "cases": "a: one", "expect": "x", **fields}


def failure(case):
    return f"{'=' * 79}\nTests.cpp:1:\nTEST CASE:  {case}\n\nTests.cpp:2: ERROR: CHECK( x ) is NOT correct!\n"


class AnyFailureKills(unittest.TestCase):
    def test_only_a_whole_executable_whose_expect_takes_any_output(self):
        self.assertTrue(run_mutations.any_failure_kills(GENERATED))
        for field in ({"expect": "world: x"}, {"cases": "a*"}, {"command": ["x"]}, {"expect_build_failure": True}):
            with self.subTest(field):
                self.assertFalse(run_mutations.any_failure_kills({**GENERATED, **field}))


class RelatedCases(unittest.TestCase):
    def related(self, *entries):
        return run_mutations.related_cases(GENERATED, {"c.json": list(entries[:1]), "d.json": list(entries[1:])})

    def test_the_cases_of_every_catalog_for_the_file_in_its_executable_each_once(self):
        self.assertEqual(self.related(entry(cases=r"b: x\, y,a: one"), entry(cases="a: one,c*")), r"a: one,b: x\, y,c*")

    def test_other_files_other_executables_and_commands_name_none(self):
        self.assertEqual(self.related(entry(file="b.cpp"), entry(target="u"), entry(command=["x"]), entry(cases=""),
                                      entry(cases=None)), "")

    def test_the_cases_the_selection_found_are_named_whole_beside_the_catalogs(self):
        related = run_mutations.related_cases({**GENERATED, "first_cases": ["b, c", r"d\e"]}, {"c.json": [entry()]})
        self.assertEqual(catalogs.doctest_filters(related), ["a: one", "b, c", r"d\e"])


class Steps(unittest.TestCase):
    """check_in_steps against runs answered in turn."""

    def steps(self, related, *answers):
        ran, answers = [], iter(answers)

        def timed(command, timeout):
            ran.append(command[1:])
            return next(answers)
        with mock.patch.object(run_mutations, "timed", timed):
            return ran, run_mutations.check_in_steps("t", related, 900)

    def test_a_related_case_that_fails_ends_the_check(self):
        ran, result = self.steps("a*", ("failed", "out", 1.0))
        self.assertEqual(ran, [["-tc=a*", "--abort-after=1"]])
        self.assertEqual(result, ("failed", "out", 1.0, "related"))

    def test_related_cases_that_pass_leave_it_to_the_whole_executable(self):
        for status in ("failed", "passed"):
            with self.subTest(status):
                ran, result = self.steps("a*", ("passed", "", 1.0), (status, "whole", 5.0))
                self.assertEqual(ran[1:], [["--abort-after=1"]])
                self.assertEqual(result, (status, "whole", 6.0, "whole"))

    def test_a_stopped_run_that_hangs_is_decided_by_the_whole_one_not_stopped(self):
        # A test that fails a check before it lets its thread go hangs only when stopped at that check.
        for related, hangs in (("a*", ["-tc=a*", "--abort-after=1"]), ("", ["--abort-after=1"])):
            for status in ("failed", "passed", "timeout"):
                with self.subTest(related=related, status=status):
                    ran, result = self.steps(related, ("timeout", "", 900.0), (status, "all", 30.0))
                    self.assertEqual(ran, [hangs, []])
                    self.assertEqual(result, (status, "all", 930.0, "again"))

    def test_related_cases_that_cannot_start_leave_it_to_the_whole_executable(self):
        # Such as a command line longer than Windows takes.
        self.assertEqual(self.steps("a*", ("error", "", 0.0), ("passed", "", 5.0))[1][0], "passed")

    def test_no_related_case_runs_the_whole_executable_only(self):
        self.assertEqual(self.steps("", ("passed", "", 5.0)), ([["--abort-after=1"]], ("passed", "", 5.0, "whole")))

    def test_a_stop_at_a_case_that_may_fail_is_no_pass(self):
        # doctest stops at a should_fail case's failure too, reports success and has not run the cases after it.
        ran, result = self.steps("", ("passed", "Aborting - too many failed asserts!\n", 2.0), ("failed", "all", 5.0))
        self.assertEqual(ran, [["--abort-after=1"], []])
        self.assertEqual(result, ("failed", "all", 7.0, "again"))


class Main(unittest.TestCase):
    """The runner in a repository of its own, with an executable whose cases fail by what a.cpp holds."""

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name) / "repository"
        self.out = Path(directory.name)
        (self.root / "build").mkdir(parents=True)
        (self.root / "build" / "CMakeCache.txt").write_text("", encoding="utf-8")
        (self.root / ".gitignore").write_text("build/\n", encoding="utf-8")
        (self.root / "a.cpp").write_text("near = 0; far = 0; none = 0;\n", encoding="utf-8")
        (self.root / "mutations.json").write_text(json.dumps({"mutants": [entry(cases="near")]}), encoding="utf-8")
        for arguments in (["init", "-q"], ["add", "-A"],
                          ["-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "-m", "1"]):
            subprocess.run(["git", "-C", str(self.root), *arguments], check=True)
        self.alone = "passed"  # what the related cases give on the unmutated tree
        self.stopped = "passed"  # what the whole executable gives there when it stops at a failure
        self.ran, self.built, self.rebuilt = [], [], []

    def other(self, command, timeout):
        """A second executable, of the cases "near" (which never fails here) and "none"."""
        broken = "none = 1" in (self.root / "a.cpp").read_text(encoding="utf-8")
        return ("failed", failure("none"), 1.0) if broken and "-tc=near" not in command else ("passed", "", 1.0)

    def timed(self, command, timeout):
        if "--build" in command:
            self.built.append(command[command.index("--target") + 1:])
            return "passed", "", 0.0
        self.ran.append(command[1:])
        if command[0] == "other":
            return self.other(command, timeout)
        source = (self.root / "a.cpp").read_text(encoding="utf-8")
        related = "-tc=near" in command
        for given in ((self.alone,) if related else (self.stopped,) if command[1:] else ()):
            if given != "passed":
                return given.removesuffix(" stopped"), failure("near") + run_mutations.STOPPED, 1.0
        for case in ("near",) if related else ("near", "far"):
            if f"{case} = 1" in source:
                return "failed", failure(case), 1.0
        return "passed", "", 1.0

    def rebuild(self, command, timeout):
        self.rebuilt.append(command[-1])
        return "passed", ""

    def run_main(self, *names, cases="near", without=(), **fields):
        """`without`: those of `names` that have none of the `fields`."""
        mutants = [{**GENERATED, "id": n, "find": f"{n} = 0", "replace": f"{n} = 1", **({} if n in without else fields)}
                   for n in names]
        named = {} if cases else {"catalogs_at": lambda head, root: {}}  # no catalog names a case of the file
        path, ledger, text = self.out / "auto.json", self.out / "l.jsonl", io.StringIO()
        path.write_text(json.dumps({"name": "auto", "mutants": mutants}), encoding="utf-8")
        with mock.patch.object(run_mutations, "REPOSITORY", self.root), redirect_stdout(text), \
                mock.patch.object(run_mutations, "timed", self.timed), \
                mock.patch.object(run_mutations, "executable", lambda build_dir, name: name), \
                mock.patch.multiple(run_mutations, **named or {"catalogs_at": run_mutations.catalogs_at}), \
                mock.patch.object(run_mutations, "run", self.rebuild), \
                mock.patch.object(sys, "argv", ["run_mutations.py", "--build-dir", "build", "--catalog", str(path),
                                                "--ledger", str(ledger)]):
            run_mutations.main()
        lines = [json.loads(line) for line in ledger.read_text(encoding="utf-8").splitlines()]
        return {line["id"]: (line["outcome"], line["stage"], line["killed_by"]) for line in lines}, text.getvalue()

    def test_each_mutant_is_killed_by_the_step_that_finds_it_or_survives_the_whole(self):
        found, _ = self.run_main("near", "far", "none")
        self.assertEqual(found, {"near": ("killed", "related", ["near"]), "far": ("killed", "whole", ["far"]),
                                 "none": ("survived", "whole", [])})

    def test_the_first_cases_change_which_step_decides_and_not_the_outcome(self):
        # Of the unmutated tree the related cases pass, or fail and are not used.
        for self.alone in ("passed", "failed"):
            with self.subTest(self.alone):
                with_them, text = self.run_main("near", "far", "none", first_cases=["near"], cases="")
                without, _ = self.run_main("near", "far", "none", cases="")
                self.assertEqual({i: r[0] for i, r in with_them.items()}, {i: r[0] for i, r in without.items()})
                self.assertEqual(with_them["near"][1], "related" if self.alone == "passed" else "whole")
                self.assertEqual("related cases of a.cpp: failed unmutated, not used" in text, self.alone == "failed")
                self.assertIn(f"killed by: the cases run first {int(self.alone == 'passed')}, the whole executable "
                              f"{1 + (self.alone == 'failed')}, the whole executable run again 0", text)

    def test_a_mutant_of_several_executables_is_killed_by_the_first_that_fails(self):
        found, _ = self.run_main("near", "none", other_targets=["other"])
        self.assertEqual(found, {"near": ("killed", "related", ["near"]), "none": ("killed", "whole", ["none"])})
        self.assertEqual(set(map(tuple, self.built)), {("t", "other")})
        self.assertEqual(self.rebuilt, ["other", "t"])  # from the restored source: no mutant stays in either
        # A second each: the related cases and the whole of the first, and the whole of the second.
        last = json.loads((self.out / "l.jsonl").read_text(encoding="utf-8").splitlines()[-1])
        self.assertEqual((last["id"], last["test_seconds"]), ("none", 3.0))
        # The second runs only after the first passed whole: two runs for near's related cases and the one that killed it.
        self.ran.clear()
        self.run_main("near", other_targets=["other"])
        self.assertEqual(self.ran.count(["-tc=near", "--abort-after=1"]), 2)

    def test_a_mutant_no_executable_fails_on_survives_them_all(self):
        self.other = lambda command, timeout: ("passed", "", 1.0)
        self.assertEqual(self.run_main("none", other_targets=["other"])[0], {"none": ("survived", "whole", [])})

    def test_a_second_executable_that_cannot_stop_early_is_run_whole_with_the_first(self):
        other = self.other
        self.other = lambda command, timeout: ("failed", failure("none"), 1.0) if command[1:] else other(command, timeout)
        found, _ = self.run_main("near", "none", other_targets=["other"])
        self.assertEqual(found, {"near": ("killed", None, ["near"]), "none": ("killed", None, ["none"])})

    def test_a_second_executable_that_fails_unmutated_stops_the_run(self):
        self.other = lambda command, timeout: ("failed", failure("none"), 1.0)
        for without in ((), ("far",)):  # also beside a mutant that runs the first alone, which passes
            with self.subTest(without), self.assertRaises(FileNotFoundError):  # no result was written
                self.run_main("near", "far", without=without, other_targets=["other"])

    def test_related_cases_that_fail_unmutated_in_the_second_executable_kill_nothing(self):
        self.other = lambda command, timeout: ("failed", failure("near"), 1.0) if "-tc=near" in command else ("passed", "", 1.0)
        found, text = self.run_main("none", other_targets=["other"], first_cases=["near"], cases="")
        self.assertEqual(found, {"none": ("survived", "whole", [])})
        self.assertIn("related cases of a.cpp: failed unmutated, not used", text)

    def test_a_first_executable_that_times_out_is_no_verdict_whatever_the_second_says(self):
        timed = self.timed

        def slow(command, timeout):
            mutated = "none = 1" in (self.root / "a.cpp").read_text(encoding="utf-8")
            return ("timeout", "", 1.0) if command[0] == "t" and mutated else timed(command, timeout)
        for self.other in (self.other, lambda command, timeout: ("passed", "", 1.0)):
            self.timed = slow
            self.assertEqual(self.run_main("none", other_targets=["other"])[0]["none"][0], "timeout")
            (self.out / "l.jsonl").unlink()

    def test_no_step_is_named_when_none_killed(self):
        self.assertNotIn("killed by:", self.run_main("none")[1])

    def test_a_first_case_that_fails_only_alone_kills_what_the_whole_would_not(self):
        # Accepted (mutation-speed declaration 3): a case the others prepare something for.
        timed = self.timed

        def prepared(command, timeout):
            return timed(command, timeout) if "-tc=near" in command or "--build" in command else ("passed", "", 1.0)
        self.timed = prepared
        self.assertEqual(self.run_main("near", first_cases=["near"], cases="")[0], {"near": ("killed", "related", ["near"])})
        self.assertEqual(self.run_main("near", cases="")[0], {"near": ("survived", "whole", [])})

    def test_the_related_cases_are_checked_once_unmutated(self):
        self.run_main("near", "far")
        related = ["-tc=near", "--abort-after=1"]
        self.assertEqual(self.ran, [["--abort-after=1"], related, related, related, ["--abort-after=1"]])

    def test_related_cases_that_fail_unmutated_kill_nothing(self):
        # "passed stopped": a should_fail case failed as it should, and the cases after it did not run.
        for status, said in (("failed", "failed"), ("timeout", "timeout"), ("passed stopped", "stopped")):
            with self.subTest(status):
                self.alone = status
                found, text = self.run_main("near", "none")
                self.assertEqual(found, {"near": ("killed", "whole", ["near"]), "none": ("survived", "whole", [])})
                self.assertIn(f"related cases of a.cpp: {said} unmutated, not used", text)

    def test_an_executable_that_stops_or_fails_unmutated_when_stopped_is_never_stopped(self):
        # A case with expected_failures(2), stopped at the first, did not fail as often as it should; one behind a
        # should_fail case is not even seen.
        for self.stopped in ("failed", "passed stopped"):
            with self.subTest(self.stopped):
                found, _ = self.run_main("near", "none")
                self.assertEqual(found, {"near": ("killed", None, ["near"]), "none": ("survived", None, [])})

    def test_without_a_head_no_related_cases_are_used(self):
        # No git, or no checkout: there is no commit to read the catalogs of.
        with mock.patch.object(run_mutations, "git_line", lambda *arguments: None):
            found, _ = self.run_main("near", "none")
        self.assertEqual(found, {"near": ("killed", "whole", ["near"]), "none": ("survived", "whole", [])})

    def test_catalogs_that_cannot_be_read_only_name_no_cases(self):
        (self.root / "mutations.json").write_text("{", encoding="utf-8")
        subprocess.run(["git", "-C", str(self.root), "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "-a",
                        "-m", "2"], check=True)
        found, text = self.run_main("near", "none")
        self.assertEqual(found, {"near": ("killed", "whole", ["near"]), "none": ("survived", "whole", [])})
        self.assertIn("the catalogs cannot be read", text)


if __name__ == "__main__":
    unittest.main()
