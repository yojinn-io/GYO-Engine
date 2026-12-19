"""Pin the time box: waiting is not work, and the hint comes only past the overrun."""

from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build/ci/local"))
import hint_hook


class TimeBoxTests(unittest.TestCase):
    def test_gaps_longer_than_the_limit_are_waiting(self):
        gap = hint_hook.SETTINGS["gap_seconds"]
        self.assertEqual(hint_hook.work_seconds([0, 60, 60 + gap + 1, 60 + gap + 31], gap), 90)

    def test_no_hint_within_the_overrun(self):
        box = {"label": "x", "hours": 1.0, "stamps": [0.0]}
        stamps = range(60, int(1.5 * 3600) + 1, 60)
        for at in stamps:
            box, hint = hint_hook.tool_done(box, float(at))
            self.assertIsNone(hint)

    def test_a_hint_past_the_overrun(self):
        box = {"label": "x", "hours": 1.0, "stamps": [float(at) for at in range(0, int(1.5 * 3600) + 1, 60)]}
        box, hint = hint_hook.tool_done(box, box["stamps"][-1] + 60)
        self.assertIn("stop and report", hint)

    def test_waiting_does_not_bring_the_hint(self):
        box = {"label": "x", "hours": 1.0, "stamps": [0.0]}
        box, hint = hint_hook.tool_done(box, 10 * 3600.0)
        self.assertIsNone(hint)

    def test_the_status_after_a_compaction_is_the_handoff_status(self):
        text = hint_hook.status_text(ROOT)
        self.assertIn(hint_hook.SETTINGS["process"], text)
        self.assertGreater(len(text.splitlines()), 1)


if __name__ == "__main__":
    unittest.main()
