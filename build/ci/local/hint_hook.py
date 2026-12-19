#!/usr/bin/env python3
"""Hints that never block: the status after a compaction, and the time box.

``session-start`` (SessionStart, source ``compact``) adds the HANDOFF status and where the process is written.
``timebox start|stop`` opens and closes a time box of the worktree; ``tool-done`` (PostToolUse) adds each gap since
the last finished tool call to the work time when it is no longer than ``gap_seconds``: a longer gap is waiting (for
the user, L1, the Linux host), not work. Past ``overrun`` times the estimate every tool call gets a hint that the time
box is over, and the first overrun is logged for the milestone count.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from support import evidence_folder, markdown_section, now  # noqa: E402

SETTINGS = json.loads((HERE / "hint_hook.json").read_text(encoding="utf-8"))


def toplevel(cwd: Path) -> Path | None:
    try:
        result = subprocess.run(["git", "rev-parse", "--show-toplevel"], cwd=cwd, capture_output=True, text=True,
                                check=False)
    except OSError:
        return None  # the worktree was removed under the session, or git is missing: nothing to time
    return Path(result.stdout.strip()) if result.returncode == 0 else None


def read_box(path: Path) -> dict | None:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return None


def write_box(path: Path, box: dict) -> None:
    """Whole or not at all: parallel tool calls read the file while another writes it."""
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f"{path.name}.{os.getpid()}")
    temporary.write_text(json.dumps(box), encoding="utf-8")
    os.replace(temporary, path)


def box_file(folder: Path, top: Path) -> Path:
    return folder / "timebox" / (hashlib.sha256(str(top).encode()).hexdigest()[:16] + ".json")


def tool_done(box: dict, at: float) -> tuple[dict, str | None]:
    """The box after a tool call finished at `at`, and the hint to add (None while inside the box)."""
    gap = at - box["last"]
    box = dict(box, last=at, worked=box["worked"] + (gap if 0 <= gap <= SETTINGS["gap_seconds"] else 0))
    if box["worked"] <= box["hours"] * 3600 * SETTINGS["overrun"]:
        return box, None
    return box, (f"The time box {box['label']!r} ({box['hours']} h) is past {SETTINGS['overrun']} times its "
                 f"estimate: {box['worked'] / 3600:.1f} h of work. The rule of the time box is to stop and report.")


def status_text(top: Path) -> str:
    handoff = top / SETTINGS["handoff"]
    lines = markdown_section(handoff.read_text(encoding="utf-8"), SETTINGS["status_heading"]) if handoff.exists() else []
    return (f"After the compaction: the status of {SETTINGS['handoff']} follows; the process is in "
            f"{SETTINGS['process']}.\n" + "\n".join(lines).strip())


def log(folder: Path, box: dict, what: str) -> None:
    entry = {"time": now(), "event": what, "label": box["label"], "hours": box["hours"], "worktree": box["worktree"],
             "work_hours": round(box["worked"] / 3600, 2), "overrun": box["overrun"]}
    folder.mkdir(parents=True, exist_ok=True)
    with open(folder / "timebox.jsonl", "a", encoding="utf-8") as stream:
        stream.write(json.dumps(entry, ensure_ascii=False) + "\n")


def emit(event: str, context: str) -> None:
    print(json.dumps({"hookSpecificOutput": {"hookEventName": event, "additionalContext": context}}, ensure_ascii=False))


def timebox(action: str, label: str | None, hours: float | None, cwd: Path) -> int:
    top = toplevel(cwd)
    if top is None:
        print("not in a git worktree", file=sys.stderr)
        return 1
    folder = evidence_folder(top)
    path = box_file(folder, top)
    old = read_box(path)
    if old is not None:
        log(folder, old, "stop" if action == "stop" else "replaced")
    if path.exists():
        path.unlink()
    if action == "start":
        if not label or not hours:
            print("start needs --label and --hours", file=sys.stderr)
            return 1
        write_box(path, {"label": label, "hours": hours, "worktree": str(top), "worked": 0.0, "last": time.time(),
                         "overrun": False})
    return 0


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
        return timebox(arguments.action, arguments.label, arguments.hours, Path.cwd())
    try:
        event = json.load(sys.stdin)
    except json.JSONDecodeError:
        return 0
    top = toplevel(Path(event.get("cwd") or "."))
    if top is None:
        return 0
    if arguments.command == "session-start":
        if event.get("source") == "compact":
            emit("SessionStart", status_text(top))
        return 0
    folder = evidence_folder(top)
    path = box_file(folder, top)
    box = read_box(path)
    if box is None:
        return 0
    data, hint = tool_done(box, time.time())
    if hint and not data["overrun"]:
        data["overrun"] = True
        log(folder, data, "overrun")
    write_box(path, data)
    if hint:
        emit("PostToolUse", hint)
    return 0


if __name__ == "__main__":
    sys.exit(main())
