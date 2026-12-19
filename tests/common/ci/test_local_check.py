"""Pin the push gate and the local check's verdicts: what is blocked, what passes, when the host is given up."""

import io
import json
from pathlib import Path
import subprocess
import sys
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
for folder in ("build", "build/ci/common", "build/ci/local"):
    sys.path.insert(0, str(ROOT / folder))
from workspace import TemporaryDirectory
import local_check
from local_check import Host, Records, Repository, Shell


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
        self.commit("base")
        git(self.repo, "update-ref", "refs/remotes/origin/master", "HEAD")
        self.records = Records(self.root / "evidence")
        self.repository = Repository(Shell(self.repo))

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

    def decide(self, command):
        return local_check.decide(command, self.ws.repo, lambda repository: self.ws.records)


class PushDetectionTests(unittest.TestCase):
    def test_push_commands_are_found_with_their_directory(self):
        cases = {
            "git push": [None],
            "git push -u origin HEAD": [None],
            "git -C other push origin x": ["other"],
            "cd card && git push": ["card"],
            "git fetch -q && git merge -q origin/master && git push -q": [None],
            "git status": [],
            "echo git push": [],
            "git log --grep push": [],
            "gh pr create --title push": [],
        }
        for command, expected in cases.items():
            with self.subTest(command=command):
                self.assertEqual(local_check.pushes(command), expected)


class GateTests(WorkspaceTest):
    def test_a_push_without_a_record_is_blocked(self):
        allowed, reason = self.decide("git push")
        self.assertFalse(allowed)
        self.assertIn("local_check.py run", reason)

    def test_a_push_of_a_passed_tree_is_allowed(self):
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "passed": True, "build": "passed"})
        self.assertEqual(self.decide("git push"), (True, ""))

    def test_a_failed_record_does_not_open_the_gate(self):
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "passed": False, "build": "failed"})
        self.assertFalse(self.decide("git push")[0])

    def test_a_record_of_another_tree_does_not_open_the_gate(self):
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "passed": True, "build": "passed"})
        self.ws.write("docs/a.md", "b\n")
        self.ws.commit("docs")
        # The document segment runs on every tree: a documentation-only change still needs its own run.
        self.assertFalse(self.decide("git push")[0])

    def test_a_degraded_record_opens_the_gate(self):
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "passed": True, "build": "degraded"})
        self.assertTrue(self.decide("git push")[0])

    def test_other_commands_are_not_judged(self):
        self.assertEqual(self.decide("git status && ls"), (True, ""))

    def push_event(self):
        return io.StringIO(json.dumps({"tool_name": "Bash", "tool_input": {"command": "git push"},
                                       "cwd": str(self.ws.repo), "session_id": "s"}))

    def test_the_blocking_hook_blocks_with_exit_2_and_logs(self):
        with mock.patch.dict(local_check.SETTINGS["gate"], {"blocking": True}), \
             mock.patch("sys.stderr", new=io.StringIO()) as stderr:
            code = local_check.gate(self.push_event(), self.ws.repo, lambda repository: self.ws.records)
        self.assertEqual(code, 2)
        self.assertIn("local_check.py run", stderr.getvalue())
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


class ReuseTests(WorkspaceTest):
    def test_a_tree_differing_only_in_documentation_reuses_the_build(self):
        first = self.ws.repository.tree()
        self.ws.records.append("records", {"tree": first, "passed": True, "build": "passed"})
        self.ws.write("docs/a.md", "b\n")
        second = self.ws.commit("docs")
        self.assertEqual(local_check.build_reusable(self.ws.repository, second, self.ws.records)["tree"], first)

    def test_a_tree_differing_in_code_builds_again(self):
        self.ws.records.append("records", {"tree": self.ws.repository.tree(), "passed": True, "build": "passed"})
        self.ws.write("src/a.cpp", "int b;\n")
        tree = self.ws.commit("code")
        self.assertIsNone(local_check.build_reusable(self.ws.repository, tree, self.ws.records))


class CheckTests(WorkspaceTest):
    def run_check(self, mac, linux):
        with mock.patch.object(local_check, "mac_segment", return_value=mac) as mac_mock, \
             mock.patch.object(local_check, "linux_segment", return_value=linux) as linux_mock:
            entry = local_check.check(self.ws.repository, None, self.ws.records)
        return entry, mac_mock, linux_mock

    def code_change(self):
        self.ws.write("src/a.cpp", "int b;\n")
        self.ws.commit("code")

    def test_a_blocking_mac_failure_fails_without_asking_the_host(self):
        self.code_change()
        with mock.patch.dict(local_check.SETTINGS["mac"], {"blocking": True}):
            entry, _, linux = self.run_check({"result": "failed"}, None)
        self.assertFalse(entry["passed"])
        linux.assert_not_called()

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

    def test_document_findings_are_reported_without_failing(self):
        self.ws.write("docs/architecture/target/v2/new.md", "# no marker\n")
        self.ws.commit("docs")
        entry, _, _ = self.run_check(None, None)
        self.assertTrue(entry["documents"])
        self.assertTrue(entry["passed"])

    def test_uncommitted_changes_reach_no_verdict(self):
        self.ws.write("src/a.cpp", "int c;\n")
        with self.assertRaises(local_check.CheckError):
            local_check.check(self.ws.repository, None, self.ws.records)


class DocumentTests(WorkspaceTest):
    def test_findings_are_reported(self):
        base = git(self.ws.repo, "rev-parse", "HEAD")
        self.ws.write("docs/architecture/target/v2/new.zh-Hant.md", "# no marker\n")
        self.ws.write("docs/dev_logs/marked.md", "<!-- batch: v8-x -->\n# ok\n")
        self.ws.write("docs/architecture/target/v2/rebuild-batch-plan.zh-Hant.md",
                      "## 後續小事（卡片交來、還沒排）\n\n| 事項 | 出處 | 什麼時候做 |\n|---|---|---|\n"
                      "| has one | x | #1 合併後 |\n| has none | x |  |\n")
        self.ws.commit("docs")
        findings = local_check.document_findings(self.ws.repository, base, "HEAD")
        self.assertTrue(any("new.zh-Hant.md" in finding for finding in findings))
        self.assertFalse(any("marked.md" in finding for finding in findings))
        self.assertTrue(any("has none" in finding for finding in findings))
        self.assertFalse(any("has one" in finding for finding in findings))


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
        return subprocess.CompletedProcess(args, code, text.encode(), b"")


def host(docker, **linux):
    clock = iter(range(0, 100000, 30))
    settings = dict(local_check.SETTINGS["linux"], **linux)
    return Host(docker, sleep=lambda seconds: None, clock=lambda: next(clock), linux=settings)


class HostTests(unittest.TestCase):
    def test_an_unanswered_connection_is_unreachable(self):
        docker = FakeDocker(version=lambda args, options: subprocess.TimeoutExpired(args, options["timeout"]))
        self.assertFalse(host(docker).reachable())
        self.assertEqual(docker.calls[0][0], "version")

    def test_the_check_waits_for_the_running_check(self):
        running = iter(["gyo-localcheck-run", ""])
        docker = FakeDocker(ps=lambda args, options: next(running) if "name=^gyo-localcheck-run$" in args else "")
        self.assertIsNone(host(docker).wait_turn())

    def test_mutation_caps_with_four_more_above_sixteen_queue_then_degrade(self):
        docker = FakeDocker(ps=lambda args, options: "gyo-mut-a gyo-mut-b" if "label=gyo.mutation.name" in args else "",
                            inspect=lambda args, options: str(int(7e9)))
        self.assertEqual(host(docker, queue_seconds=60).wait_turn(), "queue")

    def test_mutation_caps_leaving_four_cpus_do_not_queue(self):
        docker = FakeDocker(ps=lambda args, options: "gyo-mut-a" if "label=gyo.mutation.name" in args else "",
                            inspect=lambda args, options: str(int(12e9)))
        self.assertIsNone(host(docker).wait_turn())

    def test_an_uncapped_mutation_container_counts_as_the_whole_host(self):
        docker = FakeDocker(ps=lambda args, options: "gyo-mut-seed", inspect=lambda args, options: "0")
        self.assertEqual(host(docker).busy_cpus(), 16.0)

    def disk_host(self, frees):
        gib = 1 << 30
        volumes = ["gyo-localcheck-old", "gyo-localcheck-new", "gyo-localcheck-ccache"]
        removed = []
        free = iter(frees)

        def volume(args, options):
            if args[1] == "ls":
                return "\n".join(volumes)
            if args[1] == "rm":
                volumes.remove(args[2])
                removed.append(args[2])
            return ""

        docker = FakeDocker(volume=volume, run=lambda args, options: f"Avail Size\n{next(free) * gib} {100 * gib}")
        return host(docker), removed

    def test_room_is_made_by_removing_the_least_recently_used_check_volume_only(self):
        checker, removed = self.disk_host([40, 60])
        reason = checker.make_room("gyo-localcheck-card", "image", {"gyo-localcheck-old": "1", "gyo-localcheck-new": "2"})
        self.assertIsNone(reason)
        self.assertEqual(removed, ["gyo-localcheck-old"])

    def test_no_room_after_removing_every_check_volume_degrades(self):
        checker, removed = self.disk_host([10, 10, 10])
        self.assertEqual(checker.make_room("gyo-localcheck-card", "image", {}), "disk")
        self.assertNotIn("gyo-localcheck-ccache", removed)

    def test_an_existing_volume_needs_no_room(self):
        checker, removed = self.disk_host([])
        self.assertIsNone(checker.make_room("gyo-localcheck-old", "image", {}))
        self.assertEqual(removed, [])


class LinuxSegmentTests(unittest.TestCase):
    def test_an_unreachable_host_is_a_logged_degradation(self):
        ws = Workspace()
        self.addCleanup(ws.close)
        docker = FakeDocker(version=lambda args, options: (1, ""))
        result = local_check.linux_segment(ws.repository, host(docker), ws.root, ws.records)
        self.assertEqual((result["result"], result["reason"]), ("degraded", "unreachable"))
        self.assertEqual(ws.records.read("degrades")[0]["reason"], "unreachable")


if __name__ == "__main__":
    unittest.main()
