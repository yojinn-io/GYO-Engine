#!/usr/bin/env python3
"""Read the cold store back (tools/cold_store.py moves documents into it).

``cold_lookup.py <batch or original path> [--page N] [--lines L]``
    Print the documents the index names, each from the commit it records, behind a line
    ``# <batch> <path> @ <commit>``. A path reads its latest row and names the commits of earlier ones; a batch reads
    every document of the batch. The output is cut into pages of L lines (default 200); each page ends with
    ``page N/M``.
``cold_lookup.py --check <path>...``
    Print every path that is neither tracked in the working tree nor in the cold store. A reference to a moved document
    stays valid: the cold store reads it by its original path.

Exit 0 when found (or every path is known), 1 otherwise or on an error, 2 for wrong arguments.
"""

import argparse
import math
from pathlib import Path
import posixpath
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from cold_store import Row, StoreError, checked_git, read_index  # noqa: E402

PAGE_LINES = 200


def normalized(path: str) -> str:
    return posixpath.normpath(path.replace("\\", "/"))


def known_paths(root: Path) -> set[str]:
    """Every tracked file and folder, and every path of the cold store. Untracked files do not count: whether a
    reference is broken must not depend on what one machine happens to hold."""
    files = [path for path in checked_git(root, "ls-files", "-z").split("\0") if path]
    paths = {".", *files, *(row.path for row in read_index(root))}
    for path in files:
        folder = posixpath.dirname(path)
        while folder and folder not in paths:
            paths.add(folder)
            folder = posixpath.dirname(folder)
    return paths


def known(root: Path, path: str, paths: set[str] | None = None) -> bool:
    """Whether a referenced repository path is tracked in the working tree or in the cold store; a path out of the
    repository never is."""
    return normalized(path) in (known_paths(root) if paths is None else paths)


def entries(rows: list[Row], key: str) -> list[tuple[Row, list[str]]]:
    """The rows a key names, each with the commits of earlier rows for the same path."""
    key = normalized(key)
    by_path = [row for row in rows if row.path == key]
    if by_path:
        return [(by_path[-1], [row.commit for row in by_path[:-1]])]
    latest: dict[str, int] = {}
    for position, row in enumerate(rows):
        if row.batch == key:
            latest[row.path] = position
    return [(rows[position], [row.commit for row in rows[:position] if row.path == rows[position].path])
            for position in latest.values()]


def document(root: Path, row: Row) -> list[str]:
    done = subprocess.run(["git", "show", f"{row.commit}:{row.path}"], cwd=root, capture_output=True)
    if done.returncode:
        raise StoreError(f"git show {row.commit}:{row.path}: {done.stderr.decode(errors='replace').strip()}")
    return done.stdout.decode("utf-8", errors="replace").splitlines()


def output(root: Path, found: list[tuple[Row, list[str]]]) -> list[str]:
    lines = []
    for row, earlier in found:
        heading = f"# {row.batch} {row.path} @ {row.commit[:12]}"
        if earlier:
            heading += " (earlier: " + ", ".join(commit[:12] for commit in earlier) + ")"
        lines.append(heading)
        lines.extend(document(root, row))
    return lines


def run_lookup(root: Path, arguments) -> int:
    found = entries(read_index(root), arguments.key)
    if not found:
        where = " (it is in the working tree)" if (root / normalized(arguments.key)).exists() else ""
        print(f"cold-lookup: {arguments.key} is not in the cold store{where}", file=sys.stderr)
        return 1
    lines = output(root, found)
    pages = max(1, math.ceil(len(lines) / arguments.lines))
    if not 1 <= arguments.page <= pages:
        print(f"cold-lookup: page {arguments.page} is past the last page, {pages}", file=sys.stderr)
        return 1
    start = (arguments.page - 1) * arguments.lines
    for line in lines[start:start + arguments.lines]:
        print(line)
    print(f"page {arguments.page}/{pages}")
    return 0


def run_check(root: Path, arguments) -> int:
    paths = known_paths(root)
    unknown = [path for path in arguments.check if not known(root, path, paths)]
    for path in unknown:
        print(path)
    return 1 if unknown else 0


def positive(text: str) -> int:
    value = int(text)
    if value < 1:
        raise argparse.ArgumentTypeError("must be 1 or more")
    return value


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=HERE.parent)
    parser.add_argument("key", nargs="?", help="a batch or an original path")
    parser.add_argument("--page", type=positive, default=1)
    parser.add_argument("--lines", type=positive, default=PAGE_LINES)
    parser.add_argument("--check", nargs="+", metavar="PATH")
    arguments = parser.parse_args(argv)
    if (arguments.key is None) == (arguments.check is None):
        parser.error("give either a batch or path, or --check")
    try:
        run = run_check if arguments.check else run_lookup
        return run(arguments.root.resolve(), arguments)
    except StoreError as error:
        print(f"cold-lookup: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
