"""Pin the merge step's verdicts: which changes wait for the user, when a milestone is due, and the cold store call."""

import contextlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import unittest
import unittest.mock

ROOT = Path(__file__).resolve().parents[3]
for folder in ("build", "tools"):
    sys.path.insert(0, str(ROOT / folder))
from workspace import TemporaryDirectory
import merge_step

RULES = json.loads((ROOT / "tools" / "rule_paths.json").read_text("utf-8"))


def git(path, *args):
    return subprocess.run(["git", *args], cwd=path, check=True, capture_output=True, text=True).stdout.strip()


def mutant(identifier, expect="FAIL: x", guards=("clause 1",)):
    return {"id": identifier, "file": "src/a.cpp", "find": "a", "replace": "b", "expect": expect,
            "guards": list(guards)}


class Repository:
    def __init__(self):
        self.temporary = TemporaryDirectory()
        self.root = Path(self.temporary.name)
        git(self.root, "init", "-q", "-b", "master")
        git(self.root, "config", "user.email", "t@example.invalid")
        git(self.root, "config", "user.name", "t")
        self.write("src/a.cpp", "int a;\n")
        self.write("docs/a.md", "a\n")
        self.write("tests/x/mutations.json", json.dumps({"mutants": [mutant("kept"), mutant("plain", guards=())]}))
        self.commit("base")
        self.base = git(self.root, "rev-parse", "HEAD")

    def write(self, path, text):
        target = self.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")

    def commit(self, message):
        git(self.root, "add", "-A")
        git(self.root, "commit", "-q", "--allow-empty", "-m", message)
        return git(self.root, "rev-parse", "HEAD")

    def branch_with(self, files, name="card"):
        git(self.root, "switch", "-q", "-c", name, self.base)
        for path, text in files.items():
            if text is None:
                (self.root / path).unlink()
            else:
                self.write(path, text)
        head = self.commit(name)
        git(self.root, "switch", "-q", "master")
        return head

    def merge(self, number, files):
        head = self.branch_with(files, name=f"pr{number}")
        git(self.root, "merge", "-q", "--no-ff", "-m", f"Merge pull request #{number} from x/pr{number}", head)
        self.base = git(self.root, "rev-parse", "HEAD")

    def reasons(self, head):
        return merge_step.rule_reasons(self.root, "master", head, RULES)[0]

    def review(self, head):
        return merge_step.rule_reasons(self.root, "master", head, RULES)[1]

    def close(self):
        self.temporary.cleanup()


class RuleClassTests(unittest.TestCase):
    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)

    def mutants_after(self, *mutants):
        return self.repo.branch_with({"tests/x/mutations.json": json.dumps({"mutants": list(mutants)})})

    def test_a_program_change_is_not_rule_class(self):
        self.assertEqual([], self.repo.reasons(self.repo.branch_with({"src/a.cpp": "int a = 1;\n"})))

    def test_rule_text_and_rule_programs_are_rule_class(self):
        for path in ("AGENTS.md", "agents/navigator.md", ".claude/settings.json", "build/ci/local/hint_hook.py",
                     "tests/common/mutation/run_mutations.py", "tests/common/ci/test_x.py", "tools/rule_paths.json",
                     ".github/workflows/ci.yml", ".github/actions/native-setup/action.yml", "CLAUDE.md",
                     "game/CLAUDE.md", "engine/AGENTS.md", ".claude/settings.local.json", ".claude/skills/x/SKILL.md",
                     ".mcp.json", "build/ci/common/product_registry.py", "tests/common/mutation/CMakeLists.txt",
                     "tests/common/authority_scan/run_mutations.py"):
            with self.subTest(path=path):
                self.assertTrue(self.repo.reasons(self.repo.branch_with({path: "x\n"}, name="b-" + path.replace("/", "-").replace(".", "_"))))

    def test_a_glob_matches_only_its_pattern(self):
        self.assertEqual([], self.repo.reasons(self.repo.branch_with({"tests/common/other/README.md": "x\n"})))

    def test_deleting_a_guarding_mutant_is_rule_class(self):
        reasons = self.repo.reasons(self.mutants_after(mutant("plain", guards=())))
        self.assertEqual(["tests/x/mutations.json: guarding mutant kept deleted"], reasons)

    def test_changing_a_guarding_expectation_is_listed_for_review_not_rule_class(self):
        head = self.mutants_after(mutant("kept", expect="FAIL"), mutant("plain", guards=()))
        self.assertEqual([], self.repo.reasons(head))
        self.assertEqual(["tests/x/mutations.json: expect of guarding mutant kept changed"], self.repo.review(head))

    def test_every_changed_field_of_a_guarding_mutant_is_listed_but_its_description(self):
        changed = dict(mutant("kept"), find="c", file="src/b.cpp", replace="a", command=["true"], what="reworded")
        head = self.mutants_after(changed, mutant("plain", guards=()))
        self.assertEqual(["tests/x/mutations.json: command, file, find, replace of guarding mutant kept changed"],
                         self.repo.review(head))

    def test_taking_one_clause_off_the_guards_is_rule_class(self):
        self.repo.branch_with({"tests/x/mutations.json": json.dumps({"mutants": [
            mutant("both", guards=("clause 1", "clause 2"))]})}, name="two")
        git(self.repo.root, "merge", "-q", "two")
        self.repo.base = git(self.repo.root, "rev-parse", "HEAD")
        head = self.mutants_after(mutant("both", guards=("clause 1",)))
        self.assertEqual(["tests/x/mutations.json: mutant both no longer guards ['clause 2']"],
                         self.repo.reasons(head))

    def test_deleting_a_whole_list_deletes_its_guarding_mutants(self):
        head = self.repo.branch_with({"tests/x/mutations.json": None})
        self.assertEqual(["tests/x/mutations.json: guarding mutant kept deleted"], self.repo.reasons(head))

    def test_a_repeated_mutant_id_is_an_error(self):
        head = self.mutants_after(mutant("kept"), mutant("kept"))
        with self.assertRaises(ValueError):
            self.repo.reasons(head)

    def test_review_paths_are_listed_and_do_not_decide(self):
        head = self.repo.branch_with({"tests/common/CMakeLists.txt": "add_subdirectory(x)\n",
                                      "tools/milestones.json": "{}\n"})
        self.assertEqual([], self.repo.reasons(head))
        self.assertEqual(["tests/common/CMakeLists.txt: changed", "tools/milestones.json: changed"],
                         self.repo.review(head))

    def test_the_rules_are_read_at_the_merge_base_not_from_the_change(self):
        rules = dict(RULES, rule_text=RULES["rule_text"] + ["special.txt"])
        self.repo.write("tools/rule_paths.json", json.dumps(rules))
        self.repo.write("special.txt", "a\n")
        self.repo.base = self.repo.commit("rules")
        loosened = dict(rules, rule_text=RULES["rule_text"], rule_programs=[])
        head = self.repo.branch_with({"tools/rule_paths.json": json.dumps(loosened), "special.txt": "b\n"})
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = merge_step.main(["--root", str(self.repo.root), "rule-class", "--base", "master", "--head", head])
        self.assertEqual(merge_step.VERDICT, code)
        self.assertIn("special.txt: rule_text (special.txt)", output.getvalue())

    def test_a_list_that_does_not_parse_is_an_error_not_an_empty_list(self):
        head = self.repo.branch_with({"tests/x/mutations.json": "{"})
        with self.assertRaises(ValueError):
            self.repo.reasons(head)

    def test_the_review_list_does_not_change_the_exit_code(self):
        head = self.mutants_after(mutant("kept", expect="FAIL"), mutant("plain", guards=()))
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = merge_step.main(["--root", str(self.repo.root), "rule-class", "--base", "master", "--head", head])
        self.assertEqual(0, code)
        self.assertIn("expect of guarding mutant kept changed", output.getvalue())

    def test_unguarding_a_mutant_is_rule_class(self):
        reasons = self.repo.reasons(self.mutants_after(mutant("kept", guards=()), mutant("plain", guards=())))
        self.assertEqual(1, len(reasons))

    def test_unguarded_and_added_mutants_are_free(self):
        self.assertEqual([], self.repo.reasons(self.mutants_after(mutant("kept"), mutant("new"))))

    def test_the_command_exits_one_only_for_rule_class(self):
        program = self.repo.branch_with({"src/a.cpp": "int b;\n"})
        rule = self.repo.branch_with({"AGENTS.md": "x\n"}, name="rule")
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(0, merge_step.main(["--root", str(self.repo.root), "rule-class", "--base", "master",
                                                 "--head", program]))
            self.assertEqual(merge_step.VERDICT, merge_step.main(["--root", str(self.repo.root), "rule-class",
                                                                  "--base", "master", "--head", rule]))


class MilestoneTests(unittest.TestCase):
    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)
        self.start = self.repo.base

    def due(self, every, records=None):
        settings = self.repo.root / "milestones.json"
        settings.write_text(json.dumps({"milestones": [{"commit": self.start, "date": "d", "note": ""}]
                                        if records is None else records}))
        rules = self.repo.root / "rules.json"
        rules.write_text(json.dumps(dict(RULES, milestone_every_code_prs=every)))
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = merge_step.main(["--root", str(self.repo.root), "--rules", str(rules), "milestone",
                                    "--head", "master", "--milestones", str(settings)])
        return code, output.getvalue()

    def test_only_program_changing_merges_count(self):
        self.repo.merge(10, {"src/a.cpp": "int a = 2;\n"})
        self.repo.merge(11, {"docs/a.md": "b\n"})
        self.repo.merge(12, {"src/b.cpp": "int b;\n", "docs/b.md": "b\n"})
        self.assertEqual([10, 12], merge_step.code_merges(self.repo.root, self.start, "master"))

    def test_a_milestone_is_due_at_the_count(self):
        self.repo.merge(10, {"src/a.cpp": "int a = 2;\n"})
        self.assertEqual(0, self.due(2)[0])
        self.repo.merge(11, {"src/a.cpp": "int a = 3;\n"})
        code, output = self.due(2)
        self.assertEqual(merge_step.VERDICT, code)
        self.assertIn("#10 #11", output)

    def test_no_recorded_milestone_is_an_error_not_a_verdict(self):
        with self.assertRaises(ValueError):
            self.due(2, records=[])

    def test_a_milestone_off_the_line_is_an_error(self):
        elsewhere = self.repo.branch_with({"src/c.cpp": "int c;\n"}, name="elsewhere")
        self.repo.merge(10, {"src/a.cpp": "int a = 2;\n"})
        with self.assertRaises(ValueError):
            merge_step.code_merges(self.repo.root, elsewhere, "master")


class ColdStoreTests(unittest.TestCase):
    def test_a_missing_cold_store_is_an_error(self):
        repo = Repository()
        self.addCleanup(repo.close)
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(1, merge_step.main(["--root", str(repo.root), "cold-store", "v8-x"]))

    def test_a_failing_cold_store_is_an_error(self):
        repo = Repository()
        self.addCleanup(repo.close)
        repo.write("tools/cold_store.py", "import sys\nsys.exit(1)\n")
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(1, merge_step.main(["--root", str(repo.root), "cold-store", "v8-x"]))

    def test_the_cold_store_is_called_with_the_batches(self):
        repo = Repository()
        self.addCleanup(repo.close)
        repo.write("tools/cold_store.py", "import sys\nopen('called', 'w').write(' '.join(sys.argv[1:]))\n")
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(0, merge_step.main(["--root", str(repo.root), "cold-store", "v8-x", "v8-y"]))
        self.assertEqual("move v8-x v8-y", (repo.root / "called").read_text())



class CatalogsTests(unittest.TestCase):
    """Whether every catalog entry's find is there once in the tree the merge would make (card-flow 5.2)."""

    CHECK = ("catalog_finds.py", "catalogs.py", "find_replace.py")

    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)

    def install(self, names=CHECK):
        # The step runs the target repository's own check, as cold-store runs its own store. Copied untracked, after
        # the branches are made, so no commit carries it and switching branches does not take it away.
        folder = self.repo.root / "tests" / "common" / "mutation"
        folder.mkdir(parents=True, exist_ok=True)
        for name in names:
            shutil.copy(ROOT / "tests" / "common" / "mutation" / name, folder / name)
        return folder / "catalog_finds.py"

    def catalogs(self, head):
        output, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
            code = merge_step.main(["--root", str(self.repo.root), "catalogs", "--base", "master", "--head", head])
        return code, output.getvalue() + errors.getvalue()

    def entry(self, find):
        return json.dumps({"mutants": [{"id": "e", "file": "src/a.cpp", "find": find, "replace": "x",
                                        "expect": "FAIL: y"}]})

    def test_a_merge_that_strands_a_find_is_a_verdict_though_each_side_passed(self):
        # The code change branches off before a documentation-only change adds an entry on the line it rewrites:
        # each pull request's own merge commit passes, the merge of both does not.
        code = self.repo.branch_with({"src/a.cpp": "int a; // x\n"}, name="code")
        self.repo.merge(20, {"docs/scripts/x_mutations.json": self.entry("int a;\n")})
        check = self.install()
        for side in ("master", code):
            alone = subprocess.run([sys.executable, "-B", str(check), "--commit", side], capture_output=True, text=True)
            self.assertEqual(0, alone.returncode, alone.stdout + alone.stderr)
        status, output = self.catalogs(code)
        self.assertEqual(merge_step.VERDICT, status, output)
        self.assertIn("docs/scripts/x_mutations.json  e:  find is in src/a.cpp 0 times, not once", output)
        self.assertIn("would leave a stale find on master", output)

    def test_a_merge_with_every_find_once_passes(self):
        code = self.repo.branch_with({"src/b.cpp": "int b;\n"}, name="code")
        self.repo.merge(20, {"docs/scripts/x_mutations.json": self.entry("int a;\n")})
        self.install()
        status, output = self.catalogs(code)
        self.assertEqual(0, status, output)
        self.assertIn("checked at tree ", output)
        self.assertIn("2 catalogs, 3 entries", output)
        self.assertNotIn("would leave a stale find", output)

    def test_a_head_that_does_not_merge_cleanly_is_an_error_not_a_verdict(self):
        code = self.repo.branch_with({"src/a.cpp": "int b;\n"}, name="code")
        self.repo.merge(20, {"src/a.cpp": "int c;\n"})
        self.install()
        self.assertEqual(1, self.catalogs(code)[0])

    def test_a_check_that_cannot_run_is_an_error_not_a_verdict(self):
        code = self.repo.branch_with({"src/b.cpp": "int b;\n"}, name="code")
        self.install(names=("catalog_finds.py", "find_replace.py"))
        self.assertEqual(1, self.catalogs(code)[0])


class LeftoversTests(unittest.TestCase):
    """What card-flow 5.3 still owes after merges: a HANDOFF row, the cold store, follow-ups whose trigger has come."""

    V2 = "docs/architecture/target/v2/"
    TABLE = "# plan\n\n## 後續小事（x）\n\n| 項目 | 來源 | 什麼時候做 |\n|---|---|---|\n"
    ROW = "| `v8-x-1222-merge-{0}` | **merged** |\n"

    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)
        self.record(handoff="", plan=[], lines=[])
        self.since = self.repo.base

    def record(self, **documents):
        """Commit on master what the main session writes: decision rows, follow-up rows, feature lines."""
        if "handoff" in documents:
            self.repo.write(self.V2 + "HANDOFF.md", "# H\n\n| 代號 | 內容 |\n|---|---|\n" + documents["handoff"])
        if "plan" in documents:
            rows = "".join(f"| {item} | source | {when} |\n" for item, when in documents["plan"])
            self.repo.write(self.V2 + "rebuild-batch-plan.zh-Hant.md",
                            self.TABLE + rows + "\n## 別節\n\n| other | s | #10 合併後 |\n")
        if "lines" in documents:
            self.repo.write(self.V2 + "feature-lines.zh-Hant.md", "".join(f"{line}\n" for line in documents["lines"]))
        self.repo.base = self.repo.commit("records")

    def run_step(self, *arguments):
        output, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
            code = merge_step.main(["--root", str(self.repo.root), *arguments])
        return code, output.getvalue(), errors.getvalue()

    def leftovers(self, head="master"):
        code, output, _ = self.run_step("leftovers", "--master", "master", "--head", head, "--since", self.since)
        found = [line for line in output.splitlines() if not line.startswith("leftovers: ")]
        self.assertEqual(merge_step.VERDICT if found else 0, code, output)
        return found

    def followups(self, *triggers, lines=()):
        self.record(handoff=self.ROW.format(10), plan=[(f"item {n}", when) for n, when in enumerate(triggers)],
                    lines=list(lines))
        return self.leftovers()

    def test_nothing_left_passes(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.record(handoff=self.ROW.format(10))
        code, output, _ = self.run_step("leftovers", "--master", "master", "--head", "master", "--since", self.since)
        self.assertEqual(0, code, output)
        self.assertIn("leftovers: none", output)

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

    def test_the_documents_are_read_at_the_head_not_on_master(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        records = self.repo.branch_with({self.V2 + "HANDOFF.md": self.ROW.format(10)}, name="records")
        self.assertEqual(1, len(self.leftovers()))
        self.assertEqual([], self.leftovers(records))

    def test_a_merged_batch_still_in_the_tree_is_left(self):
        self.repo.merge(10, {"docs/d.md": "<!-- batch: v8-done -->\n# d\n", "docs/e.md": "<!-- batch: v8-done -->\n",
                             "docs/f.md": "# f\n<!-- batch: v8-later -->\n", "docs/g.md": "<!-- spec -->\n"})
        found = self.leftovers()
        self.assertEqual(1, len(found), found)
        self.assertIn("v8-done: ", found[0])
        self.assertIn("docs/d.md docs/e.md", found[0])

    def test_a_batch_with_unmerged_commits_is_still_going(self):
        self.repo.merge(10, {"docs/d.md": "<!-- batch: v8-card -->\n"})
        self.repo.branch_with({"src/a.cpp": "int c;\n"}, name="next（v8-card-two）")
        self.assertEqual(1, len(self.leftovers()), "a longer code is another batch")
        self.repo.branch_with({"src/a.cpp": "int d;\n"}, name="next（v8-card）")
        self.assertEqual([], self.leftovers())

    def test_a_follow_up_whose_pull_requests_have_merged_is_left(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        for when in ("#10 合併後", "**#10 合併後**（x）", "C 線（#10）合併時", "等別的；#10（已合併）合併後開卡",
                     "~~搬 master 後，已完成~~ → #10 合併後"):
            with self.subTest(when=when):
                found = self.followups(when)
                self.assertEqual(1, len(found), found)
                self.assertIn("rebuild-batch-plan.zh-Hant.md:7: ", found[0])
                self.assertIn("item 0", found[0])

    def test_a_follow_up_still_waiting_or_handled_is_not_left(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.assertEqual([], self.followups(
            "#11 合併後", "#10 與 #11 都合併後", "#10 合併後，且 #11 已合併", "#10 合併後，下一次動 x 的批",
            "#10 合併後，下次動 x", "下一次動 #10 的檔", "#10 合併後；**已完成**：#10", "#10 合併後 **已處理**",
            "已開卡：#10 合併後", "2026-12-12 開卡，#10 合併後", "搬 master 之後"))

    def test_a_struck_item_is_not_left(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.record(handoff=self.ROW.format(10), plan=[("~~gone~~", "#10 合併後")])
        self.assertEqual([], self.leftovers())

    def test_a_cell_that_holds_a_bar_does_not_hide_the_trigger(self):
        self.repo.merge(10, {"src/a.cpp": "int b;\n"})
        self.record(handoff=self.ROW.format(10), plan=[("`a|b` and `c\\|d`", "#10 合併後")])
        self.assertEqual(1, len(self.leftovers()))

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
                with self.assertRaises(ValueError):
                    self.leftovers()

    def test_a_missing_document_is_an_error_not_a_pass(self):
        for name in ("HANDOFF.md", "rebuild-batch-plan.zh-Hant.md", "feature-lines.zh-Hant.md"):
            with self.subTest(name=name):
                head = self.repo.branch_with({self.V2 + name: None}, name="without-" + name)
                with self.assertRaises(ValueError):
                    self.leftovers(head)

    def test_rule_class_shows_the_leftovers_and_keeps_its_verdict(self):
        self.repo.merge(10, {"docs/d.md": "<!-- batch: v8-done -->\n"})
        for path, verdict in (("src/a.cpp", 0), ("AGENTS.md", merge_step.VERDICT)):
            head = self.repo.branch_with({path: "x\n"}, name="b-" + path.replace("/", "-"))
            with self.subTest(path=path), unittest.mock.patch.object(merge_step, "ROWS_SINCE", self.since):
                code, output, _ = self.run_step("rule-class", "--base", "master", "--head", head)
                self.assertEqual(verdict, code)
                self.assertIn("v8-done: ", output)

    def test_leftovers_that_cannot_be_read_do_not_change_the_rule_class_verdict(self):
        self.repo.write(self.V2 + "rebuild-batch-plan.zh-Hant.md", "# plan\n")
        self.repo.base = self.repo.commit("broken")
        head = self.repo.branch_with({"src/a.cpp": "x\n"})
        with unittest.mock.patch.object(merge_step, "ROWS_SINCE", self.since):
            code, _, errors = self.run_step("rule-class", "--base", "master", "--head", head)
        self.assertEqual(0, code)
        self.assertIn("leftovers: could not be read", errors)


if __name__ == "__main__":
    unittest.main()
