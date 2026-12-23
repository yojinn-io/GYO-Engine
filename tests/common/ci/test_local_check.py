"""Pin the push gate and the local check's verdicts: what is blocked, what passes, when the host is given up."""

import datetime
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
for folder in ("build", "build/ci/common", "build/ci/local"):
    sys.path.insert(0, str(ROOT / folder))
from workspace import TemporaryDirectory
import local_check
from local_check import Host, Records, Repository, Runner


def git(path, *args):
    return subprocess.run(["git", *args], cwd=path, check=True, capture_output=True, text=True).stdout.strip()


class Workspace:
    """A repository with an origin/master and one commit on top."""

    def __init__(self):
        self.temporary = TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.repo = self.root / "repo"
        self.repo.mkdir()
        git(self.repo, "init", "-q", "-b", "card")
        git(self.repo, "config", "user.email", "t@example.invalid")
        git(self.repo, "config", "user.name", "t")
        self.write("src/a.cpp", "int a;\n")
        self.write("docs/a.md", "a\n")
        self.write("AGENTS.md", "rules\n")
        self.commit("base")
        git(self.repo, "update-ref", "refs/remotes/origin/master", "HEAD")
        self.records = Records(self.root / "evidence")
        self.repository = Repository(Runner(self.repo))

    def write(self, path, text):
        (self.repo / path).parent.mkdir(parents=True, exist_ok=True)
        (self.repo / path).write_text(text, encoding="utf-8")

    def commit(self, message):
        git(self.repo, "add", "-A")
        git(self.repo, "commit", "-q", "-m", message)
        return git(self.repo, "rev-parse", "HEAD^{tree}")

    def close(self):
        self.temporary.cleanup()


class WorkspaceTest(unittest.TestCase):
    def setUp(self):
        self.ws = Workspace()
        self.addCleanup(self.ws.close)

    def passed(self, tree=None, build="passed"):
        self.ws.records.append("records", {"tree": tree or self.ws.repository.tree(), "branch": "card",
                                           "passed": True, "build": build})

    def missing(self, command):
        return local_check.unchecked(command, self.ws.repo, lambda repository: self.ws.records)[0]


class PushDetectionTests(unittest.TestCase):
    def test_push_commands_are_found_with_their_directory_and_revisions(self):
        cases = {
            "git push": [(None, ["HEAD"])],
            "git push -u origin HEAD": [(None, ["HEAD"])],
            "git push origin other:refs/heads/x": [(None, ["other"])],
            "git push origin +a b": [(None, ["a", "b"])],
            "git push origin :gone": [(None, [])],
            "git push --all origin": [(None, ["--all"])],
            "git -C other push origin x": [("other", ["x"])],
            "cd card && git push": [("card", ["HEAD"])],
            "(cd card && git push)": [("card", ["HEAD"])],
            "GIT_TRACE=1 git push": [(None, ["HEAD"])],
            "git fetch -q && git merge -q origin/master && git push -q": [(None, ["HEAD"])],
            "git push origin --delete old": [(None, [])],
            "git push --tags": [(None, [])],
            "if true; then git push; fi": [(None, ["HEAD"])],
            "time git push": [(None, ["HEAD"])],
            "(cd sub && ls); git push": [(None, ["HEAD"])],
            "git status\ngit push origin y": [(None, ["y"])],
            'git commit -m "fix\ngit push origin master later"': [],
            "gh pr create --body \"$(cat <<'EOF'\ngit push origin feature\nEOF\n)\"": [],
            "cat <<EOF > notes\ngit push x\nEOF\ngit push": [(None, ["HEAD"])],
            "git push --dry-run origin HEAD:refs/heads/x 2>&1 | tail -2": [(None, ["HEAD"])],
            "git push origin x >/dev/null 2>&1": [(None, ["x"])],
            "git push origin 2>errors.txt x": [(None, ["x"])],
            "git push origin x &> log.txt && echo done": [(None, ["x"])],
            "git push origin x < /dev/null": [(None, ["x"])],
            "git push origin 123 > /dev/null": [(None, ["123"])],
            "git push origin 2 &>log": [(None, ["2"])],
            "cd 2 >/dev/null && git push": [("2", ["HEAD"])],
            "git push origin <in x": [(None, ["x"])],
            "(cd a)>log; git push origin x": [(None, ["x"])],
            "git push origin x {fd}>log": [(None, ["x"])],
            "git push origin 'a 2>b' x": [(None, ["a 2>b", "x"])],
            "git status": [],
            "echo git push": [],
            "echo 'a; git push x'": [],
            "git log --grep push": [],
            "gh pr create --title push": [],
        }
        for command, expected in cases.items():
            with self.subTest(command=command):
                self.assertEqual(local_check.pushes(command), expected)


class GateTests(WorkspaceTest):
    def test_a_push_without_a_record_is_blocked(self):
        self.assertEqual(self.missing("git push"), ["HEAD"])

    def test_a_push_of_a_passed_tree_is_allowed(self):
        self.passed()
        self.assertEqual(self.missing("git push"), [])

    def test_a_failed_record_does_not_open_the_gate(self):
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "passed": False, "build": "failed"})
        self.assertEqual(self.missing("git push"), ["HEAD"])

    def test_a_record_of_another_schema_does_not_open_the_gate(self):
        with mock.patch.dict(local_check.SETTINGS, {"schema": 0}):
            self.passed()
        self.assertEqual(self.missing("git push"), ["HEAD"])

    def test_a_record_of_another_tree_does_not_open_the_gate(self):
        self.passed()
        self.ws.write("docs/a.md", "b\n")
        self.ws.commit("docs")
        # The document segment runs on every tree: a documentation-only change still needs its own run.
        self.assertEqual(self.missing("git push"), ["HEAD"])

    def test_the_pushed_revision_is_judged_not_the_checked_out_one(self):
        checked = self.ws.repository.tree()
        git(self.ws.repo, "branch", "other")
        self.ws.write("src/a.cpp", "int b;\n")
        self.ws.commit("code")
        self.passed()
        self.assertEqual(self.missing("git push origin other"), ["other"])
        self.passed(checked)
        self.assertEqual(self.missing("git push origin other"), [])

    def test_a_degraded_record_opens_the_gate(self):
        self.passed(build="degraded")
        self.assertEqual(self.missing("git push"), [])

    def test_other_commands_are_not_judged(self):
        self.assertEqual(self.missing("git status && ls"), [])

    def test_an_unknown_revision_is_not_blocked(self):
        missing, unknown, _ = local_check.unchecked("git push origin nothing-here", self.ws.repo,
                                                    lambda repository: self.ws.records)
        self.assertEqual(missing, [])
        self.assertTrue(unknown)

    def push_event(self):
        return io.StringIO(json.dumps({"tool_name": "Bash", "tool_input": {"command": "git push"},
                                       "cwd": str(self.ws.repo), "session_id": "s"}))

    def test_the_blocking_hook_denies_by_its_output_not_its_exit_code_and_logs(self):
        with mock.patch.dict(local_check.SETTINGS["gate"], {"blocking": True}), \
             mock.patch("sys.stdout", new=io.StringIO()) as stdout:
            code = local_check.gate(self.push_event(), self.ws.repo, lambda repository: self.ws.records)
        self.assertEqual(code, 0)
        output = json.loads(stdout.getvalue())["hookSpecificOutput"]
        self.assertEqual(output["permissionDecision"], "deny")
        self.assertIn(str(local_check.HERE / "local_check.py") + " run", output["permissionDecisionReason"])
        self.assertEqual([entry["would_block"] for entry in self.ws.records.read("blocks")], [False])

    def test_the_hook_not_yet_blocking_lets_the_push_go_tells_claude_and_logs(self):
        with mock.patch.dict(local_check.SETTINGS["gate"], {"blocking": False}), \
             mock.patch("sys.stdout", new=io.StringIO()) as stdout:
            code = local_check.gate(self.push_event(), self.ws.repo, lambda repository: self.ws.records)
        self.assertEqual(code, 0)
        output = json.loads(stdout.getvalue())["hookSpecificOutput"]
        self.assertNotIn("permissionDecision", output)
        self.assertIn("would have blocked", output["additionalContext"])
        self.assertEqual([entry["would_block"] for entry in self.ws.records.read("blocks")], [True])

    def test_the_hook_lets_other_commands_through_silently(self):
        event = {"tool_name": "Bash", "tool_input": {"command": "ls"}, "cwd": str(self.ws.repo)}
        code = local_check.gate(io.StringIO(json.dumps(event)), self.ws.repo, lambda repository: self.ws.records)
        self.assertEqual(code, 0)
        self.assertEqual(self.ws.records.read("blocks"), [])


class RecordTests(WorkspaceTest):
    def test_a_broken_line_is_skipped(self):
        self.passed()
        with open(self.ws.records.path("records"), "a", encoding="utf-8") as stream:
            stream.write('{"tree": "cut by a cra\n')
        self.assertEqual(len(self.ws.records.passed()), 1)


class ReuseTests(WorkspaceTest):
    def test_a_tree_differing_only_in_documentation_reuses_the_build(self):
        first = self.ws.repository.tree()
        self.passed(first)
        self.ws.write("docs/a.md", "b\n")
        second = self.ws.commit("docs")
        self.assertEqual(local_check.build_reusable(self.ws.repository, second, "card", self.ws.records)["tree"], first)

    def test_a_tree_differing_only_in_a_data_file_reuses_the_build(self):
        first = self.ws.repository.tree()
        self.passed(first)
        self.ws.write("tests/common/mutation/history/snapshot.jsonl", "{}\n")
        self.ws.write("docs/a.md", "b\n")
        second = self.ws.commit("snapshot")
        self.assertEqual(local_check.build_reusable(self.ws.repository, second, "card", self.ws.records)["tree"], first)

    def test_a_check_without_the_mac_is_not_reused(self):
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "branch": "card", "passed": False,
                                           "build": local_check.LINUX_ONLY})
        self.assertIsNone(local_check.build_reusable(self.ws.repository, self.ws.repository.tree(), "card",
                                                     self.ws.records))

    def test_a_build_whose_documents_failed_is_reused_once_they_are_fixed(self):
        first = self.ws.repository.tree()
        self.ws.records.append("records", {"tree": first, "branch": "card", "passed": False, "build": "passed"})
        self.ws.write("docs/a.md", "fixed\n")
        second = self.ws.commit("docs")
        self.assertEqual(local_check.build_reusable(self.ws.repository, second, "card", self.ws.records)["tree"], first)

    def test_another_branch_s_build_is_not_reused(self):
        self.passed()
        self.ws.write("docs/a.md", "b\n")
        tree = self.ws.commit("docs")
        self.assertIsNone(local_check.build_reusable(self.ws.repository, tree, "other", self.ws.records))

    def test_a_tree_differing_in_code_builds_again(self):
        self.passed()
        self.ws.write("src/a.cpp", "int b;\n")
        tree = self.ws.commit("code")
        self.assertIsNone(local_check.build_reusable(self.ws.repository, tree, "card", self.ws.records))


class CheckTests(WorkspaceTest):
    def run_check(self, mac, linux):
        with mock.patch.object(local_check, "mac_segment", return_value=mac) as mac_mock, \
             mock.patch.object(local_check, "linux_segment", return_value=linux) as linux_mock:
            entry = local_check.check(self.ws.repository, None, self.ws.records)
        return entry, mac_mock, linux_mock

    def code_change(self):
        self.ws.write("src/a.cpp", "int b;\n")
        self.ws.commit("code")

    def test_a_blocking_mac_failure_fails(self):
        self.code_change()
        with mock.patch.dict(local_check.SETTINGS["mac"], {"blocking": True}):
            entry, _, _ = self.run_check({"result": "failed"}, {"result": "passed"})
        self.assertFalse(entry["passed"])

    def test_a_mac_failure_is_reported_only_while_not_blocking(self):
        self.code_change()
        with mock.patch.dict(local_check.SETTINGS["mac"], {"blocking": False}):
            entry, _, linux = self.run_check({"result": "failed", "step": "warnings"}, {"result": "passed"})
        self.assertTrue(entry["passed"])
        self.assertEqual(entry["mac"]["result"], "failed")
        linux.assert_called_once()

    def test_a_degraded_host_still_passes_and_says_so(self):
        self.code_change()
        entry, _, _ = self.run_check({"result": "passed"}, {"result": "degraded", "reason": "unreachable"})
        self.assertTrue(entry["passed"])
        self.assertEqual(entry["build"], "degraded")

    def test_a_linux_failure_fails(self):
        self.code_change()
        entry, _, _ = self.run_check({"result": "passed"}, {"result": "failed", "step": "warnings"})
        self.assertFalse(entry["passed"])

    def test_a_documentation_change_builds_nothing(self):
        self.ws.write("docs/a.md", "b\n")
        self.ws.commit("docs")
        entry, mac, _ = self.run_check(None, None)
        self.assertEqual(entry["build"], "exempt")
        self.assertTrue(entry["passed"])
        mac.assert_not_called()

    def test_a_data_file_builds_nothing_and_one_beside_it_does(self):
        for path, build in (("tests/common/mutation/history/snapshot.jsonl", "exempt"), ("tools/milestones.json", "exempt"),
                            ("README.zh-Hant.md", "exempt"), ("tests/common/mutation/history/x_mutations.json", "passed"),
                            ("tools/README.md", "passed")):
            with self.subTest(path):
                self.ws.write(path, "{}\n")
                self.ws.commit("data")
                entry, _, _ = self.run_check({"result": "passed"}, {"result": "passed"})
                self.assertEqual(entry["build"], build)

    def run_without_the_mac(self, linux):
        with mock.patch.object(local_check, "mac_segment") as mac, \
             mock.patch.object(local_check, "linux_segment", return_value=linux), \
             mock.patch.object(local_check, "Repository", return_value=self.ws.repository), \
             mock.patch.object(local_check, "Records", return_value=self.ws.records), \
             mock.patch.object(local_check.signal, "signal"), mock.patch("sys.stdout", io.StringIO()):
            status = local_check.main(["run", "--only", "linux"])
        mac.assert_not_called()
        return status, self.ws.records.read("records")[-1]

    def test_a_check_without_the_mac_is_no_passed_one(self):
        self.code_change()
        status, entry = self.run_without_the_mac({"result": "passed"})
        self.assertEqual((status, entry["passed"], entry["mac"]), (3, False, {"result": "not run"}))
        self.assertEqual(self.ws.records.passed(), [])

    def test_a_check_without_the_mac_fails_when_the_linux_segment_gave_no_pass(self):
        self.code_change()
        for result in ("failed", "degraded"):
            with self.subTest(result):
                status, entry = self.run_without_the_mac({"result": result})
                self.assertEqual((status, entry["build"], entry["passed"]), (1, "failed", False))

    def test_a_check_without_the_mac_runs_the_linux_segment_a_degraded_one_left_out(self):
        self.code_change()
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "branch": self.ws.repository.branch(),
                                           "passed": True, "build": "degraded"})
        status, entry = self.run_without_the_mac({"result": "passed"})
        self.assertEqual((status, entry["build"]), (3, local_check.LINUX_ONLY))

    def test_a_linux_segment_that_fails_later_takes_back_the_degraded_pass(self):
        self.code_change()
        branch = self.ws.repository.branch()
        for later, stands in (("degraded", True), ("failed", False)):
            for documents_after in (False, True):
                with self.subTest(later=later, documents_after=documents_after):
                    self.ws.write("engine/a.cpp", f"int {later}{documents_after};\n")
                    self.ws.commit("code")
                    self.ws.records.append("records", {"tree": self.ws.repository.tree(), "branch": branch,
                                                       "passed": True, "build": "degraded"})
                    if documents_after:
                        self.ws.write("docs/a.md", f"{later}\n")
                        self.ws.commit("docs")
                    tree = self.ws.repository.tree()
                    self.run_without_the_mac({"result": later})
                    reused = local_check.build_reusable(self.ws.repository, tree, branch, self.ws.records)
                    self.assertEqual(reused is not None, stands)
                    if not documents_after:
                        self.assertEqual(tree in {entry["tree"] for entry in self.ws.records.passed()}, stands)
                    # Checked again and passed, it stands again.
                    self.ws.records.append("records", {"tree": tree, "branch": branch, "passed": True,
                                                       "build": "passed"})
                    self.assertEqual(local_check.build_reusable(self.ws.repository, tree, branch,
                                                                self.ws.records)["build"], "passed")
                    self.assertIn(tree, {entry["tree"] for entry in self.ws.records.passed()})

    def test_a_host_out_of_reach_does_not_take_back_its_last_failure(self):
        self.code_change()
        for documents_after in (False, True):
            with self.subTest(documents_after=documents_after):
                if documents_after:
                    self.ws.write("docs/a.md", "after\n")
                    self.ws.commit("docs")
                if not documents_after:
                    self.run_check({"result": "passed"}, {"result": "failed"})
                entry, _, _ = self.run_check({"result": "passed"}, {"result": "degraded"})
                self.assertEqual((entry["build"], entry["passed"]), ("failed", False))
        entry, _, _ = self.run_check({"result": "passed"}, {"result": "passed"})
        self.assertTrue(entry["passed"])

    def test_a_degraded_check_that_ends_beside_another_is_no_failure(self):
        self.code_change()
        beside = {"tree": self.ws.repository.tree(), "branch": self.ws.repository.branch(), "passed": True,
                  "build": "degraded", "linux": {"result": "degraded"}}

        def linux_segment(*_):
            self.ws.records.append("records", beside)
            return {"result": "degraded"}
        with mock.patch.object(local_check, "mac_segment", return_value={"result": "passed"}), \
             mock.patch.object(local_check, "linux_segment", side_effect=linux_segment):
            entry = local_check.check(self.ws.repository, None, self.ws.records)
        self.assertEqual((entry["build"], entry["passed"]), ("degraded", True))

    def test_a_failure_on_another_branch_takes_back_the_degraded_pass(self):
        self.code_change()
        tree, branch = self.ws.repository.tree(), self.ws.repository.branch()
        self.ws.records.append("records", {"tree": tree, "branch": branch, "passed": True, "build": "degraded"})
        self.ws.records.append("records", {"tree": tree, "branch": "other", "passed": False, "build": "failed",
                                           "linux": {"result": "failed"}})
        self.assertIsNone(local_check.build_reusable(self.ws.repository, tree, branch, self.ws.records))

    def test_a_check_without_the_mac_fails_on_its_documents(self):
        self.code_change()
        self.ws.write("docs/architecture/target/v2/new.md", "# no marker\n")
        self.ws.commit("docs")
        with mock.patch.dict(local_check.SETTINGS["documents"], {"blocking": True}):
            self.assertEqual(self.run_without_the_mac({"result": "passed"})[0], 1)

    def test_document_findings_are_reported_without_failing(self):
        self.ws.write("docs/architecture/target/v2/new.md", "# no marker\n")
        self.ws.commit("docs")
        with mock.patch.dict(local_check.SETTINGS["documents"], {"blocking": False}):
            entry, _, _ = self.run_check(None, None)
        self.assertTrue(entry["documents"])
        self.assertTrue(entry["passed"])

    def test_document_findings_fail_once_blocking(self):
        self.ws.write("docs/architecture/target/v2/new.md", "# no marker\n")
        self.ws.commit("docs")
        with mock.patch.dict(local_check.SETTINGS["documents"], {"blocking": True}):
            entry, _, _ = self.run_check(None, None)
        self.assertFalse(entry["passed"])

    def test_no_change_from_the_base_builds_nothing(self):
        entry, mac, _ = self.run_check(None, None)
        self.assertEqual(entry["build"], "exempt")
        mac.assert_not_called()

    def test_uncommitted_changes_reach_no_verdict(self):
        self.ws.write("src/a.cpp", "int c;\n")
        with self.assertRaises(local_check.CheckError):
            local_check.check(self.ws.repository, None, self.ws.records)


class DocumentTests(WorkspaceTest):
    def test_findings_are_reported(self):
        base = git(self.ws.repo, "rev-parse", "HEAD")
        self.ws.write("docs/architecture/target/v2/new.zh-Hant.md", "# no marker\n")
        self.ws.write("docs/dev_logs/marked.md", "<!-- batch: v8-x -->\n# ok\n")
        self.ws.write("docs/dev_logs/trailing.md", "<!-- batch: v8-x --> \t\n# ok\n")
        self.ws.write("docs/dev_logs/extra.md", "<!-- batch: v8-x --> more\n# not a marker the cold store reads\n")
        self.ws.write("docs/architecture/target/v2/rebuild-batch-plan.zh-Hant.md",
                      "## 後續小事（卡片交來、還沒排）\n\n| 事項 | 出處 | 什麼時候做 |\n|---|---|---|\n"
                      "| has one | x | #1 合併後 |\n| has none | x |  |\n")
        self.ws.commit("docs")
        findings = local_check.document_findings(self.ws.repository, base, "HEAD")
        self.assertTrue(any("new.zh-Hant.md" in finding for finding in findings))
        self.assertFalse(any("marked.md" in finding for finding in findings))
        self.assertFalse(any("trailing.md" in finding for finding in findings))
        self.assertTrue(any("extra.md" in finding for finding in findings))
        self.assertTrue(any("has none" in finding for finding in findings))
        self.assertFalse(any("has one" in finding for finding in findings))

    def status_findings(self, lines):
        limits = local_check.SETTINGS["documents"]
        handoff = limits["handoff"]
        self.ws.write(handoff, f"# HANDOFF\n\n{limits['handoff_status_heading']}\n\n"
                      + "".join(f"- item {n}\n" for n in range(lines))
                      + "\n## 決定\n\n- not counted\n")
        self.ws.commit("status")
        return [finding for finding in local_check.document_findings(self.ws.repository, "HEAD", "HEAD")
                if finding.startswith(handoff)]

    def test_the_status_at_its_limit_passes(self):
        self.assertEqual([], self.status_findings(local_check.SETTINGS["documents"]["handoff_status_lines"]))

    def test_the_status_one_line_over_its_limit_is_reported(self):
        self.assertEqual(1, len(self.status_findings(local_check.SETTINGS["documents"]["handoff_status_lines"] + 1)))


class ResidentTests(WorkspaceTest):
    """The resident rules: the rules file alone stays short, and with its imports it does not grow."""

    def findings(self, rules_lines, imported_lines, byte_limit=10_000):
        self.ws.write("AGENTS.md", "@agents/x.md\n" + "rule\n" * (rules_lines - 1))
        self.ws.write("agents/x.md", "imported\n" * imported_lines)
        self.ws.commit("rules")
        return self.checked(byte_limit)

    def checked(self, byte_limit):
        with mock.patch.dict(local_check.SETTINGS["documents"], {"resident_lines": 60, "resident_bytes": byte_limit}):
            return [finding for finding in local_check.document_findings(self.ws.repository, "HEAD", "HEAD")
                    if finding.startswith("AGENTS.md")]

    def test_the_line_limit_counts_the_rules_alone(self):
        self.assertEqual([], self.findings(53, 200))

    def test_rules_over_the_line_limit_are_reported(self):
        self.assertEqual(["AGENTS.md: 61 lines > 60"], self.findings(61, 0))

    def test_the_line_limit_itself_passes(self):
        self.assertEqual([], self.findings(60, 0))

    def test_nested_and_inline_imports_count_but_code_does_not(self):
        self.ws.write("AGENTS.md", "rules, see @agents/x.md\n`@agents/code.md`\n")
        self.ws.write("agents/x.md", "@deeper/y.md\n")
        self.ws.write("agents/deeper/y.md", "y" * 100 + "\n")
        self.ws.write("agents/code.md", "c" * 1000 + "\n")
        self.ws.commit("rules")
        size = sum(len(text) for text in ("rules, see @agents/x.md\n`@agents/code.md`\n", "@deeper/y.md\n",
                                         "y" * 100 + "\n"))
        self.assertEqual([f"AGENTS.md with its imports: {size} bytes > {size - 1}"], self.checked(size - 1))
        self.assertEqual([], self.checked(size))

    def test_a_tree_without_resident_rules_is_reported(self):
        (self.ws.repo / "AGENTS.md").unlink()
        self.ws.commit("no rules")
        self.assertEqual(["AGENTS.md: resident rules AGENTS.md not found"], self.checked(10_000))

    def test_an_import_that_does_not_exist_is_reported(self):
        self.ws.write("AGENTS.md", "@agents/missing.md\n")
        self.ws.commit("rules")
        self.assertEqual(["AGENTS.md: imported file agents/missing.md not found"], self.checked(10_000))

    def test_imports_over_the_byte_limit_are_reported(self):
        size = len("@agents/x.md\n") + len("rule\n") * 9 + len("imported\n") * 200
        self.assertEqual([f"AGENTS.md with its imports: {size} bytes > {size - 1}"], self.findings(10, 200, size - 1))
        self.assertEqual([], self.checked(size))


class FakeDocker:
    """docker --context answers from a table of handlers keyed by the first docker argument."""

    def __init__(self, **handlers):
        self.handlers = handlers
        self.calls = []

    def run(self, args, **options):
        docker = args[3:]
        self.calls.append(docker)
        handler = self.handlers.get(docker[0])
        out = handler(docker, options) if handler else ""
        if isinstance(out, Exception):
            raise out
        code, text = (out if isinstance(out, tuple) else (0, out))
        return subprocess.CompletedProcess(args, code, text if isinstance(text, bytes) else text.encode(), b"")


LINUX = dict(local_check.SETTINGS["linux"], container="check", lock="lock", label="checks", mutation_label="mutation",
             volume_prefix="checks-", cpus=4, host_cpus=16, queue_seconds=1200, poll_seconds=30)


def host(docker, **linux):
    clock = iter(range(0, 100000, 30))
    return Host(docker, sleep=lambda seconds: None, clock=lambda: next(clock), linux=dict(LINUX, **linux))


class HostTests(unittest.TestCase):
    def test_an_unanswered_connection_is_unreachable(self):
        docker = FakeDocker(version=lambda args, options: subprocess.TimeoutExpired(args, options["timeout"]))
        self.assertFalse(host(docker).reachable())
        self.assertEqual(docker.calls[0][0], "version")

    def test_the_check_waits_for_the_running_check(self):
        running = iter(["check", ""])
        docker = FakeDocker(ps=lambda args, options: next(running) if "name=^check$" in args else "",
                            inspect=lambda args, options: (1, ""))
        self.assertIsNone(host(docker).wait_turn("image"))

    def test_mutation_caps_with_four_more_above_sixteen_queue_then_degrade(self):
        docker = FakeDocker(ps=lambda args, options: "mut-a mut-b" if "label=mutation" in args else "",
                            inspect=lambda args, options: str(int(7e9)))
        self.assertEqual(host(docker, queue_seconds=60).wait_turn("image"), "queue")

    def test_mutation_caps_leaving_four_cpus_do_not_queue(self):
        docker = FakeDocker(ps=lambda args, options: "mut-a" if "label=mutation" in args else "",
                            inspect=lambda args, options: str(int(12e9)) if "lock" not in args else (1, ""))
        self.assertIsNone(host(docker).wait_turn("image"))

    def test_a_slot_taken_by_another_check_queues_then_degrades(self):
        docker = FakeDocker(inspect=lambda args, options: (1, ""), create=lambda args, options: (1, "name in use"))
        self.assertEqual(host(docker, queue_seconds=60).wait_turn("image"), "queue")

    def test_the_slot_is_a_container_of_a_fixed_name(self):
        docker = FakeDocker(inspect=lambda args, options: (1, ""))
        self.assertIsNone(host(docker).wait_turn("image"))
        self.assertIn(["create", "--name", "lock"], [call[:3] for call in docker.calls])

    def test_a_slot_left_by_a_killed_check_is_freed(self):
        docker = FakeDocker(inspect=lambda args, options: "2026-12-20T00:00:00.123456789Z")
        checker = host(docker)
        checker.wall = lambda: datetime.datetime(2026, 12, 21, tzinfo=datetime.timezone.utc).timestamp()
        self.assertIsNone(checker.wait_turn("image"))
        self.assertIn(["rm", "-f", "lock"], docker.calls)

    def test_a_recent_slot_is_not_freed(self):
        docker = FakeDocker(inspect=lambda args, options: "2026-12-20T00:00:00Z", create=lambda a, o: (1, ""))
        checker = host(docker, queue_seconds=60)
        checker.wall = lambda: datetime.datetime(2026, 12, 20, 0, 10, tzinfo=datetime.timezone.utc).timestamp()
        self.assertEqual(checker.wait_turn("image"), "queue")
        self.assertNotIn(["rm", "-f", "lock"], docker.calls)

    def test_an_uncapped_mutation_container_counts_as_the_whole_host(self):
        docker = FakeDocker(ps=lambda args, options: "mut-seed", inspect=lambda args, options: "0")
        self.assertEqual(host(docker).busy_cpus(), 16.0)

    def disk_host(self, frees):
        """Volumes labelled as checks, and one of the mutation runs that is not."""
        gib = 1 << 30
        volumes = {"checks-old": "checks", "checks-new": "checks", "mutation-seed": "mutation"}
        removed = []
        free = iter(frees)

        def volume(args, options):
            if args[1] == "ls":
                label = next((arg.split("=", 1)[1] for arg in args if arg.startswith("label=")), None)
                return "\n".join(name for name, owner in volumes.items() if label in (None, owner))
            if args[1] == "create":
                volumes[args[-1]] = "checks"
            if args[1] == "rm":
                volumes.pop(args[2])
                removed.append(args[2])
            return ""

        docker = FakeDocker(volume=volume, run=lambda args, options: f"Avail Size\n{next(free) * gib} {100 * gib}")
        return host(docker), removed

    def test_room_is_made_by_removing_the_least_recently_used_check_volume(self):
        checker, removed = self.disk_host([40, 60])
        reason = checker.make_room("checks-card", "card", "image", {"checks-old": "1", "checks-new": "2"})
        self.assertIsNone(reason)
        self.assertEqual(removed, ["checks-old"])

    def test_no_room_after_removing_every_check_volume_degrades_and_spares_other_volumes(self):
        checker, removed = self.disk_host([10, 10, 10])
        self.assertEqual(checker.make_room("checks-card", "card", "image", {}), "disk")
        self.assertNotIn("mutation-seed", removed)
        self.assertIn("checks-card", removed)

    def test_the_room_left_counts_the_shared_compiler_cache_at_its_cap(self):
        # 50 GiB free of 100: 50 - 16 (a tree) = 34 would keep 30 %, but 50 - 16 - 5 (the cache's cap) = 29 does not.
        checker, removed = self.disk_host([50, 60])
        self.assertIsNone(checker.make_room("checks-card", "card", "image", {"checks-old": "1", "checks-new": "2"}))
        self.assertEqual(removed, ["checks-old"])

    def test_every_linux_container_shares_the_one_compiler_cache_volume(self):
        cache = local_check.linux_compiler_cache(local_check.SETTINGS["linux"])
        options, arguments = cache.docker_options, cache.configure_arguments
        self.assertEqual(options[:2], ["-v", f"{cache.volume}:/ccache"])
        self.assertIn(f"CCACHE_MAXSIZE={cache.max_gib}Gi", options)
        self.assertFalse([o for o in options if o.startswith("CCACHE_BASEDIR")], options)
        self.assertIn("-DCMAKE_CXX_COMPILER_LAUNCHER=ccache", arguments)
        self.assertIn("-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON", arguments)
        self.assertIn("-DCMAKE_CXX_COMPILER_LAUNCHER=ccache", local_check.container_script("c", "build/x"))

    def test_an_existing_volume_needs_no_room(self):
        checker, removed = self.disk_host([])
        self.assertIsNone(checker.make_room("checks-old", "old", "image", {}))
        self.assertEqual(removed, [])


def logs_tar(result_line: str) -> bytes:
    stream = io.BytesIO()
    with tarfile.open(fileobj=stream, mode="w") as archive:
        data = result_line.encode()
        info = tarfile.TarInfo("logs/result.txt")
        info.size = len(data)
        archive.addfile(info, io.BytesIO(data))
    return stream.getvalue()


class LinuxSegmentTests(unittest.TestCase):
    def setUp(self):
        self.ws = Workspace()
        self.addCleanup(self.ws.close)
        self.ws.write("build/ci/linux-toolchain/Dockerfile", "FROM scratch\n")
        self.ws.write("CMakePresets.json", json.dumps({"configurePresets": [
            {"name": "base", "binaryDir": "${sourceDir}/build/target/_build/${presetName}"},
            {"name": "test", "inherits": "base"}]}))
        self.ws.write("src/a.cpp", "int b;\n")
        self.ws.commit("code")
        self.logs = self.ws.root / "logs"
        self.logs.mkdir()

    def segment(self, result_line="0 0 0 0 0 120", run=None):
        def docker_run(args, options):
            if "--name" in args:
                return run(args, options) if run else ""
            if "tar" in args:
                return logs_tar(result_line)
            return f"Avail Size\n{90 << 30} {100 << 30}"

        docker = FakeDocker(version=lambda args, options: "27", ps=lambda args, options: "",
                            inspect=lambda args, options: (1, ""), image=lambda args, options: "",
                            volume=lambda args, options: "", kill=lambda a, o: "", run=docker_run)
        self.docker = docker
        return local_check.linux_segment(self.ws.repository, host(docker), self.logs, self.ws.records), docker

    def test_an_unreachable_host_is_a_logged_degradation(self):
        docker = FakeDocker(version=lambda args, options: (1, ""))
        result = local_check.linux_segment(self.ws.repository, host(docker), self.logs, self.ws.records)
        self.assertEqual((result["result"], result["reason"]), ("degraded", "unreachable"))
        self.assertEqual(self.ws.records.read("degrades")[0]["reason"], "unreachable")

    def test_every_step_passing_passes(self):
        result, _ = self.segment()
        self.assertEqual((result["result"], result["step"], result["seconds"]), ("passed", None, 120))

    def test_the_first_failed_step_is_named(self):
        result, _ = self.segment("0 0 0 1 1 120")
        self.assertEqual((result["result"], result["step"]), ("failed", "warnings"))

    def test_sources_out_of_reach_degrade(self):
        result, _ = self.segment("1 1 1 1 1 5")
        self.assertEqual((result["result"], result["reason"]), ("degraded", "network"))

    def test_a_run_past_its_time_reaches_no_verdict_and_leaves_nothing_on_the_host(self):
        with self.assertRaises(local_check.CheckError):
            self.segment(run=lambda args, options: subprocess.TimeoutExpired(args, options["timeout"]))
        self.assertIn(["kill", "check"], self.docker.calls)
        self.assertIn(["rm", "-f", "lock"], self.docker.calls)

    def test_a_stopped_check_leaves_nothing_on_the_host(self):
        def stopped(args, options):
            raise SystemExit(143)  # SIGTERM, as main() turns it

        with self.assertRaises(SystemExit):
            self.segment(run=stopped)
        self.assertIn(["kill", "check"], self.docker.calls)
        self.assertIn(["rm", "-f", "lock"], self.docker.calls)

    def test_the_container_uses_the_platform_compilers_and_the_preset_build_dir(self):
        _, docker = self.segment()
        script = next(call for call in docker.calls if call[0] == "run" and "--name" in call)[-1]
        toolchain = local_check.TOOLCHAINS["linux-x64"]
        self.assertIn(f"-DCMAKE_CXX_COMPILER={toolchain['cxx']}", script)
        self.assertIn("ctest --test-dir build/target/_build/test", script)


class MacSegmentTests(WorkspaceTest):
    def run_mac(self, failing):
        commands, self.environments = [], []

        def run(args, **options):
            commands.append(args)
            self.environments.append(options.get("env"))
            step = "configure" if "--preset" in args else "build" if "--build" in args else "warnings"
            return subprocess.CompletedProcess(args, 1 if step == failing else 0, b"", b"")

        self.ws.repository.runner.run = run
        logs = self.ws.root / "logs"
        logs.mkdir(exist_ok=True)
        with mock.patch.object(local_check.shutil, "which", return_value="cmake"):
            return local_check.mac_segment(self.ws.repository, logs), commands

    def test_the_gate_is_the_checked_tree_s_own(self):
        result, commands = self.run_mac(None)
        self.assertEqual(result["result"], "passed")
        self.assertIn(str(self.ws.repo / "build/ci/common/warning_gate.py"), commands[-1])

    def test_an_installed_compiler_cache_serves_every_language_from_the_worktree(self):
        program = self.ws.root / "ccache"
        program.write_text("")
        cache = {"program": str(program), "languages": ["C", "CXX"], "environment": {"CCACHE_NOHASHDIR": "true"}}
        with mock.patch.dict(local_check.SETTINGS["mac"], {"compiler_cache": cache}):
            arguments, environment = local_check.compiler_cache(self.ws.repository)
        self.assertEqual(arguments, [f"-DCMAKE_C_COMPILER_LAUNCHER={program}", f"-DCMAKE_CXX_COMPILER_LAUNCHER={program}"])
        self.assertEqual((environment["CCACHE_BASEDIR"], environment["CCACHE_NOHASHDIR"]), (str(self.ws.repo), "true"))

    def test_the_sub_builds_take_the_segment_s_jobs_or_the_caller_s_when_fewer(self):
        # Without the variable a sub-build (the shader tools' DXC) takes every core, whatever the outer --parallel says.
        for program in ("cache", "absent"):
            (self.ws.root / "cache").write_text("")
            for asked, jobs in ((None, "6"), ("2", "2"), ("12", "6"), ("", "6"), ("0", "6")):
                caller = {} if asked is None else {"CMAKE_BUILD_PARALLEL_LEVEL": asked}
                with self.subTest(asked=asked, program=program), \
                     mock.patch.dict(local_check.SETTINGS["mac"], {"parallel": 6, "compiler_cache": {
                         "program": str(self.ws.root / program), "languages": [], "environment": {}}}), \
                     mock.patch.dict(local_check.os.environ, caller):
                    if asked is None:
                        local_check.os.environ.pop("CMAKE_BUILD_PARALLEL_LEVEL", None)
                    _, commands = self.run_mac(None)
                self.assertEqual(commands[1][-2:], ["--parallel", jobs])
                self.assertEqual([e["CMAKE_BUILD_PARALLEL_LEVEL"] for e in self.environments[:2]], [jobs, jobs])
                self.assertIn("PATH", self.environments[1])

    def test_a_missing_compiler_cache_builds_without_it(self):
        cache = {"program": str(self.ws.root / "absent"), "languages": ["C"], "environment": {}}
        with mock.patch.dict(local_check.SETTINGS["mac"], {"compiler_cache": cache}):
            self.assertEqual(local_check.compiler_cache(self.ws.repository), ([], None))

    def test_a_setup_the_mac_cannot_do_is_its_own_failure(self):
        with mock.patch.object(local_check.shutil, "which", return_value=None):
            result = local_check.mac_or_setup_failure(self.ws.repository, self.ws.root)
        self.assertEqual((result["result"], result["step"]), ("failed", "setup"))

    def test_a_failed_build_is_not_judged_by_the_warning_gate(self):
        result, commands = self.run_mac("build")
        self.assertEqual((result["result"], result["step"]), ("failed", "build"))
        self.assertEqual(len(commands), 2)


if __name__ == "__main__":
    unittest.main()
