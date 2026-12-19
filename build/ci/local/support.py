"""What the local check and the hint hook share: where their records live, timestamps, Markdown sections."""

from __future__ import annotations

import datetime
from pathlib import Path
import subprocess


def evidence_folder(cwd: Path) -> Path:
    """build/evidence/local-check of the main checkout, shared by every worktree of the repository at `cwd`."""
    common = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"], cwd=cwd,
                            capture_output=True, text=True, check=True).stdout.strip()
    return Path(common).parent / "build" / "evidence" / "local-check"


def now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def markdown_section(text: str, heading: str) -> list[str]:
    """The lines of the level-2 section titled `heading` (the heading line itself excluded)."""
    lines, inside = [], False
    for line in text.splitlines():
        if line.startswith("## "):
            inside = line.strip() == heading
            continue
        if inside:
            lines.append(line)
    return lines
