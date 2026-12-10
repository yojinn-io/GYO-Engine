"""container_run: which mutants a whole rerun selects, how they are split into segments, when a segment's run
counts, and how a mutant that was not killed is classified. Nothing here starts Docker."""
import unittest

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
    def test_every_mutant_once_and_sizes_differ_by_at_most_one(self):
        selection = {"b.json": ["b1", "b2", "b3"], "a.json": ["a1", "a2", "a3", "a4"]}
        segments = container_run.split(selection, 3)
        flat = sorted((c, i) for segment in segments for c, ids in segment.items() for i in ids)
        self.assertEqual(flat, sorted((c, i) for c, ids in selection.items() for i in ids))
        sizes = [sum(len(ids) for ids in segment.values()) for segment in segments]
        self.assertLessEqual(max(sizes) - min(sizes), 1)

    def test_split_is_deterministic(self):
        selection = {"a.json": ["a2", "a1"], "b.json": ["b1"]}
        self.assertEqual(container_run.split(selection, 2), container_run.split(dict(reversed(selection.items())), 2))

    def test_more_segments_than_mutants_leaves_no_empty_segment(self):
        self.assertEqual(len(container_run.split({"a.json": ["a1", "a2"]}, 5)), 2)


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
        self.assertEqual(problems, ["baseline failed (exit 2)"])

    def test_a_run_without_its_total_line_does_not_count(self):
        _, problems = container_run.read_run(["m1"], 1, log("m1: killed"))
        self.assertTrue(problems)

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
    texts = {(0, "c.log"): log("started", "m1: killed", "m3: killed", "2/2 killed"),
             (1, "c.log"): log("started", "m2: survived", "0/1 killed")}

    def record(self, head="h1", finished=True, runs=None):
        return {"head": head, "finished": finished,
                "runs": [{"catalog": "c.json", "log": "c.log", "exit": 1}] if runs is None else runs}

    def judged(self, records):
        return container_run.judge(self.plan, self.run_record, records, lambda index, name: self.texts[(index, name)])

    def test_a_complete_run_counts(self):
        summary = self.judged([self.record(), self.record()])
        self.assertTrue(summary["valid"], summary["problems"])
        self.assertEqual(summary["counts"], {"total": 3, "killed": 2, "survived": 1, "wrong_failure": 0, "stale": 0})
        self.assertEqual(summary["outcomes"], {"c.json": {"m1": "killed", "m3": "killed", "m2": "survived"}})

    def test_another_head_does_not_count(self):
        self.assertFalse(self.judged([self.record(), self.record(head="h2")])["valid"])

    def test_an_unfinished_segment_does_not_count(self):
        self.assertFalse(self.judged([self.record(), self.record(finished=False)])["valid"])

    def test_a_catalog_not_run_does_not_count(self):
        self.assertFalse(self.judged([self.record(), self.record(runs=[])])["valid"])

    def test_a_missing_segment_record_does_not_count(self):
        self.assertFalse(self.judged([self.record(), None])["valid"])

    def test_group_means_keep_each_runs_first_timed_mutant_apart(self):
        summary = self.judged([self.record(), self.record()])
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


class Estimate(unittest.TestCase):
    def test_sum_over_groups_shared_by_segments(self):
        seconds = container_run.estimate({"world": 60.0, "go": 20.0}, {"world": 10, "go": 5}, 2, 1.0)
        self.assertEqual(seconds, 350.0)

    def test_baselines_are_added_per_run(self):
        self.assertEqual(container_run.estimate({"world": 60.0}, {"world": 10}, 2, 1.0, 100.0, 4), 500.0)

    def test_a_group_without_a_sample_takes_the_slowest_sample(self):
        seconds = container_run.estimate({"world": 60.0, "go": 20.0}, {"client": 2}, 1, 1.0)
        self.assertEqual(seconds, 120.0)


if __name__ == "__main__":
    unittest.main()
