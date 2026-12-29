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
"target" as well, that target is built first, and with "then" (a list of commands) as well, those run in turn while
all before them passed: the other tests that check its file. A generated mutant may have "other_targets" (test
executables that check its file too): all are built, and each runs only when those before it passed, so the mutant
survives only them all; its timeout is for each run. A mutant with "platforms" (prefixes
of sys.platform, such as "win32", "darwin", "linux") runs only there: it
mutates code that is compiled on those platforms only, and elsewhere it is
reported as skipped and left out of the count. A catalog with a top-level "build" (a name of
builds.json; "test" when left out) runs only in a build directory whose CMakeCache.txt has that build's cache
variables, with that build's environment. Each comma-separated filter of
"cases" must select a test case (doctest --count); a mutant with one that does
not is reported no_case and not run. A mutant whose find is not in its file
exactly once is reported stale (see find_replace for line breaks). The
unmutated tree must pass every used check first; every
file is restored afterwards. A doctest mutant that any failure kills and that names no cases (a generated one) runs
the cases the catalogs name for its file, and its "first_cases", first and stops at the first failure; the whole
executable runs only when those passed, so a mutant survives only a whole run (v8-arch-gyo2-mutation-speed 2). Python only, with subprocess timeouts, so it runs
the same on Windows, Linux and macOS.

Each mutant run (skipped, stale and no_case included) appends one JSON line to a ledger: the head, the catalog and
its hash, the id, the file, the build, the platform, the outcome, the doctest test cases that failed when it was killed
("killed_by"; only the first where the run stopped there), what decided it ("stage": "related", "whole" or "again", null where
the check has no such steps), the build and test seconds, and whether the checkout was exactly the head while it ran ("clean": true, false, or null
when git does not say; only true makes it a result of the head, v8-arch-gyo2-harness-mutation-tool-fixes 7). The
ledger is for counting (ledger.py), never for the outcome: one that cannot be written is warned about and the run
goes on. By default it is
build/evidence/mutation-history/<branch>/<time>-<head>.jsonl in the main checkout; --ledger names another file
(v8-arch-gyo2-harness-mutation-ledger 4.1).

Usage (from the repository root):
  python3 tests/common/mutation/run_mutations.py \
      --build-dir build/target/_build/test [--cmake PATH] [--only ID ... | --selection FILE] [--catalog FILE]
      [--ledger FILE]
--catalog runs another Engine plan's catalog in the same format (default: the
mutations.json next to this script). --selection runs the mutants of the catalog that a selection file of
selection.py chose (it prints the command for each catalog, the generated one included), each printed with why; the
selection is not made again. A selection of another head, a catalog it does not name and an id (of it or of --only)
the catalog does not have are errors: nothing would run, and "0/0 killed" would read as success. A catalog with a
top-level "name" (the generated one: "auto") is recorded under that
name; a mutant's "operator" and "line_sha" go to its line.
Exit status: 0 when every selected mutant that runs on this platform is killed (also when there is none: the cap cut
them all, or all are skipped; it says so), 1 otherwise, 2 on a baseline error or a selection that does not
fit the checkout.
"""
import argparse
import collections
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

import find_replace
from catalogs import DEFAULT_BUILD, catalogs_at

REPOSITORY = Path(__file__).resolve().parents[3]
CATALOG = Path(__file__).resolve().with_name("mutations.json")
BUILDS = Path(__file__).resolve().with_name("builds.json")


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


def executables_of(mutant):
    """The test executables a mutant that has no "command" runs, in that order."""
    return (mutant["target"], *mutant.get("other_targets", ()))


def check_key(mutant):
    if "command" in mutant:
        return "command|" + mutant.get("target", "") + "|" + "\0\0".join(
            "\0".join(command) for command in (mutant["command"], *mutant.get("then", ())))
    return "+".join(executables_of(mutant)) + "|" + mutant.get("cases", "")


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
    stage: str | None = None  # what decided a check in steps: "related" cases, the "whole" executable, or it "again"


STOP_AT_FIRST = "--abort-after=1"
STOPPED = "Aborting - too many failed asserts"


def any_failure_kills(mutant):
    """Whether a mutant's check may run in steps and stop at its first failure: a doctest run of a whole executable
    whose "expect" takes any output. Another "expect" may name a later failure than the first."""
    return "command" not in mutant and not mutant.get("cases") and not mutant.get("expect_build_failure") \
        and mutant.get("expect") == ""


def related_cases(mutant, catalogs):
    """The -tc value of the cases to run first for this mutant ("" for none): those the catalogs ({path: mutants}) name
    for its file in its executable, and its "first_cases", which the selection found in the ledgers."""
    named = {case_filter for mutants in catalogs.values() for other in mutants
             if other.get("file") == mutant["file"] and other.get("target") == mutant["target"]
             and "command" not in other for case_filter in case_filters(other.get("cases") or "")}
    named |= {re.sub(r"([\\,])", r"\\\1", name) for name in mutant.get("first_cases", ())}
    return ",".join(sorted(named))


def timed(command, timeout):
    started = time.monotonic()
    status, output = run(command, timeout)
    return status, output, round(time.monotonic() - started, 3)


def check_in_steps(program, related, timeout):
    """(status, output, seconds, stage) of a check any failure decides (any_failure_kills): the related cases, then,
    unless one failed, the whole executable, each stopped at its first failure. Only the whole executable lets a
    mutant survive. The executable runs once more, not stopped, and decides, when stopping may have changed the result:
    - a run timed out: doctest stops by an exception, and a test that would have let a thread go after the failed
      check waits for it for ever instead;
    - it reported success though it stopped: a case marked should_fail or may_fail failed as it may, and the cases
      after it did not run."""
    spent = 0.0
    for stage, cases in (("related", ["-tc=" + related]), ("whole", []))[0 if related else 1:]:
        status, output, seconds = timed([program, *cases, STOP_AT_FIRST], timeout)
        spent += seconds
        if status == "failed":
            return status, output, round(spent, 3), stage
        if status == "timeout":
            break
    if status != "passed" or STOPPED in output:
        status, output, seconds = timed([program], timeout)
        spent += seconds
        stage = "again"
    return status, output, round(spent, 3), stage


def check(mutant, build_dir, cmake, related=None):
    """Build and test a mutant; related: for a check in steps, {executable: its related_cases that pass unmutated} (an
    executable without any may be left out), or None to run its command as the catalog gives it."""
    build_seconds = 0.0
    if mutant.get("target"):
        status, output, build_seconds = timed(
            [cmake, "--build", str(build_dir), "--target", *executables_of(mutant)], 1800)
        if status != "passed":
            return Check("build_failed", output, build_seconds)
    if related is not None:
        test_seconds, stages = 0.0, []
        for name in executables_of(mutant):
            status, output, seconds, stage = check_in_steps(
                str(executable(build_dir, name)), related.get(name, ""), mutant.get("timeout", 300))
            test_seconds = round(test_seconds + seconds, 3)
            stages.append(stage)
            if status != "passed":
                return Check(status, output, build_seconds, test_seconds, stage)
        # Passed: "again" when any executable had to run again, for the baseline to see that one cannot stop early.
        return Check(status, output, build_seconds, test_seconds, "again" if "again" in stages else "whole")
    if "command" in mutant:
        commands = [[command_part(part, build_dir, cmake) for part in command]
                    for command in (mutant["command"], *mutant.get("then", ()))]
    else:
        cases = ["-tc=" + mutant["cases"]] if mutant.get("cases") else []
        commands = [[str(executable(build_dir, name)), *cases] for name in executables_of(mutant)]
    test_seconds = 0.0
    for command in commands:
        status, output, seconds = timed(command, mutant.get("timeout", 300))
        test_seconds = round(test_seconds + seconds, 3)
        if status != "passed":
            break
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


def killed_at(stages):
    """The line that says which step killed how many of the mutants checked in steps ({stage: count})."""
    return "killed by: " + ", ".join(f"{name} {stages.get(stage, 0)}" for stage, name in (
        ("related", "the cases run first"), ("whole", "the whole executable"),
        ("again", "the whole executable run again")))


def related_to_run(mutants, build_dir, head):
    """{id: {executable: related_cases}} of the mutants to check in steps. Related cases must pass on their own
    unmutated, in the tree the baseline just built: ones that do not would kill every mutant of the file, so none are
    used for it. They only make a kill quicker: catalogs that cannot be read name none."""
    try:
        catalogs = catalogs_at(head, root=REPOSITORY) if mutants and head else {}
    except (ValueError, subprocess.CalledProcessError) as error:
        print(f"related cases: the catalogs cannot be read ({error}), none used")
        catalogs = {}

    @functools.cache
    def usable(file, program, related, timeout):
        status, output, _ = timed([program, "-tc=" + related, STOP_AT_FIRST], timeout)
        status = "stopped" if status == "passed" and STOPPED in output else status  # some of them did not run
        if status != "passed":
            print(f"related cases of {file}: {status} unmutated, not used")
        return status == "passed"

    found = {}
    for mutant in mutants:
        found[mutant["id"]] = {}
        for name in executables_of(mutant):
            related = related_cases({**mutant, "target": name}, catalogs)
            if related and usable(mutant["file"], str(executable(build_dir, name)), related, mutant.get("timeout", 300)):
                found[mutant["id"]][name] = related
    return found


def clean_at(head):
    """Whether the checkout is exactly commit `head` (files not added count, ignored ones do not): True, False, or
    None when git does not say."""
    at = git_line("rev-parse", "HEAD")
    changes = git_line("--no-optional-locks", "status", "--porcelain", "--untracked-files=normal")
    if head is None or at is None or changes is None:
        return None
    return at == head and not changes


def both_clean(before, after):
    """clean_at over an interval, from its two ends."""
    return False if False in (before, after) else None if None in (before, after) else True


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
        self.not_clean = 0
        if self.broken:
            print("ledger: no main checkout to write it in; this run is not recorded")

    def write(self, mutant, outcome, result=None, clean=None):
        self.not_clean += clean is not True
        if self.broken:
            return
        killed_by = (failed_cases(result.output) if outcome == "killed" and result is not None
                     and "command" not in mutant and not mutant.get("expect_build_failure") else [])
        record = {**self.common, "id": mutant["id"], "file": mutant.get("file"), "outcome": outcome, "clean": clean,
                  "killed_by": killed_by, "stage": result.stage if result else None,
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


class Misfit(Exception):
    """A selection that does not fit the checkout or the catalog: running what is left of it would hide the rest."""


def selected(path, name, head):
    """{id: reasons} of the mutants of catalog `name` that a selection file (selection.py) made at `head` chose,
    printed with their reasons (v8-arch-gyo2-harness-mutation-select 4.6, Q8-A: selected once, run as selected)."""
    chosen = json.loads(Path(path).read_text(encoding="utf-8"))
    reasons = {(r["catalog"], r["id"]): r["value"] for r in chosen["reasons"]}
    print(f"selection {chosen['base'][:9]}..{chosen['head'][:9]}: {path}")
    if chosen["head"] != head:
        raise Misfit(f"it was made at {chosen['head'][:9]}, the checkout is at {(head or 'no commit')[:9]}: "
                     f"select again")
    named = {catalog for catalog, _ in reasons}
    if name not in named:
        raise Misfit(f"it does not name {name}, only {', '.join(sorted(named)) or 'nothing'}")
    picked = {i: reasons.get((name, i), []) for i in chosen["run"].get(name, [])}
    if not picked:
        print(f"none of {name} to run: what it chose there was cut by the cap")
    for identifier, why in picked.items():
        print(f"{identifier}: selected ({'; '.join(why)})")
    return picked


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--cmake", default="cmake")
    chosen = parser.add_mutually_exclusive_group()
    chosen.add_argument("--only", nargs="*")
    chosen.add_argument("--selection", metavar="FILE",
                        help="run the mutants of this catalog that this selection file of selection.py chose")
    parser.add_argument("--catalog", default=str(CATALOG))
    parser.add_argument("--ledger")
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
    # No Python process of a check writes bytecode: a .pyc is checked by its source's mtime in seconds and its size, so
    # one written for a mutant put back within the same second at the same length (== and !=, 0 and 1) would be read
    # for the next check (v8-arch-gyo2-harness-mutation-python 4.3).
    os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
    head = git_line("rev-parse", "HEAD")
    ledger = Ledger(Path(args.ledger).resolve() if args.ledger else default_ledger(
        head, datetime.datetime.now(datetime.timezone.utc)), {
        "head": head, "catalog": catalog.get("name") or catalog_name(catalog_path),
        "catalog_sha256": hashlib.sha256(catalog_bytes).hexdigest(), "build": name, "platform": platform_name()})
    try:
        wanted = args.only or None
        if args.selection:
            wanted = selected(args.selection, catalog.get("name") or catalog_name(catalog_path), head)
        if wanted is not None:
            gone = sorted(set(wanted) - {m["id"] for m in mutants})
            if gone:
                raise Misfit(f"{catalog_path} has no mutant {', '.join(gone)}")
            mutants = [m for m in mutants if m["id"] in wanted]
    except Misfit as misfit:
        print(f"selection error: {misfit}")
        return 2
    clean = clean_at(head)
    if clean is False:
        print("warning: uncommitted changes: the results are recorded as not clean, so they are no results of the head "
              "(not in the snapshot)")
    skipped = [m for m in mutants if m.get("platforms") and not sys.platform.startswith(tuple(m["platforms"]))]
    for mutant in skipped:
        print(f"{mutant['id']}: skipped (runs on {', '.join(mutant['platforms'])}; this is {sys.platform})")
        ledger.write(mutant, "skipped", clean=clean)
    mutants = file_by_file([m for m in mutants if m not in skipped])
    in_steps = [m for m in mutants if any_failure_kills(m)]
    # Those whose executables a stop at a failure keeps from passing unmutated in one run each (expected_failures).
    whole_only = set()
    for mutant in {(check_key(m), m in in_steps): m for m in mutants}.values():
        status, output, *_, stage = check(mutant, build_dir, args.cmake, {} if mutant in in_steps else None)
        if mutant in in_steps and (status, stage) != ("passed", "whole"):
            whole_only.add(executables_of(mutant))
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
    related = related_to_run([m for m in in_steps if executables_of(m) not in whole_only], build_dir, head)
    killed, decided = 0, collections.Counter()
    for mutant in mutants:
        if mutant["id"] in unmatched:
            print(f"{mutant['id']}: no_case ({', '.join(map(repr, unmatched[mutant['id']]))} select no test case)")
            ledger.write(mutant, "no_case", clean=clean)
            continue
        path = REPOSITORY / mutant["file"]
        # Bytes, so a restore is byte-identical whatever the line endings are.
        original = path.read_bytes()
        try:
            mutated = find_replace.mutate(original, mutant["find"], mutant["replace"])
        except find_replace.Stale as stale:
            print(f"{mutant['id']}: stale ({stale})")
            ledger.write(mutant, "stale", clean=clean)
            continue
        try:
            path.write_bytes(mutated)
            result = check(mutant, build_dir, args.cmake, related.get(mutant["id"]))
            status, output = result.status, result.output
        finally:
            path.write_bytes(original)
        detected = "build_failed" if mutant.get("expect_build_failure") else "failed"
        if status == detected and re.search(mutant["expect"], output):
            outcome = "killed"
            killed += 1
            decided[result.stage] += 1
        elif status == detected:
            outcome = "wrong_failure"
        else:
            outcome = status if status != "passed" else "survived"
        print(f"{mutant['id']}: {outcome}")
        # Asked once between two mutants: the end of one check is the start of the next.
        before, clean = clean, clean_at(head)
        ledger.write(mutant, outcome, result, both_clean(before, clean))
    # Rebuild the restored sources so the build tree matches the checkout again.
    for target in sorted({name for m in mutants if "target" in m for name in executables_of(m)}):
        run([args.cmake, "--build", str(build_dir), "--target", target], 1800)
    print(f"{killed}/{len(mutants)} killed" + (f", {len(skipped)} skipped on this platform" if skipped else ""))
    if killed > decided[None]:
        print(killed_at(decided))
    if ledger.not_clean:
        print(f"warning: {ledger.not_clean} of the results are not known to be of a clean checkout: they are "
              f"no results of the head")
    return 0 if killed == len(mutants) else 1


if __name__ == "__main__":
    sys.exit(main())
