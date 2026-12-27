"""ledger.py: classifications, the survivors left to classify, and the snapshot
(v8-arch-gyo2-harness-mutation-ledger 4.4, 4.5)."""
import io
import json
import os
import subprocess
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

import ledger


def record(identifier, outcome="killed", head="h1", time="2026-12-21T00:00:00.000000Z", catalog="c.json", **rest):
    return {"head": head, "catalog": catalog, "catalog_sha256": "s-" + catalog, "id": identifier, "file": "f.cpp",
            "build": "test", "platform": "linux-x64", "outcome": outcome, "killed_by": rest.pop("killed_by", []),
            "build_seconds": rest.pop("build_seconds", 1.0), "test_seconds": rest.pop("test_seconds", 2.0),
            "operator": None, "line_sha": None, "time": time, "clean": True, **rest}


def write_lines(path, lines):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("".join(json.dumps(line) + "\n" for line in lines), encoding="utf-8")


class Classify(unittest.TestCase):
    def test_survivors_of_the_latest_results_without_a_classification_are_listed(self):
        with tempfile.TemporaryDirectory() as root:
            branch = Path(root) / "claude" / "x"
            write_lines(branch / "a.jsonl", [record("fixed-later", "survived", time="2026-12-21T01:00:00.000000Z"),
                                             record("left", "survived", time="2026-12-21T01:00:00.000000Z"),
                                             record("done", "survived", time="2026-12-21T01:00:00.000000Z")])
            write_lines(branch / "b.jsonl", [record("fixed-later", "killed", time="2026-12-21T02:00:00.000000Z")])
            ledger.classify(branch, "c.json", "done", "h1", "equivalent", "same value either way")
            self.assertEqual([r["id"] for r in ledger.unclassified(branch, FakeCommits({"h1": 1}))], ["left"])
            [entry] = ledger.read_lines(branch / ledger.CLASSIFICATIONS)
        self.assertEqual((entry["classification"], entry["note"], entry["head"]), ("equivalent", "same value either way",
                                                                                  "h1"))

    def test_a_classification_of_another_head_does_not_count(self):
        with tempfile.TemporaryDirectory() as root:
            branch = Path(root)
            write_lines(branch / "a.jsonl", [record("m", "survived", head="h2")])
            ledger.classify(branch, "c.json", "m", "h1", "test-gap", "")
            self.assertEqual(len(ledger.unclassified(branch, FakeCommits({"h2": 2}))), 1)

    def test_a_base_rerun_written_later_does_not_hide_the_heads_survivor(self):
        with tempfile.TemporaryDirectory() as root:
            repository, branch = Path(root) / "repository", Path(root) / "ledgers"
            base, head = commits_in(repository, [{"f.cpp": "base\n"}, {"f.cpp": "head\n"}])
            write_lines(branch / "run.jsonl", [record("m", "survived", head=head, time="2026-12-21T01:00:00.000000Z")])
            write_lines(branch / "run-base.jsonl", [record("m", "killed", head=base, time="2026-12-21T02:00:00.000000Z")])
            found = ledger.unclassified(branch, ledger.Commits(head, root=repository))
            self.assertEqual([(r["id"], r["head"]) for r in found], [("m", head)])

    def left(self, records, times):
        with tempfile.TemporaryDirectory() as root:
            write_lines(Path(root) / "a.jsonl", records)
            return [(r["id"], r["head"], r["platform"]) for r in ledger.unclassified(Path(root), FakeCommits(times))]

    def test_a_survivor_on_one_platform_is_listed(self):
        self.assertEqual(self.left([record("m", "survived", platform="linux-x64"),
                                    record("m", "killed", platform="macos-x64", time="2026-12-21T09:00:00.000000Z")],
                                   {"h1": 1}), [("m", "h1", "linux-x64")])

    def test_a_result_without_a_check_does_not_hide_a_survivor(self):
        for outcome in ("stale", "no_case", "skipped"):
            with self.subTest(outcome):
                self.assertEqual(self.left([record("m", "survived"), record("m", outcome, head="h2")],
                                           {"h1": 1, "h2": 2}), [("m", "h1", "linux-x64")])

    def test_a_kill_not_known_clean_hides_no_later_survivor_of_an_older_clean_kill(self):
        with tempfile.TemporaryDirectory() as root:
            write_lines(Path(root) / "a.jsonl", [
                record("m", head="h1"), record("m", "survived", head="h2", clean=False),
                record("m", head="h2", clean=False, time="2026-12-21T01:00:00.000000Z")])
            found = ledger.open_results(Path(root), FakeCommits({"h1": 1, "h2": 2}))
        self.assertEqual([(r["head"], r["outcome"]) for r in found], [("h2", "survived")])

    def test_a_kill_not_known_clean_hides_no_survivor_where_no_result_is_clean(self):
        with tempfile.TemporaryDirectory() as root:
            write_lines(Path(root) / "a.jsonl", [record("m", "survived", clean=None), record("m", head="h2", clean=None)])
            found = ledger.open_results(Path(root), FakeCommits({"h1": 1, "h2": 2}))
        self.assertEqual([(r["head"], r["outcome"]) for r in found], [("h1", "survived"), ("h2", "killed")])

    def test_a_result_not_known_clean_does_not_hide_a_survivor(self):
        for unknown in ({"clean": False}, {"clean": None}):
            with self.subTest(unknown):
                self.assertEqual(self.left([record("m", "survived"), record("m", "killed", head="h2", **unknown)],
                                           {"h1": 1, "h2": 2}), [("m", "h1", "linux-x64")])

    def test_a_survivor_not_known_clean_is_listed(self):
        self.assertEqual(self.left([record("m", "killed"), record("m", "survived", head="h2", clean=False)],
                                   {"h1": 1, "h2": 2}), [("m", "h2", "linux-x64")])

    def test_a_classified_survivor_not_known_clean_does_not_hide_a_clean_one_of_another_head(self):
        with tempfile.TemporaryDirectory() as root:
            branch = Path(root)
            write_lines(branch / "a.jsonl", [record("m", "survived"), record("m", "survived", head="h2", clean=False)])
            ledger.classify(branch, "c.json", "m", "h2", "equivalent", "")
            found = ledger.unclassified(branch, FakeCommits({"h1": 1, "h2": 2}))
        self.assertEqual([(r["id"], r["head"]) for r in found], [("m", "h1")])

    def test_a_result_without_a_verdict_is_open_until_classified_or_run_again(self):
        times = {"h1": 1, "h2": 2}
        for outcome in ("timeout", "wrong_failure", "build_failed", "no_case", "stale"):
            with self.subTest(outcome), tempfile.TemporaryDirectory() as root:
                branch = Path(root)
                write_lines(branch / "a.jsonl", [record("m"), record("m", outcome, head="h2")])
                self.assertEqual([(r["id"], r["outcome"]) for r in ledger.open_results(branch, FakeCommits(times))],
                                 [("m", outcome)])
                ledger.classify(branch, "c.json", "m", "h2", "out-of-contract", "")
                self.assertEqual(ledger.open_results(branch, FakeCommits(times)), [])
        with tempfile.TemporaryDirectory() as root:
            write_lines(Path(root) / "a.jsonl", [record("m", "timeout"), record("m", head="h2"),
                                                 record("n"), record("n", "skipped", head="h2")])
            self.assertEqual(ledger.open_results(Path(root), FakeCommits(times)), [])

    def test_only_the_four_classes(self):
        with tempfile.TemporaryDirectory() as root, self.assertRaises(SystemExit):
            ledger.classify(Path(root), "c.json", "m", "h1", "maybe", "")


class FakeCommits:
    def __init__(self, times, unmerged=()):
        self.times, self.unmerged = times, set(unmerged)

    def merged(self, head):
        return head not in self.unmerged

    def time(self, head):
        return self.times[head]


class FakeCatalogs:
    """The catalogs a snapshot holds records to: `present` mutants, and per (catalog, id, head) the reasons a record
    is excluded."""

    def __init__(self, present, excluded=None):
        self.present, self.excluded, self.edited = set(present), excluded or {}, set()

    def unchanged_since(self, item, commit):
        return (item, commit) not in self.edited

    def reasons(self, record):
        item = (record["catalog"], record["id"])
        return self.excluded.get((*item, record["head"]), [])


class Snapshot(unittest.TestCase):
    def test_one_sorted_line_per_mutant_with_the_stable_fields_only(self):
        runs = [record("b", killed_by=["case b"]), record("a", "survived")]
        lines, summary, _ = ledger.snapshot([], runs, {("c.json", "a", "h1"): "test-gap"}, FakeCommits({"h1": 1}))
        self.assertEqual([line["id"] for line in lines], ["a", "b"])
        self.assertTrue(all(tuple(sorted(line)) == tuple(sorted(ledger.STABLE)) for line in lines))
        self.assertEqual((lines[0]["classification"], lines[1]["killed_by"]), ("test-gap", ["case b"]))
        self.assertEqual(summary["sources"], [{"head": "h1", "catalogs": {"c.json": "s-c.json"}}])
        self.assertEqual((summary["outcomes"], summary["with_killed_by"]), ({"killed": 1, "survived": 1}, 1))

    def test_the_latest_head_wins_even_when_an_older_head_was_run_later(self):
        runs = [record("m", "killed", head="new", time="2026-12-21T01:00:00.000000Z"),
                record("m", "survived", head="old", time="2026-12-21T02:00:00.000000Z")]
        lines, _, _ = ledger.snapshot([], runs, {}, FakeCommits({"new": 20, "old": 10}))
        self.assertEqual(lines[0]["outcome"], "killed")

    def test_of_one_head_the_line_written_last_wins(self):
        runs = [record("m", "survived", time="2026-12-21T01:00:00.000000Z"),
                record("m", "killed", time="2026-12-21T02:00:00.000000Z")]
        self.assertEqual(ledger.snapshot([], runs, {}, FakeCommits({"h1": 1}))[0][0]["outcome"], "killed")

    def test_a_head_not_merged_is_left_out(self):
        runs = [record("m", "killed", head="merged"), record("m", "survived", head="branch")]
        lines, _, left_out = ledger.snapshot([], runs, {}, FakeCommits({"merged": 1, "branch": 2}, {"branch"}))
        self.assertEqual((lines[0]["outcome"], [r["head"] for r in left_out]), ("killed", ["branch"]))

    def test_a_run_that_skipped_a_mutant_does_not_replace_one_that_ran_it(self):
        runs = [record("m", "killed", head="mac"), record("m", "skipped", head="linux")]
        lines, _, _ = ledger.snapshot([], runs, {}, FakeCommits({"mac": 1, "linux": 2}))
        self.assertEqual(lines[0]["outcome"], "killed")

    def test_a_skipped_run_does_not_replace_the_previous_snapshots_result(self):
        previous = [{"catalog": "c.json", "id": "m", "file": "f.cpp", "operator": None, "outcome": "killed",
                     "killed_by": ["x"], "classification": None}]
        lines, _, _ = ledger.snapshot(previous, [record("m", "skipped")], {}, FakeCommits({"h1": 1}))
        self.assertEqual((lines[0]["outcome"], lines[0]["killed_by"]), ("killed", ["x"]))

    def test_the_previous_snapshot_is_kept_for_mutants_not_run_since(self):
        previous = [{"catalog": "c.json", "id": "old", "file": "f.cpp", "operator": None, "outcome": "killed",
                     "killed_by": ["x"], "classification": None}]
        lines, _, _ = ledger.snapshot(previous, [record("new")], {}, FakeCommits({"h1": 1}))
        self.assertEqual([line["id"] for line in lines], ["new", "old"])
        self.assertEqual(lines[1]["killed_by"], ["x"])

    def test_a_record_not_known_clean_is_left_out(self):
        old = record("old")
        del old["clean"]
        runs = [record("m", "survived"), record("m", "killed", head="h2", clean=False), record("n", clean=None), old]
        lines, summary, _ = ledger.snapshot([], runs, {}, FakeCommits({"h1": 1, "h2": 2}))
        self.assertEqual([(line["id"], line["outcome"]) for line in lines], [("m", "survived")])
        self.assertEqual(summary["excluded"], {"killed: not known clean": 3})

    def test_an_entry_edited_since_loses_its_previous_result(self):
        line = {"catalog": "c.json", "file": "f.cpp", "operator": None, "outcome": "killed", "killed_by": ["x"],
                "classification": None}
        catalogs = FakeCatalogs({("c.json", "edited"), ("c.json", "same")})
        catalogs.edited.add((("c.json", "edited"), "then"))
        lines, summary, _ = ledger.snapshot([{**line, "id": "edited"}, {**line, "id": "same"}], [], {},
                                            FakeCommits({}), catalogs, "then")
        self.assertEqual([line["id"] for line in lines], ["same"])
        self.assertEqual((summary["edited_since"], summary["without_result"], summary["retired_since"]), (1, 1, 0))

    def test_a_generated_mutant_is_not_counted_as_retired(self):
        runs = [record("kept", test_seconds=2.0), record("auto:f.cpp:0:logical", catalog="auto", test_seconds=90.0)]
        lines, summary, _ = ledger.snapshot([], runs, {}, FakeCommits({"h1": 1}), FakeCatalogs({("c.json", "kept")}))
        self.assertEqual([line["id"] for line in lines], ["kept"])
        self.assertEqual((summary["retired_since"], summary["generated"]), (0, 1))
        self.assertEqual(summary["seconds"]["test_seconds"], {"median": 2.0, "of": 1})
        self.assertEqual(summary["sources"], [{"head": "h1", "catalogs": {"c.json": "s-c.json"}}])

    def test_a_mutant_retired_since_its_result_is_dropped(self):
        lines, summary, _ = ledger.snapshot([], [record("kept"), record("retired")], {}, FakeCommits({"h1": 1}),
                                            FakeCatalogs({("c.json", "kept")}))
        self.assertEqual(([line["id"] for line in lines], summary["retired_since"]), (["kept"], 1))

    def test_a_record_the_catalogs_do_not_admit_is_left_to_its_ledger(self):
        # The invalid result of a later head is excluded; the valid one of an earlier head stays.
        runs = [record("m", "killed", head="mac", platform="macos-x64"),
                record("m", "survived", head="linux", platform="linux-x64")]
        catalogs = FakeCatalogs({("c.json", "m")}, {("c.json", "m", "linux"): ["build", "platform"]})
        lines, summary, _ = ledger.snapshot([], runs, {}, FakeCommits({"mac": 1, "linux": 2}), catalogs)
        self.assertEqual((lines[0]["outcome"], summary["excluded"]), ("killed", {"survived: build+platform": 1}))

    def test_results_that_differ_by_platform_at_one_head_are_listed(self):
        runs = [record("m", "killed", platform="macos-x64"), record("m", "survived", platform="linux-x64"),
                record("n", "killed", platform="macos-x64"), record("n", "killed", platform="linux-x64"),
                record("o", "skipped", platform="linux-x64"), record("o", "killed", platform="macos-x64")]
        _, summary, _ = ledger.snapshot([], runs, {}, FakeCommits({"h1": 1}))
        self.assertEqual(summary["platforms_differ"], [["c.json", "m", "h1"]])

    def test_the_same_input_writes_the_same_bytes_and_a_file_over_the_limit_is_named(self):
        runs = [record(f"m{i}") for i in range(3)]
        with tempfile.TemporaryDirectory() as one, tempfile.TemporaryDirectory() as two:
            for directory in (one, two):
                lines, summary, _ = ledger.snapshot([], runs, {}, FakeCommits({"h1": 1}))
                self.assertEqual(ledger.write_snapshot(Path(directory), lines, summary), [])
            for name in ("snapshot.jsonl", "summary.json"):
                self.assertEqual((Path(one) / name).read_bytes(), (Path(two) / name).read_bytes())
            with mock.patch.object(ledger, "LIMIT_BYTES", 10):
                over = ledger.write_snapshot(Path(one), lines, summary)
        self.assertEqual([item.split()[0] for item in over], ["snapshot.jsonl", "summary.json"])


def run_git(root, *arguments):
    subprocess.run(["git", "-C", str(root), *arguments], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)


def commits_in(repository, trees):
    """A new repository with one commit per tree ({path: text}), a minute apart; their full shas, oldest first."""
    run_git(repository.parent, "init", "-q", str(repository))
    shas = []
    for minute, tree in enumerate(trees):
        for path, text in tree.items():
            (repository / path).parent.mkdir(parents=True, exist_ok=True)
            (repository / path).write_text(text, encoding="utf-8")
        run_git(repository, "add", "-A")
        when = f"2026-12-21T00:{minute:02d}:00Z"
        subprocess.run(["git", "-C", str(repository), "-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q",
                        "-m", str(minute)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       env={**os.environ, "GIT_AUTHOR_DATE": when, "GIT_COMMITTER_DATE": when})
        shas.append(head_of(repository))
    return shas


def head_of(root):
    return subprocess.run(["git", "-C", str(root), "rev-parse", "HEAD"], check=True, stdout=subprocess.PIPE,
                          text=True).stdout.strip()


class CatalogsAdmit(unittest.TestCase):
    """Catalogs.reasons against a repository of two commits: a tsan catalog whose mutant named no platforms, then
    the same mutant run on darwin only."""

    tsan = "audio/mutations-tsan.json"

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        repository = Path(cls.directory.name) / "repository"
        mutant = {"id": "m", "file": "f.cpp", "find": "a", "replace": "b"}
        now = {**mutant, "platforms": ["darwin"]}
        trees = [{cls.tsan: json.dumps({"build": "tsan", "mutants": [mutant]})},
                 {cls.tsan: json.dumps({"build": "test", "mutants": [now]})},
                 {cls.tsan: json.dumps({"build": "tsan", "mutants": [{**now, "what": "in other words"}]})},
                 {cls.tsan: json.dumps({"build": "tsan", "mutants": [now]})}]
        cls.older, cls.other_build, cls.reworded, cls.head = commits_in(repository, trees)
        cls.catalogs = ledger.Catalogs(cls.head, root=repository)

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def tsan_record(self, **fields):
        return {**record("m", head=self.head, catalog=self.tsan, build="tsan", platform="macos-x64"), **fields}

    def test_a_record_of_the_entry_build_and_platform_there_are_is_admitted(self):
        self.assertEqual(self.catalogs.reasons(self.tsan_record()), [])

    def test_another_build_or_platform_is_not(self):
        self.assertEqual(self.catalogs.reasons(self.tsan_record(build="test", platform="linux-x64")),
                         ["build", "platform"])

    def test_a_record_of_an_entry_changed_since_is_not(self):
        self.assertEqual(self.catalogs.reasons(self.tsan_record(head=self.older)), ["entry"])

    def test_an_entry_is_unchanged_since_a_commit_that_had_the_same(self):
        self.assertTrue(self.catalogs.unchanged_since((self.tsan, "m"), self.head))
        self.assertFalse(self.catalogs.unchanged_since((self.tsan, "m"), self.older))

    def test_a_result_of_another_build_of_the_catalog_is_not_of_the_entry_there_is(self):
        self.assertFalse(self.catalogs.unchanged_since((self.tsan, "m"), self.other_build))

    def test_a_reworded_entry_keeps_its_result(self):
        self.assertTrue(self.catalogs.unchanged_since((self.tsan, "m"), self.reworded))
        self.assertEqual(self.catalogs.reasons(self.tsan_record(head=self.reworded)), [])

    def test_a_retired_mutant_is_left_to_the_retired_count(self):
        self.assertEqual(self.catalogs.reasons(self.tsan_record(id="no-such-mutant")), [])


class CommandLine(unittest.TestCase):
    def test_snapshot_writes_the_files_and_leaves_unmerged_heads_out(self):
        head = head_of(ledger.REPOSITORY)
        with tempfile.TemporaryDirectory() as root:
            runs, out = Path(root) / "runs.jsonl", Path(root) / "history"
            catalog = "tests/common/mutation/runner_mutations.json"
            first = json.loads((ledger.REPOSITORY / catalog).read_text(encoding="utf-8"))["mutants"][0]["id"]
            write_lines(runs, [record(first, head=head, catalog=catalog), record("n", head="0" * 40),
                               record("gone", head=head, catalog=catalog)])
            text = io.StringIO()
            with redirect_stdout(text):
                status = ledger.main(["--history", root, "snapshot", "--runs", str(runs), "--out", str(out),
                                      "--master", "HEAD", "--first"])
            self.assertEqual(status, 0)
            self.assertEqual([line["id"] for line in ledger.read_lines(out / "snapshot.jsonl")], [first])
            self.assertIn("left out: results of " + "0" * 40, text.getvalue())

    def test_snapshot_reads_the_classifications_the_history_keeps(self):
        head = head_of(ledger.REPOSITORY)
        catalog = "tests/common/mutation/runner_mutations.json"
        first = json.loads((ledger.REPOSITORY / catalog).read_text(encoding="utf-8"))["mutants"][0]["id"]
        with tempfile.TemporaryDirectory() as root:
            runs, out = Path(root) / "runs.jsonl", Path(root) / "history"
            write_lines(runs, [record(first, "survived", head=head, catalog=catalog,
                                      build=json.loads((ledger.REPOSITORY / catalog).read_text(encoding="utf-8"))
                                      .get("build", "test"))])
            ledger.classify(Path(root) / "b", catalog, first, head, "equivalent", "")
            with redirect_stdout(io.StringIO()):
                ledger.main(["--history", root, "snapshot", "--runs", str(runs), "--out", str(out), "--master", "HEAD",
                             "--first"])
            [line] = ledger.read_lines(out / "snapshot.jsonl")
        self.assertEqual(line["classification"], "equivalent")

    CATALOG = "tests/common/mutation/runner_mutations.json"

    def shoot(self, root, runs, *arguments):
        """(exit status, output) of snapshot over `runs` into <root>/history."""
        write_lines(Path(root) / "runs.jsonl", runs)
        text = io.StringIO()
        with redirect_stdout(text), redirect_stderr(text):
            try:
                status = ledger.main(["--history", root, "snapshot", "--runs", str(Path(root) / "runs.jsonl"), "--out",
                                      str(Path(root) / "history"), "--master", "HEAD", *arguments])
            except SystemExit as stop:
                status = stop.code
        return status, text.getvalue()

    def ids(self, number):
        text = (ledger.REPOSITORY / self.CATALOG).read_text(encoding="utf-8")
        return [m["id"] for m in json.loads(text)["mutants"][:number]]

    def test_an_existing_snapshot_needs_the_previous_one(self):
        head = head_of(ledger.REPOSITORY)
        one, two = (record(i, head=head, catalog=self.CATALOG) for i in self.ids(2))
        with tempfile.TemporaryDirectory() as root:
            place = Path(root) / "history" / "snapshot.jsonl"
            self.assertEqual(self.shoot(root, [one])[0], 2)
            self.assertFalse(place.exists())
            self.assertEqual(self.shoot(root, [one], "--first")[0], 0)
            before = place.read_bytes()
            self.assertEqual(self.shoot(root, [two], "--first")[0], 2)
            self.assertEqual(place.read_bytes(), before)
            self.assertEqual(self.shoot(root, [two], "--previous", str(place))[0], 0)
            self.assertEqual([line["id"] for line in ledger.read_lines(place)], sorted([one["id"], two["id"]]))
            self.assertEqual(json.loads((Path(root) / "history" / "summary.json").read_text(encoding="utf-8"))[
                "catalogs_at"], head)

    def test_a_snapshot_is_not_replaced_by_one_merged_from_another(self):
        head = head_of(ledger.REPOSITORY)
        one, two = (record(i, head=head, catalog=self.CATALOG) for i in self.ids(2))
        with tempfile.TemporaryDirectory() as root, tempfile.TemporaryDirectory() as elsewhere:
            self.shoot(root, [one], "--first")
            self.shoot(elsewhere, [two], "--first")
            place = Path(root) / "history" / "snapshot.jsonl"
            before = place.read_bytes()
            status, text = self.shoot(root, [two], "--previous", str(Path(elsewhere) / "history" / "snapshot.jsonl"))
            self.assertEqual((status, place.read_bytes()), (2, before))
        self.assertIn("--previous", text)

    def test_an_empty_snapshot_is_not_written(self):
        with tempfile.TemporaryDirectory() as root:
            status, text = self.shoot(root, [record("n", head="0" * 40)], "--first")
            self.assertEqual(status, 2)
            self.assertIn("nothing is written", text)
            self.assertFalse((Path(root) / "history").exists())

    def test_a_previous_snapshot_that_does_not_say_its_catalogs_is_refused(self):
        head = head_of(ledger.REPOSITORY)
        [one] = (record(i, head=head, catalog=self.CATALOG) for i in self.ids(1))
        with tempfile.TemporaryDirectory() as root:
            self.shoot(root, [one], "--first")
            (Path(root) / "history" / "summary.json").write_text("{}", encoding="utf-8")
            status, text = self.shoot(root, [one], "--previous", str(Path(root) / "history" / "snapshot.jsonl"))
        self.assertEqual(status, 2)
        self.assertIn("catalogs_at", text)

    def unclassified(self, root, branch="b"):
        text = io.StringIO()
        with redirect_stdout(text):
            status = ledger.main(["--history", root, "unclassified", "--branch", branch])
        return status, text.getvalue()

    def test_a_branch_without_records_is_an_error(self):
        head = head_of(ledger.REPOSITORY)
        with tempfile.TemporaryDirectory() as root:
            write_lines(Path(root) / "b" / "a.jsonl", [record("m", head=head), record("n", head=head, clean=None)])
            status, text = self.unclassified(root)
            self.assertIn("1 files, 2 results", text)
            self.assertIn(f"results of each head: {head[:9]} 2", text)
            self.assertIn("1 results not known", text)
            self.assertEqual(self.unclassified(root, "bb")[0], 2)
            write_lines(Path(root) / "empty" / "a.jsonl", [])
            self.assertEqual(self.unclassified(root, "empty")[0], 2)
            (Path(root) / "b" / "c.jsonl").write_text('{"half": ', encoding="utf-8")
            self.assertEqual(self.unclassified(root)[0], 2)
            write_lines(Path(root) / "c" / "a.jsonl", [record("m", "survived", head=head)])
            self.assertEqual(self.unclassified(root, "c")[0], 1)

    def test_unclassified_fails_on_a_result_without_a_verdict_and_on_nothing_run(self):
        head = head_of(ledger.REPOSITORY)
        with tempfile.TemporaryDirectory() as root:
            write_lines(Path(root) / "late" / "a.jsonl", [record("m", "timeout", head=head), record("n", head=head)])
            status, text = self.unclassified(root, "late")
            self.assertEqual(status, 1)
            self.assertIn("c.json m on linux-x64: timeout", text)
            self.assertIn("0 survivors and 1 results without a verdict have no classification", text)
            write_lines(Path(root) / "none" / "a.jsonl", [record("m", "skipped", head=head)])
            self.assertEqual(self.unclassified(root, "none")[0], 2)

    def test_a_mutant_only_unclean_runs_killed_has_no_verdict(self):
        head = head_of(ledger.REPOSITORY)
        for clean, others, expected in ((None, [], 1), (False, [], 1), (True, [], 0),
                                        (None, [record("m", head=head)], 0),
                                        (None, [record("m", "skipped", head=head)], 1),
                                        (None, [record("m", head=head, platform="macos-arm64")], 1)):
            with self.subTest(clean=clean, others=others), tempfile.TemporaryDirectory() as root:
                write_lines(Path(root) / "b" / "a.jsonl", [record("m", head=head, clean=clean), *others])
                status, text = self.unclassified(root)
                self.assertEqual(status, expected)
                self.assertEqual("m on linux-x64: killed, not known to be of a clean checkout" in text, bool(expected))

    def test_a_survivor_classified_at_another_head_shows_it_and_stays_open(self):
        head = head_of(ledger.REPOSITORY)
        with tempfile.TemporaryDirectory() as root:
            write_lines(Path(root) / "b" / "a.jsonl", [record("m", "survived", head=head)])
            ledger.classify(Path(root) / "b", "c.json", "m", "0" * 40, "equivalent", "same either way")
            status, text = self.unclassified(root)
        self.assertEqual(status, 1)
        self.assertIn("at 000000000 it was classified equivalent: same either way", text)

    def test_classify_keeps_the_full_head_a_short_one_names(self):
        head = head_of(ledger.REPOSITORY)
        with tempfile.TemporaryDirectory() as root:
            ledger.main(["--history", root, "classify", "--branch", "b", "--catalog", "c.json", "--id", "m",
                         "--head", head[:9], "--as", "equivalent"])
            [entry] = ledger.read_lines(Path(root) / "b" / ledger.CLASSIFICATIONS)
        self.assertEqual(entry["head"], head)

    def test_the_catalogs_of_the_batch_head_keep_its_new_mutants(self):
        head = head_of(ledger.REPOSITORY)
        catalog = "tests/common/mutation/runner_mutations.json"
        with tempfile.TemporaryDirectory() as root:
            runs, out = Path(root) / "runs.jsonl", Path(root) / "history"
            write_lines(runs, [record("only-on-the-branch", head=head, catalog=catalog)])
            present = {(catalog, "only-on-the-branch")}
            def catalogs_at(at, builds=False, root=None):
                found = {catalog: [{"id": i} for c, i in present]} if at == head else {}
                return (found, {catalog: "test"} if found else {}) if builds else found

            with redirect_stdout(io.StringIO()), mock.patch.object(ledger, "catalogs_at", catalogs_at):
                ledger.main(["--history", root, "snapshot", "--runs", str(runs), "--out", str(out),
                             "--master", "HEAD", "--catalogs-at", head, "--first"])
            self.assertEqual([line["id"] for line in ledger.read_lines(out / "snapshot.jsonl")], ["only-on-the-branch"])


if __name__ == "__main__":
    unittest.main()
