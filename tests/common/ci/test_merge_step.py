"""Pin the merge step's verdicts: which changes wait for the user, when a milestone is due, and the cold store call."""

import contextlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import unittest
from unittest import mock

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

    def test_the_command_exits_with_the_verdict_only_for_rule_class(self):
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


class UnclassifiedTests(unittest.TestCase):
    """What the mutation ledger says of the pull request's branch, its exit code read as a verdict or an error."""

    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)

    def unclassified(self, ledger, head="master"):
        # Untracked, as CatalogsTests.install does: no commit carries it, so no comparison of commits shows it.
        path = self.repo.root / "tests" / "common" / "mutation" / "ledger.py"
        path.unlink(missing_ok=True)
        if ledger is not None:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("import sys\n" + ledger, "utf-8")
        output, errors = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
            code = merge_step.main(["--root", str(self.repo.root), "unclassified", "--branch", "claude/card",
                                    "--base", "master", "--head", head])
        return code, output.getvalue(), errors.getvalue()

    def ran(self, *heads):
        return "print('results of each head: " + ", ".join(f"{head[:9]} 2" for head in heads) + "')\n"

    def test_a_branch_with_every_result_classified_passes_and_its_name_is_handed_on(self):
        code, output, _ = self.unclassified("print(*sys.argv[1:])\n")
        self.assertEqual(0, code)
        self.assertIn("unclassified --branch claude/card\n", output)

    def test_what_changed_since_the_last_commit_with_results_is_named_and_changes_no_verdict(self):
        first = self.repo.branch_with({"src/a.cpp": "int b;\n"})
        self.repo.merge(20, {"src/other.cpp": "int o;\n"})
        git(self.repo.root, "switch", "-q", "card")
        self.repo.write("tests/b.py", "b\n")
        second = self.repo.commit("second")
        git(self.repo.root, "merge", "-q", "--no-edit", "master")
        self.repo.write("src/a.cpp", "int c;\n")
        self.repo.write("docs/b.md", "b\n")
        head = self.repo.commit("third")
        # The nearest one counts, wherever the ledger names it; the file that came with master is only counted.
        for heads in ((first, second), (second, first)):
            code, output, _ = self.unclassified(self.ran(*heads), head)
            self.assertEqual(0, code)
            self.assertIn(f"since {second[:9]}, the last commit with results, 1 of the files this change makes differ: "
                          "src/a.cpp; and 1 it does not make\n", output)
        self.assertIn("2 of the files this change makes differ: src/a.cpp tests/b.py;",
                      self.unclassified(self.ran(first), head)[1])

    def test_only_documents_changed_since_the_results_says_none(self):
        ran = self.repo.branch_with({"src/a.cpp": "int b;\n"})
        git(self.repo.root, "switch", "-q", "card")
        self.repo.write("docs/b.md", "b\n")
        output = self.unclassified(self.ran(ran), self.repo.commit("docs"))[1]
        self.assertIn("0 of the files this change makes differ: none; and 0 it does not make\n", output)

    def test_results_of_no_commit_in_the_change_are_said_to_be_so(self):
        elsewhere = self.repo.branch_with({"src/a.cpp": "int b;\n"})
        for ledger in (self.ran(elsewhere), self.ran("0" * 40), "print('results of each head: no head 3')\n"):
            with self.subTest(ledger=ledger):
                code, output, _ = self.unclassified(ledger)
                self.assertEqual(0, code)
                self.assertIn("the ledger names no commit with results that master contains\n", output)

    def test_a_ledger_that_lists_no_commits_is_not_said_to_have_none_in_the_change(self):
        self.assertEqual("the ledger did not say which commits its results are of\n", self.unclassified("")[1])

    def test_a_mutation_catalog_under_docs_is_no_document(self):
        ran = self.repo.branch_with({"src/a.cpp": "int b;\n"})
        git(self.repo.root, "switch", "-q", "card")
        self.repo.write("docs/scripts/x_mutations.json", "{}\n")
        self.assertIn("1 of the files this change makes differ: docs/scripts/x_mutations.json;",
                      self.unclassified(self.ran(ran), self.repo.commit("catalog"))[1])

    def test_a_revision_that_is_not_there_is_an_error_not_a_branch_without_results(self):
        code, output, errors = self.unclassified("print('asked')\n", "no-such-head")
        self.assertEqual((1, ""), (code, output))
        self.assertIn("no-such-head is not a commit here", errors)

    def test_the_real_ledger_is_read_as_the_stand_ins_above_are(self):
        # Those fix what this step does with an exit code and a line; this, that the ledger still writes them so.
        head = self.repo.branch_with({"src/a.cpp": "int b;\n"})
        # Its modules are this repository's; its git history and its records are those of the one it is put in.
        modules = os.pathsep.join(str(ROOT / folder) for folder in ("tests/common/mutation", "build/ci/common"))
        self.enterContext(mock.patch.dict(os.environ, PYTHONPATH=modules))
        program = (ROOT / "tests/common/mutation/ledger.py").read_text("utf-8")
        code, output, errors = self.unclassified(program, head)
        self.assertEqual(1, code, output + errors)
        self.assertIn("nothing to judge", output, errors)
        self.assertIn("the ledger names no commit with results", output)

        for outcome, clean, verdict, shown in (
                ("survived", True, merge_step.VERDICT, "m-1 on linux-x64: survived (head"),
                # An old runner's survivor carries the suffix of its old kills, and is counted as a survivor still.
                ("survived", None, merge_step.VERDICT, "m-1 on linux-x64: survived, not known to be of a clean checkout"),
                ("survived", None, merge_step.VERDICT, "1 survivors and 0 results without a verdict"),
                ("killed", None, merge_step.VERDICT, "m-1 on linux-x64: killed, not known to be of a clean checkout"),
                ("killed", True, 0, "0 survivors and 0 results without a verdict")):
            with self.subTest(outcome=outcome, clean=clean, shown=shown):
                record = {"catalog": "x.json", "id": "m-1", "platform": "linux-x64", "outcome": outcome, "head": head,
                          "time": "2026-12-23T00:00:00Z", **({} if clean is None else {"clean": clean})}
                self.repo.write("build/evidence/mutation-history/claude/card/run.jsonl", json.dumps(record) + "\n")
                code, output, errors = self.unclassified(program, head)
                self.assertEqual((verdict, ""), (code, errors), output)
                self.assertIn(shown, output)
                self.assertIn(f"since {head[:9]}, the last commit with results, 0 of the files", output)

    def test_a_result_without_a_classification_is_a_verdict_and_is_shown(self):
        code, output, _ = self.unclassified("print('x.json m-1: survived')\nsys.exit(1)\n")
        self.assertEqual(merge_step.VERDICT, code)
        self.assertIn("x.json m-1: survived\n", output)

    def test_a_branch_without_a_ledger_is_neither_a_pass_nor_a_verdict(self):
        code, output, errors = self.unclassified("print('nothing to judge')\nsys.exit(2)\n")
        self.assertEqual(1, code)
        self.assertIn("nothing to judge\n", output)
        self.assertIn("claude/card", errors)

    def test_a_ledger_that_breaks_is_an_error_not_a_verdict(self):
        # Python itself exits 1 on an uncaught error, the ledger's own code for a result left to classify.
        for ledger in ("raise RuntimeError('broken')\n", None):
            with self.subTest(ledger=ledger):
                code, _, errors = self.unclassified(ledger)
                self.assertEqual(1, code)
                self.assertNotEqual("", errors)


class CatalogsTests(unittest.TestCase):
    """Whether every catalog entry's find is there once in the tree the merge would make (card-flow 5.2)."""

    # The check and what it imports, by way of the selection, the ledger and the CI's scope.
    CHECK = (*(f"tests/common/mutation/{name}.py" for name in ("catalog_finds", "catalogs", "find_replace", "selection",
                                                               "ledger")),
             "build/ci/common/ci_scope.py", "build/ci/common/product_registry.py", "build/workspace.py",
             "build/content_contract.py", "build/acceptance/common/package_contract.py")

    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)

    def install(self, names=CHECK):
        # The step runs the target repository's own check, as cold-store runs its own store. Copied untracked, after
        # the branches are made, so no commit carries it and switching branches does not take it away.
        for name in names:
            (self.repo.root / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / name, self.repo.root / name)
        return self.repo.root / self.CHECK[0]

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
        self.install(names=[name for name in self.CHECK if not name.endswith("/catalogs.py")])
        self.assertEqual(1, self.catalogs(code)[0])


if __name__ == "__main__":
    unittest.main()
