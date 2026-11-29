#!/usr/bin/env python3
"""Count the compiler warnings of build logs and compare them with a baseline.

A warning is a compiler diagnostic with a file and a line (GCC and Clang
``path:line[:col]: warning: ... [-Wflag]``, MSVC ``path(line[,col]): warning Cnnnn:``).
One (file, line, kind) counts once however many translation units print it.
The baseline holds, per platform, the number of distinct lines per (file, kind):
a line moving inside a file changes nothing, a (file, kind) above its count is new.

``check`` fails (exit 1) when a log has a (file, kind) above the baseline, and
prints GitHub annotations: ``::error`` for the new, ``::warning`` for the known,
``::notice`` when the baseline is above what was built. ``update`` writes the
counts of the given logs as a platform's baseline.
"""

from __future__ import annotations

import argparse
import collections
import json
import os
from pathlib import Path
import posixpath
import re
import sys

GCC = re.compile(r"(?P<path>[^\s:]+?\.(?:c|cc|cpp|h|hpp|inl)):(?P<line>\d+):(?:\d+:)? warning: "
                 r"(?P<message>.*?)(?: ?\[(?P<flag>-W[^\]]+)\])?\s*$")
MSVC = re.compile(r"(?P<path>[A-Za-z]:\\[^\(]+?|[^\s\(]+?)\((?P<line>\d+)(?:,\d+)?\)\s*: warning "
                  r"(?P<flag>C\d+): ?(?P<message>.*?)\s*$")
TIMESTAMP = re.compile(r"^\d{4}-\d{2}-\d{2}T[\d:.]+Z ")
COLOUR = re.compile(r"\x1b\[[0-9;]*m")
DEPENDENCY = re.compile(r"(?:^|/)_deps/(?P<rest>.+)$")
SYSTEM_INCLUDE = re.compile(r"/include/(?P<rest>.+)$")
DRIVE = re.compile(r"^[A-Za-z]:/")
UNKNOWN_KIND = "?"

# GitHub shows at most this many annotations of one level per step.
ANNOTATIONS_PER_LEVEL = 10


class Diagnostic(collections.namedtuple("Diagnostic", "file line kind message")):
    """One compiler warning, its file already normalized."""


def normalize(path: str, root: str) -> str:
    """Repository-relative path; `_deps/...` for fetched sources; `<std>/...` for system headers."""
    path = posixpath.normpath(path.replace("\\", "/"))
    if dependency := DEPENDENCY.search(path):
        return "_deps/" + dependency.group("rest")
    root = posixpath.normpath(root.replace("\\", "/")).rstrip("/") + "/"
    if path.lower().startswith(root.lower()):
        return path[len(root):]
    # A system header is named from its include directory on, so the runner's install path drops out.
    if is_absolute(path) and (system := SYSTEM_INCLUDE.search(path)):
        return "<std>/" + system.group("rest")
    return path


def is_absolute(path: str) -> bool:
    return path.startswith("/") or DRIVE.match(path) is not None


def parse(lines, root: str):
    """Every warning of a log, one per (file, line, kind), in first-seen order."""
    seen = {}
    for raw in lines:
        line = COLOUR.sub("", TIMESTAMP.sub("", raw.rstrip("\r\n")))
        match = GCC.search(line) or MSVC.search(line)
        if match is None:
            continue
        warning = Diagnostic(normalize(match["path"], root), int(match["line"]), match["flag"] or UNKNOWN_KIND,
                           match["message"])
        seen.setdefault((warning.file, warning.line, warning.kind), warning)
    return list(seen.values())


def counts(warnings) -> dict[tuple[str, str], int]:
    lines = collections.defaultdict(set)
    for warning in warnings:
        lines[(warning.file, warning.kind)].add(warning.line)
    return {key: len(value) for key, value in lines.items()}


def read_logs(paths, root: str):
    warnings = {}
    for path in paths:
        with open(path, encoding="utf-8", errors="replace") as log:
            for warning in parse(log, root):
                warnings.setdefault((warning.file, warning.line, warning.kind), warning)
    return list(warnings.values())


def load_baseline(path: Path) -> dict:
    with open(path, encoding="utf-8") as file:
        return json.load(file)


def platform_counts(baseline: dict, platform: str) -> dict[tuple[str, str], int]:
    if platform not in baseline["platforms"]:
        raise SystemExit(f"warning_gate: the baseline has no platform {platform!r}")
    return {(entry["file"], entry["kind"]): entry["count"] for entry in baseline["platforms"][platform]}


class Comparison(collections.namedtuple("Comparison", "new known lower")):
    """new: warnings of a (file, kind) above the baseline; known: within it;
    lower: (file, kind, built, allowed) the baseline allows more of."""


def compare(warnings, allowed: dict[tuple[str, str], int]) -> Comparison:
    built = counts(warnings)
    over = {key for key, count in built.items() if count > allowed.get(key, 0)}
    new = [warning for warning in warnings if (warning.file, warning.kind) in over]
    known = [warning for warning in warnings if (warning.file, warning.kind) not in over]
    lower = sorted((file, kind, built.get((file, kind), 0), count)
                   for (file, kind), count in allowed.items() if built.get((file, kind), 0) < count)
    return Comparison(new, known, lower)


def escape_data(text: str) -> str:
    return text.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


def escape_property(text: str) -> str:
    return escape_data(text).replace(":", "%3A").replace(",", "%2C")


def annotation(level: str, warning: Diagnostic, title: str) -> str:
    properties = [f"title={escape_property(title)}"]
    # Only a repository file can be linked; a system or fetched header is named in the text.
    if not warning.file.startswith(("<std>/", "_deps/")) and not is_absolute(warning.file):
        properties[:0] = [f"file={escape_property(warning.file)}", f"line={warning.line}"]
        text = f"[{warning.kind}] {warning.message}"
    else:
        text = f"{warning.file}:{warning.line} [{warning.kind}] {warning.message}"
    return f"::{level} {','.join(properties)}::{escape_data(text)}"


def annotations(comparison: Comparison, platform: str) -> list[str]:
    result = [annotation("error", warning, f"New compiler warning ({platform})")
              for warning in comparison.new[:ANNOTATIONS_PER_LEVEL]]
    result += [annotation("warning", warning, f"Compiler warning in the baseline ({platform})")
               for warning in comparison.known[:ANNOTATIONS_PER_LEVEL]]
    if comparison.lower:
        listed = "; ".join(f"{file} [{kind}] {built} < {allowed}" for file, kind, built, allowed in comparison.lower)
        result.append(f"::notice title={escape_property(f'Warning baseline can be lowered ({platform})')}::"
                      f"{escape_data(listed)}")
    return result


def summary(comparison: Comparison, allowed: dict[tuple[str, str], int], platform: str) -> str:
    built = counts(comparison.new + comparison.known)
    keys = sorted(set(built) | set(allowed))
    out = [f"### Compiler warnings ({platform})", "",
           f"New: **{len(comparison.new)}**, in the baseline: {len(comparison.known)}.", ""]
    if keys:
        out += ["| file | kind | built | baseline |", "|---|---|---:|---:|"]
        out += [f"| `{file}` | `{kind}` | {built.get((file, kind), 0)} | {allowed.get((file, kind), 0)} |"
                for file, kind in keys]
        out.append("")
    for title, warnings in (("New", comparison.new), ("In the baseline", comparison.known)):
        if warnings:
            out += [f"{title}:", ""]
            out += [f"- `{w.file}:{w.line}` `{w.kind}` {w.message}" for w in warnings]
            out.append("")
    return "\n".join(out) + "\n"


def check(arguments) -> int:
    allowed = platform_counts(load_baseline(arguments.baseline), arguments.platform)
    comparison = compare(read_logs(arguments.log, arguments.root), allowed)
    for line in annotations(comparison, arguments.platform):
        print(line)
    text = summary(comparison, allowed, arguments.platform)
    print(text)
    if arguments.summary:
        with open(arguments.summary, "a", encoding="utf-8") as file:
            file.write(text)
    return 1 if comparison.new else 0


def update(arguments) -> int:
    baseline = load_baseline(arguments.baseline)
    previous = {(entry["file"], entry["kind"]): entry.get("reason", "")
                for entry in baseline["platforms"].get(arguments.platform, [])}
    built = counts(read_logs(arguments.log, arguments.root))
    baseline["platforms"][arguments.platform] = [
        {"file": file, "kind": kind, "count": count, "reason": previous.get((file, kind), "")}
        for (file, kind), count in sorted(built.items())]
    with open(arguments.baseline, "w", encoding="utf-8") as file:
        json.dump(baseline, file, ensure_ascii=False, indent=2)
        file.write("\n")
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    for name, function in (("check", check), ("update", update)):
        command = commands.add_parser(name)
        command.set_defaults(function=function)
        command.add_argument("--baseline", type=Path, required=True)
        command.add_argument("--platform", required=True)
        command.add_argument("--root", default=os.environ.get("GITHUB_WORKSPACE", os.getcwd()),
                             help="the checkout the logs' paths are under")
        command.add_argument("--log", action="append", required=True, help="a build log; may repeat")
        if name == "check":
            command.add_argument("--summary", default=os.environ.get("GITHUB_STEP_SUMMARY"),
                                 help="a Markdown file the summary is appended to")
    arguments = parser.parse_args(argv)
    return arguments.function(arguments)


if __name__ == "__main__":
    sys.exit(main())
