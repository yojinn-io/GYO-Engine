"""The milestone recount: which pull requests and runs it counts, how it splits their time, and how it counts tokens."""
import json
import sys
import tempfile
import unittest
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools"))
import pr_timing  # noqa: E402
from pr_timing import Commit, Run, Settings  # noqa: E402

SETTINGS = Settings()


def at(hour, minute=0, day=20):
    return datetime(2026, 12, day, hour, minute, tzinfo=timezone.utc)


def iso(moment):
    return moment.isoformat()


class FakeHistory:
    """Two pull requests merged into master: #7 after the milestone, #5 at it."""

    def __init__(self):
        self.lines = {("f7", "h7"): [Commit("c1", at(1), 1, "add the tool"),
                                     Commit("m1", at(2), 2, "Merge master"),
                                     Commit("h7", at(5), 1, "fix: 敵対的検査を受けて")],
                      ("f5", "h5"): [Commit("h5", at(0, day=19), 1, "docs only")]}

    def first_parent_merges(self, ref):
        assert ref == "origin/master"
        return {"h7": ("M7", "p7"), "h5": ("M5", "p5")}

    def is_ancestor(self, older, newer):
        return older == "M5" and newer == "milestone"

    def fork_point(self, a, b):
        return {"h7": "f7", "h5": "f5"}[a]

    def line(self, base, head):
        return self.lines[(base, head)]

    def changed(self, base, head):
        return {"h7": ["tools/a.py"], "h5": ["docs/a.md"]}[head]

    def touched(self, sha):
        return ["tools/a.py"]


def raw_run(identifier, branch, sha, start, end, conclusion, attempt=1):
    return {"databaseId": identifier, "headBranch": branch, "headSha": sha, "startedAt": iso(start),
            "updatedAt": iso(end), "conclusion": conclusion, "attempt": attempt}


def reply(identity, branch, stamp, output, model="claude-opus-5-5", cache_read=100):
    return {"type": "assistant", "gitBranch": branch, "timestamp": iso(stamp),
            "message": {"id": identity, "model": model,
                        "usage": {"input_tokens": 1, "cache_creation_input_tokens": 10,
                                  "cache_read_input_tokens": cache_read, "output_tokens": output}}}


class Fixture(unittest.TestCase):
    runs = [raw_run(1, "card", "c1", at(1, 10), at(1, 40), "failure"),     # failed L1
            raw_run(2, "card", "c1", at(1, 50), at(1, 55), "success"),     # 5 min, only picked the scope
            raw_run(3, "card", "c1", at(1, 45), at(1, 48), "failure"),     # failed early: a compile error
            raw_run(4, "card", "h7", at(5, 10), at(5, 40), "success", 2),  # turned green by a rerun
            raw_run(5, "card", "zz", at(3), at(3, 30), "failure"),         # same branch name, not this pull request
            raw_run(6, "card", "h7", at(10), at(10, 30), "success")]       # after the merge

    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        root = Path(self.temporary.name)
        self.folder = root / "data"
        self.folder.mkdir()
        (self.folder / "prs.json").write_text(json.dumps([
            {"number": 7, "headRefName": "card", "headRefOid": "h7", "createdAt": iso(at(1)),
             "mergedAt": iso(at(6))},
            {"number": 5, "headRefName": "old", "headRefOid": "h5", "createdAt": iso(at(0, day=19)),
             "mergedAt": iso(at(1, day=19))},
            {"number": 4, "headRefName": "squashed", "headRefOid": "h4", "createdAt": iso(at(0)),
             "mergedAt": iso(at(1))}]), encoding="utf-8")
        (self.folder / "runs.json").write_text(json.dumps(self.runs), encoding="utf-8")
        (self.folder / "meta.json").write_text(json.dumps({"base": "master", "runs_since": "2026-12-18",
                                                           "runs_complete": True}), encoding="utf-8")
        self.projects = root / "projects"
        self.session = self.projects / "-Users-me-GYO-Engine"
        (self.session / "s1" / "subagents").mkdir(parents=True)
        (self.projects / "-Users-me-Other").mkdir()

    def tearDown(self):
        self.temporary.cleanup()

    def data(self, settings=SETTINGS):
        return pr_timing.Data(self.folder, FakeHistory(), settings)

    def counted_phases(self):
        return pr_timing.phases(self.data(), "milestone")


class SampleTests(Fixture):
    def test_the_sample_starts_after_the_milestone_and_says_what_it_left_out(self):
        result = self.counted_phases()
        self.assertEqual([7], [row["pr"] for row in result["rows"]])
        self.assertEqual({4: "not merged by a merge commit on the base line", 5: "merged at or before milestone"},
                         {item["pr"]: item["why"] for item in result["skipped"]})


class L1Tests(Fixture):
    def test_an_l1_is_a_run_of_this_pull_request_s_commits_before_the_merge_that_ran_or_failed(self):
        self.assertEqual(["1", "3", "4"], [run.id for run in self.data().l1_runs(
            {"headRefName": "card", "mergedAt": iso(at(6))}, FakeHistory().lines[("f7", "h7")])])

    def test_the_ten_minute_floor_applies_to_runs_that_did_not_fail(self):
        def run(minutes, conclusion):
            return Run("r", "card", "c1", at(1), at(1, minutes), conclusion, 1)
        self.assertFalse(pr_timing.counts_as_l1(run(9, "success"), at(6), SETTINGS))
        self.assertTrue(pr_timing.counts_as_l1(run(11, "success"), at(6), SETTINGS))
        self.assertTrue(pr_timing.counts_as_l1(run(2, "failure"), at(6), SETTINGS))
        self.assertFalse(pr_timing.counts_as_l1(run(11, "success"), at(0), SETTINGS))

    def test_a_pull_request_s_row_counts_its_runs_failures_and_reruns(self):
        row = self.counted_phases()["rows"][0]
        self.assertEqual((3, 2, 1, 63), (row["l1_runs"], row["l1_fail"], row["l1_reruns"], row["l1_minutes"]))
        self.assertEqual([[iso(at(1, 40)), iso(at(1, 45))], [iso(at(1, 48)), iso(at(5, 10))]], row["failed_l1"])

    def test_runs_that_may_be_missing_leave_the_l1_counts_empty(self):
        (self.folder / "meta.json").write_text(json.dumps({"runs_complete": False}), encoding="utf-8")
        row = self.counted_phases()["rows"][0]
        self.assertEqual((None, None, None), (row["l1_runs"], row["l1_fail"], row["l1_minutes"]))

    def test_failures_not_yet_classified_and_reruns_are_listed(self):
        classes = self.folder / "classes.tsv"
        classes.write_text("pr\trun\tclass\tcause\tsource\n7\t1\tregression\tx\ty\n", encoding="utf-8")
        result = pr_timing.unclassified_failures(self.data(), classes, "milestone")
        self.assertEqual([{"pr": 7, "run": "3"}], result["failed"])
        self.assertEqual([{"pr": 7, "run": "4", "attempts": 2}], result["rerun"])


class FetchTests(unittest.TestCase):
    def test_runs_at_the_cap_are_complete_only_when_they_reach_back_to_the_start(self):
        def runs(count, oldest):
            return [{"startedAt": oldest}] + [{"startedAt": "2026-12-20T00:00:00Z"}] * (count - 1)
        self.assertTrue(pr_timing.runs_complete(runs(999, "2026-12-20T00:00:00Z"), "2026-12-18"))
        self.assertFalse(pr_timing.runs_complete(runs(pr_timing.RUN_CAP, "2026-12-19T00:00:00Z"), "2026-12-18"))
        self.assertTrue(pr_timing.runs_complete(runs(pr_timing.RUN_CAP, "2026-12-18T05:00:00Z"), "2026-12-18"))


class TimeTests(Fixture):
    def test_the_time_is_split_at_the_first_commit_the_last_own_commit_and_the_merge(self):
        row = self.counted_phases()["rows"][0]
        self.assertEqual((5.0, 4.0, 1.0, 2, 1, False),
                         (row["total_h"], row["work_h"], row["tail_h"], row["commits"], row["catchup_merges"],
                          row["docs_only"]))

    def test_short_pull_requests_stay_out_of_the_medians(self):
        rows = [{"docs_only": True, "total_h": 0.1, "work_h": 0, "tail_h": 0, "commits": 1, "catchup_merges": 0,
                 "l1_runs": 0, "l1_reruns": 0, "l1_minutes": 0, "after_l1_h": None},
                {"docs_only": True, "total_h": 3.0, "work_h": 1, "tail_h": 2, "commits": 1, "catchup_merges": 0,
                 "l1_runs": 1, "l1_reruns": 0, "l1_minutes": 20, "after_l1_h": 1}]
        self.assertEqual(1, pr_timing.median_summary(rows, SETTINGS)["docs"]["prs"])

    def test_the_gaps_are_named_by_the_commit_that_closes_them(self):
        kinds = pr_timing.gaps(self.data(), "milestone")["kinds"]
        self.assertEqual({"catchup-merge": 1.0, "review": 3.0, "to-merge": 1.0},
                         {kind: value["hours"] for kind, value in kinds.items()})

    def test_a_commit_is_named_by_the_first_matching_subject_then_by_its_files(self):
        self.assertEqual("mutation", pr_timing.commit_kind("突変の review", ["a.cpp"], SETTINGS))
        self.assertEqual("ci-fix", pr_timing.commit_kind("Windows で直す", ["a.cpp"], SETTINGS))
        self.assertEqual("docs", pr_timing.commit_kind("add a page", ["docs/a.md"], SETTINGS))
        self.assertEqual("impl", pr_timing.commit_kind("add a page", ["src/a.cpp"], SETTINGS))


class TokenTests(Fixture):
    def setUp(self):
        super().setUp()
        pr_timing.write(self.folder, "phases", self.counted_phases())

    def write(self, path, records):
        path.write_text("".join(json.dumps(record) + "\n" for record in records), encoding="utf-8")

    def counted(self):
        return pr_timing.tokens(self.data(), self.projects, "GYO-Engine")

    def total(self, result, owner, kind="output_tokens", **match):
        return sum(row.get(kind, 0) for row in result["rows"] if row["owner"] == owner
                   and all(row[key] == value for key, value in match.items()))

    def test_one_reply_written_as_several_lines_counts_once(self):
        same = reply("m1", "card", at(2), 50)
        self.write(self.session / "s1.jsonl", [same, same, same])
        result = self.counted()
        self.assertEqual(50, self.total(result, "7"))
        self.assertEqual(1, result["messages"])

    def test_a_line_carrying_zeros_does_not_hide_the_reply_s_usage(self):
        self.write(self.session / "s1.jsonl", [reply("m1", "card", at(2), 0, cache_read=0),
                                               reply("m1", "card", at(2), 50)])
        result = self.counted()
        self.assertEqual((50, 100), (self.total(result, "7"), self.total(result, "7", "cache_read_input_tokens")))

    def test_the_main_session_s_branches_stay_out_of_the_pull_requests(self):
        for branch in SETTINGS.main_branches:
            with self.subTest(branch=branch):
                self.write(self.session / "s1.jsonl", [reply("m1", branch, at(2), 40),
                                                       reply("m2", "card", at(2), 5)])
                result = self.counted()
                self.assertEqual(40, self.total(result, pr_timing.MAIN_SESSION))
                self.assertEqual(5, self.total(result, "7"))

    def test_a_branch_outside_the_sample_or_no_branch_is_its_own_row(self):
        self.write(self.session / "s1.jsonl", [reply("m1", "someone-else", at(2), 9), reply("m2", "", at(2), 1)])
        self.assertEqual(10, self.total(self.counted(), pr_timing.OUTSIDE))

    def test_replies_fall_into_the_phase_of_their_time(self):
        self.write(self.session / "s1.jsonl", [reply("a", "card", at(0, 30), 1), reply("b", "card", at(1, 20), 2),
                                               reply("c", "card", at(3), 4), reply("d", "card", at(5, 30), 8),
                                               reply("e", "card", at(7), 16)])
        result = self.counted()
        self.assertEqual({"before-first-commit": 1, "work": 2, "after-failed-l1": 4, "tail": 8, "after-merge": 16},
                         {phase: self.total(result, "7", phase=phase)
                          for phase in ("before-first-commit", "work", "after-failed-l1", "tail", "after-merge")})

    def test_models_and_roles_are_kept_apart_and_review_is_compared_with_the_rest(self):
        self.write(self.session / "s1.jsonl", [reply("m1", "card", at(2), 30)])
        agent = self.session / "s1" / "subagents" / "agent-a.jsonl"
        self.write(agent, [reply("m2", "card", at(2), 15, model="claude-fable-5-2")])
        agent.with_suffix(".meta.json").write_text(json.dumps({"description": "Adversarial check of P7"}))
        reviewer = self.session / "s1" / "subagents" / "agent-b.jsonl"
        self.write(reviewer, [reply("m3", "card", at(2), 15)])
        reviewer.with_suffix(".meta.json").write_text(json.dumps({"agentType": "pure-code-reviewer"}))
        result = self.counted()
        self.assertEqual(15, self.total(result, "7", model="claude-fable-5-2", role="review"))
        self.assertEqual(30, self.total(result, "7", model="claude-opus-5-5", role="main-thread"))
        self.assertEqual(1.0, result["review_over_rest"]["7"]["output_tokens"])

    def test_a_checkout_is_not_a_check(self):
        self.assertEqual("subagent", pr_timing.role_of({"description": "checkout the branch"}, SETTINGS))

    def test_only_matching_working_directories_are_read(self):
        self.write(self.projects / "-Users-me-Other" / "x.jsonl", [reply("m1", "card", at(2), 3)])
        self.assertEqual(0, self.counted()["messages"])

    def test_the_earliest_record_is_reported(self):
        self.write(self.session / "s1.jsonl", [reply("a", "card", at(3), 1), reply("b", "card", at(3, day=19), 1)])
        self.assertTrue(self.counted()["earliest_record"].startswith("2026-12-19T03:00"))

    def test_tokens_need_the_phases_first(self):
        (self.folder / "phases.json").unlink()
        with self.assertRaises(pr_timing.ToolError):
            self.counted()


if __name__ == "__main__":
    unittest.main()
