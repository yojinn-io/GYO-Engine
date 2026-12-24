"""Pin tools/merge_step.py leftovers. Its own module, so its many small repositories do not count against the time
limit of test_merge_step.py's CTest (git is slow to start on Windows)."""

import contextlib
import io
import json
from pathlib import Path
import subprocess
import unittest
from unittest import mock

from test_merge_step import git, merge_step, Repository, RULES


class LeftoversTests(unittest.TestCase):
    """What card-flow 5.3 still owes after merges: a HANDOFF row, the cold store, follow-ups whose trigger has come."""

    V2 = "docs/architecture/target/v2/"
    TABLE = "# plan\n\n## 後續小事（卡片交來、還沒排）\n\n| 項目 | 來源 | 什麼時候做 |\n| :-- |---|---|\n"
    ROW = "| `v8-x-1222-merge-{0}` | **merged** |\n"

    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)
        self.record(handoff="", plan=[], lines=["├─ zero｜觸發：#99 合併後"])
        self.since = self.repo.base

    def record(self, **documents):
        """Commit on master what the main session writes: decision rows, follow-up rows, feature lines."""
        if "handoff" in documents:
            self.repo.write(self.V2 + "HANDOFF.md", "# H\n\n| 代號 | 內容 |\n|---|---|\n" + documents["handoff"])
        if "plan" in documents:
            rows = "".join(f"| {item} | source | {when} |\n" for item, when in documents["plan"])
            self.repo.write(self.V2 + "rebuild-batch-plan.zh-Hant.md",
                            "| before | s | #10 合併後 |\n\n" + self.TABLE + rows + "\n## 別節\n\n| other | s | #10 合併後 |\n")
        if "lines" in documents:
            self.repo.write(self.V2 + "feature-lines.zh-Hant.md", "".join(f"{line}\n" for line in documents["lines"]))
        self.repo.base = self.repo.commit("records")

    def run_step(self, *arguments):
        output, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
            code = merge_step.main(["--root", str(self.repo.root), *arguments])
        return code, output.getvalue(), errors.getvalue()

    def rules(self):
        path = Path(self.repo.temporary.name + "-rules.json")
        path.write_text(json.dumps(dict(RULES, handoff_rows_since=self.since)))
        self.addCleanup(path.unlink, missing_ok=True)
        return "--rules", str(path)

    def leftovers(self, head="master"):
        code, output, _ = self.run_step(*self.rules(), "leftovers", "--master", "master", "--head", head)
        *found, first, second = output.splitlines()
        self.summary = f"{first}\n{second}"
        self.assertEqual(merge_step.VERDICT if found else 0, code, output)
        self.assertTrue(self.summary.startswith(f"leftovers: {len(found) or 'none'} at "), output)
        return found

    def error(self, head="master", rules=None):
        """What the command says when it cannot tell: one line and exit 1, never a verdict."""
        code, output, errors = self.run_step(*(rules or self.rules()), "leftovers", "--master", "master",
                                             "--head", head)
        self.assertEqual((1, "", 1), (code, output, len(errors.splitlines())), errors)
        return errors

    def followups(self, *triggers, lines=()):
        self.record(handoff=self.ROW.format(10), plan=[(f"item {n}", when) for n, when in enumerate(triggers)],
                    lines=[*lines, "└─ last｜觸發：#99 合併後"])
        return self.leftovers()

    def test_nothing_left_passes(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.record(handoff=self.ROW.format(10))
        self.assertEqual([], self.leftovers())

    def test_the_summary_says_what_was_not_judged(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.assertEqual([], self.followups("下一次動 x 的批", "等 #11", "搬 master 之後", "#12 合併後，且 `v8-one` 合併後", "#10 合併後；已處理",
                                            lines=("├─ #9 已合併｜觸發：#10 合併後",)))
        self.assertIn(" (merges up to #10); waiting for #12, #99, v8-one\n", self.summary)
        self.assertIn("\nnot judged: 3 triggers in no form this reads (1 of them name a pull request or batch),"
                      " 2 rows marked handled", self.summary)

    def test_records_older_than_the_merges_are_an_error_not_a_list(self):
        old = self.repo.base
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.assertIn("does not contain master", self.error(old))

    def test_rules_from_before_the_starting_point_are_an_error_that_says_what_to_do(self):
        self.repo.write("tools/rule_paths.json", json.dumps({}))
        self.repo.commit("old rules")
        self.assertIn("handoff_rows_since; give --rules tools/rule_paths.json", self.error(rules=("--root", str(self.repo.root))))

    def test_a_program_merge_without_its_row_is_left(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.record(handoff=self.ROW.format(100) + "| `v8-y` | mentions merge-10 and #10 |\n")
        found = self.leftovers()
        self.assertEqual(1, len(found), found)
        self.assertIn("#10: ", found[0])

    def test_a_documentation_merge_needs_no_row(self):
        self.repo.merge(10, {"docs/a.md": "b\n"})
        self.assertEqual([], self.leftovers())

    def test_merges_up_to_the_start_need_no_row(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.since = self.repo.base
        self.assertEqual([], self.leftovers())

    def test_a_row_in_an_archived_handoff_counts(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.repo.write(self.V2 + "handoff-2026-11-14_2026-12-21.zh-Hant.md", self.ROW.format(10))
        self.repo.commit("archive")
        self.assertEqual([], self.leftovers())

    def test_a_row_in_any_other_document_does_not_count(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.repo.write(self.V2 + "x-merge-approval.zh-Hant.md", self.ROW.format(10))
        self.repo.commit("other")
        self.assertEqual(1, len(self.leftovers()))

    def test_the_documents_are_read_at_the_head_not_on_master(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        records = self.repo.branch_with({self.V2 + "HANDOFF.md": self.ROW.format(10)}, name="records")
        self.assertEqual(1, len(self.leftovers()))
        self.assertEqual([], self.leftovers(records))
        self.assertIn(f" at {git(self.repo.root, 'rev-parse', '--short', records)} ", self.summary)
        # Without --head it is the checkout, so the main session's commit counts before it is pushed.
        git(self.repo.root, "switch", "-q", "records")
        self.assertEqual(0, self.run_step(*self.rules(), "leftovers", "--master", "master")[0])

    def test_a_merged_batch_still_in_the_tree_is_left(self):
        self.repo.merge(10, {"docs/d.md": "<!-- batch: v8-done -->\n# d\n", "docs/e.md": "<!-- batch: v8-done -->\n",
                             "docs/f.md": "# f\n<!-- batch: v8-later -->\n", "docs/g.md": "<!-- spec -->\n"})
        found = self.leftovers()
        self.assertEqual(1, len(found), found)
        self.assertIn("v8-done: ", found[0])
        self.assertIn("docs/d.md docs/e.md", found[0])

    def test_a_search_for_batches_that_fails_is_an_error_not_a_pass(self):
        run = subprocess.run

        def broken(command, **options):
            if command[:2] == ["git", "grep"]:
                return subprocess.CompletedProcess(command, 128, "", "fatal: broken\n")
            return run(command, **options)

        with mock.patch.object(merge_step.subprocess, "run", broken):
            self.assertIn("git grep: fatal: broken", self.error())

    def test_a_batch_with_unmerged_commits_is_still_going(self):
        self.repo.merge(10, {"docs/d.md": "<!-- batch: v8-card -->\n"})
        self.repo.branch_with({"src/a.cpp": "int c;\n"}, name="next（v8-card-two）")
        self.assertEqual(1, len(self.leftovers()), "a longer code is another batch")
        self.assertTrue(self.summary.endswith("; batches in the tree an unmerged commit still names: none"), self.summary)
        card = self.repo.branch_with({"src/a.cpp": "int d;\n"}, name="next（v8-card）")
        self.assertEqual([], self.leftovers())
        # Moving it and forgetting it look the same from here, so the summary names it.
        self.assertTrue(self.summary.endswith("an unmerged commit still names: v8-card"), self.summary)
        # The card of another machine or worktree may be here only as what was pushed.
        git(self.repo.root, "update-ref", "refs/remotes/origin/card", card)
        git(self.repo.root, "branch", "-q", "-D", "next（v8-card）")
        self.assertEqual([], self.leftovers())

    def test_a_follow_up_whose_pull_requests_have_merged_is_left(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        for when in ("#10 合併後", "**#10 合併後**（x）", "C 線（#10）合併時", "等別的；#10（已合併）合併後開卡",
                     "~~搬 master 後，已完成~~ → #10 合併後", "#10 合併後；目前未做完"):
            with self.subTest(when=when):
                found = self.followups(when)
                self.assertEqual(1, len(found), found)
                self.assertIn("rebuild-batch-plan.zh-Hant.md:9: ", found[0])
                self.assertIn("item 0", found[0])

    def test_a_follow_up_still_waiting_or_handled_is_not_left(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.assertEqual([], self.followups(
            "#11 合併後", "#10 與 #11 都合併後", "#10 合併後，且 #11 已合併", "#10 合併後，下一次動 x 的批",
            "#10 合併後，下次動 x", "下一次動 #10 的檔", "#10 合併後；**已完成**：#10", "#10 合併後 **已處理**",
            "已開卡：#10 合併後", "2026-12-12 開卡，#10 合併後", "#10 合併後；2026-12-12 合併 `abc`", "搬 master 之後"))

    def test_a_pull_request_merged_into_another_has_merged_with_it(self):
        self.repo.merge(11, {"src/b.cpp": "int b;\n"})
        inner = self.repo.base
        git(self.repo.root, "reset", "-q", "--hard", "HEAD^1")
        git(self.repo.root, "merge", "-q", "--no-ff", "-m", "Merge pull request #10 from x/pr10", inner)
        self.assertEqual(1, len(self.followups("#11 合併後")))

    def test_a_follow_up_waits_for_the_batches_it_names(self):
        when = "第 1 輪之後：`v8-one` 與 `v8-two` 都合併後（PR 開了再補號碼）"
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.assertEqual([], self.followups(when), "neither has been seen")
        self.repo.base = self.repo.commit("feat: x（v8-one）")
        self.repo.base = self.repo.commit("feat: y（v8-two-more）")
        self.assertEqual([], self.leftovers(), "a longer code is another batch")
        self.repo.base = self.repo.commit("feat: y（v8-two 第 2 步）")
        self.assertEqual(1, len(self.leftovers()))
        self.repo.branch_with({"src/a.cpp": "int e;\n"}, name="more（v8-one）")
        self.assertEqual([], self.leftovers(), "one still has an unmerged commit")

    def test_one_item_of_a_row_that_has_come_is_enough(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.assertEqual(1, len(self.followups("(1) #10 合併後；(2) #11 合併後")))

    def test_a_struck_item_is_not_left(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.record(handoff=self.ROW.format(10), plan=[("~~gone~~", "#10 合併後")])
        self.assertEqual([], self.leftovers())

    def test_a_bar_in_a_cell_and_a_blank_line_in_the_table_hide_no_trigger(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.record(handoff=self.ROW.format(10), plan=[("`a|b` and `c\\|d`", "#10 合併後\n\n| after | s | #10 合併後")])
        self.assertEqual(2, len(self.leftovers()))

    def test_a_feature_line_is_judged_by_what_follows_its_trigger(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        found = self.followups(lines=("├─ 待開卡｜one｜觸發：#10 合併後", "├─ #12 已合併｜two｜觸發：#10 合併後",
                                      "├─ three｜#10 合併後做的", "└─ four｜觸發：#11 合併後"))
        self.assertEqual(1, len(found), found)
        self.assertIn("feature-lines.zh-Hant.md:1: ", found[0])

    def test_a_table_that_cannot_be_read_is_an_error_not_a_pass(self):
        plan = self.V2 + "rebuild-batch-plan.zh-Hant.md"
        for text in ("# plan\n", self.TABLE.split("|")[0], self.TABLE + "| item | #10 合併後 |\n"):
            with self.subTest(text=text):
                self.repo.write(plan, text)
                self.repo.commit("plan")
                self.error()

        self.record(plan=[], lines=["├─ no line has a trigger"])
        self.error()

    def test_a_missing_document_is_an_error_not_a_pass(self):
        for name in ("HANDOFF.md", "rebuild-batch-plan.zh-Hant.md", "feature-lines.zh-Hant.md"):
            with self.subTest(name=name):
                head = self.repo.branch_with({self.V2 + name: None}, name="without-" + name)
                self.error(head)

    def test_rule_class_shows_the_leftovers_and_keeps_its_verdict(self):
        self.repo.merge(10, {"docs/d.md": "<!-- batch: v8-done -->\n"})
        for path, verdict in (("src/a.cpp", 0), ("AGENTS.md", merge_step.VERDICT)):
            head = self.repo.branch_with({path: "x\n"}, name="b-" + path.replace("/", "-"))
            with self.subTest(path=path):
                code, output, _ = self.run_step(*self.rules(), "rule-class", "--base", "master", "--head", head)
                self.assertEqual(verdict, code)
                own, _, owed = output.partition("owed from earlier merges, not about this change")
                self.assertIn("rule-class", own)
                self.assertIn("\n  v8-done: ", owed)

    def test_rule_class_on_a_checkout_behind_the_base_reads_the_records_of_the_base(self):
        behind = self.repo.base
        self.repo.merge(10, {"docs/d.md": "<!-- batch: v8-done -->\n"})
        head = self.repo.branch_with({"src/a.cpp": "x\n"})
        note = "records read at master: HEAD does not contain it"
        _, output, _ = self.run_step(*self.rules(), "rule-class", "--base", "master", "--head", head)
        self.assertNotIn(note, output)
        git(self.repo.root, "switch", "-q", "--detach", behind)
        code, output, _ = self.run_step(*self.rules(), "rule-class", "--base", "master", "--head", head)
        self.assertEqual(0, code)
        self.assertIn("\n  v8-done: ", output)
        self.assertIn(note, output)

    def test_leftovers_that_cannot_be_read_do_not_change_the_rule_class_verdict(self):
        self.repo.write(self.V2 + "rebuild-batch-plan.zh-Hant.md", "# plan\n")
        self.repo.base = self.repo.commit("broken")
        head = self.repo.branch_with({"src/a.cpp": "x\n"})
        code, _, errors = self.run_step(*self.rules(), "rule-class", "--base", "master", "--head", head)
        self.assertEqual(0, code)
        self.assertIn("leftovers: could not be read: docs/architecture/target/v2/rebuild-batch-plan.zh-Hant.md: no table",
                      errors)


if __name__ == "__main__":
    unittest.main()
