"""container_run: which mutants a whole rerun selects, how they are split into segments, when a segment's run
counts, how a mutant that was not killed is classified, what a run may take of the host and how its containers are
named. Nothing here starts Docker: start and wait run against a Docker that only records the commands."""
import contextlib
import io
import json
import os
import re
import subprocess
import tarfile
import tempfile
import types
import unittest
from pathlib import Path, PurePosixPath
from unittest import mock

import catalogs
import container_run


def mutant(identifier, file="a.cpp", find="x", replace="y", **rest):
    return {"id": identifier, "file": file, "find": find, "replace": replace, "expect": "e", **rest}


class Select(unittest.TestCase):
    head = {
        "c1.json": [mutant("on-changed", file="changed.cpp"), mutant("elsewhere", file="same.cpp"),
                    mutant("new", file="same.cpp"), mutant("edited", file="same.cpp", replace="z")],
        "c2.json": [mutant("other-catalog-changed", file="changed.cpp"), mutant("other-same", file="same.cpp")],
    }
    base = {
        "c1.json": [mutant("on-changed", file="changed.cpp"), mutant("elsewhere", file="same.cpp"),
                    mutant("edited", file="same.cpp")],
        "c2.json": [mutant("other-catalog-changed", file="changed.cpp"), mutant("other-same", file="same.cpp")],
    }

    def test_changed_files_takes_mutants_on_changed_files_in_every_catalog(self):
        selected = container_run.select(self.head, self.base, {"changed.cpp"}, "changed-files")
        self.assertEqual(selected["c1.json"], ["on-changed", "new", "edited"])
        self.assertEqual(selected["c2.json"], ["other-catalog-changed"])

    def test_changed_files_takes_every_mutant_of_a_catalog_new_at_head(self):
        head = {"fresh.json": [mutant("f1", file="same.cpp"), mutant("f2", file="same.cpp")]}
        self.assertEqual(container_run.select(head, {}, set(), "changed-files"), {"fresh.json": ["f1", "f2"]})

    def test_catalogs_takes_whole_catalogs_the_change_edits(self):
        selected = container_run.select(self.head, self.base, {"c1.json"}, "catalogs")
        self.assertEqual(selected, {"c1.json": ["on-changed", "elsewhere", "new", "edited"]})

    def test_all_takes_every_mutant(self):
        selected = container_run.select(self.head, self.base, set(), "all")
        self.assertEqual(sum(len(ids) for ids in selected.values()), 6)

    def test_nothing_changed_selects_nothing(self):
        self.assertEqual(container_run.select(self.base, self.base, set(), "changed-files"), {})


class Split(unittest.TestCase):
    selection = {"b.json": ["b1", "b2", "b3"], "a.json": ["a1", "a2", "a3", "a4", "a5"]}
    files = {"a.json": {"a1": "x.cpp", "a2": "y.cpp", "a3": "x.cpp", "a4": "z.cpp", "a5": "x.cpp"},
             "b.json": {"b1": "x.cpp", "b2": "y.cpp", "b3": "y.cpp"}}

    def test_every_mutant_once(self):
        segments = container_run.split(self.selection, 3, self.files)
        flat = sorted((c, i) for segment in segments for c, ids in segment.items() for i in ids)
        self.assertEqual(flat, sorted((c, i) for c, ids in self.selection.items() for i in ids))

    def test_a_catalogs_mutants_of_one_file_stay_in_one_segment(self):
        homes = {}
        for n, segment in enumerate(container_run.split(self.selection, 3, self.files)):
            for c, ids in segment.items():
                for i in ids:
                    homes.setdefault((c, self.files[c][i]), set()).add(n)
        self.assertEqual(len(homes), 5)
        self.assertEqual({key: len(segments) for key, segments in homes.items() if len(segments) != 1}, {})

    def test_whole_files_go_largest_first_to_the_lightest_segment(self):
        sizes = [sum(len(ids) for ids in segment.values()) for segment in container_run.split(self.selection, 2, self.files)]
        self.assertEqual(sizes, [4, 4])  # a/x.cpp (3) | b/y.cpp (2), then a/y, a/z, b/x (1 each) to the lighter

    def test_a_mutant_without_a_file_is_a_unit_of_its_own(self):
        self.assertEqual(len(container_run.split({"a.json": ["a1", "a2"]}, 2)), 2)

    def test_split_is_deterministic(self):
        reordered = {c: list(reversed(ids)) for c, ids in reversed(self.selection.items())}
        self.assertEqual(container_run.split(self.selection, 2, self.files), container_run.split(reordered, 2, self.files))

    def test_more_segments_than_files_leaves_no_empty_segment(self):
        self.assertEqual(len(container_run.split(self.selection, 9, self.files)), 5)

    def test_files_of_no_seconds_leave_no_empty_segment(self):
        seconds = {c: dict.fromkeys(ids, 0.0) for c, ids in self.selection.items()}
        self.assertNotIn({}, container_run.split(self.selection, 5, self.files, seconds))

    def test_segments_are_even_in_seconds_not_in_mutants(self):
        # One file of one slow mutant against three files of many quick ones: by count the slow one gets company.
        selection = {"c.json": ["slow", "q1", "q2", "r1", "r2", "t1", "t2"]}
        files = {"c.json": {i: i[0] for i in selection["c.json"]}}
        seconds = {"c.json": {i: 90.0 if i == "slow" else 10.0 for i in selection["c.json"]}}
        self.assertEqual(container_run.split(selection, 2, files, seconds),
                         [{"c.json": ["slow"]}, {"c.json": ["q1", "q2", "r1", "r2", "t1", "t2"]}])

    def split_seconds(self, segments, **files):
        """The split of a catalog of {file: [seconds]}, whose mutants are named <file><number>."""
        seconds = {f"{file}{n}": s for file, each in files.items() for n, s in enumerate(each)}
        parts = container_run.split({"c.json": list(seconds)}, segments, {"c.json": {i: i[0] for i in seconds}},
                                    {"c.json": seconds})
        ids = [i for part in parts for i in part["c.json"]]
        self.assertEqual(sorted(ids), sorted(seconds))  # every mutant once
        return parts, [sum(seconds[i] for i in part["c.json"]) for part in parts]

    def test_a_file_longer_than_an_even_share_is_dealt_in_pieces(self):
        parts, loads = self.split_seconds(4, a=[400.0] * 60, b=[400.0] * 5, c=[400.0] * 5)
        self.assertLessEqual(max(loads), 1.25 * sum(loads) / 4)
        for file in "bc":
            self.assertEqual(sum(any(i[0] == file for i in part["c.json"]) for part in parts), 1)

    def test_no_piece_is_expected_to_take_less_than_the_least(self):
        least = container_run.PIECE_SECONDS
        for whole, pieces in ((least * 1.9, 1), (least * 2.1, 2), (least * 3.5, 3)):
            with self.subTest(whole=whole):
                self.assertEqual(len(self.split_seconds(6, a=[whole / 70] * 70)[0]), pieces)
        self.assertEqual(self.split_seconds(4, a=[2 * least - 100, 100])[1], [2 * least])  # its pieces are not even


class ExpectedSeconds(unittest.TestCase):
    """How long plan expects each mutant to take, from what earlier runs left under the evidence root."""
    head = {"c.json": [mutant("m1"), mutant("m2"), mutant("m3"), mutant("n1", file="b.cpp"), mutant("w1")],
            "d.json": [mutant("d1", file="a.cpp"), mutant("d2", file="new.cpp")]}

    def expected(self, summaries=(), ledger=()):
        with tempfile.TemporaryDirectory() as root:
            for name, seconds in enumerate(summaries):
                container_run.State(root, f"run{name}").save("summary.json", {"seconds": seconds})
            container_run.State(root, "stopped").save("summary.json", {})
            path = Path(root) / "mutation-history" / "claude" / "b" / "r.jsonl"
            path.parent.mkdir(parents=True)
            path.write_text("".join(json.dumps(record) + "\n" for record in ledger))
            selection = {c: [m["id"] for m in mutants] for c, mutants in self.head.items()}
            return container_run.expected_seconds(Path(root), self.head, selection)

    def record(self, identifier, build, test=1.0, time="1", platform="linux-x64", outcome="killed"):
        return {"catalog": "c.json", "id": identifier, "platform": platform, "outcome": outcome, "time": time,
                "build_seconds": build, "test_seconds": test}

    def test_a_mutant_never_timed_takes_its_files_mean_or_else_the_mean_of_all(self):
        seconds = self.expected([{"c.json": {"m1": 10.0, "m2": 30.0, "m3": 80.0, "n1": 2.0}}])
        self.assertEqual(seconds["c.json"], {"m1": 10.0, "m2": 30.0, "m3": 80.0, "n1": 2.0, "w1": 40.0})
        self.assertEqual(seconds["d.json"], {"d1": 40.0, "d2": 30.5})
        # One whose file nobody knows any more, such as a summary's of a mutant since deleted, counts once in all.
        self.assertEqual(self.expected([{"c.json": {"gone": 10.0, "m1": 100.0}}])["d.json"]["d2"], 55.0)

    def test_a_file_never_timed_takes_the_mean_of_the_nearest_folder_that_was(self):
        files = {"t1": "g/a/x/1.cpp", "t2": "g/a/2.cpp", "t3": "g/3.cpp", "t4": "4.cpp",
                 "u1": "g/a/x/new.cpp", "u2": "g/a/y/new.cpp", "u3": "g/b/new.cpp", "u4": "h/new.cpp"}
        self.head = {"c.json": [mutant(i, file=f) for i, f in files.items()]}
        seconds = self.expected([{"c.json": {"t1": 10.0, "t2": 20.0, "t3": 60.0, "t4": 110.0}}])["c.json"]
        self.assertEqual([seconds[i] for i in ("u1", "u2", "u3", "u4")], [10.0, 15.0, 30.0, 50.0])

    def test_generated_mutants_and_the_catalogs_ones_say_nothing_of_each_other(self):
        # The first run a whole executable, the others the cases they name.
        generated = {"catalog": "auto", "file": "a.cpp"}
        self.head = {**self.head, container_run.GENERATED: [mutant("auto:a.cpp:2:return")]}
        ledger = [self.record("m1", 4.0), {**self.record("auto:a.cpp:1:return", 399.0), **generated}]
        seconds = self.expected(ledger=ledger)
        self.assertEqual((seconds["c.json"]["m2"], seconds["c.json"]["n1"]), (5.0, 5.0))
        self.assertEqual(seconds[container_run.GENERATED], {"auto:a.cpp:2:return": 400.0})
        # Until its kind was timed, one takes the mean of all.
        self.assertEqual(self.expected(ledger=ledger[:1])[container_run.GENERATED], {"auto:a.cpp:2:return": 5.0})

    def test_the_newest_ledger_line_wins_over_the_summaries_median(self):
        summaries = [{"c.json": {"m1": 10.0, "m2": 30.0}}, {"c.json": {"m1": 11.0}}, {"c.json": {"m1": 90.0}}]
        ledger = [self.record("m2", 6.0, time="2"), self.record("m2", 50.0, time="1")]
        seconds = self.expected(summaries, ledger)["c.json"]
        self.assertEqual((seconds["m1"], seconds["m2"]), (11.0, 7.0))

    def test_a_ledger_line_of_another_platform_or_of_a_mutant_not_run_is_no_time(self):
        ledger = [self.record("m1", 4.0), self.record("m2", 99.0, platform="macos-x64"),
                  self.record("m3", None, None, outcome="skipped"), self.record("w1", 0.0, 0.0, outcome="stale")]
        self.assertEqual(self.expected(ledger=ledger)["c.json"], dict.fromkeys(["m1", "m2", "m3", "n1", "w1"], 5.0))

    def test_a_generated_mutant_takes_the_time_the_ledger_has_of_it(self):
        self.head = {**self.head, container_run.GENERATED: [mutant("auto:a.cpp:1:relational"),
                                                            mutant("auto:a.cpp:2:relational")]}
        ledger = [{**self.record("auto:a.cpp:1:relational", 40.0), "catalog": "auto", "file": "a.cpp"},
                  {**self.record("auto:a.cpp:gone:return", 50.0), "catalog": "auto", "file": "a.cpp"},
                  {**self.record("auto:b.cpp:gone:return", 7.0), "catalog": "auto", "file": "b.cpp"}]
        seconds = self.expected(ledger=ledger)
        self.assertEqual(seconds[container_run.GENERATED],
                         {"auto:a.cpp:1:relational": 41.0, "auto:a.cpp:2:relational": 46.0})

    def test_with_nothing_timed_all_take_the_same(self):
        self.assertEqual(self.expected()["c.json"], dict.fromkeys(["m1", "m2", "m3", "n1", "w1"], 1.0))


def log(*lines):
    return "".join(f"[2026-12-09T10:00:{n:02d}Z] {line}\n" for n, line in enumerate(lines))


class ReadRun(unittest.TestCase):
    def test_every_requested_mutant_reported_and_counted(self):
        text = log("m1: killed", "m2: survived", "m3: stale (find is in a.cpp 0 times)", "1/3 killed")
        outcomes, problems = container_run.read_run(["m1", "m2", "m3"], 1, text)
        self.assertEqual(outcomes, {"m1": "killed", "m2": "survived", "m3": "stale"})
        self.assertEqual(problems, [])

    def test_zero_of_zero_does_not_count(self):
        _, problems = container_run.read_run([], 0, log("0/0 killed"))
        self.assertTrue(problems)

    def test_a_requested_mutant_without_a_result_does_not_count(self):
        _, problems = container_run.read_run(["m1", "m2"], 1, log("m1: killed", "1/1 killed"))
        self.assertTrue(problems)

    def test_a_total_that_disagrees_with_the_lines_does_not_count(self):
        _, problems = container_run.read_run(["m1", "m2"], 1, log("m1: killed", "m2: survived", "2/2 killed"))
        self.assertTrue(problems)

    def test_a_baseline_error_does_not_count(self):
        _, problems = container_run.read_run(["m1"], 2, log("m1: killed", "1/1 killed"))
        self.assertEqual(problems, ["a baseline failed, or the run was refused (exit 2)"])

    def test_a_run_without_its_total_line_does_not_count(self):
        _, problems = container_run.read_run(["m1"], 1, log("m1: killed"))
        self.assertTrue(problems)

    def test_a_run_of_mutants_all_skipped_on_this_platform_counts(self):
        text = log("m1: skipped (runs on darwin; this is linux)", "m2: skipped (runs on win32; this is linux)",
                   "0/0 killed, 2 skipped on this platform")
        outcomes, problems = container_run.read_run(["m1", "m2"], 0, text)
        self.assertEqual(outcomes, {"m1": "skipped", "m2": "skipped"})
        self.assertEqual(problems, [])

    def test_skipped_mutants_are_reported_but_left_out_of_the_total(self):
        text = log("m2: skipped (runs on win32; this is linux)", "m1: killed", "1/1 killed, 1 skipped on this platform")
        outcomes, problems = container_run.read_run(["m1", "m2"], 0, text)
        self.assertEqual(outcomes, {"m1": "killed", "m2": "skipped"})
        self.assertEqual(problems, [])

    def test_durations_between_results(self):
        text = ("[2026-12-09T10:00:00Z] started\n[2026-12-09T10:01:00Z] m1: killed\n"
                "[2026-12-09T10:01:50Z] m2: killed\n[2026-12-09T10:01:51Z] 2/2 killed\n")
        self.assertEqual(container_run.durations(text), {"m1": 60.0, "m2": 50.0})

    def test_skipped_mutants_leave_the_baseline_with_the_first_timed_one(self):
        text = ("[2026-12-09T10:00:00Z] started\n[2026-12-09T10:00:00Z] m0: skipped (runs on win32; this is linux)\n"
                "[2026-12-09T10:02:00Z] m1: killed\n[2026-12-09T10:02:00Z] m2: stale (find is in a.cpp 0 times)\n"
                "[2026-12-09T10:02:40Z] m3: survived\n")
        self.assertEqual(container_run.durations(text), {"m1": 120.0, "m3": 40.0})


class ComparableAtBase(unittest.TestCase):
    """Which failing mutants are rerun at the base: only one the base has with the same contents, in a catalog that
    runs in the same build there (a catalog moved to a sanitizer build would otherwise rerun in the test build at the
    base, survive, and pass as a failure the base already had)."""
    failing = {"c.json": {"m1": "survived", "m2": "survived"}}
    head = {"c.json": {"m1": {"id": "m1", "find": "a"}, "m2": {"id": "m2", "find": "b"}}}

    def test_a_mutant_the_base_has_alike_in_the_same_build_is_rerun_there(self):
        base = {"c.json": {"m1": {"id": "m1", "find": "a"}, "m2": {"id": "m2", "find": "other"}}}
        self.assertEqual(container_run.comparable_at_base(self.failing, self.head, base, {"c.json": "test"},
                                                          {"c.json": "test"}), {"c.json": ["m1"]})

    def test_a_catalog_whose_build_changed_has_nothing_to_compare(self):
        self.assertEqual(container_run.comparable_at_base(self.failing, self.head, self.head, {"c.json": "asan"},
                                                          {"c.json": "test"}), {"c.json": []})


class Classify(unittest.TestCase):
    def test_killed_when_run_alone(self):
        self.assertEqual(container_run.classify("killed", "survived"), "killed-alone")

    def test_absent_or_changed_at_the_base_is_this_change(self):
        self.assertEqual(container_run.classify("survived", None), "this-change")

    def test_killed_at_the_base_is_this_change(self):
        self.assertEqual(container_run.classify("survived", "killed"), "this-change")

    def test_the_same_outcome_at_the_base_was_already_there(self):
        self.assertEqual(container_run.classify("wrong_failure", "wrong_failure"), "base")

    def test_another_outcome_at_the_base_is_this_change(self):
        self.assertEqual(container_run.classify("survived", "stale"), "this-change")


class Judge(unittest.TestCase):
    plan = {"name": "n", "head": "h1", "base": "b1", "scope": "changed-files",
            "groups": {"c.json": {"m1": "t_tests", "m2": "t_tests", "m3": "command:go"}}}
    run_record = {"image": "i", "segments": [{"c.json": ["m1", "m3"]}, {"c.json": ["m2"]}]}
    texts = {(0, "c_cpu.log"): log("started", "m1: killed", "m3: killed", "2/2 killed"),
             (0, "c_cpu1.log"): log("started", "m1: killed", "1/1 killed"),
             (0, "c_gpu.log"): log("started", "m3: killed", "1/1 killed"),
             (1, "c_cpu.log"): log("started", "m2: survived", "0/1 killed")}

    def record(self, head="h1", finished=True, runs=None, ids=("m1", "m3")):
        return {"head": head, "finished": finished,
                "runs": [{"catalog": "c.json", "environment": "cpu", "ids": list(ids), "log": "c_cpu.log", "exit": 1}]
                if runs is None else runs}

    def judged(self, records):
        return container_run.judge(self.plan, self.run_record, records, lambda index, name: self.texts[(index, name)])

    def run_entry(self, environment, ids, log):
        return {"catalog": "c.json", "environment": environment, "ids": ids, "log": log, "exit": 0}

    def test_a_complete_run_counts(self):
        summary = self.judged([self.record(), self.record(ids=["m2"])])
        self.assertTrue(summary["valid"], summary["problems"])
        self.assertEqual(summary["counts"], {"total": 3, "killed": 2, "survived": 1, "wrong_failure": 0, "stale": 0})
        self.assertEqual(summary["outcomes"], {"c.json": {"m1": "killed", "m3": "killed", "m2": "survived"}})

    def test_the_summary_names_the_build_each_catalog_ran_in(self):
        self.assertEqual(self.judged([self.record(), self.record(ids=["m2"])])["builds"], {"c.json": "test"})
        plan = dict(self.plan, catalog_builds={"c.json": "tsan"})
        summary = container_run.judge(plan, self.run_record, [self.record(), self.record(ids=["m2"])],
                                      lambda index, name: self.texts[(index, name)])
        self.assertEqual(summary["builds"], {"c.json": "tsan"})

    def test_a_catalog_run_once_per_step_counts(self):
        steps = [self.run_entry("cpu", ["m1"], "c_cpu1.log"), self.run_entry("gpu", ["m3"], "c_gpu.log")]
        summary = self.judged([self.record(runs=steps), self.record(ids=["m2"])])
        self.assertTrue(summary["valid"], summary["problems"])
        self.assertEqual(summary["outcomes"], {"c.json": {"m1": "killed", "m3": "killed", "m2": "survived"}})
        self.assertEqual([r["environment"] for r in summary["segments"][0]["runs"]], ["cpu", "gpu"])

    def test_runs_that_leave_out_or_repeat_a_planned_mutant_do_not_count(self):
        for ids in ((["m1"],), (["m1"], ["m1", "m3"])):
            with self.subTest(ids=ids):
                runs = [self.run_entry("cpu", part, "c_cpu1.log") for part in ids]
                self.assertFalse(self.judged([self.record(runs=runs), self.record(ids=["m2"])])["valid"])

    def test_another_head_does_not_count(self):
        self.assertFalse(self.judged([self.record(), self.record(head="h2", ids=["m2"])])["valid"])

    def test_an_unfinished_segment_does_not_count(self):
        self.assertFalse(self.judged([self.record(), self.record(finished=False, ids=["m2"])])["valid"])

    def test_a_catalog_not_run_does_not_count(self):
        self.assertFalse(self.judged([self.record(), self.record(runs=[])])["valid"])

    def test_a_missing_segment_record_does_not_count(self):
        self.assertFalse(self.judged([self.record(), None])["valid"])

    def test_group_means_keep_each_runs_first_timed_mutant_apart(self):
        summary = self.judged([self.record(), self.record(ids=["m2"])])
        means, first = container_run.group_means(self.plan, summary)
        self.assertEqual(means, {"command:go": 1.0})
        self.assertEqual(first, 1.0)


class SegmentCount(unittest.TestCase):
    def test_the_smaller_of_what_cpus_and_memory_hold(self):
        self.assertEqual(container_run.segment_count(32, 16.0), 3)
        self.assertEqual(container_run.segment_count(10, 64.0), 4)

    def test_a_small_host_still_runs_one(self):
        self.assertEqual(container_run.segment_count(2, 4.0), 1)

    def test_the_disk_holds_the_seed_and_its_copies_with_a_margin(self):
        self.assertEqual(container_run.disk_count(8.0, 30.0), 4)
        self.assertEqual(container_run.disk_count(8.0, 28.0), 3)
        self.assertEqual(container_run.disk_count(8.0, 2.0), 1)

    def test_the_disk_keeps_room_for_the_compiler_cache_to_grow_to_its_cap(self):
        self.assertEqual(container_run.disk_count(8.0, 30.0, reserved_gib=5), 3)


class Estimate(unittest.TestCase):
    def test_sum_over_groups_shared_by_segments(self):
        seconds = container_run.estimate({"world": 60.0, "go": 20.0}, {"world": 10, "go": 5}, 2, 1.0)
        self.assertEqual(seconds, 350.0)

    def test_baselines_are_added_per_run(self):
        self.assertEqual(container_run.estimate({"world": 60.0}, {"world": 10}, 2, 1.0, 100.0, 4), 500.0)

    def test_a_group_without_a_sample_takes_the_slowest_sample(self):
        seconds = container_run.estimate({"world": 60.0, "go": 20.0}, {"client": 2}, 1, 1.0)
        self.assertEqual(seconds, 120.0)


GIB = 2**30


LOCAL = container_run.Reserve(cpus=4, memory_gib=8)


class LimitsOfARun(unittest.TestCase):
    def test_by_default_the_seed_leaves_the_local_checks_cpus_and_memory_and_builds_with_its_cap(self):
        # 12 CPUs leave the local check its 4, so it runs beside the seed: the seed leaves its 8 GiB too.
        self.assertEqual(container_run.Limits().seed(16, 30.6, LOCAL), (12, 12.0, 18))

    def test_a_seed_the_local_check_cannot_run_beside_keeps_only_the_hosts_memory(self):
        # 14 CPUs leave 2, too few for a local check, which waits: the seed need not leave its memory.
        self.assertEqual(container_run.Limits(seed_cpus=14.0).seed(16, 30.6, LOCAL), (14, 14.0, 26))

    def test_seed_jobs_and_the_seed_cap_are_set_apart(self):
        self.assertEqual(container_run.Limits(seed_jobs=2).seed(16, 30.6, LOCAL), (2, 12.0, 18))
        self.assertEqual(container_run.Limits(seed_cpus=4.0, seed_memory_gib=8).seed(16, 30.6, LOCAL), (4, 4.0, 8))

    def test_by_default_segments_fit_at_two_cpus_and_four_gib_and_share_the_host(self):
        limits = container_run.Limits()
        self.assertEqual(limits.fit(16, 30.6, 12.0, 90.0), container_run.segment_count(16, 30.6))
        self.assertEqual(limits.segment(16, 30.6, 3), (14 / 3, 8))

    def test_an_asked_segment_size_sets_how_many_fit_and_what_each_gets(self):
        limits = container_run.Limits(segment_cpus=4.0, segment_memory_gib=6)
        self.assertEqual(limits.fit(16, 30.6, 12.0, 90.0), 3)
        self.assertEqual(limits.segment(16, 30.6, 3), (4.0, 6))

    def test_asked_segments_are_at_most_what_fits(self):
        self.assertEqual(container_run.Limits(segments=2).wanted(6), 2)
        self.assertEqual(container_run.Limits(segments=9).wanted(6), 6)
        self.assertEqual(container_run.Limits().wanted(6), 6)

    def test_segments_the_local_check_can_run_beside_leave_its_memory(self):
        # By default the segments take every CPU the host leaves, so a local check waits for them; asked smaller,
        # 2 x 2 CPUs leave it room, and the segments then share the memory less its 8 GiB.
        self.assertEqual(container_run.Limits().segment(16, 30.6, 2, LOCAL), (7.0, 13))
        self.assertEqual(container_run.Limits(segment_cpus=2.0).segment(16, 30.6, 2, LOCAL), (2.0, 9))

    def test_one_asked_axis_leaves_the_other_to_the_default(self):
        limits = container_run.Limits(segment_cpus=4.0)
        self.assertEqual(limits.fit(16, 30.6, 12.0, 90.0), 3)
        self.assertEqual(limits.segment(16, 30.6, 3), (4.0, 8))


class RecordingDocker(container_run.Docker):
    """A Docker that answers like a 16-CPU, 30 GiB host and records what it is asked to run."""

    def __init__(self, wait_times_out=False):
        super().__init__("test")
        self.commands, self.wait_times_out, self.puts = [], wait_times_out, []

    def run(self, *arguments, **options):
        self.commands.append(arguments)
        if arguments[0] == "wait" and self.wait_times_out:
            raise subprocess.TimeoutExpired(arguments, options.get("timeout"))

    def put(self, name, volume, image, path, data):
        self.puts.append((path, data))
        super().put(name, volume, image, path, data)

    def output(self, *arguments):
        self.commands.append(arguments)
        if arguments[0] == "info":
            return f"16 {30 * GIB}"
        if option(arguments, "--name") == "gyo-mut-n-probe":
            return f"{12 * 2**20}\n{90 * 2**20}"
        raise AssertionError(arguments)

    def succeeds(self, *arguments):
        return True

    def image(self, dockerfile):
        return "image", "sha256:image"

    def labelled(self, kind, name):
        return []

    def containers(self):
        """{name: options} of every container it was asked to start; one without a name stands as None."""
        return {option(command, "--name"): command for command in self.commands if command[0] == "run"}


def option(command, flag):
    return command[command.index(flag) + 1] if flag in command else None


# The host's settings as start reads them (build/ci/local/local_check.py), fixed here: a local check of 4 CPUs.
CACHE = types.SimpleNamespace(docker_options=["-v", "cache:/ccache", "-e", "CCACHE_DIR=/ccache"],
                              configure_arguments=["-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"],
                              volume="cache", label="cache.label", max_gib=5)


class Starting:
    plan = {"name": "n", "head": "h", "base": "b", "scope": "all",
            "selection": {"c.json": [f"m{i}" for i in range(6)]}, "groups": {}, "not_on_linux": {}}

    def started(self, limits):
        docker = RecordingDocker()
        with tempfile.TemporaryDirectory() as root, mock.patch.object(container_run, "host_settings",
                                                                     return_value=(LOCAL, CACHE)):
            state = container_run.State(root, "n")
            state.save("plan.json", self.plan)
            container_run.start(docker, state, limits, "url")
            return docker, state.load("run.json")


class StartAContainerRun(Starting, unittest.TestCase):

    def test_every_container_is_named_and_labelled_for_clean(self):
        docker, _ = self.started(container_run.Limits())
        containers = docker.containers()
        self.assertNotIn(None, containers)
        self.assertIn("gyo-mut-n-seed", containers)
        self.assertIn("gyo-mut-n-probe", containers)
        for name, command in containers.items():
            self.assertTrue(name.startswith("gyo-mut-n-"), name)
            self.assertEqual(option(command, "--label"), "gyo.mutation.name=n", name)

    def test_the_tool_goes_into_the_seed_volume_with_every_module_of_its_own_directory_it_imports(self):
        docker, _ = self.started(container_run.Limits())
        put = dict(docker.puts)
        here = Path(container_run.__file__).resolve()
        imported = {name for name in re.findall(r"^(?:from|import) (\w+)", here.read_text(encoding="utf-8"), re.M)
                    if here.with_name(f"{name}.py").is_file()}
        self.assertTrue(imported)
        self.assertEqual(put[container_run.TOOL], here.read_bytes())
        for name in imported:
            path = str(PurePosixPath(container_run.TOOL).with_name(f"{name}.py"))
            self.assertEqual(put.get(path), here.with_name(f"{name}.py").read_bytes(), name)

    def test_only_the_seed_has_a_network(self):
        docker, _ = self.started(container_run.Limits())
        for name, command in docker.containers().items():
            self.assertEqual(option(command, "--network"), None if name == "gyo-mut-n-seed" else "none", name)

    def test_by_default_the_seed_leaves_the_local_checks_cpus_and_builds_with_as_many_jobs(self):
        docker, record = self.started(container_run.Limits())
        seed = docker.containers()["gyo-mut-n-seed"]
        self.assertEqual((option(seed, "--cpus"), option(seed, "--memory")), ("12.0", "18g"))
        self.assertIn("CMAKE_BUILD_PARALLEL_LEVEL=12", seed)
        self.assertEqual(len(record["segments"]), 6)
        self.assertEqual(record["per_segment"], {"cpus": 2.3, "memory_gib": 4})

    def test_the_asked_seed_and_segments_are_what_the_containers_get(self):
        limits = container_run.Limits(seed_jobs=2, seed_cpus=4.0, seed_memory_gib=8, segments=2, segment_cpus=2.0,
                                      segment_memory_gib=4)
        docker, record = self.started(limits)
        containers = docker.containers()
        seed = containers["gyo-mut-n-seed"]
        self.assertEqual((option(seed, "--cpus"), option(seed, "--memory")), ("4.0", "8g"))
        self.assertIn("CMAKE_BUILD_PARALLEL_LEVEL=2", seed)
        segments = {name: c for name, c in containers.items() if "segment" in c}
        self.assertEqual(sorted(segments), ["gyo-mut-n-0", "gyo-mut-n-1"])
        for command in segments.values():
            self.assertEqual((option(command, "--cpus"), option(command, "--memory")), ("2.0", "4g"))
            self.assertIn("--init", command)
        self.assertEqual(record["seed"], {"jobs": 2, "cpus": 4.0, "memory_gib": 8})


class Wait(unittest.TestCase):
    def test_segments_past_the_timeout_are_stopped(self):
        docker = RecordingDocker(wait_times_out=True)
        with tempfile.TemporaryDirectory() as root:
            state = container_run.State(root, "n")
            state.save("run.json", {"segments": [{}, {}]})
            with self.assertRaises(SystemExit):
                container_run.wait(docker, state, 0.5)
        self.assertEqual(docker.commands[-1], ("stop", "gyo-mut-n-0", "gyo-mut-n-1"))


class StartWithTheCompilerCache(Starting, unittest.TestCase):
    plan = dict(Starting.plan, catalog_builds={"c.json": "tsan"},
                builds=[{"name": "test", "preset": "test", "cache": {}, "targets": None},
                        {"name": "tsan", "preset": "test", "cache": {"CMAKE_CXX_FLAGS": "-fsanitize=thread"},
                         "targets": ["gyo_audio_tests"]}])

    def test_the_seed_and_every_segment_share_the_one_cache_volume_which_clean_leaves(self):
        docker, _ = self.started(container_run.Limits())
        self.assertIn(("volume", "create", "--label", "cache.label", "cache"), docker.commands)
        for name, command in docker.containers().items():
            if name == "gyo-mut-n-seed" or "segment" in command:
                self.assertIn("cache:/ccache", command, name)

    def test_the_seed_is_told_every_build_and_the_compiler_launchers(self):
        docker, _ = self.started(container_run.Limits())
        puts = [json.loads(data) for destination, data in docker.puts if destination == "/work/tool/run.json"]
        self.assertEqual([b["name"] for b in puts[0]["builds"]], ["test", "tsan"])
        self.assertIn("-DCMAKE_CXX_COMPILER_LAUNCHER=ccache", puts[0]["configure"])
        self.assertEqual(puts[-1]["catalog_builds"], {"c.json": "tsan"})


    def test_only_the_seed_writes_the_cache_and_the_segments_read_it(self):
        # A segment's objects are of mutated sources nobody builds again; written, they would push the seed's out of
        # the capped cache, and the next card's first build would compile cold again.
        docker, _ = self.started(container_run.Limits())
        segments = {name: command for name, command in docker.containers().items() if "segment" in command}
        self.assertTrue(segments)
        self.assertNotIn("CCACHE_READONLY=1", docker.containers()["gyo-mut-n-seed"])
        for name, command in segments.items():
            self.assertIn("CCACHE_READONLY=1", command, name)


class StartDealsTheSeedsTree(Starting, unittest.TestCase):
    """What start() hands on: the plan's files to split() and the cache's cap to the disk count."""

    def test_the_plans_files_keep_one_files_mutants_in_one_segment(self):
        self.plan = dict(Starting.plan, files={"c.json": {f"m{i}": "a.cpp" for i in range(6)}})
        _, record = self.started(container_run.Limits())
        self.assertEqual(len(record["segments"]), 1)

    def test_the_plans_seconds_even_the_segments(self):
        ids = Starting.plan["selection"]["c.json"]
        self.plan = dict(Starting.plan, seconds={"c.json": {i: 50.0 if i == "m0" else 10.0 for i in ids}})
        _, record = self.started(container_run.Limits(segments=2))
        self.assertEqual(record["segments"], [{"c.json": ["m0"]}, {"c.json": ids[1:]}])

    def test_the_disk_keeps_the_caches_room(self):
        class SmallDisk(RecordingDocker):
            def output(self, *arguments):
                if option(arguments, "--name") == "gyo-mut-n-probe":
                    self.commands.append(arguments)
                    return f"{12 * 2**20}\n{42 * 2**20}"
                return super().output(*arguments)

        with mock.patch.object(container_run, "host_settings", return_value=(LOCAL, CACHE)), \
                tempfile.TemporaryDirectory() as root:
            state = container_run.State(root, "n")
            state.save("plan.json", self.plan)
            container_run.start(SmallDisk(), state, container_run.Limits(), "url")
            # 42 GiB free, a 12 GiB tree, a 5 GiB margin: 4 segments, 3 once the cache's 5 GiB is kept.
            self.assertEqual(len(state.load("run.json")["segments"]), 3)


class MakeAPlan(unittest.TestCase):
    def test_the_plan_names_each_mutants_file(self):
        catalog = "tests/common/mutation/runner_mutations.json"
        mutants = json.loads((container_run.REPOSITORY / catalog).read_text())["mutants"][:2]
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()):
            state = container_run.State(root, "n")
            container_run.make_plan(state, "HEAD", "HEAD", "all", {catalog: [m["id"] for m in mutants]})
            self.assertEqual(state.load("plan.json")["files"], {catalog: {m["id"]: m["file"] for m in mutants}})

    def test_the_plan_says_how_long_each_mutant_is_expected_to_take(self):
        catalog = "tests/common/mutation/runner_mutations.json"
        ids = [m["id"] for m in json.loads((container_run.REPOSITORY / catalog).read_text())["mutants"][:2]]
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()):
            container_run.State(root, "before").save("summary.json", {"seconds": {catalog: {ids[0]: 7.0}}})
            state = container_run.State(root, "n")
            container_run.make_plan(state, "HEAD", "HEAD", "all", {catalog: ids})
            self.assertEqual(state.load("plan.json")["seconds"], {catalog: dict.fromkeys(ids, 7.0)})


    def test_the_plan_names_the_branch_it_was_made_on(self):
        catalog = "tests/common/mutation/runner_mutations.json"
        first = json.loads((container_run.REPOSITORY / catalog).read_text())["mutants"][0]["id"]
        branch = subprocess.run(["git", "-C", str(container_run.REPOSITORY), "rev-parse", "--abbrev-ref", "HEAD"],
                                stdout=subprocess.PIPE, text=True).stdout.strip()
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()):
            state = container_run.State(root, "n")
            container_run.make_plan(state, "HEAD", "HEAD", "all", {catalog: [first]})
            self.assertEqual(state.load("plan.json")["branch"], "detached" if branch == "HEAD" else branch)


    def test_a_catalog_with_its_own_runner_is_left_out_and_named(self):
        own = "own/mutations.json"
        catalogs = {own: [{"id": "z", "file": "scan.py", "find": "a", "replace": "b"}],
                    "c/mutations.json": [mutant("m1", target="t_tests")]}
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()) as printed, \
                mock.patch.object(container_run, "catalogs_with",
                                  return_value=(catalogs, {c: "test" for c in catalogs})), \
                mock.patch.object(container_run, "catalogs_at", return_value={}):
            state = container_run.State(root, "n")
            container_run.make_plan(state, "HEAD", "HEAD", "all")
            plan = state.load("plan.json")
        self.assertIn(own, plan["own_runner"])
        self.assertNotIn(own, plan["selection"])
        self.assertIn(f"run by its own runner, not here: {own}", printed.getvalue())

    def test_the_change_scope_plans_the_generated_mutants_as_a_catalog_of_their_own(self):
        generated = {"name": "auto", "build": "test", "mutants": [
            mutant("auto:a.cpp:0123456789ab:relational", target="t_tests", platforms=["darwin"])]}
        chosen = types.SimpleNamespace(to_json=lambda: {"cap": 7}, summary=lambda: ["change: 1 to run"])
        picked = ({container_run.GENERATED: ["auto:a.cpp:0123456789ab:relational"]},
                  {container_run.GENERATED: generated}, chosen)
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()), \
                mock.patch.object(container_run, "change_selection", return_value=picked) as selecting:
            state = container_run.State(root, "n")
            container_run.make_plan(state, "HEAD", "HEAD", "change", change={"build_dir": "b", "cmake": "cmake",
                                                                            "clauses": []})
            plan = state.load("plan.json")
        self.assertEqual(selecting.call_args.args[2]["ledger_root"], Path(root) / "mutation-history")
        self.assertEqual(plan["generated"], {container_run.GENERATED: generated})
        self.assertEqual(plan["catalog_builds"], {container_run.GENERATED: "test"})
        self.assertEqual(plan["files"], {container_run.GENERATED: {"auto:a.cpp:0123456789ab:relational": "a.cpp"}})
        self.assertEqual(plan["not_on_linux"], {container_run.GENERATED: ["auto:a.cpp:0123456789ab:relational"]})
        self.assertEqual(plan["change"], {"cap": 7})

    def test_the_change_scope_selects_for_the_linux_containers_on_whatever_host_plans(self):
        import selection
        chosen = types.SimpleNamespace(run={"c.json": ["m"]}, auto={"name": "auto", "mutants": []})
        with mock.patch.object(selection, "select_change", return_value=chosen) as selecting:
            run, generated, _ = container_run.change_selection("h", "b", {
                "build_dir": "d", "cmake": "cmake", "clauses": ["x 1"],
                "ledger_root": Path("l")})
        self.assertEqual(selecting.call_args.kwargs["platform"], "linux")
        self.assertEqual(selecting.call_args.kwargs["clauses"], ["x 1"])
        self.assertEqual((run, generated), ({"c.json": ["m"]}, {}))

    def test_a_rerun_of_a_plan_keeps_its_generated_catalog(self):
        generated = {container_run.GENERATED: {"name": "auto", "mutants": [mutant("g1", target="t_tests")]}}
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()):
            state = container_run.State(root, "n")
            container_run.make_plan(state, "HEAD", "HEAD", "all", {container_run.GENERATED: ["g1"]},
                                    generated=generated)
            plan = state.load("plan.json")
        self.assertEqual(plan["selection"], {container_run.GENERATED: ["g1"]})
        self.assertEqual(plan["generated"], generated)


class PlanInAContainer(unittest.TestCase):
    """plan --in-container: the pushed head is planned on the Docker host from this machine's earlier runs."""

    def plan(self, plan, *arguments, branch="claude/b"):
        """What the command line, given on `branch`, gave to the one `docker run`, and the plan.json it left."""
        real = container_run.git

        def git(*command):
            return branch if command == ("rev-parse", "--abbrev-ref", "HEAD") else real(*command)

        calls = []

        class Planning(RecordingDocker):
            def run(self, *command, **options):
                calls.append((command, options))
                return subprocess.CompletedProcess(command, 0, stdout=json.dumps(plan).encode())

        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()), \
                mock.patch.object(container_run, "Docker", Planning), mock.patch.object(container_run, "git", git):
            evidence = Path(root)
            for path in ("mutation-history/claude/b/r.jsonl", "before/summary.json", "before/seg0/out/big.log"):
                (evidence / path).parent.mkdir(parents=True, exist_ok=True)
                (evidence / path).write_text("{}\n")
            (evidence / "ids").write_text("c.json m1\n")
            with mock.patch("sys.argv", ["container_run.py", "--evidence", root, "plan", "--name", "n", "--head", "HEAD",
                                         "--base", "HEAD", "--in-container",
                                         *(a.replace("ROOT", root) for a in arguments)]):
                self.assertEqual(container_run.main(), 0)
            return calls, container_run.State(root, "n").load("plan.json")

    def test_the_head_is_planned_there_and_the_plan_comes_back(self):
        calls, saved = self.plan({"name": "n", "head": "h"}, "--clause", "x 1", "--only-file", "ROOT/ids")
        self.assertEqual(saved, {"name": "n", "head": "h"})
        (command, options), = calls
        head = container_run.git("rev-parse", "HEAD")
        self.assertEqual(command[command.index("sh") + 4:],
                         ("--name", "n", "--head", head, "--base", head, "--scope", "change", "--clause", "x 1",
                          "--only-file", "/work/evidence/only.txt"))
        self.assertIn(f"HEAD={head}", command)
        # `collect` files the run's ledger under the plan's branch.
        self.assertIn("BRANCH=claude/b", command)
        self.assertIn("BRANCH=", self.plan({}, branch="HEAD")[0][0][0])
        self.assertIn(f"REPOSITORY={container_run.REPOSITORY_URL}", command)
        self.assertIsNone(option(command, "--network"))  # it clones
        self.assertEqual((option(command, "--cpus"), option(command, "--memory")), ("2.0", "4g"))
        self.assertIn("--rm", command)
        self.assertFalse([part for part in command if "\\work" in part])  # the container's paths, on Windows too
        with tarfile.open(fileobj=io.BytesIO(options["input"])) as sent:
            self.assertEqual(sorted(sent.getnames()),
                             ["before/summary.json", "mutation-history/claude/b/r.jsonl", "only.txt"])

    @unittest.skipIf(os.name == "nt", "the script runs in a Linux container")
    def test_the_script_plans_the_head_on_its_branch_and_prints_only_the_plan(self):
        def git(*arguments):
            return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", *arguments], cwd=remote,
                                  check=True, capture_output=True, text=True).stdout.strip()

        def run(work, configures, branch):
            (root / "bin/cmake").write_text(f"#!/bin/sh\necho configured\nexit {configures}\n")
            environment = dict(os.environ, PATH=f"{root / 'bin'}{os.pathsep}{os.environ['PATH']}", HOME=str(work / "home"),
                               REPOSITORY=str(remote), HEAD=head, NAME="n", BRANCH=branch)
            return subprocess.run(["sh", "-c", container_run.PLAN_SCRIPT.replace(container_run.AT, str(work)), "sh",
                                   "--name", "n", "--clause", "x 1(4)"], env=environment, capture_output=True,
                                  input=container_run.earlier_runs(root))

        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            remote, tool = root / "remote", root / "remote/tests/common/mutation/container_run.py"
            tool.parent.mkdir(parents=True)
            (root / "bin").mkdir()
            (root / "bin/cmake").write_text("")
            (root / "bin/cmake").chmod(0o755)
            (root / "before").mkdir()
            (root / "before/summary.json").write_text("{}")
            tool.write_text(
                "import json, pathlib, subprocess, sys\n"
                "evidence = pathlib.Path(sys.argv[2])\n"
                "git = lambda *a: subprocess.run(['git', *a], capture_output=True, text=True).stdout.strip()\n"
                "print('selected')\n"
                "(evidence / 'n').mkdir()\n"
                "(evidence / 'n/plan.json').write_text(json.dumps([git('rev-parse', 'HEAD'),\n"
                "    git('rev-parse', '--abbrev-ref', 'HEAD'), sys.argv[3:], (evidence / 'before/summary.json').exists()]))\n")
            git("init", "--quiet")
            git("add", ".")
            git("commit", "--quiet", "-m", "head")
            head = git("rev-parse", "HEAD")
            tool.write_text("raise SystemExit('not the head')\n")
            git("commit", "--quiet", "-am", "later")
            for branch, checked_out in (("claude/b", "claude/b"), ("", "HEAD")):
                done = run(root / f"work-{checked_out[-1]}", 0, branch)
                self.assertEqual(json.loads(done.stdout), [head, checked_out, ["plan", "--name", "n", "--clause", "x 1(4)"],
                                                           True])
            failed = run(root / "work-failed", 1, "")
            self.assertEqual((failed.returncode, failed.stdout), (5, b""))
            self.assertIn(b"configured", failed.stderr)

    def test_only_the_change_scope_goes_there(self):
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            self.plan({}, "--scope", "all")


class SeedWritesTheGeneratedCatalog(unittest.TestCase):
    def test_the_seed_puts_the_generated_catalog_into_the_checkout(self):
        catalog = {"name": "auto", "mutants": [mutant("g1", target="t_tests")]}
        done = subprocess.CompletedProcess([], 0, stdout="v")
        with tempfile.TemporaryDirectory() as work, contextlib.redirect_stdout(io.StringIO()), \
                mock.patch.object(container_run, "WORK", Path(work)), \
                mock.patch.object(container_run.subprocess, "run", return_value=done):
            (Path(work) / "tool").mkdir()
            (Path(work) / "tool" / "run.json").write_text(json.dumps(
                {"head": "h", "repository": "r", "builds": [], "generated": {container_run.GENERATED: catalog}}))
            container_run.seed()
            written = json.loads((Path(work) / "src" / container_run.GENERATED).read_text(encoding="utf-8"))
        self.assertEqual(written, catalog)


class GatherTheLedger(unittest.TestCase):
    """collect puts the segments' ledgers together under mutation-history/<branch>/<name>.jsonl
    (v8-arch-gyo2-harness-mutation-ledger 4.3)."""

    def gather(self, runs_of_segments, plan):
        with tempfile.TemporaryDirectory() as root:
            state = container_run.State(root, "n")
            records = []
            for index, runs in enumerate(runs_of_segments):
                out = state.directory / f"seg{index}" / "out"
                out.mkdir(parents=True)
                for name, text in runs:
                    if name and text is not None:
                        (out / name).write_text(text, encoding="utf-8")
                records.append({"runs": [{"ledger": name} for name, _ in runs]})
            path = container_run.gather_ledger(state, plan, records)
            return (path and Path(path).relative_to(root).as_posix(),
                    path and Path(path).read_text(encoding="utf-8"))

    def test_every_segments_lines_in_segment_order(self):
        path, text = self.gather([[("a.jsonl", "1\n"), ("b.jsonl", "2\n")], [("a.jsonl", "3\n")]],
                                 {"branch": "claude/x"})
        self.assertEqual(path, "mutation-history/claude/x/n.jsonl")
        self.assertEqual(text, "1\n2\n3\n")

    def test_a_segment_cut_off_in_a_line_leaves_the_next_ones_lines_whole(self):
        self.assertEqual(self.gather([[("a.jsonl", "1\n2")], [("a.jsonl", "")], [("a.jsonl", "3\n")]],
                                     {"branch": "b"})[1], "1\n2\n3\n")

    def test_runs_without_a_ledger_give_none(self):
        self.assertEqual(self.gather([[(None, None)]], {"branch": "b"}), (None, None))

    def test_the_report_says_which_step_killed_how_many(self):
        lines = [{"outcome": "killed", "stage": "related"}, {"outcome": "killed", "stage": "whole"},
                 {"outcome": "survived", "stage": "whole"}, {"outcome": "killed", "stage": None}, {"outcome": "killed"},
                 {"outcome": "killed", "stage": "related"}]
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "n.jsonl"
            path.write_text("".join(json.dumps(line) + "\n" for line in lines), encoding="utf-8")
            stages = container_run.stages(path.as_posix())
            path.write_text(path.read_text(encoding="utf-8")[:-5], encoding="utf-8")  # the last line is cut off
            cut_off = container_run.stages(path.as_posix())
        self.assertEqual((stages, cut_off, container_run.stages(None)), ({"related": 2, "whole": 1}, {"related": 1, "whole": 1}, {}))
        summary = {"name": "n", "head": "h", "base": "b", "scope": "change", "run": {}, "versions": None, "valid": True,
                   "counts": {}, "segments": [], "outcomes": {}, "seconds": {}, "first": {}, "stages": stages}
        self.assertIn("killed by: the cases run first 2, the whole executable 1, the whole executable run again 0\n",
                      container_run.summary_text({"not_on_linux": {}, "groups": {}}, summary))

    def test_a_plan_from_before_branches_is_detached(self):
        self.assertEqual(self.gather([[("a.jsonl", "1\n")]], {})[0], "mutation-history/detached/n.jsonl")


class FetchedDocker(container_run.Docker):
    """A Docker whose segments' outputs are already where collect fetches them to."""

    def __init__(self):
        super().__init__("test")

    def fetch(self, container, path, directory):
        pass


class CollectKeepsTheLedger(unittest.TestCase):
    def prepare(self, root):
        state = container_run.State(root, "n")
        state.save("plan.json", dict(Judge.plan, branch="claude/x", not_on_linux={}))
        state.save("run.json", {"image": "i", "segments": [{"c.json": ["m1", "m3"]}, {"c.json": ["m2"]}]})
        for index, (ids, line) in enumerate(((["m1", "m3"], "1\n"), (["m2"], "2\n"))):
            out = state.directory / f"seg{index}" / "out"
            out.mkdir(parents=True)
            (out / "c_cpu.log").write_text(Judge.texts[(index, "c_cpu.log")], encoding="utf-8")
            (out / "c_cpu.jsonl").write_text(line, encoding="utf-8")
            (out / "segment.json").write_text(json.dumps(
                {"head": "h1", "finished": True, "runs": [{"catalog": "c.json", "environment": "cpu", "ids": ids,
                                                          "log": "c_cpu.log", "ledger": "c_cpu.jsonl", "exit": 1}]}),
                encoding="utf-8")
        return state

    def test_a_ledger_that_cannot_be_written_leaves_the_judgement_written(self):
        with tempfile.TemporaryDirectory() as root:
            state = self.prepare(root)
            (Path(root) / "mutation-history").write_text("not a directory", encoding="utf-8")
            text = io.StringIO()
            with contextlib.redirect_stdout(text):
                summary = container_run.collect(FetchedDocker(), state)
            self.assertIsNone(summary["ledger"])
            self.assertTrue(json.loads((state.directory / "summary.json").read_text(encoding="utf-8"))["valid"])
            self.assertIn("ledger: cannot write", text.getvalue())

    def test_collect_puts_the_ledger_beside_the_runs_and_names_it_in_the_summary(self):
        with tempfile.TemporaryDirectory() as root, contextlib.redirect_stdout(io.StringIO()):
            state = container_run.State(root, "n")
            state.save("plan.json", dict(Judge.plan, branch="claude/x", not_on_linux={}))
            state.save("run.json", {"image": "i", "segments": [{"c.json": ["m1", "m3"]}, {"c.json": ["m2"]}]})
            for index, (ids, line) in enumerate(((["m1", "m3"], "{}\n"),
                                                  (["m2"], '{"outcome": "killed", "stage": "related"}\n'))):
                out = state.directory / f"seg{index}" / "out"
                out.mkdir(parents=True)
                (out / "c_cpu.log").write_text(Judge.texts[(index, "c_cpu.log")], encoding="utf-8")
                (out / "c_cpu.jsonl").write_text(line, encoding="utf-8")
                (out / "segment.json").write_text(json.dumps(
                    {"head": "h1", "finished": True, "runs": [{"catalog": "c.json", "environment": "cpu", "ids": ids,
                                                              "log": "c_cpu.log", "ledger": "c_cpu.jsonl",
                                                              "exit": 1}]}), encoding="utf-8")
            summary = container_run.collect(FetchedDocker(), state)
            path = Path(root) / "mutation-history" / "claude" / "x" / "n.jsonl"
            self.assertEqual(summary["ledger"], path.as_posix())
            self.assertEqual(path.read_text(encoding="utf-8"), '{}\n{"outcome": "killed", "stage": "related"}\n')
            self.assertEqual(summary["stages"], {"related": 1})


class BuildsOfAPlan(unittest.TestCase):
    known = {"builds": {"test": {"preset": "test", "cache": {}}, "tsan": {"preset": "test", "cache": {"X": "1"}}}}
    by_id = {"a.json": {"a1": {"target": "t1"}}, "s.json": {"s1": {"target": "gyo_audio_tests"}},
             "c.json": {"c1": {"target": "gyo_audio_tests"}, "c2": {"command": []}}}

    def builds(self, catalog_builds, known=None):
        with mock.patch.object(container_run, "git", return_value=json.dumps(known or self.known)):
            return container_run.builds_of("h" * 40, catalog_builds, self.by_id)

    def test_test_is_built_whole_and_first_and_another_build_only_for_its_mutants_targets(self):
        builds = self.builds({"a.json": "test", "s.json": "tsan"})
        self.assertEqual([(b["name"], b["targets"]) for b in builds], [("test", None), ("tsan", ["gyo_audio_tests"])])
        self.assertEqual(builds[1]["cache"], {"X": "1"})

    def test_a_build_with_a_mutant_that_names_no_target_is_built_whole(self):
        builds = self.builds({"c.json": "tsan"})
        self.assertEqual([(b["name"], b["targets"]) for b in builds], [("test", None), ("tsan", None)])

    def test_a_build_the_tested_commit_does_not_name_stops_the_plan(self):
        with self.assertRaises(SystemExit):
            self.builds({"s.json": "msan"})


class SegmentUnderXvfb(unittest.TestCase):
    def test_the_gpu_steps_runner_runs_under_its_own_xvfb(self):
        command = container_run.runner_command("c.json", ["m1", "m2"], True, "build/target/_build/test")
        self.assertEqual(command[:2], ["xvfb-run", "-a"])
        self.assertEqual(command[-5:], ["--catalog", "c.json", "--only", "m1", "m2"])

    def test_the_cpu_steps_runner_runs_without_a_display(self):
        command = container_run.runner_command("c.json", ["m1", "m2"], False, "build/target/_build/tsan")
        self.assertNotIn("xvfb-run", command)
        self.assertEqual(option(command, "--build-dir"), "build/target/_build/tsan")
        self.assertEqual(command[-5:], ["--catalog", "c.json", "--only", "m1", "m2"])

    def test_lavapipe_is_the_one_vulkan_driver(self):
        with tempfile.TemporaryDirectory() as icds:
            Path(icds, "lvp_icd.x86_64.json").write_text("{}")
            Path(icds, "radeon_icd.x86_64.json").write_text("{}")
            environment = container_run.gpu_environment(icds, "/run")
        self.assertTrue(environment["VK_DRIVER_FILES"].endswith("lvp_icd.x86_64.json"))
        self.assertEqual(environment["SDL_VIDEODRIVER"], "x11")

    def test_no_or_several_lavapipe_drivers_stop_the_segment(self):
        for names in ((), ("lvp_icd.x86_64.json", "lvp_icd.i686.json")):
            with tempfile.TemporaryDirectory() as icds:
                for name in names:
                    Path(icds, name).write_text("{}")
                with self.assertRaises(SystemExit):
                    container_run.gpu_environment(icds, "/run")


def ctest_test(name, label, *command):
    """One test of `ctest --show-only=json-v1`."""
    return {"name": name, "command": [f"/work/src/build/{command[0]}", *command[1:]],
            "properties": [{"name": "LABELS", "value": [label]}]}


# What the L1 rows run as CTest tests: the window's tests on SDL's dummy driver in the CPU step, the GPU device's
# frames under Xvfb in the GPU step, and the GPU device's contracts (no GPU) in the CPU step.
CTEST = [ctest_test("sdl_window.events", "cpu", "gyo_sdl_window_tests", "--test-case=sdl_window:*"),
         ctest_test("sdl_gpu.frames", "gpu", "gyo_sdl_gpu_tests", "--test-case=sdl_gpu frames:*"),
         ctest_test("sdl_gpu.contracts", "cpu", "gyo_sdl_gpu_tests", "--test-case=sdl_gpu contracts:*"),
         ctest_test("sdl_gpu.unwritten", "cpu", "gyo_sdl_gpu_tests", "--test-case=sdl_gpu unwritten:*",
                    "--no-skip"),
         ctest_test("render.unit", "cpu", "gyo_render_tests"),
         ctest_test("sdl_gpu.taa", "gpu-slow", "gyo_sdl_gpu_tests", "--test-case=sdl_gpu taa:*")]
HOST_TOOLS = [ctest_test("process_texture_gap", "shader", "gyo_shader_host_tools")]


class CaseFilters(unittest.TestCase):
    def test_filters_meet_when_a_name_matches_both(self):
        self.assertTrue(catalogs.overlap("sdl_gpu shadow: the view's shadow fallbacks*", "sdl_gpu shadow:*"))
        self.assertTrue(catalogs.overlap("sdl_gpu shadow:*", "sdl_gpu shadow: the view's shadow fallbacks*"))
        self.assertTrue(catalogs.overlap("ab*", "a*c"))
        self.assertTrue(catalogs.overlap("SDL_GPU Frames:*", "sdl_gpu frames:?"))

    def test_filters_that_no_name_matches_both_do_not_meet(self):
        self.assertFalse(catalogs.overlap("sdl_gpu frames:*", "sdl_gpu contracts:*"))
        self.assertFalse(catalogs.overlap("a?c", "abcd"))
        self.assertFalse(catalogs.overlap("*x", "*y"))


class CheckedTests(unittest.TestCase):
    def test_the_commands_after_the_first_are_checks_too(self):
        tests = {"{build}": [{"name": "a", "command": ["/b/one"]}, {"name": "b", "command": ["/b/two"]},
                             {"name": "c", "command": ["/b/three"]}]}
        mutant = {"command": ["{python}", "check.py"], "then": [["{exe:two}"], ["{exe:one}"], ["{exe:two}"]]}
        self.assertEqual([t["name"] for t in container_run.checked_tests(mutant, tests.get)], ["b", "a"])


class FakeRunner:
    """A run_mutations.py run that reports every mutant it is given killed."""

    def __init__(self, command):
        ids = command[command.index("--only") + 1:]
        self.stdout = iter([f"{i}: killed\n" for i in ids] + [f"{len(ids)}/{len(ids)} killed\n"])

    def wait(self):
        return 0


class SegmentEnvironment(unittest.TestCase):
    """A segment runs each mutant as the L1 Linux row runs the CTest tests its check repeats: under Xvfb with SDL on X11
    and Lavapipe when one of them is labelled gpu (the GPU step), as they are otherwise (the CPU step)."""
    catalog = {"mutants": [
        mutant("sw-held", target="gyo_sdl_window_tests", cases="sdl_window: SetWindowMode makes*"),
        mutant("gp-frames", target="gyo_sdl_gpu_tests", cases="sdl_gpu frames:*"),
        mutant("gp-contract", target="gyo_sdl_gpu_tests", cases="sdl_gpu contracts: a view*"),
        mutant("gp-unwritten", target="gyo_sdl_gpu_tests",
               command=["{exe:gyo_sdl_gpu_tests}", "-tc=sdl_gpu unwritten:*"]),
        mutant("gp-frames-command", target="gyo_sdl_gpu_tests",
               command=["{exe:gyo_sdl_gpu_tests}", "--test-case=sdl_gpu frames:*"]),
        mutant("gp-every-case", target="gyo_sdl_gpu_tests"),
        mutant("rd-whole", target="gyo_render_tests"),
        mutant("sa-tool", target="gyo_shader_host_tools",
               command=["ctest", "--test-dir", "{build}/host-tools", "-R", "process_texture_gap"]),
        mutant("gp-by-ctest", target="gyo_sdl_gpu_tests",
               command=["ctest", "--test-dir", "{build}", "-R", "^sdl_gpu\\.frames$"]),
        mutant("sw-by-ctest", target="gyo_sdl_window_tests",
               command=["ctest", "--test-dir", "{build}", "-R", "^sdl_window\\.events$"]),
        mutant("gp-wrapped", target="gyo_sdl_gpu_tests",
               command=["{python}", "-c", "wrapper", "{exe:gyo_sdl_gpu_tests}", "--test-case=sdl_gpu frames:*"]),
        mutant("gp-label-matched", target="gyo_sdl_gpu_tests", cases="sdl_gpu taa:*"),
        mutant("guard", command=["{python}", "-B", "tests/guard.py"])]}

    def segment(self, ids, listing_exit=0, runner_help="  --ledger LEDGER\n"):
        """{tuple of ids: (command, environment)} of each runner the segment starts for `ids` of c.json, and the
        segment's record; `runner_help` is what the checkout's run_mutations.py --help prints."""
        started = {}

        def popen(command, cwd, env, **options):
            started[tuple(command[command.index("--only") + 1:])] = (command, env)
            return FakeRunner(command)

        def run(command, **options):
            if command[0] == "git":
                return subprocess.CompletedProcess(command, 0, "h1\n")
            if command[-1] == "--help":
                return subprocess.CompletedProcess(command, 0, runner_help)
            if command[0] == "ctest":
                tests = HOST_TOOLS if command[command.index("--test-dir") + 1].endswith("host-tools") else CTEST
                return subprocess.CompletedProcess(command, listing_exit,
                                                   json.dumps({"kind": "ctestInfo", "tests": tests}))
            raise AssertionError(command)

        with tempfile.TemporaryDirectory() as work, tempfile.TemporaryDirectory() as icds:
            Path(icds, "lvp_icd.x86_64.json").write_text("{}")
            Path(work, "tool").mkdir()
            Path(work, "tool", "run.json").write_text(json.dumps({"head": "h1", "segments": [{"c.json": ids}]}))
            Path(work, "src").mkdir()
            Path(work, "src", "c.json").write_text(json.dumps(self.catalog))
            with mock.patch.object(container_run, "WORK", Path(work)), \
                    mock.patch.object(container_run, "ICD_DIRECTORY", Path(icds)), \
                    mock.patch.object(container_run.subprocess, "Popen", popen), \
                    mock.patch.object(container_run.subprocess, "run", run), \
                    mock.patch.dict(os.environ):
                os.environ.pop("SDL_VIDEODRIVER", None)
                container_run.segment(0)
                record = json.loads(Path(work, "out", "segment.json").read_text())
        return started, record

    def test_each_run_keeps_its_ledger_beside_its_log(self):
        started, record = self.segment(["sw-held"])
        command, _ = started[("sw-held",)]
        [entry] = record["runs"]
        self.assertEqual(entry["ledger"], entry["log"][:-len(".log")] + ".jsonl")
        self.assertEqual(Path(command[command.index("--ledger") + 1]).name, entry["ledger"])

    def test_a_runner_from_before_the_ledger_runs_without_one(self):
        started, record = self.segment(["sw-held"], runner_help="  --catalog CATALOG\n")
        command, _ = started[("sw-held",)]
        self.assertNotIn("--ledger", command)
        self.assertIsNone(record["runs"][0]["ledger"])

    def test_a_window_test_of_the_cpu_step_runs_without_x11_or_xvfb(self):
        started, _ = self.segment(["sw-held"])
        command, environment = started[("sw-held",)]
        self.assertIsNone(environment.get("SDL_VIDEODRIVER"))
        self.assertIsNone(environment.get("VK_DRIVER_FILES"))
        self.assertNotEqual(command[0], "xvfb-run")

    def test_a_test_of_the_gpu_step_runs_under_xvfb_on_x11_and_lavapipe(self):
        started, _ = self.segment(["gp-frames"])
        command, environment = started[("gp-frames",)]
        self.assertEqual(command[0], "xvfb-run")
        self.assertEqual(environment["SDL_VIDEODRIVER"], "x11")
        self.assertTrue(environment["VK_DRIVER_FILES"].endswith("lvp_icd.x86_64.json"))

    def test_a_catalog_runs_once_per_step_with_each_mutant_once(self):
        ids = [m["id"] for m in self.catalog["mutants"]]
        started, record = self.segment(ids)
        gpu = ("gp-frames", "gp-frames-command", "gp-every-case", "gp-by-ctest", "gp-wrapped", "gp-label-matched")
        cpu = ("sw-held", "gp-contract", "gp-unwritten", "rd-whole", "sa-tool", "sw-by-ctest", "guard")
        self.assertEqual(set(started), {cpu, gpu})
        self.assertEqual(started[gpu][1]["SDL_VIDEODRIVER"], "x11")
        self.assertIsNone(started[cpu][1].get("SDL_VIDEODRIVER"))
        self.assertEqual([(r["catalog"], tuple(r["ids"])) for r in record["runs"]], [("c.json", cpu), ("c.json", gpu)])
        self.assertEqual(len({r["log"] for r in record["runs"]}), 2)
        self.assertTrue(record["finished"])

    def test_the_record_names_the_tests_that_decided_each_step(self):
        _, record = self.segment(["sw-held", "gp-frames", "guard"])
        tests = {i: names for r in record["runs"] for i, names in r["tests"].items()}
        self.assertEqual(tests, {"sw-held": ["sdl_window.events"], "gp-frames": ["sdl_gpu.frames"], "guard": []})

    def test_a_failed_test_listing_stops_the_segment(self):
        with self.assertRaises(SystemExit):
            self.segment(["sw-held"], listing_exit=1)


if __name__ == "__main__":
    unittest.main()
