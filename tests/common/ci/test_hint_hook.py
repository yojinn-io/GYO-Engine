"""Pin the time box: waiting is not work, the hint comes only past the overrun, nothing is timed unregistered."""

import io
import json
from pathlib import Path
import subprocess
import sys
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
for folder in ("build", "build/ci/local"):
    sys.path.insert(0, str(ROOT / folder))
from workspace import TemporaryDirectory
import hint_hook

GAP = hint_hook.SETTINGS["gap_seconds"]


def box(hours=1.0, worked=0.0, last=0.0):
    return {"label": "x", "hours": hours, "worktree": "w", "worked": worked, "last": last, "overrun": False}


class TimeBoxTests(unittest.TestCase):
    def test_gaps_longer_than_the_limit_are_waiting(self):
        state = box()
        for at in (60, 60 + GAP + 1, 60 + GAP + 31):
            state, _ = hint_hook.tool_done(state, float(at))
        self.assertEqual(state["worked"], 90)

    def test_no_hint_within_the_overrun(self):
        state = box()
        for at in range(60, int(1.5 * 3600) + 1, 60):
            state, hint = hint_hook.tool_done(state, float(at))
            self.assertIsNone(hint)

    def test_a_hint_past_the_overrun(self):
        state, hint = hint_hook.tool_done(box(worked=1.5 * 3600, last=0.0), 60.0)
        self.assertIn("stop and report", hint)

    def test_waiting_does_not_bring_the_hint(self):
        state, hint = hint_hook.tool_done(box(), 10 * 3600.0)
        self.assertIsNone(hint)


class HookTests(unittest.TestCase):
    def setUp(self):
        self.temporary = TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.repo = Path(self.temporary.name)
        subprocess.run(["git", "init", "-q", str(self.repo)], check=True)
        self.folder = self.repo / "build" / "evidence" / "local-check"

    def hook(self, command, event):
        with mock.patch("sys.stdin", new=io.StringIO(json.dumps(dict(event, cwd=str(self.repo))))), \
             mock.patch("sys.stdout", new=io.StringIO()) as stdout:
            self.assertEqual(hint_hook.main([command]), 0)
        return stdout.getvalue()

    def test_nothing_is_timed_without_a_registered_box(self):
        self.assertEqual(self.hook("tool-done", {}), "")
        self.assertFalse((self.folder / "timebox").exists())

    def test_a_registered_box_is_timed(self):
        with mock.patch.object(Path, "cwd", return_value=self.repo):
            self.assertEqual(hint_hook.main(["timebox", "start", "--label", "x", "--hours", "1"]), 0)
        self.hook("tool-done", {})
        state = json.loads(next((self.folder / "timebox").iterdir()).read_text())
        self.assertEqual(state["label"], "x")

    def test_a_new_box_replacing_an_open_one_is_logged(self):
        with mock.patch.object(Path, "cwd", return_value=self.repo):
            hint_hook.main(["timebox", "start", "--label", "x", "--hours", "1"])
            hint_hook.main(["timebox", "start", "--label", "y", "--hours", "1"])
        events = [json.loads(line)["event"] for line in (self.folder / "timebox.jsonl").read_text().splitlines()]
        self.assertEqual(events, ["replaced"])

    def test_the_status_after_a_compaction_is_the_handoff_status(self):
        handoff = self.repo / hint_hook.SETTINGS["handoff"]
        handoff.parent.mkdir(parents=True)
        handoff.write_text("# H\n\n## 現況\n\nstopped at step 2\n\n## 決定\n\nnot this\n", encoding="utf-8")
        output = json.loads(self.hook("session-start", {"source": "compact"}))["hookSpecificOutput"]["additionalContext"]
        self.assertIn("stopped at step 2", output)
        self.assertIn(hint_hook.SETTINGS["process"], output)
        self.assertNotIn("not this", output)

    def test_a_removed_worktree_adds_nothing_and_does_not_fail(self):
        with mock.patch("sys.stdin", new=io.StringIO(json.dumps({"cwd": str(self.repo / "gone")}))), \
             mock.patch("sys.stdout", new=io.StringIO()) as stdout:
            self.assertEqual(hint_hook.main(["tool-done"]), 0)
        self.assertEqual(stdout.getvalue(), "")

    def test_a_torn_box_file_is_not_timed(self):
        path = hint_hook.box_file(self.folder, self.repo)
        path.parent.mkdir(parents=True)
        path.write_text('{"label": "x", "hou', encoding="utf-8")
        self.assertEqual(self.hook("tool-done", {}), "")

    def test_other_session_starts_add_nothing(self):
        self.assertEqual(self.hook("session-start", {"source": "startup"}), "")


if __name__ == "__main__":
    unittest.main()
