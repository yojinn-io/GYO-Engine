#!/usr/bin/env python3
"""Hints that never block: the status after a compaction, and the time box.

``session-start`` (SessionStart, source ``compact``) adds the HANDOFF status and where the process is written.
``timebox start|stop`` opens and closes a time box of the worktree; ``tool-done`` (PostToolUse) stamps each
finished tool call. The work time is the sum of the gaps between stamps no longer than ``gap_seconds``: a longer gap
is waiting (for the user, L1, the Linux host), not work. Past ``overrun`` times the estimate every tool call gets a
hint that the time box is over, and the first overrun is logged for the milestone count.
"""

from __future__ import annotations

import argparse
import datetime
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
SETTINGS = json.loads((HERE / "local_check.json").read_text(encoding="utf-8"))["hints"]


def toplevel(cwd: Path) -> Path | None:
    result = subprocess.run(["git", "rev-parse", "--show-toplevel"], cwd=cwd, capture_output=True, text=True, check=False)
    return Path(result.stdout.strip()) if result.returncode == 0 else None


def evidence(top: Path) -> Path:
    common = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"], cwd=top,
                            capture_output=True, text=True, check=True).stdout.strip()
    return Path(common).parent / "build" / "evidence" / "local-check"


def box_file(folder: Path, top: Path) -> Path:
    return folder / "timebox" / (hashlib.sha256(str(top).encode()).hexdigest()[:16] + ".json")


def work_seconds(stamps, gap) -> float:
    return sum(later - earlier for earlier, later in zip(stamps, stamps[1:]) if later - earlier <= gap)


def tool_done(box: dict, at: float) -> tuple[dict, str | None]:
    """The box with this stamp, and the hint to add (None when inside the box)."""
    box = dict(box, stamps=[*box["stamps"], at])
    worked = work_seconds(box["stamps"], SETTINGS["gap_seconds"])
    limit = box["hours"] * 3600 * SETTINGS["overrun"]
    if worked <= limit:
        return box, None
    hint = (f"The time box {box['label']!r} ({box['hours']} h) is past {SETTINGS['overrun']} times its estimate: "
            f"{worked / 3600:.1f} h of work. The rule of the time box is to stop and report.")
    return box, hint


def status_text(top: Path) -> str:
    handoff = top / SETTINGS["handoff"]
    lines, inside = [], False
    if handoff.exists():
        for line in handoff.read_text(encoding="utf-8").splitlines():
            if line.startswith("## "):
                inside = line.strip() == SETTINGS["status_heading"]
                continue
            if inside:
                lines.append(line)
    return (f"After the compaction: the status of {SETTINGS['handoff']} follows; the process is in "
            f"{SETTINGS['process']}.\n" + "\n".join(lines).strip())


def emit(event: str, context: str) -> None:
    print(json.dumps({"hookSpecificOutput": {"hookEventName": event, "additionalContext": context}}, ensure_ascii=False))


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("session-start")
    commands.add_parser("tool-done")
    box = commands.add_parser("timebox")
    box.add_argument("action", choices=("start", "stop"))
    box.add_argument("--label")
    box.add_argument("--hours", type=float)
    arguments = parser.parse_args(argv)

    if arguments.command == "timebox":
        top = toplevel(Path.cwd())
        if top is None:
            print("not in a git worktree", file=sys.stderr)
            return 1
        path = box_file(evidence(top), top)
        if arguments.action == "start":
            if not arguments.label or not arguments.hours:
                print("start needs --label and --hours", file=sys.stderr)
                return 1
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(json.dumps({"label": arguments.label, "hours": arguments.hours, "worktree": str(top),
                                        "stamps": [time.time()], "overrun": False}), encoding="utf-8")
        elif path.exists():
            data = json.loads(path.read_text(encoding="utf-8"))
            log(path.parent.parent, data, "stop")
            path.unlink()
        return 0

    event = json.load(sys.stdin)
    top = toplevel(Path(event.get("cwd") or "."))
    if top is None:
        return 0
    if arguments.command == "session-start":
        if event.get("source") == "compact":
            emit("SessionStart", status_text(top))
        return 0
    path = box_file(evidence(top), top)
    if not path.exists():
        return 0
    data, hint = tool_done(json.loads(path.read_text(encoding="utf-8")), time.time())
    if hint and not data["overrun"]:
        data["overrun"] = True
        log(path.parent.parent, data, "overrun")
    path.write_text(json.dumps(data), encoding="utf-8")
    if hint:
        emit("PostToolUse", hint)
    return 0


def log(folder: Path, box: dict, what: str) -> None:
    entry = {"time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"), "event": what,
             "label": box["label"], "hours": box["hours"], "worktree": box["worktree"],
             "work_hours": round(work_seconds(box["stamps"], SETTINGS["gap_seconds"]) / 3600, 2),
             "overrun": box["overrun"]}
    with open(folder / "timebox.jsonl", "a", encoding="utf-8") as stream:
        stream.write(json.dumps(entry, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    sys.exit(main())
