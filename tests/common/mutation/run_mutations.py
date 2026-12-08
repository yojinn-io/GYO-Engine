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
reported as skipped and left out of the count. Each comma-separated filter of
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
import json
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import find_replace  # noqa: E402

REPOSITORY = Path(__file__).resolve().parents[3]
CATALOG = Path(__file__).resolve().with_name("mutations.json")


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


def unmatched_filters(cases, count):
    """The filters of cases that select no test case; count(filter) is the number a filter selects."""
    return [f for f in case_filters(cases) if count(f) == 0]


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
    mutants = json.loads((REPOSITORY / args.catalog).read_text(encoding="utf-8"))["mutants"]
    if args.only:
        mutants = [m for m in mutants if m["id"] in args.only]
    skipped = [m for m in mutants if m.get("platforms") and not sys.platform.startswith(tuple(m["platforms"]))]
    for mutant in skipped:
        print(f"{mutant['id']}: skipped (runs on {', '.join(mutant['platforms'])}; this is {sys.platform})")
    mutants = [m for m in mutants if m not in skipped]
    for mutant in {check_key(m): m for m in mutants}.values():
        status, output = check(mutant, build_dir, args.cmake)
        if status != "passed":
            print(f"baseline {check_key(mutant)}: {status}\n{output[-2000:]}")
            return 2
    # Each filter of "cases" must select a test case: doctest splits -tc at commas, and a filter that selects
    # nothing (a test name with a comma) runs nothing, so the mutant would look survived or killed by the rest.
    counts = {}
    unmatched = {}
    for mutant in mutants:
        if "command" in mutant or not mutant.get("cases"):
            continue
        for case_filter in case_filters(mutant["cases"]):
            key = (mutant["target"], case_filter)
            if key not in counts:
                status, output = run([str(executable(build_dir, mutant["target"])), "-tc=" + case_filter, "-c"], 300)
                counts[key] = case_count(output) if status == "passed" else None
                if counts[key] is None:
                    print(f"baseline {mutant['target']} -tc={case_filter} -c: {status}, no count\n{output[-2000:]}")
                    return 2
        missing = unmatched_filters(mutant["cases"], lambda f: counts[(mutant["target"], f)])
        if missing:
            unmatched[mutant["id"]] = missing
    killed = 0
    for mutant in mutants:
        if mutant["id"] in unmatched:
            print(f"{mutant['id']}: no_case ({', '.join(unmatched[mutant['id']])} selects no test case)")
            continue
        path = REPOSITORY / mutant["file"]
        # Bytes, so a restore is byte-identical whatever the line endings are.
        original = path.read_bytes()
        count, mutated = find_replace.apply(original, mutant["find"], mutant["replace"])
        if count != 1:
            print(f"{mutant['id']}: stale")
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
