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

Each mutant run (skipped, stale and no_case included) appends one JSON line to a ledger: the head, the catalog and
its hash, the id, the file, the build, the platform, the outcome, the doctest test cases that failed when it was killed
("killed_by"), and the build and test seconds. The ledger is for counting (ledger.py), never for the outcome: one that
cannot be written is warned about and the run goes on. By default it is
build/evidence/mutation-history/<branch>/<time>-<head>.jsonl in the main checkout; --ledger names another file
(v8-arch-gyo2-harness-mutation-ledger 4.1).

Usage (from the repository root):
  python3 tests/common/mutation/run_mutations.py \
      --build-dir build/target/_build/test [--cmake PATH] [--only ID ... | --changed-since BASE [--clause LABEL]
      [--no-reuse]] [--catalog FILE] [--ledger FILE]
--catalog runs another Engine plan's catalog in the same format (default: the
mutations.json next to this script). --changed-since runs the mutants of the catalog that selection.py selects for the
change BASE..HEAD, each printed with why (the build directory must be configured at HEAD). A catalog with a top-level
"name" (the generated one: "auto") is recorded under that name; a mutant's "operator" and "line_sha" go to its line.
Exit status: 0 when every selected mutant is killed, 1 otherwise, 2 on a baseline error.
"""
import argparse
import datetime
import functools
import hashlib
import json
import os
import platform
import re
import subprocess
import sys
import time
from pathlib import Path

import typing

import container_run
import find_replace
import selection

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


class Check(typing.NamedTuple):
    """What one check gave: the status, its output, and the seconds its build and its test took (0 for a step it had
    not: no target to build, or a build that failed before the test)."""
    status: str
    output: str
    build_seconds: float = 0.0
    test_seconds: float = 0.0


def timed(command, timeout):
    started = time.monotonic()
    status, output = run(command, timeout)
    return status, output, round(time.monotonic() - started, 3)


def check(mutant, build_dir, cmake):
    build_seconds = 0.0
    if mutant.get("target"):
        status, output, build_seconds = timed([cmake, "--build", str(build_dir), "--target", mutant["target"]], 1800)
        if status != "passed":
            return Check("build_failed", output, build_seconds)
    if "command" in mutant:
        command = [command_part(part, build_dir, cmake) for part in mutant["command"]]
    else:
        command = [str(executable(build_dir, mutant["target"]))]
        if mutant.get("cases"):
            command.append("-tc=" + mutant["cases"])
    status, output, test_seconds = timed(command, mutant.get("timeout", 300))
    return Check(status, output, build_seconds, test_seconds)


# doctest's console report: each test case that logs anything starts after a line of "=" with "TEST CASE:  <name>"
# (doctest.h ConsoleReporter::logTestStart), and a failure is a line "<file>:<line>: ERROR: " or "FATAL ERROR: "
# (a failed CHECK or REQUIRE, FAIL, a crash or an exception) or one of the failures test_case_end reports. A test case
# that only logged a MESSAGE or a WARN is reported the same way but did not fail.
SEPARATOR = re.compile(r"^={20,}\s*$", re.M)
CASE_NAME = re.compile(r"^TEST CASE:  (.*?)\s*$", re.M)
FAILURE = re.compile(r"^[^\n]*?(?::\d+:|\(\d+\):) (?:FATAL ERROR|ERROR): |^Test case exceeded time limit|"
                     r"^Should have failed but didn't|^Didn't fail exactly|^Aborting - too many failed asserts", re.M)
# should_fail, may_fail and expected_failures: test_case_end marks a case whose asserts failed as not failed.
EXCUSED = re.compile(r"^(?:Failed as expected|Allowed to fail|Failed exactly \d+ times as expected) so marking it as "
                     r"not failed", re.M)
COLOUR = re.compile(r"\x1b\[[0-9;]*m")


def failed_cases(output):
    """The doctest test cases that failed in a run's output, sorted, each once (subcases are not names of their own:
    a selection matches test case names). A case marked as not failed did not fail, in whichever of its blocks the
    mark comes."""
    failed, excused = set(), set()
    for block in SEPARATOR.split(COLOUR.sub("", output)):
        name = CASE_NAME.search(block)
        if name and FAILURE.search(block):
            failed.add(name.group(1))
        if name and EXCUSED.search(block):
            excused.add(name.group(1))
    return sorted(failed - excused)


def git_line(*arguments):
    """A line git answers, or None: no git, or not a checkout (the ledger then has no head; the run is the same)."""
    try:
        done = subprocess.run(["git", "-C", str(REPOSITORY), *arguments], stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, text=True)
    except OSError:
        return None
    return done.stdout.strip() if done.returncode == 0 else None


def platform_name():
    """linux-x64, macos-arm64, windows-x64 and the like."""
    system = {"linux": "linux", "darwin": "macos", "win32": "windows"}.get(sys.platform, sys.platform)
    machine = platform.machine().lower()
    return f"{system}-" + {"x86_64": "x64", "amd64": "x64", "aarch64": "arm64"}.get(machine, machine)


def default_ledger(head, now):
    """build/evidence/mutation-history/<branch>/<time>-<head>.jsonl in the main checkout (a detached HEAD: detached/),
    or None outside a git checkout."""
    common = git_line("rev-parse", "--path-format=absolute", "--git-common-dir")
    if common is None:
        return None
    branch = git_line("rev-parse", "--abbrev-ref", "HEAD")
    branch = "detached" if branch in (None, "HEAD") else branch
    return (Path(common).parent / "build" / "evidence" / "mutation-history" / branch
            / f"{now:%Y%m%dT%H%M%SZ}-{(head or 'unknown')[:9]}.jsonl")


class Ledger:
    """Appends one JSON line per mutant run. It counts, it never decides: a ledger that cannot be written is warned
    about once and the run goes on with the same outcomes and exit status."""

    def __init__(self, path, common):
        self.path, self.common, self.broken = path, common, path is None
        if self.broken:
            print("ledger: no main checkout to write it in; this run is not recorded")

    def write(self, mutant, outcome, result=None):
        if self.broken:
            return
        killed_by = (failed_cases(result.output) if outcome == "killed" and result is not None
                     and "command" not in mutant and not mutant.get("expect_build_failure") else [])
        record = {**self.common, "id": mutant["id"], "file": mutant.get("file"), "outcome": outcome,
                  "killed_by": killed_by,
                  "build_seconds": result.build_seconds if result else 0.0,
                  "test_seconds": result.test_seconds if result else 0.0,
                  "operator": mutant.get("operator"), "line_sha": mutant.get("line_sha"),
                  "time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.%fZ")}
        try:
            self.path.parent.mkdir(parents=True, exist_ok=True)
            with open(self.path, "a", encoding="utf-8") as file:
                file.write(json.dumps(record, ensure_ascii=False, sort_keys=True) + "\n")
        except OSError as error:
            self.broken = True
            print(f"ledger: cannot write {self.path} ({error}); the rest of this run is not recorded")


def catalog_name(path):
    """The catalog's path from the repository root, as the catalogs name each other ("/" on every platform)."""
    try:
        return path.resolve().relative_to(REPOSITORY).as_posix()
    except ValueError:
        return path.as_posix()


def changed_since(args, build_dir, head, name):
    """{id: reasons} of the mutants of catalog `name` the change args.changed_since..head selects, printed with their
    reasons; None when the selection cannot be made (v8-arch-gyo2-harness-mutation-select 4.6)."""
    repository = selection.Repository(REPOSITORY)
    try:
        base = repository.commit(args.changed_since)
        model = selection.read_model(build_dir, args.cmake, head, REPOSITORY)
        chosen = selection.select(repository, base, head, model, clauses=args.clause,
                                  ledger_root=selection.history_root(repository),
                                  branch=selection.current_branch(repository), reuse=not args.no_reuse)
    except selection.Unresolved as error:
        print("baseline the selection cannot be made:\n  " + "\n  ".join(error.messages))
        return None
    finally:
        repository.close()
    print("\n".join(chosen.summary()))
    picked = {i: chosen.reasons[(name, i)] for i in chosen.run.get(name, [])}
    for identifier, reasons in picked.items():
        print(f"{identifier}: selected ({'; '.join(reasons)})")
    return picked


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--cmake", default="cmake")
    chosen = parser.add_mutually_exclusive_group()
    chosen.add_argument("--only", nargs="*")
    chosen.add_argument("--changed-since", metavar="BASE",
                        help="run the mutants of this catalog that the change BASE..HEAD selects (selection.py), "
                             "with --build-dir configured at HEAD")
    parser.add_argument("--catalog", default=str(CATALOG))
    parser.add_argument("--ledger")
    container_run.selection_arguments(parser)
    args = parser.parse_args()
    build_dir = (REPOSITORY / args.build_dir).resolve()
    catalog_path = REPOSITORY / args.catalog
    catalog_bytes = catalog_path.read_bytes()
    catalog = json.loads(catalog_bytes.decode("utf-8"))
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
    head = git_line("rev-parse", "HEAD")
    ledger = Ledger(Path(args.ledger).resolve() if args.ledger else default_ledger(
        head, datetime.datetime.now(datetime.timezone.utc)), {
        "head": head, "catalog": catalog.get("name") or catalog_name(catalog_path),
        "catalog_sha256": hashlib.sha256(catalog_bytes).hexdigest(), "build": name, "platform": platform_name()})
    if args.only:
        mutants = [m for m in mutants if m["id"] in args.only]
    elif args.changed_since:
        picked = changed_since(args, build_dir, head, catalog.get("name") or catalog_name(catalog_path))
        if picked is None:
            return 2
        mutants = [m for m in mutants if m["id"] in picked]
    skipped = [m for m in mutants if m.get("platforms") and not sys.platform.startswith(tuple(m["platforms"]))]
    for mutant in skipped:
        print(f"{mutant['id']}: skipped (runs on {', '.join(mutant['platforms'])}; this is {sys.platform})")
        ledger.write(mutant, "skipped")
    mutants = file_by_file([m for m in mutants if m not in skipped])
    for mutant in {check_key(m): m for m in mutants}.values():
        status, output, *_ = check(mutant, build_dir, args.cmake)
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
            ledger.write(mutant, "no_case")
            continue
        path = REPOSITORY / mutant["file"]
        # Bytes, so a restore is byte-identical whatever the line endings are.
        original = path.read_bytes()
        try:
            mutated = find_replace.mutate(original, mutant["find"], mutant["replace"])
        except find_replace.Stale as stale:
            print(f"{mutant['id']}: stale ({stale})")
            ledger.write(mutant, "stale")
            continue
        try:
            path.write_bytes(mutated)
            result = check(mutant, build_dir, args.cmake)
            status, output = result.status, result.output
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
        ledger.write(mutant, outcome, result)
    # Rebuild the restored sources so the build tree matches the checkout again.
    for target in sorted({m["target"] for m in mutants if "target" in m}):
        run([args.cmake, "--build", str(build_dir), "--target", target], 1800)
    print(f"{killed}/{len(mutants)} killed" + (f", {len(skipped)} skipped on this platform" if skipped else ""))
    return 0 if killed == len(mutants) else 1


if __name__ == "__main__":
    sys.exit(main())
