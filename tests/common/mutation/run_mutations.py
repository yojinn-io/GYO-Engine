"""Mutation runner for the time-threads-trace plan (Engine-owned; no product dependency).

Each mutant in mutations.json replaces one exact text in one source file, rebuilds
its target, runs its test executable (optionally filtered to doctest test cases)
and counts as killed only when the run fails AND its output matches the mutant's
expected message. A mutant with "expect_build_failure": true is killed instead
when its build fails with the expected message (a configure-time guard). A
mutant with "command" (a list; "{python}" stands for this interpreter, "{cmake}"
for the --cmake executable, "{exe:NAME}" for the built executable NAME and "{build}", anywhere in a part,
for the --build-dir) runs that command from the
repository root instead of the target's executable, for checks that are
scripts (a source guard, or a script that drives a built probe); with a
"target" as well, that target is built first. A mutant with "platforms" (prefixes
of sys.platform, such as "win32", "darwin", "linux") runs only there: it
mutates code that is compiled on those platforms only, and elsewhere it is
reported as skipped and left out of the count. A catalog with a top-level "build" (a name of
builds.json; "test" when left out) runs only in a build directory whose CMakeCache.txt has that build's cache
variables, with that build's environment. Each comma-separated filter of
"cases" must select a test case (doctest --count); a mutant with one that does
not is reported no_case and not run. A mutant whose find is not in its file
exactly once is reported stale (see find_replace for line breaks). The
unmutated tree must pass every used check first; every
file is restored afterwards. Python only, with subprocess timeouts, so it runs
the same on Windows, Linux and macOS.

Usage (from the repository root):
  python3 tests/common/mutation/run_mutations.py \
      --build-dir build/target/_build/test [--cmake PATH] [--only ID ...] [--catalog FILE]
--catalog runs another Engine plan's catalog in the same format (default: the
mutations.json next to this script).
Exit status: 0 when every selected mutant is killed, 1 otherwise, 2 on a baseline error.
"""
import argparse
import functools
import json
import os
import re
import subprocess
import sys
from pathlib import Path

import find_replace

REPOSITORY = Path(__file__).resolve().parents[3]
CATALOG = Path(__file__).resolve().with_name("mutations.json")
BUILDS = Path(__file__).resolve().with_name("builds.json")
DEFAULT_BUILD = "test"


def run(command, timeout):
    try:
        done = subprocess.run(command, cwd=REPOSITORY, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired:
        return "timeout", ""
    except OSError as error:
        return "error", str(error)
    return ("passed" if done.returncode == 0 else "failed"), done.stdout


def executable(build_dir, name):
    for suffix in ("", ".exe"):
        for path in build_dir.rglob(name + suffix):
            if path.is_file():
                return path
    raise SystemExit(f"test executable {name} not found under {build_dir}")


CASE_COUNT = re.compile(r"unskipped test cases passing the current filters: (\d+)")
COUNT_TIMEOUT = 300


class NoCount(Exception):
    """A doctest run with --count gave no count."""


def case_filters(cases):
    """The filters doctest's -tc makes of cases: split at each comma not escaped with a backslash (doctest's
    parseCommaSepArgs), empty ones dropped. Each keeps its escapes, so -tc=<filter> is that one filter again."""
    filters, current, escaped = [], "", False
    for character in cases:
        if escaped:
            escaped = False
        elif character == "\\":
            escaped = True
        elif character == ",":
            filters.append(current)
            current = ""
            continue
        current += character
    filters.append(current)
    return [f for f in filters if f]


def case_count(output):
    """The test cases a doctest run with --count reports, or None when its output has no count."""
    match = CASE_COUNT.search(output)
    return int(match.group(1)) if match else None


def doctest_case_count(build_dir, target, case_filter):
    """The test cases the filter selects in the target's doctest executable (--count runs none of them)."""
    status, output = run([str(executable(build_dir, target)), "-tc=" + case_filter, "-c"], COUNT_TIMEOUT)
    count = case_count(output) if status == "passed" else None
    if count is None:
        raise NoCount(f"{target} -tc={case_filter} -c: {status}, no count\n{output[-2000:]}")
    return count


def mutants_without_case(mutants, count):
    """{id: the filters that select no test case} of the mutants whose "cases" filter their target's run (not a
    "command"); count(target, filter) is the number a filter selects."""
    unmatched = {}
    for mutant in mutants:
        if "command" in mutant or not mutant.get("cases"):
            continue
        missing = [f for f in case_filters(mutant["cases"]) if count(mutant["target"], f) == 0]
        if missing:
            unmatched[mutant["id"]] = missing
    return unmatched


def cache_entries(text):
    """{name: value} of a CMakeCache.txt's entries (NAME:TYPE=VALUE lines)."""
    entries = {}
    for line in text.splitlines():
        match = re.match(r"^([^#/][^:=]*):[A-Z_]+=(.*)$", line)
        if match:
            entries[match.group(1)] = match.group(2)
    return entries


def build_mismatches(build, cache):
    """The cache variables of `build` (a builds.json entry) that `cache` lacks or sets otherwise, as messages."""
    return [f"{name} is {cache[name]!r}, the build needs {value!r}" if name in cache else f"{name} is not set, "
            f"the build needs {value!r}" for name, value in build["cache"].items() if cache.get(name) != value]


def check_key(mutant):
    if "command" in mutant:
        return "command|" + mutant.get("target", "") + "|" + "\0".join(mutant["command"])
    return mutant["target"] + "|" + mutant.get("cases", "")


def command_part(part, build_dir, cmake):
    if part == "{python}":
        return sys.executable
    if part == "{cmake}":
        return cmake
    if part.startswith("{exe:") and part.endswith("}"):
        return str(executable(build_dir, part[len("{exe:"):-1]))
    return part.replace("{build}", build_dir.as_posix())


def file_by_file(mutants):
    """The mutants in a row per file, each file where it first appears: a restore changes that file back, so the next
    mutant of the same file rebuilds only its dependants once, not once per switch between files
    (v8-arch-gyo2-harness-mutation-cost 4.1)."""
    first = {}
    for index, mutant in enumerate(mutants):
        first.setdefault(mutant.get("file"), index)
    return sorted(mutants, key=lambda mutant: first[mutant.get("file")])


def check(mutant, build_dir, cmake):
    if mutant.get("target"):
        status, output = run([cmake, "--build", str(build_dir), "--target", mutant["target"]], 1800)
        if status != "passed":
            return "build_failed", output
    if "command" in mutant:
        return run([command_part(part, build_dir, cmake) for part in mutant["command"]], mutant.get("timeout", 300))
    command = [str(executable(build_dir, mutant["target"]))]
    if mutant.get("cases"):
        command.append("-tc=" + mutant["cases"])
    return run(command, mutant.get("timeout", 300))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--only", nargs="*")
    parser.add_argument("--catalog", default=str(CATALOG))
    args = parser.parse_args()
    build_dir = (REPOSITORY / args.build_dir).resolve()
    catalog = json.loads((REPOSITORY / args.catalog).read_text(encoding="utf-8"))
    mutants = catalog["mutants"]
    # A catalog run in a build it was not written for would report its mutants survived, not misrun.
    name = catalog.get("build", DEFAULT_BUILD)
    builds = json.loads(BUILDS.read_text(encoding="utf-8"))["builds"]
    if name not in builds:
        print(f"baseline build {name!r} is not one of {BUILDS.name}: {', '.join(sorted(builds))}")
        return 2
    cache_file = build_dir / "CMakeCache.txt"
    mismatches = build_mismatches(builds[name], cache_entries(cache_file.read_text(encoding="utf-8", errors="replace"))
                                  if cache_file.is_file() else {})
    if mismatches:
        print(f"baseline build {name!r} does not match {cache_file}: " + "; ".join(mismatches))
        return 2
    os.environ.update(builds[name]["env"])
    if args.only:
        mutants = [m for m in mutants if m["id"] in args.only]
    skipped = [m for m in mutants if m.get("platforms") and not sys.platform.startswith(tuple(m["platforms"]))]
    for mutant in skipped:
        print(f"{mutant['id']}: skipped (runs on {', '.join(mutant['platforms'])}; this is {sys.platform})")
    mutants = file_by_file([m for m in mutants if m not in skipped])
    for mutant in {check_key(m): m for m in mutants}.values():
        status, output = check(mutant, build_dir, args.cmake)
        if status != "passed":
            print(f"baseline {check_key(mutant)}: {status}\n{output[-2000:]}")
            return 2
    # Each filter of "cases" must select a test case: doctest splits -tc at commas, and a filter that selects
    # nothing (a test name with a comma) runs nothing, so the mutant would look survived or killed by the rest.
    try:
        unmatched = mutants_without_case(mutants, functools.cache(functools.partial(doctest_case_count, build_dir)))
    except NoCount as error:
        print(f"baseline {error}")
        return 2
    killed = 0
    for mutant in mutants:
        if mutant["id"] in unmatched:
            print(f"{mutant['id']}: no_case ({', '.join(map(repr, unmatched[mutant['id']]))} select no test case)")
            continue
        path = REPOSITORY / mutant["file"]
        # Bytes, so a restore is byte-identical whatever the line endings are.
        original = path.read_bytes()
        try:
            mutated = find_replace.mutate(original, mutant["find"], mutant["replace"])
        except find_replace.Stale as stale:
            print(f"{mutant['id']}: stale ({stale})")
            continue
        try:
            path.write_bytes(mutated)
            status, output = check(mutant, build_dir, args.cmake)
        finally:
            path.write_bytes(original)
        detected = "build_failed" if mutant.get("expect_build_failure") else "failed"
        if status == detected and re.search(mutant["expect"], output):
            outcome = "killed"
            killed += 1
        elif status == detected:
            outcome = "wrong_failure"
        else:
            outcome = status if status != "passed" else "survived"
        print(f"{mutant['id']}: {outcome}")
    # Rebuild the restored sources so the build tree matches the checkout again.
    for target in sorted({m["target"] for m in mutants if "target" in m}):
        run([args.cmake, "--build", str(build_dir), "--target", target], 1800)
    print(f"{killed}/{len(mutants)} killed" + (f", {len(skipped)} skipped on this platform" if skipped else ""))
    return 0 if killed == len(mutants) else 1


if __name__ == "__main__":
    sys.exit(main())
