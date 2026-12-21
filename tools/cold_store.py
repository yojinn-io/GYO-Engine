#!/usr/bin/env python3
"""The cold store: a finished batch's documents leave the working tree and stay readable from git history.

``move <batch>...``  remove from the working tree every tracked Markdown file whose first line is
                     ``<!-- batch: <batch> -->`` and append one row per file to the index (batch, original path, the
                     commit that holds its last version). The removal and the index are staged, not committed: the
                     caller commits them together with its own record of the batches. Several batches move at once
                     because a second move must wait for the first to be committed, and that commit is not on
                     origin/master yet.

The commit recorded is HEAD, which must already be on origin/master: master's history is never rewritten, so a commit
on it can always be read back, while one on an unmerged branch may be collected away.
Nothing is changed when any check fails. Exit 0 on success, 1 on an error, 2 for wrong arguments.
Read the cold store back with tools/cold_lookup.py.
"""

import argparse
from pathlib import Path
import subprocess
import sys
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
INDEX = "docs/cold-index.tsv"
COLUMNS = ("batch", "path", "commit")
MASTER = "origin/master"


class StoreError(Exception):
    pass


class Row(NamedTuple):
    batch: str
    path: str
    commit: str


def git(root: Path, *arguments: str) -> subprocess.CompletedProcess:
    # Git writes paths in UTF-8 whatever the locale says.
    return subprocess.run(["git", *arguments], cwd=root, capture_output=True, encoding="utf-8")


def checked_git(root: Path, *arguments: str) -> str:
    done = git(root, *arguments)
    if done.returncode:
        raise StoreError(f"git {' '.join(arguments)}: {done.stderr.strip()}")
    return done.stdout


def read_index(root: Path) -> list[Row]:
    """The index rows in the order they were appended; no index is an empty cold store."""
    path = root / INDEX
    if not path.exists():
        return []
    # Lines end at "\n" only, the one line break the writer refuses in a cell (str.splitlines would also cut at
    # characters a path may hold, and one such row would make the whole index unreadable).
    lines = [line.removesuffix("\r") for line in path.read_text(encoding="utf-8").split("\n")]
    if lines and not lines[-1]:
        lines.pop()
    if not lines or tuple(lines[0].split("\t")) != COLUMNS:
        raise StoreError(f"{INDEX}: the first line is not the header {' '.join(COLUMNS)}")
    rows = []
    for number, line in enumerate(lines[1:], start=2):
        cells = line.split("\t")
        if len(cells) != len(COLUMNS):
            raise StoreError(f"{INDEX}:{number}: {len(cells)} columns, not {len(COLUMNS)}")
        rows.append(Row(*cells))
    return rows


def marker(batch: str) -> str:
    return f"<!-- batch: {batch} -->"


def marked(root: Path, batches: list[str]) -> dict[str, list[str]]:
    """For each batch, the tracked Markdown files whose first line is its marker, and nothing else: the marker alone
    decides."""
    wanted = {marker(batch): batch for batch in batches}
    found: dict[str, list[str]] = {batch: [] for batch in batches}
    # Markers are read from HEAD, the commit the index records, so the files chosen are the files recorded.
    done = git(root, "grep", "-z", "-n", "--full-name", "-I", "-e", "^<!-- batch: ", "HEAD", "--", "*.md")
    if done.returncode not in (0, 1):  # 1: no match at all
        raise StoreError(f"git grep: {done.stderr.strip()}")
    for record in done.stdout.split("\n"):
        if not record:
            continue
        name, number, text = record.split("\0", 2)
        # Trailing blanks are allowed, as the local check allows them (local_check.json, marker_pattern).
        batch = wanted.get(text.rstrip(" \t\r"))
        if number == "1" and batch is not None:
            found[batch].append(name.removeprefix("HEAD:"))
    return {batch: sorted(paths) for batch, paths in found.items()}


def refusal(root: Path, found: dict[str, list[str]]) -> str | None:
    """Why nothing may be moved, or None."""
    empty = [batch for batch, paths in found.items() if not paths]
    if empty:
        return "no tracked Markdown file starts with " + ", ".join(marker(batch) for batch in empty)
    unsafe = [cell for batch, paths in found.items() for cell in (batch, *paths) if "\t" in cell or "\n" in cell]
    if unsafe:
        return f"names the index cannot hold (a tab or a line break): {unsafe}"
    # The index is only ever appended to. (A marked file must equal the recorded commit too; git rm without -f
    # already refuses one with uncommitted changes, and refuses them all before it removes any.)
    changed = checked_git(root, "status", "--porcelain", "--", INDEX)
    if changed:
        return f"uncommitted changes to the index:\n{changed.rstrip()}"
    on_master = git(root, "merge-base", "--is-ancestor", "HEAD", MASTER)
    if on_master.returncode == 1:
        return f"HEAD is not on {MASTER}: a commit off master may be collected away and the cold store could not read it back"
    if on_master.returncode:
        return f"cannot tell whether HEAD is on {MASTER}: {on_master.stderr.strip()}"
    return None


def append(root: Path, rows: list[Row]) -> None:
    path = root / INDEX
    fresh = not path.exists()
    path.parent.mkdir(parents=True, exist_ok=True)
    unended = not fresh and not path.read_bytes().endswith(b"\n")
    with path.open("a", encoding="utf-8", newline="\n") as index:
        if fresh:
            index.write("\t".join(COLUMNS) + "\n")
        if unended:  # A last row without its line break would swallow the first row appended.
            index.write("\n")
        for row in rows:
            index.write("\t".join(row) + "\n")


def move(root: Path, batches: list[str]) -> list[Row]:
    found = marked(root, batches)
    reason = refusal(root, found)
    if reason:
        raise StoreError(reason)
    head = checked_git(root, "rev-parse", "--verify", "HEAD").strip()
    rows = [Row(batch, path, head) for batch, paths in found.items() for path in paths]
    # Literal: a path such as a[1].md must not match a1.md, which carries no marker.
    checked_git(root, "--literal-pathspecs", "rm", "-q", "--", *(row.path for row in rows))
    append(root, rows)
    checked_git(root, "add", "--", INDEX)
    return rows


def run_move(root: Path, arguments) -> int:
    rows = move(root, arguments.batches)
    for row in rows:
        print(f"moved {row.batch} {row.path}")
    print(f"{len(rows)} file(s) indexed at {rows[0].commit} in {INDEX}; staged, not committed")
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=HERE.parent)
    commands = parser.add_subparsers(dest="command", required=True)
    moving = commands.add_parser("move")
    moving.add_argument("batches", nargs="+", metavar="batch")
    moving.set_defaults(run=run_move)
    arguments = parser.parse_args(argv)
    try:
        return arguments.run(arguments.root.resolve(), arguments)
    except StoreError as error:
        print(f"cold-store: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
