"""Whole mutation reruns in Docker containers on another machine, so a long rerun leaves this checkout and this
machine alone (Engine-owned; no product dependency).

Every Docker call goes through one context (--context, default gyo-linux): named volumes only, no host path is
mounted. A container clones the repository at a commit and builds it once: the test build whole, and each other build
of tests/common/mutation/builds.json a selected catalog asks for (its top-level "build") for its mutants' targets, each
in build/target/_build/<build>, all through the host's shared compiler cache (build/ci/local/local_check.json); that
volume is copied into one volume per segment, each mounted at the same path, so every copy keeps the same absolute paths and up-to-date
build. Each segment runs that commit's own run_mutations.py on its share of the selected mutants, with no network,
in the environment the L1 Linux row runs the CTest tests a mutant's check repeats in: under Xvfb with SDL on X11 and
Mesa's Lavapipe, as the GPU step does, when one of them is labelled gpu; as they are, as the CPU step does, otherwise
(so a window test on SDL's dummy driver keeps it). Each catalog of a segment is one run per step.
The runner edits sources in place, which is why every segment has its own checkout. The image is this checkout's
build/ci/linux-toolchain/Dockerfile (the L1 linux-x64 toolchain), whatever commit is tested.

Every container is named gyo-mut-<name>-... and labelled gyo.mutation.name=<name>, so `clean` finds it. Only the seed,
which clones the repository, has a network. By default start sizes everything from the host (`docker info`): the
seed is capped at the CPUs the local check leaves and builds with as many jobs, and the segments share CPUs - 2 and
memory - 4 GiB. Each segment gets whole files: a catalog's mutants of one file run in a row in one segment, so a
segment rebuilds what a restore changed only when it moves to another file; only a file that takes longer than an even
share of the run is dealt in pieces (split). Files are dealt by their earlier times. --seed-jobs,
--seed-cpus, --seed-memory, --segments, --segment-cpus and --segment-memory set each part apart, so a run can share
the host with others; classify takes the same options for its reruns.

Subcommands, run from this checkout (results go to <evidence>/<name>/, by default build/evidence of the main checkout):
  plan      choose the mutants of a commit (--scope changed-files | catalogs | all, against --base, by default the
            merge base with --base-ref) and write plan.json; reads git and earlier runs' times. --in-container makes
            it on the Docker host, where this machine cannot configure the build
  start     make the image if the host lacks it, build the commit, copy it per segment, start the segments (run.json)
  wait      block until every segment has stopped (docker wait); --timeout-hours stops them when it runs out
  collect   fetch every segment's logs, judge whether the run counts, write summary.json and summary.txt, and put
            the segments' ledgers together in <evidence>/mutation-history/<branch>/<name>.jsonl (the branch the plan
            was made on), the ledger run_mutations.py keeps of each mutant run
  estimate  predict a plan's time from a sample run's per-mutant times
  classify  rerun the mutants that were not killed, alone at the head and alone at the base, and classify each
  clean     remove the containers and volumes of a name and of its classify reruns
"seed" and "segment" run inside the containers.

A run counts only when every selected mutant has exactly one result, the runner's "X/Y killed" agrees with them, Y is
not 0 unless every mutant of that run is skipped on Linux, no baseline failed and every segment finished at the planned
head; a mutant is killed only as run_mutations.py decides.
"""
import argparse
import collections
import dataclasses
import datetime
import functools
import hashlib
import io
import json
import math
import os
import re
import statistics
import subprocess
import sys
import tarfile
import typing
from pathlib import Path, PurePosixPath

from catalogs import (DEFAULT_BUILD, catalogs_at, default_base_ref, doctest_filters, doctest_filters_of, overlap,
                      own_runner, selection_arguments)

REPOSITORY = Path(__file__).resolve().parents[3]
DOCKERFILE = REPOSITORY / "build" / "ci" / "linux-toolchain" / "Dockerfile"
REPOSITORY_URL = "https://github.com/yojinn-io/GYO-Engine.git"
BUILDS = "tests/common/mutation/builds.json"
WORK = Path("/work")
# The tool's place in a container keeps its place in the repository, so REPOSITORY stays defined there.
TOOL = (WORK / "tool" / Path(__file__).resolve().relative_to(REPOSITORY)).as_posix()
# What the tool imports, shipped beside it.
CATALOGS = Path(__file__).resolve().with_name("catalogs.py")
LABEL = "gyo.mutation.name"
SCOPES = ("change", "changed-files", "catalogs", "all")
# Where a plan's generated mutants go in the tested checkout (build/ is not tracked), as a catalog of their own.
GENERATED = "build/mutation-select/auto_mutations.json"
RERUNS = ("alone", "base")
# What one segment needs, and what the host keeps for itself.
SEGMENT_CPUS, SEGMENT_MEMORY_GIB = 2, 4
HOST_CPUS, HOST_MEMORY_GIB = 2, 4
# The local check's settings: it queues while the mutation containers' caps and its own pass the host's CPUs, so the
# seed is capped below what it takes. Read on the host only (the containers get this file alone).
LOCAL_CHECK = REPOSITORY / "build" / "ci" / "local"
# Disk the host keeps free after every segment's copy of the built tree.
DISK_MARGIN_GIB = 5
# The display Xvfb gives the runner, as in the L1 Linux GPU step.
SCREEN = "-screen 0 1920x1080x24"
# The label regular expression of the tests the L1 Linux GPU step runs (ctest -L gpu); the CPU step runs the others
# with the environment as it is (neither step's runner applies CTest's per-test ENVIRONMENT: the runner runs the
# executables, not ctest).
GPU_LABEL = "gpu"
# The arguments of a doctest executable that filter the test cases it runs.
ICD_DIRECTORY = Path("/usr/share/vulkan/icd.d")
# How much slower a mutant runs next to the other segments than alone.
CONTENTION = 1.2
# The least a piece of a file dealt to several segments takes: each further segment rebuilds what the file's last
# restore changed (up to about 8 minutes for a widely included header, 2026-12-26) and may run the unmutated checks of
# its catalog again (up to about 10).
PIECE_SECONDS = 1800
OUTCOME = re.compile(r"^(\S+): (killed|survived|wrong_failure|stale|no_case|skipped|build_failed|failed|timeout|error)"
                     r"(?: \(.*\))?$")
TOTAL = re.compile(r"^(\d+)/(\d+) killed(?:, (\d+) skipped on this platform)?$")
STAMPED = re.compile(r"^\[([0-9T:.\-]+)Z\] (.*)$")
NOT_FAILURES = ("killed", "skipped")
# Outcomes of a mutant that was built and checked; the others (stale, no_case, skipped, error) take no time.
TIMED = ("killed", "survived", "wrong_failure", "failed", "build_failed", "timeout")


# ---- choosing and splitting ---------------------------------------------------------------------------------------

def select(head, base, changed, scope):
    """{catalog: [id]} of the mutants a rerun takes; head and base map a catalog's path to its mutants. changed-files
    takes the mutants on a changed file and those new or edited since the base (D184), catalogs every mutant of a
    catalog the change edits, all every mutant."""
    selection = {}
    for catalog, mutants in head.items():
        before = {m["id"]: m for m in base.get(catalog, [])}
        if scope == "all" or (scope == "catalogs" and catalog in changed):
            ids = [m["id"] for m in mutants]
        elif scope == "changed-files":
            ids = [m["id"] for m in mutants if m.get("file") in changed or before.get(m["id"]) != m]
        else:
            ids = []
        if ids:
            selection[catalog] = ids
    return selection


def measured(root):
    """({(catalog, id): seconds}, {(catalog, id): file}) of the mutants earlier runs under the evidence `root` timed on
    Linux: the median of the runs' summaries, or the newest ledger line where there is one (the ledgers began with the
    runner that takes a file's mutants in a row, which is the one that runs now); the file where a ledger names it. The
    generated mutants are under the plan's name for their catalog: the ledgers call it ledger.AUTO."""
    # Imported here: a container gets this file and catalogs.py, and only plan, on the host, reads the ledgers.
    import ledger
    seen = {}
    for path in root.glob("*/summary.json"):
        for catalog, seconds in json.loads(path.read_text(encoding="utf-8")).get("seconds", {}).items():
            for identifier, value in seconds.items():
                seen.setdefault((catalog, identifier), []).append(value)
    records = [record for path in ledger.run_files(root / "mutation-history")
               for record in ledger.readable_lines(path) if record["outcome"] in TIMED and ledger.system_of(record) == "linux"]
    newest = {(GENERATED if catalog == ledger.AUTO else catalog, identifier): record
              for (catalog, identifier), record in ledger.latest(records).items()}
    seconds = {key: statistics.median(values) for key, values in seen.items()} | {
        key: (record["build_seconds"] or 0) + (record["test_seconds"] or 0) for key, record in newest.items()}
    return seconds, {key: record.get("file") for key, record in newest.items()}


def places(file):
    """`file` and the folders it is in, the nearest first, each once; the last, "", holds every file, and is the only
    place of a mutant whose file is not known ("")."""
    path = PurePosixPath(file)
    return [*(place.as_posix() for place in (path, *path.parents) if place.name), ""]


def expected_seconds(root, catalogs, selection):
    """{catalog: {id: seconds}}: how long each selected mutant is expected to take, for split. One never timed takes
    the mean of the timed mutants of its kind in its file (the same file rebuilds the same things), or else in the
    nearest folder that has any, those no longer in a catalog and the generated ones of other changes included; with
    none of its kind, the mean of all. The generated ones are a kind of their own: they run a whole executable, a
    catalog's only the cases it names. The mean, not the median: a few that take minutes are most of a file's time
    (v8-arch-gyo2-mutation-estimate 2). With nothing timed every mutant takes the same, so split counts mutants."""
    (timed, ran_on), near = measured(root), {}
    file_of = {(c, m["id"]): m.get("file") for c, mutants in catalogs.items() for m in mutants}
    for mutant, seconds in timed.items():
        for place in places(file_of.get(mutant) or ran_on.get(mutant) or ""):
            near.setdefault((mutant[0] == GENERATED, place), []).append(seconds)
    every = list(timed.values()) or [1.0]

    def expected(mutant):
        if mutant in timed:
            return timed[mutant]
        kinds = ((mutant[0] == GENERATED, place) for place in places(file_of[mutant] or ""))
        return statistics.fmean(next((near[k] for k in kinds if k in near), every))

    return {c: {i: expected((c, i)) for i in ids} for c, ids in selection.items()}


def dealt(items, count):
    """`items` [(seconds, item)] in at most `count` lots of items, none empty: the longest first, each to the lot with
    the least to do so far (the longest processing time first rule)."""
    lots = [[] for _ in range(min(count, len(items)))]
    loads = [0] * len(lots)
    for seconds, item in sorted(items, key=lambda entry: (-entry[0], entry[1])):
        lightest = loads.index(min(loads))
        loads[lightest] += seconds
        lots[lightest].append(item)
    return lots


def split(selection, segments, files=None, seconds=None):
    """Deal the selected mutants into at most `segments` segments, keeping each file's mutants of a catalog together:
    a segment that moves to another file rebuilds what the last mutant's restore changed, so mixing files costs a
    rebuild per switch. Whole files go, longest first, to the segment with the least to do so far (the longest
    processing time first rule). In a segment the runner itself runs a catalog's mutants file by file
    (run_mutations.file_by_file), so the order of the ids here does not matter; they are sorted only to be
    deterministic. files: {catalog: {id: file}}; a mutant without one is a unit of its own. seconds: {catalog: {id:
    seconds}} (expected_seconds); a mutant counts as one at least: times are read in whole seconds, and files of none
    would all go to one segment and leave another empty.
    A file that takes longer than an even share of the whole run would alone decide when the run ends, so it is dealt
    in as many pieces as such shares it holds, none expected to take less than PIECE_SECONDS
    (v8-arch-gyo2-mutation-speed 2)."""
    files, seconds = files or {}, seconds or {}
    units = {}
    for catalog, ids in selection.items():
        for identifier in ids:
            file = files.get(catalog, {}).get(identifier)
            units.setdefault((catalog, file or "\0" + identifier), []).append(identifier)

    def time(catalog, identifier):
        return max(1, seconds.get(catalog, {}).get(identifier, 1))

    share = sum(time(catalog, i) for catalog, ids in selection.items() for i in ids) / segments
    pieces = []
    for (catalog, file), ids in units.items():
        count = math.ceil(sum(time(catalog, i) for i in ids) / share)
        while True:
            lots = [(sum(time(catalog, i) for i in lot), lot)
                    for lot in dealt([(time(catalog, i), i) for i in ids], count)]
            if len(lots) == 1 or min(lots)[0] >= PIECE_SECONDS:
                break
            count = len(lots) - 1
        pieces += [(seconds_of, (catalog, file, number, tuple(lot))) for number, (seconds_of, lot) in enumerate(lots)]
    parts = []
    for lot in dealt(pieces, segments):
        parts.append({})
        for catalog, _, _, ids in lot:
            parts[-1].setdefault(catalog, []).extend(ids)
    return [{catalog: sorted(ids) for catalog, ids in sorted(part.items())} for part in parts]


class Reserve(typing.NamedTuple):
    """What a local check takes of the host while it runs."""
    cpus: float
    memory_gib: float


def kept_beside(cpus, taken_cpus, reserved):
    """The GiB to leave for a local check beside containers that take `taken_cpus` of a host's `cpus`: its memory
    when its CPUs fit beside them (it then runs instead of waiting, build/ci/local/local_check.py wait_turn), none
    when they do not."""
    return reserved.memory_gib if taken_cpus + reserved.cpus <= cpus else 0


@functools.cache
def host_settings():
    """(what a local check takes, the host's shared compiler cache), both as the local check sets them
    (build/ci/local/local_check.py, whose settings say both once). Read on the host only: a container has no local
    check."""
    sys.path.insert(0, str(LOCAL_CHECK))
    import local_check
    linux = local_check.SETTINGS["linux"]
    return Reserve(linux["cpus"], linux["memory_gib"]), local_check.linux_compiler_cache(linux)


def build_dir(name):
    """Where the seed builds a build of builds.json: its own directory, so two builds of one preset never share a
    tree (test's is the test preset's binaryDir)."""
    return f"build/target/_build/{name}"


def segment_count(cpus, memory_gib, segment_cpus=SEGMENT_CPUS, segment_memory_gib=SEGMENT_MEMORY_GIB):
    """How many segments of `segment_cpus` and `segment_memory_gib` a host of `cpus` and `memory_gib` holds next to
    what it keeps for itself."""
    return max(1, int(min((cpus - HOST_CPUS) // segment_cpus, (memory_gib - HOST_MEMORY_GIB) // segment_memory_gib)))


def disk_count(tree_gib, free_gib, reserved_gib=0):
    """How many segments fit the disk: the seed's built tree is the first, each other one copies it, and
    DISK_MARGIN_GIB stays free besides `reserved_gib` (what the shared compiler cache may still grow to)."""
    return max(1, 1 + int((free_gib - DISK_MARGIN_GIB - reserved_gib) // tree_gib))


@dataclasses.dataclass(frozen=True)
class Limits:
    """What a run may take of the host; None leaves a part to the host's size (`docker info`)."""
    seed_jobs: int | None = None
    seed_cpus: float | None = None
    seed_memory_gib: int | None = None
    segments: int | None = None
    segment_cpus: float | None = None
    segment_memory_gib: int | None = None

    def seed(self, cpus, memory_gib, reserved):
        """(build jobs, cpus, memory GiB) of the seed on a host of `cpus` and `memory_gib`: by default capped at what
        the host leaves after a local check's CPUs (`reserved`), building with as many jobs, and at the memory the
        host leaves after HOST_MEMORY_GIB and, when a local check fits beside it, the check's memory: a build of
        many jobs could otherwise take the memory of the check that runs beside it."""
        cap = float(max(1, cpus - reserved.cpus)) if self.seed_cpus is None else self.seed_cpus
        jobs = max(1, math.floor(cap)) if self.seed_jobs is None else self.seed_jobs
        memory = (max(1, int(memory_gib - HOST_MEMORY_GIB - kept_beside(cpus, cap, reserved)))
                  if self.seed_memory_gib is None else self.seed_memory_gib)
        return jobs, cap, memory

    def fit(self, cpus, memory_gib, tree_gib, free_gib, reserved_gib=0):
        """How many segments the host and its disk hold; each axis counts at the asked size of a segment, or at
        SEGMENT_CPUS and SEGMENT_MEMORY_GIB when none is asked."""
        per_cpus = SEGMENT_CPUS if self.segment_cpus is None else self.segment_cpus
        per_memory = SEGMENT_MEMORY_GIB if self.segment_memory_gib is None else self.segment_memory_gib
        return min(segment_count(cpus, memory_gib, per_cpus, per_memory), disk_count(tree_gib, free_gib, reserved_gib))

    def wanted(self, fit):
        """How many segments to deal the mutants into: the asked number, at most what fits."""
        return fit if self.segments is None else min(self.segments, fit)

    def segment(self, cpus, memory_gib, count, reserved=Reserve(0, 0)):
        """(cpus, memory GiB) of each of `count` segments: on each axis as asked, or an even share of what the host
        does not keep (memory at least half of SEGMENT_MEMORY_GIB), nor leaves a local check (`reserved`) that fits
        beside the segments' CPUs."""
        share_cpus = max(1.0, (cpus - HOST_CPUS) / count) if self.segment_cpus is None else self.segment_cpus
        kept = HOST_MEMORY_GIB + kept_beside(cpus, share_cpus * count, reserved)
        share_memory = (max(SEGMENT_MEMORY_GIB // 2, int((memory_gib - kept) / count))
                        if self.segment_memory_gib is None else self.segment_memory_gib)
        return share_cpus, share_memory


def container_options(name, role, *, network=False, cpus=None, memory_gib=None):
    """`docker run` options of a container of run `name`: named gyo-mut-<name>-<role> and labelled, so `clean` finds
    it; no network unless asked; capped at `cpus` and `memory_gib` when given."""
    options = ["--name", resource(name, role), "--label", f"{LABEL}={name}"]
    if not network:
        options += ["--network", "none"]
    if cpus is not None:
        options += ["--cpus", f"{cpus:.1f}"]
    if memory_gib is not None:
        options += ["--memory", f"{memory_gib}g"]
    return options


def group(mutant):
    """What a mutant's time depends on: its test executables, or the program its command runs."""
    if "command" in mutant:
        return "command:" + Path(mutant["command"][0]).name.strip("{}")
    return " + ".join([mutant["target"], *mutant.get("other_targets", ())])


# ---- reading a run ------------------------------------------------------------------------------------------------

def unstamped(text):
    """(time or None, line) for each line of a segment log."""
    for line in text.splitlines():
        match = STAMPED.match(line)
        if match:
            yield datetime.datetime.fromisoformat(match.group(1)), match.group(2)
        else:
            yield None, line


def read_run(ids, exit_code, text):
    """({id: outcome}, [problem]) of one run_mutations.py run over `ids`; the run counts only without problems."""
    wanted, outcomes, problems, total = set(ids), {}, [], None
    for _, line in unstamped(text):
        match = OUTCOME.match(line)
        if match and match.group(1) in wanted:
            if match.group(1) in outcomes:
                problems.append(f"{match.group(1)} reported twice")
            outcomes[match.group(1)] = match.group(2)
        elif TOTAL.match(line):
            total = TOTAL.match(line)
    if exit_code == 2:
        problems.append("a baseline failed, or the run was refused (exit 2)")
    missing = [i for i in ids if i not in outcomes]
    if missing:
        problems.append(f"no result for {len(missing)}: {' '.join(missing[:10])}")
    if total is None:
        problems.append("no 'X/Y killed' line: the run did not finish")
    else:
        killed, counted, skipped = int(total.group(1)), int(total.group(2)), int(total.group(3) or 0)
        if counted == 0 and skipped == 0:
            problems.append("0/0: nothing ran")
        lines = list(outcomes.values())
        if (killed, counted, skipped) != (lines.count("killed"), len(lines) - lines.count("skipped"),
                                          lines.count("skipped")):
            problems.append(f"'{total.group(0)}' disagrees with the per-mutant lines")
    return outcomes, problems


def durations(text):
    """{id: seconds} of the mutants that were built and checked, each from the result before it (or the run's first
    line). Skipped mutants are reported before the runner's baseline, so they do not move the start: the first timed
    mutant of a run carries the baseline."""
    seconds, previous = {}, None
    for time, line in unstamped(text):
        if time is None:
            continue
        match = OUTCOME.match(line)
        if previous is None:
            previous = time
        elif match and match.group(2) != "skipped":
            if match.group(2) in TIMED:
                seconds[match.group(1)] = (time - previous).total_seconds()
            previous = time
    return seconds


def counts(outcomes):
    """The tally of a run: total leaves skipped mutants out, as the runner does."""
    values = list(outcomes)
    tally = {"total": len(values) - values.count("skipped")}
    for outcome in ("killed", "survived", "wrong_failure", "stale"):
        tally[outcome] = values.count(outcome)
    for outcome in sorted(set(values) - {"killed", "survived", "wrong_failure", "stale"}):
        tally[outcome] = values.count(outcome)
    return tally


def judge(plan, run, records, logs):
    """The summary of a run: records[i] is segment i's segment.json (None when missing) and logs(i, name) the text of
    one of its logs. The run counts ("valid") only when every planned catalog of every segment ran at the planned head,
    every segment finished and every run reads without problems (read_run)."""
    summary = {key: plan[key] for key in ("name", "head", "base", "scope")}
    summary.update(run={key: run[key] for key in run if key != "segments"},
                   segments=[], outcomes={}, seconds={}, first={}, problems=[])
    # Which build of builds.json each catalog ran in (a plan from before builds were recorded: the test build).
    summary["builds"] = {catalog: plan.get("catalog_builds", {}).get(catalog, DEFAULT_BUILD)
                         for part in run["segments"] for catalog in sorted(part)}
    for index, part in enumerate(run["segments"]):
        record = records[index] or {"runs": []}
        entry = {"index": index, "head": record.get("head"), "finished": record.get("finished", False), "runs": []}
        if entry["head"] != plan["head"]:
            summary["problems"].append(f"seg{index}: head {entry['head']} is not {plan['head']}")
        if not entry["finished"]:
            summary["problems"].append(f"seg{index}: did not finish")
        for catalog, ids in part.items():
            ran = [r for r in record["runs"] if r["catalog"] == catalog]
            if sorted(i for r in ran for i in r["ids"]) != sorted(ids):
                summary["problems"].append(f"seg{index} {catalog}: its runs are not of its planned mutants, each once")
                continue
            for r in ran:
                text = logs(index, r["log"])
                outcomes, problems = read_run(r["ids"], r["exit"], text)
                summary["problems"] += [f"seg{index} {catalog} ({r['environment']}): {p}" for p in problems]
                summary["outcomes"].setdefault(catalog, {}).update(outcomes)
                seconds = durations(text)
                summary["seconds"].setdefault(catalog, {}).update(seconds)
                if seconds:
                    summary["first"].setdefault(catalog, []).append(next(iter(seconds)))
                entry["runs"].append({"catalog": catalog, "environment": r["environment"], "exit": r["exit"],
                                      "counts": counts(outcomes.values()), "problems": problems})
        summary["segments"].append(entry)
    summary["counts"] = counts(o for per in summary["outcomes"].values() for o in per.values())
    summary["valid"] = not summary["problems"]
    return summary


def group_means(plan, summary):
    """({group: mean seconds per mutant}, mean seconds of a run's first timed mutant): the first one of each run
    carries the runner's baseline, so it is kept apart."""
    times, firsts = {}, []
    for catalog, seconds in summary["seconds"].items():
        first = set(summary["first"].get(catalog, ()))
        for identifier, value in seconds.items():
            if identifier in first:
                firsts.append(value)
            else:
                times.setdefault(plan["groups"][catalog][identifier], []).append(value)
    return {g: sum(v) / len(v) for g, v in times.items()}, (sum(firsts) / len(firsts) if firsts else 0.0)


def classify(alone, at_base):
    """Where a mutant not killed in the whole run comes from, from its reruns alone at the head and alone at the base
    (None when the base has no such mutant, or one with other contents): killed when run alone ("killed-alone"), not
    killed the same way at the base ("base"), or this change ("this-change")."""
    if alone == "killed":
        return "killed-alone"
    if at_base is not None and at_base == alone:
        return "base"
    return "this-change"


def comparable_at_base(failing, head_by_id, base_by_id, head_builds, base_builds):
    """{catalog: ids} of the failing mutants worth rerunning at the base: the base has each with the same contents, in a
    catalog run in the same build there; a catalog that moved to another build compares with nothing, since its
    mutants would run in the other build at the base and survive for that reason alone."""
    return {c: [i for i in per if head_builds.get(c) == base_builds.get(c)
                and base_by_id.get(c, {}).get(i) == head_by_id[c][i]] for c, per in failing.items()}


def estimate(seconds, sizes, segments, contention, baseline=0.0, runs=0):
    """Seconds a plan takes: each group's mean time per mutant times its mutants, plus `runs` runner baselines of
    `baseline` seconds, shared by the segments and slowed by `contention`; a group the sample has no time for takes
    the slowest sampled one."""
    slowest = max(seconds.values())
    work = sum(size * seconds.get(name, slowest) for name, size in sizes.items()) + baseline * runs
    return work / segments * contention


# ---- local state ----------------------------------------------------------------------------------------------------

def run(command, **options):
    print("$ " + " ".join(command), flush=True)
    return subprocess.run(command, check=True, **options)


def output(command):
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True).stdout.strip()


def git(*arguments, root=REPOSITORY):
    return output(["git", "-C", str(root), *arguments])


def evidence_root():
    common = Path(git("rev-parse", "--path-format=absolute", "--git-common-dir"))
    return common.parent / "build" / "evidence"


def builds_of(head, catalog_builds, by_id):
    """[{name, preset, cache, targets}] the seed builds for the selected catalogs, from the builds.json of the tested
    commit: test whole (its catalogs name every kind of check), any other build only for its mutants' targets when
    every one of them names its target."""
    try:
        known = json.loads(git("show", f"{head}:{BUILDS}"))["builds"]
    except subprocess.CalledProcessError:
        known = {DEFAULT_BUILD: {"preset": DEFAULT_BUILD, "cache": {}}}
    names = sorted(set(catalog_builds.values()) | {DEFAULT_BUILD}, key=lambda name: (name != DEFAULT_BUILD, name))
    unknown = [name for name in names if name not in known]
    if unknown:
        raise SystemExit(f"catalogs ask for builds that {BUILDS} at {head[:9]} does not name: {', '.join(unknown)}")
    builds = []
    for name in names:
        mutants = [by_id[c][i] for c, build in catalog_builds.items() if build == name for i in by_id[c]]
        # None builds the whole tree: the test build, or a build one of whose mutants runs a command without naming
        # the target it needs.
        targets = None if name == DEFAULT_BUILD or any("target" not in m for m in mutants) else sorted(
            {m["target"] for m in mutants})
        builds.append({"name": name, "preset": known[name]["preset"], "cache": known[name]["cache"], "targets": targets})
    return builds


def sha256(data):
    return hashlib.sha256(data).hexdigest()


class State:
    """A name's files: plan.json (what to run), run.json (how start ran it), summary.json, classification.json."""

    def __init__(self, root, name):
        self.root, self.name, self.directory = Path(root), name, Path(root) / name

    def load(self, file):
        return json.loads((self.directory / file).read_text(encoding="utf-8"))

    def save(self, file, data):
        self.directory.mkdir(parents=True, exist_ok=True)
        (self.directory / file).write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def catalogs_with(commit, generated=None):
    """catalogs_at(commit, builds=True) with a plan's generated catalogs ({path: catalog}) added."""
    found, asked = catalogs_at(commit, builds=True)
    for path, catalog in (generated or {}).items():
        found[path], asked[path] = catalog["mutants"], catalog.get("build", DEFAULT_BUILD)
    return found, asked


def change_selection(head, base, change):
    """The scope "change": selection.py's choice of base..head for the Linux containers ({catalog: ids}, the
    generated catalog under GENERATED), the generated catalogs and the Selection; change holds build_dir, cmake,
    clauses and ledger_root."""
    # Imported here: a container gets this file and catalogs.py, and the plan, the one step that selects, runs on the
    # host.
    import selection as chooser
    try:
        chosen = chooser.select_change(REPOSITORY, base, head, change["build_dir"], change["cmake"],
                                       clauses=change["clauses"], platform="linux",
                                       ledger_root=change["ledger_root"])
    except chooser.Unresolved as error:
        raise SystemExit("the selection cannot be made:\n  " + "\n  ".join(error.messages))
    run = {GENERATED if c == chooser.AUTO else c: ids for c, ids in chosen.run.items()}
    generated = {GENERATED: chosen.auto} if chosen.auto["mutants"] else {}
    return run, generated, chosen


def make_plan(state, head, base, scope, only=None, change=None, generated=None):
    """Write the plan of `state`: the selected mutants of `head` against `base`, kept to `only` ({catalog: ids})
    when given; the scope "change" selects with selection.py (change: its options, change_selection), and a rerun
    of a plan passes on the plan's generated catalogs."""
    head = git("rev-parse", "--verify", head + "^{commit}")
    base = git("rev-parse", "--verify", base + "^{commit}")
    branch = git("rev-parse", "--abbrev-ref", "HEAD")
    branch = "detached" if branch == "HEAD" else branch
    chosen = None
    if scope == "change":
        selection, generated, chosen = change_selection(
            head, base, {**change, "ledger_root": state.root / "mutation-history"})
    at_head, catalog_builds = catalogs_with(head, generated)
    own = sorted(c for c, mutants in at_head.items() if own_runner(mutants))
    at_head = {c: mutants for c, mutants in at_head.items() if c not in own}
    if scope != "change":
        changed = set(git("diff", "--name-only", base, head).splitlines())
        selection = select(at_head, catalogs_at(base), changed, scope)
    if only is not None:
        selection = {c: [i for i in ids if i in only.get(c, ())] for c, ids in selection.items()}
        selection = {c: ids for c, ids in selection.items() if ids}
    by_id = {c: {m["id"]: m for m in at_head[c]} for c in selection}
    not_on_linux = {c: [i for i in ids if by_id[c][i].get("platforms")
                        and not any(p.startswith("linux") for p in by_id[c][i]["platforms"])]
                    for c, ids in selection.items()}
    catalog_builds = {c: catalog_builds[c] for c in selection}
    plan = {"name": state.name, "head": head, "base": base, "scope": scope, "selection": selection,
            "branch": branch, "catalog_builds": catalog_builds, "builds": builds_of(head, catalog_builds, by_id),
            "groups": {c: {i: group(by_id[c][i]) for i in ids} for c, ids in selection.items()},
            "files": {c: {i: by_id[c][i].get("file", "") for i in ids} for c, ids in selection.items()},
            "seconds": expected_seconds(state.root, at_head, selection),
            "not_on_linux": {c: ids for c, ids in not_on_linux.items() if ids},
            "own_runner": own, "generated": {c: g for c, g in (generated or {}).items() if c in selection}}
    if chosen is not None:
        plan["change"] = chosen.to_json()
    state.save("plan.json", plan)
    size = sum(len(ids) for ids in selection.values())
    print(f"{state.name}: {size} mutants in {len(selection)} catalogs ({scope}, {base[:9]}..{head[:9]})")
    if chosen is not None:
        print("\n".join("  " + line for line in chosen.summary()))
    if chosen is None:
        for catalog in own:
            print(f"  run by its own runner, not here: {catalog}")
    for catalog, ids in sorted(selection.items()):
        print(f"  {catalog}: {len(ids)}")
    for catalog, ids in plan["not_on_linux"].items():
        print(f"  not on Linux, run them on their platform: {catalog}: {' '.join(ids)}")
    return plan


PLAN_CPUS, PLAN_MEMORY_GIB = 2, 4
AT = WORK.as_posix()  # as the container writes it, whatever plans
ONLY_FILE = "only.txt"  # the --only-file's name in the evidence sent to it
# plan_in_container's container: the evidence comes in on stdin and the plan goes out on stdout, everything else to
# stderr; "$@" is the plan's own options.
PLAN_SCRIPT = f"""set -eu
mkdir -p "$HOME" {AT}/evidence
tar -x -C {AT}/evidence
{{
git clone --quiet "$REPOSITORY" {AT}/src
cd {AT}/src
git cat-file -e "$HEAD^{{commit}}" 2>/dev/null || git fetch --quiet origin "$HEAD"
if [ -n "$BRANCH" ]; then git checkout --quiet -B "$BRANCH" "$HEAD"; else git checkout --quiet --detach "$HEAD"; fi
cmake --preset {DEFAULT_BUILD} -B {build_dir(DEFAULT_BUILD)} > {AT}/configure.log 2>&1 || {{ tail -40 {AT}/configure.log; exit 5; }}
python3 -B tests/common/mutation/container_run.py --evidence {AT}/evidence plan "$@"
}} >&2
cat "{AT}/evidence/$NAME/plan.json"
"""


def earlier_runs(root, only_file=None):
    """A tar of what a plan reads of the evidence `root` (the ledgers and the runs' summaries), and the --only-file."""
    stream = io.BytesIO()
    with tarfile.open(fileobj=stream, mode="w") as archive:
        for path in (*root.glob("mutation-history/**/*.jsonl"), *root.glob("*/summary.json")):
            archive.add(path, path.relative_to(root).as_posix())
        if only_file:
            archive.add(only_file, ONLY_FILE)
    return stream.getvalue()


def plan_in_container(docker, state, head, base, clauses, only_file, repository_url):
    """The scope "change"'s plan made in a container on the Docker host, for a machine that cannot configure the build:
    the pushed head is cloned and configured there, and its own container_run.py plans it from this machine's earlier
    runs. Only plan.json comes back; the container is gone after it."""
    head, base = (git("rev-parse", "--verify", commit + "^{commit}") for commit in (head, base))
    branch = git("rev-parse", "--abbrev-ref", "HEAD")
    image, _ = docker.image(DOCKERFILE.read_bytes())
    variables = {"HOME": f"{AT}/home", "REPOSITORY": repository_url, "HEAD": head, "NAME": state.name,
                 "BRANCH": "" if branch == "HEAD" else branch}
    options = ["--name", state.name, "--head", head, "--base", base, "--scope", "change",
               *(part for clause in clauses for part in ("--clause", clause)),
               *(["--only-file", f"{AT}/evidence/{ONLY_FILE}"] if only_file else [])]
    # --init: PID 1 takes the signal that stops the client; the shell would not, and would run on after it.
    done = docker.run("run", "--rm", "-i", "--init",
                      *container_options(state.name, "plan", network=True, cpus=PLAN_CPUS, memory_gib=PLAN_MEMORY_GIB),
                      *(part for name, value in variables.items() for part in ("-e", f"{name}={value}")),
                      image, "sh", "-c", PLAN_SCRIPT, "sh", *options,
                      input=earlier_runs(state.root, only_file), stdout=subprocess.PIPE)
    state.save("plan.json", json.loads(done.stdout))


# ---- Docker -------------------------------------------------------------------------------------------------------

class Docker:
    def __init__(self, context):
        self.context = context

    def command(self, *arguments):
        return ["docker", "--context", self.context, *arguments]

    def run(self, *arguments, **options):
        return run(self.command(*arguments), **options)

    def output(self, *arguments):
        return output(self.command(*arguments))

    def succeeds(self, *arguments):
        """Whether a command exits 0; its output is not kept."""
        return subprocess.run(self.command(*arguments), stdout=subprocess.DEVNULL,
                              stderr=subprocess.DEVNULL).returncode == 0

    def image(self, dockerfile):
        """The image of a Dockerfile, built on the host from stdin (no build context) when missing."""
        tag = "gyo-linux-toolchain:df-" + sha256(dockerfile)[:12]
        if not self.succeeds("image", "inspect", tag):
            self.run("build", "-t", tag, "-", input=dockerfile)
        return tag, self.output("image", "inspect", "--format", "{{.Id}}", tag)

    def labelled(self, kind, name):
        listing = ("ps", "-a") if kind == "container" else ("volume", "ls")
        return self.output(*listing, "--filter", f"label={LABEL}={name}", "--format",
                           "{{.Names}}" if kind == "container" else "{{.Name}}").split()

    def put(self, name, volume, image, path, data):
        """Write bytes into a volume through a container's stdin (no host path is mounted)."""
        self.run("run", "--rm", "-i", *container_options(name, "put"), "-v", f"{volume}:/work", image, "sh", "-c",
                 f'mkdir -p "$(dirname {path})" && cat > {path}', input=data)

    def fetch(self, container, path, destination):
        """Unpack a container's directory into a local one from `docker cp`'s tar stream."""
        stream = subprocess.run(self.command("cp", f"{container}:{path}", "-"), check=True,
                                stdout=subprocess.PIPE).stdout
        destination.mkdir(parents=True, exist_ok=True)
        with tarfile.open(fileobj=io.BytesIO(stream)) as archive:
            archive.extractall(destination, filter="data")


def resource(name, part):
    """The name of a container or volume of run `name`: segment `part`'s container and volume, or a helper's (seed,
    probe, put, copy-<index>)."""
    return f"gyo-mut-{name}-{part}"


def start(docker, state, limits, repository_url):
    plan = state.load("plan.json")
    if docker.labelled("container", state.name) or docker.labelled("volume", state.name):
        raise SystemExit(f"{state.name} already has containers or volumes on {docker.context}; clean it first")
    cpus, memory_gib = docker.output("info", "--format", "{{.NCPU}} {{.MemTotal}}").split()
    cpus, memory_gib = int(cpus), int(memory_gib) / 2**30
    dockerfile, tool = DOCKERFILE.read_bytes(), Path(__file__).read_bytes()
    image, image_id = docker.image(dockerfile)
    label = f"{LABEL}={state.name}"
    reserved, cache = host_settings()
    environment = ["-e", "GOTOOLCHAIN=local", "-e", "HOME=/work/home", *cache.docker_options]
    seed_volume = resource(state.name, 0)
    # A plan from before builds were recorded built the test build only.
    builds = plan.get("builds") or [{"name": DEFAULT_BUILD, "preset": DEFAULT_BUILD, "cache": {}, "targets": None}]
    task = {"head": plan["head"], "repository": repository_url, "builds": builds, "configure": cache.configure_arguments,
            "catalog_builds": plan.get("catalog_builds", {}), "generated": plan.get("generated", {})}
    docker.run("volume", "create", "--label", cache.label, cache.volume, stdout=subprocess.DEVNULL)
    seed_jobs, seed_cpus, seed_memory = limits.seed(cpus, memory_gib, reserved)
    docker.run("volume", "create", "--label", label, seed_volume, stdout=subprocess.DEVNULL)
    docker.put(state.name, seed_volume, image, TOOL, tool)
    docker.put(state.name, seed_volume, image, Path(TOOL).with_name(CATALOGS.name).as_posix(), CATALOGS.read_bytes())
    docker.put(state.name, seed_volume, image, "/work/tool/run.json", json.dumps(task).encode())
    # The seed clones the repository, so it is the one container with a network.
    docker.run("run", "--rm", *container_options(state.name, "seed", network=True, cpus=seed_cpus, memory_gib=seed_memory),
               "-v", f"{seed_volume}:/work", *environment, "-e", f"CMAKE_BUILD_PARALLEL_LEVEL={seed_jobs}",
               image, "python3", "-B", TOOL, "seed")
    tree_kib, free_kib = map(int, docker.output(
        "run", "--rm", *container_options(state.name, "probe"), "-v", f"{seed_volume}:/work", image, "sh", "-c",
        "du -sk /work | cut -f1; df -k --output=avail /work | tail -1").split())
    tree_gib, free_gib = tree_kib / 2**20, free_kib / 2**20
    fit = limits.fit(cpus, memory_gib, tree_gib, free_gib, cache.max_gib)
    parts = split(plan["selection"], limits.wanted(fit), plan.get("files"), plan.get("seconds"))
    share_cpus, share_memory = limits.segment(cpus, memory_gib, len(parts), reserved)
    run_record = {"context": docker.context, "repository": repository_url, "image": image, "image_id": image_id,
                  "dockerfile_sha256": sha256(dockerfile), "tool_sha256": sha256(tool),
                  "host": {"cpus": cpus, "memory_gib": round(memory_gib, 1), "tree_gib": round(tree_gib, 1),
                           "free_gib_after_seed": round(free_gib, 1)},
                  "seed": {"jobs": seed_jobs, "cpus": seed_cpus, "memory_gib": seed_memory},
                  "per_segment": {"cpus": round(share_cpus, 1), "memory_gib": share_memory}, "segments": parts}
    state.save("run.json", run_record)
    print(f"{state.name}: {len(parts)} segments (asked {limits.segments}, fit {fit}) of {share_cpus:.1f} CPUs and "
          f"{share_memory} GiB on {cpus} CPUs, {memory_gib:.1f} GiB, built tree {tree_gib:.1f} GiB, "
          f"{free_gib:.1f} GiB free")
    docker.put(state.name, seed_volume, image, "/work/tool/run.json",
               json.dumps({**task, "segments": parts}).encode())
    for index in range(1, len(parts)):
        docker.run("volume", "create", "--label", label, resource(state.name, index), stdout=subprocess.DEVNULL)
        docker.run("run", "--rm", *container_options(state.name, f"copy-{index}"), "-v", f"{seed_volume}:/from:ro",
                   "-v", f"{resource(state.name, index)}:/to", image, "cp", "-a", "/from/.", "/to/")
    for index in range(len(parts)):
        # --init: a process that reaps and forwards signals is PID 1, not the segment (nor an xvfb-run under it).
        docker.run("run", "-d", "--init", *container_options(state.name, index, cpus=share_cpus, memory_gib=share_memory),
                   "-v", f"{resource(state.name, index)}:/work", *environment,
                   # A segment only reads the cache: its objects are of mutated sources nobody builds again, and
                   # written they would push the seed's out of the capped cache.
                   "-e", "CCACHE_READONLY=1",
                   "-e", f"CMAKE_BUILD_PARALLEL_LEVEL={math.ceil(share_cpus)}", image,
                   "python3", "-B", TOOL, "segment", "--index", str(index),
                   stdout=subprocess.DEVNULL)
    print(f"{state.name}: started; `wait` blocks until they stop, then `collect`")


def wait(docker, state, timeout_hours=None):
    """Block until every segment has stopped; past `timeout_hours`, stop them (collect then finds them unfinished)."""
    names = [resource(state.name, i) for i in range(len(state.load("run.json")["segments"]))]
    try:
        docker.run("wait", *names, timeout=None if timeout_hours is None else timeout_hours * 3600)
    except subprocess.TimeoutExpired:
        docker.run("stop", *names, stdout=subprocess.DEVNULL)
        raise SystemExit(f"{state.name}: segments still running after {timeout_hours} h, stopped; `collect` reports "
                         f"them as not finished")


def collect(docker, state):
    plan, run_record = state.load("plan.json"), state.load("run.json")
    docker.fetch(resource(state.name, 0), "/work/seed", state.directory / "seed")
    records = []
    for index in range(len(run_record["segments"])):
        docker.fetch(resource(state.name, index), "/work/out", state.directory / f"seg{index}")
        path = state.directory / f"seg{index}" / "out" / "segment.json"
        records.append(json.loads(path.read_text(encoding="utf-8")) if path.exists() else None)

    def logs(index, name):
        return (state.directory / f"seg{index}" / "out" / name).read_text(encoding="utf-8", errors="replace")

    summary = judge(plan, run_record, records, logs)
    summary["ledger"] = gather_ledger(state, plan, records)
    summary["stages"] = stages(summary["ledger"])
    versions = state.directory / "seed" / "seed" / "versions.json"
    summary["versions"] = json.loads(versions.read_text(encoding="utf-8")) if versions.exists() else None
    state.save("summary.json", summary)
    text = summary_text(plan, summary)
    (state.directory / "summary.txt").write_text(text, encoding="utf-8")
    print(text, end="")
    return summary


def gather_ledger(state, plan, records):
    """Put the segments' ledgers together, segment by segment, in <evidence>/mutation-history/<branch>/<name>.jsonl
    (v8-arch-gyo2-harness-mutation-ledger 4.3), and return that path; None when no segment kept one (a commit whose
    runner keeps none)."""
    parts = [state.directory / f"seg{index}" / "out" / r["ledger"]
             for index, record in enumerate(records) if record for r in record["runs"] if r.get("ledger")]
    parts = [part for part in parts if part.exists()]
    if not parts:
        return None
    path = state.root / "mutation-history" / plan.get("branch", "detached") / f"{state.name}.jsonl"
    try:
        path.parent.mkdir(parents=True, exist_ok=True)
        # A segment that was stopped can end inside a line, which must not take the next segment's first one with it.
        texts = [part.read_text(encoding="utf-8") for part in parts]
        path.write_text("".join(text.removesuffix("\n") + "\n" for text in texts if text), encoding="utf-8")
    except OSError as error:
        # The ledger counts and never decides: the judgement is written without it.
        print(f"ledger: cannot write {path} ({error}); this run is not recorded")
        return None
    return path.as_posix()


def stages(path):
    """{step: how many mutants it killed} of a ledger, for the mutants checked in steps ("stage"), by its lines that can
    be read: it never decides."""
    import ledger  # as in measured
    records = ledger.readable_lines(path) if path else ()
    return dict(collections.Counter(r["stage"] for r in records if r.get("stage") and r.get("outcome") == "killed"))


def summary_text(plan, summary):
    lines = [f"{summary['name']}: head {summary['head']}, base {summary['base']}, scope {summary['scope']}",
             f"run {summary['run']}", f"toolchain {summary['versions']}",
             "VALID" if summary["valid"] else "NOT VALID: " + "; ".join(summary["problems"]),
             "counts " + ", ".join(f"{k} {v}" for k, v in summary["counts"].items())]
    for entry in summary["segments"]:
        for r in entry["runs"]:
            lines.append(f"seg{entry['index']} {r['catalog']} ({r['environment']}): exit {r['exit']}, "
                         + ", ".join(f"{k} {v}" for k, v in r["counts"].items()))
    for catalog, outcomes in sorted(summary["outcomes"].items()):
        for identifier, outcome in sorted(outcomes.items()):
            if outcome != "killed":
                lines.append(f"{outcome}: {catalog} {identifier}")
    for catalog, ids in plan["not_on_linux"].items():
        lines.append(f"not on Linux (run on their platform): {catalog}: {' '.join(ids)}")
    if summary.get("stages"):
        # Imported here as ledger is above: a container never writes this text and does not get the runner's module.
        from run_mutations import killed_at
        lines.append(killed_at(summary["stages"]))
    means, first = group_means(plan, summary)
    lines.append("seconds per mutant: " + ", ".join(f"{g} {s:.0f}" for g, s in sorted(means.items()))
                 + f"; first of a run (with the baseline) {first:.0f}")
    return "\n".join(lines) + "\n"


def classify_run(docker, state, limits, repository_url, timeout_hours=None):
    """Rerun the mutants not killed, alone at the head and alone at the base (only those the base has with the same
    contents), and classify each; the reruns' containers and volumes are removed afterwards."""
    summary = state.load("summary.json")
    if not summary["valid"]:
        raise SystemExit(f"{state.name}: the run does not count, nothing to classify")
    plan = state.load("plan.json")
    failing = {c: {i: o for i, o in per.items() if o not in NOT_FAILURES} for c, per in summary["outcomes"].items()}
    failing = {c: per for c, per in failing.items() if per}
    (at_head, head_builds), (at_base, base_builds) = catalogs_with(plan["head"], plan.get("generated")), catalogs_at(
        plan["base"], True)
    head_by_id = {c: {m["id"]: m for m in at_head[c]} for c in failing}
    base_by_id = {c: {m["id"]: m for m in at_base.get(c, [])} for c in failing}
    same_at_base = comparable_at_base(failing, head_by_id, base_by_id, head_builds, base_builds)
    results = {suffix: {} for suffix in RERUNS}
    for suffix, commit, only in (("alone", plan["head"], {c: list(per) for c, per in failing.items()}),
                                 ("base", plan["base"], same_at_base)):
        if not any(only.values()):
            continue
        sub = State(state.root, f"{state.name}-{suffix}")
        clean(docker, sub.name)
        make_plan(sub, commit, plan["base"], "all", only, generated=plan.get("generated"))
        try:
            start(docker, sub, dataclasses.replace(limits, segments=1), repository_url)
            wait(docker, sub, timeout_hours)
            sub_summary = collect(docker, sub)
        finally:
            clean(docker, sub.name)
        if not sub_summary["valid"]:
            raise SystemExit(f"{sub.name}: the rerun does not count")
        results[suffix] = sub_summary["outcomes"]
    rows = []
    for catalog, per in sorted(failing.items()):
        for identifier, outcome in sorted(per.items()):
            alone = results["alone"].get(catalog, {}).get(identifier)
            at_base_outcome = results["base"].get(catalog, {}).get(identifier)
            rows.append({"catalog": catalog, "id": identifier, "head": outcome, "alone": alone,
                         "base": at_base_outcome, "class": classify(alone, at_base_outcome)})
    state.save("classification.json", rows)
    text = "".join(f"{r['class']}: {r['catalog']} {r['id']} (whole run {r['head']}, alone {r['alone']}, "
                   f"base {r['base'] or 'absent or changed'})\n" for r in rows) or "every mutant was killed\n"
    (state.directory / "classification.txt").write_text(text, encoding="utf-8")
    print(text, end="")


def clean(docker, name):
    for label in (name, *(f"{name}-{suffix}" for suffix in RERUNS)):
        containers, volumes = docker.labelled("container", label), docker.labelled("volume", label)
        if containers:
            docker.run("rm", "-f", *containers, stdout=subprocess.DEVNULL)
        if volumes:
            docker.run("volume", "rm", *volumes, stdout=subprocess.DEVNULL)


# ---- inside the containers ----------------------------------------------------------------------------------------

def stamp():
    return datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None).isoformat(timespec="seconds") + "Z"


def logged(command, log, cwd):
    with open(log, "w", encoding="utf-8") as file:
        done = subprocess.run(command, cwd=cwd, stdout=file, stderr=subprocess.STDOUT)
    if done.returncode != 0:
        print(Path(log).read_text(encoding="utf-8", errors="replace")[-4000:])
        raise SystemExit(f"{' '.join(command)}: exit {done.returncode} (log {log})")


def first_line(command):
    """The first line a command prints, or what kept it from printing one."""
    try:
        lines = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True).stdout
    except OSError as error:
        return f"unavailable ({error})"
    return lines.splitlines()[0] if lines else "unavailable (no output)"


def seed():
    task = json.loads((WORK / "tool" / "run.json").read_text(encoding="utf-8"))
    source, logs = WORK / "src", WORK / "seed"
    logs.mkdir(exist_ok=True)
    print(f"[{stamp()}] clone {task['head']}", flush=True)
    subprocess.run(["git", "clone", "--quiet", task["repository"], str(source)], check=True)
    if subprocess.run(["git", "-C", str(source), "cat-file", "-e", task["head"] + "^{commit}"]).returncode != 0:
        subprocess.run(["git", "-C", str(source), "fetch", "--quiet", "origin", task["head"]], check=True)
    subprocess.run(["git", "-C", str(source), "-c", "advice.detachedHead=false", "checkout", "--quiet", "--detach",
                    task["head"]], check=True)
    # The plan's generated mutants, a catalog the segments run like any other (untracked, under build/).
    for path, catalog in task.get("generated", {}).items():
        (source / path).parent.mkdir(parents=True, exist_ok=True)
        (source / path).write_text(json.dumps(catalog, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    for build in task["builds"]:
        directory = build_dir(build["name"])
        cache = [f"-D{name}={value}" for name, value in build["cache"].items()]
        print(f"[{stamp()}] configure {build['name']}", flush=True)
        logged(["cmake", "--preset", build["preset"], "-B", directory, *cache, *task.get("configure", [])],
               logs / f"configure-{build['name']}.log", source)
        print(f"[{stamp()}] build {build['name']}", flush=True)
        targets = [] if build["targets"] is None else ["--target", *build["targets"]]
        logged(["cmake", "--build", directory, *targets], logs / f"build-{build['name']}.log", source)
    versions = {name: first_line(command) for name, command in (
        ("cxx", [os.environ.get("CXX", "c++"), "--version"]), ("cmake", ["cmake", "--version"]),
        ("ccache", ["ccache", "--version"]),
        ("ninja", ["ninja", "--version"]), ("python", [sys.executable, "--version"]), ("go", ["go", "version"]),
        ("head", ["git", "-C", str(source), "rev-parse", "HEAD"]))}
    (logs / "versions.json").write_text(json.dumps(versions, indent=2) + "\n", encoding="utf-8")
    print(f"[{stamp()}] built {versions}", flush=True)


def gpu_environment(icd_directory, runtime_directory):
    """What the L1 Linux GPU step sets for the tests: SDL on X11 (Xvfb) without audio, and Mesa's Lavapipe as the
    only Vulkan driver, found as the one lvp ICD of `icd_directory`."""
    icds = sorted(Path(icd_directory).glob("lvp_icd*.json"))
    if len(icds) != 1:
        raise SystemExit(f"expected exactly one Mesa Lavapipe ICD in {icd_directory}, found {len(icds)}")
    return {"SDL_VIDEODRIVER": "x11", "SDL_AUDIODRIVER": "dummy", "VK_DRIVER_FILES": str(icds[0]),
            "VK_ICD_FILENAMES": str(icds[0]), "XDG_RUNTIME_DIR": str(runtime_directory)}


def runner_command(catalog, ids, gpu, directory, ledger=None):
    """One run_mutations.py run over `ids` of `catalog`, keeping its ledger in `ledger` when given; for the GPU step
    under its own Xvfb (xvfb-run is a child of the segment, never PID 1). -u: the runner's lines come as they are
    printed, so each one's time stamp is when it was printed."""
    display = ["xvfb-run", "-a", "-s", SCREEN] if gpu else []
    return [*display, sys.executable, "-B", "-u", "tests/common/mutation/run_mutations.py",
            "--build-dir", directory, "--catalog", catalog, *(["--ledger", str(ledger)] if ledger else []),
            "--only", *ids]


def keeps_ledger(source):
    """Whether the checkout's run_mutations.py takes --ledger: a commit from before the ledger (a base rerun) runs
    without one."""
    done = subprocess.run([sys.executable, "-B", "tests/common/mutation/run_mutations.py", "--help"], cwd=source,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    return "--ledger" in done.stdout


def labels(test):
    """The labels of a test of `ctest --show-only=json-v1`."""
    return next((p["value"] for p in test.get("properties", []) if p["name"] == "LABELS"), [])


def checked_tests(mutant, tests_of):
    """The CTest tests a mutant's check repeats: those it runs through ctest (-R), or the tests of the doctest
    executable it runs whose cases meet its own. tests_of(directory) lists the tests of a build directory ("{build}"
    stands for the build tree) as `ctest --show-only=json-v1` does. A check that runs a script runs the tests of the
    first executable ({exe:NAME}) it names, with the arguments after it; one that names none repeats no test. The
    commands of "then" and the executables of "other_targets" are checks too."""
    checks = ([{"command": command} for command in (mutant["command"], *mutant["then"])] if mutant.get("then") else
              [{"target": name} for name in (mutant["target"], *mutant["other_targets"])] if mutant.get("other_targets")
              else [])
    if checks:
        found = [t for check in checks for t in checked_tests(check, tests_of)]
        return [t for n, t in enumerate(found) if t not in found[:n]]
    command = mutant.get("command")
    if command and command[0] == "ctest":
        directory = command[command.index("--test-dir") + 1] if "--test-dir" in command else "."
        pattern = command[command.index("-R") + 1] if "-R" in command else ""
        return [t for t in tests_of(directory) if re.search(pattern, t["name"])]
    if command:
        named = [n for n, part in enumerate(command) if part.startswith("{exe:") and part.endswith("}")]
        if not named:
            return []
        executable, filters = command[named[0]][len("{exe:"):-1], doctest_filters_of(command[named[0] + 1:])
    else:
        executable, filters = mutant["target"], doctest_filters(mutant.get("cases", "")) or None

    def meets(test):
        if "command" not in test or Path(test["command"][0]).stem != executable:
            return False
        theirs = doctest_filters_of(test["command"][1:])
        return filters is None or theirs is None or any(overlap(a, b) for a in filters for b in theirs)

    return [t for t in tests_of("{build}") if meets(t)]


def steps(ids, checked):
    """[(gpu, ids)]: `ids` split by the L1 Linux step that runs the tests each one's check repeats (checked[id], the
    GPU step when one of them is labelled gpu), the CPU step's first, none empty."""
    gpu = {i for i in ids if any(re.search(GPU_LABEL, label) for t in checked[i] for label in labels(t))}
    by_step = ((False, [i for i in ids if i not in gpu]), (True, [i for i in ids if i in gpu]))
    return [(on_gpu, part) for on_gpu, part in by_step if part]


def ctest_listing(source, build, directory):
    """The tests of a build directory ("{build}" for `build`, the catalog's build tree) as `ctest --show-only=json-v1`
    lists them; a listing that fails stops the segment, which then does not finish."""
    command = ["ctest", "--test-dir", directory.replace("{build}", build), "--show-only=json-v1"]
    listed = subprocess.run(command, cwd=source, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if listed.returncode != 0:
        raise SystemExit(f"{' '.join(command)}: exit {listed.returncode}\n{listed.stdout[-2000:]}")
    return json.loads(listed.stdout).get("tests", [])


def segment(index):
    task = json.loads((WORK / "tool" / "run.json").read_text(encoding="utf-8"))
    source, out = WORK / "src", WORK / "out"
    runtime = WORK / "xdg-runtime"
    runtime.mkdir(mode=0o700, exist_ok=True)
    out.mkdir(exist_ok=True)
    head = subprocess.run(["git", "-C", str(source), "rev-parse", "HEAD"], stdout=subprocess.PIPE,
                          text=True).stdout.strip()
    builds = task.get("catalog_builds", {})
    record = {"index": index, "head": head, "runs": [], "finished": False}
    # One listing per build tree and test directory, shared by the catalogs of one build.
    listing = functools.cache(functools.partial(ctest_listing, source))
    ledgers = keeps_ledger(source)
    for catalog, ids in task["segments"][index].items():
        mutants = {m["id"]: m for m in json.loads((source / catalog).read_text(encoding="utf-8"))["mutants"]}
        directory = build_dir(builds.get(catalog, DEFAULT_BUILD))
        tests_of = functools.partial(listing, directory)
        checked = {i: checked_tests(mutants[i], tests_of) for i in ids}
        for gpu, part in steps(ids, checked):
            environment = "gpu" if gpu else "cpu"
            log = re.sub(r"[^A-Za-z0-9]+", "_", catalog) + f"_{environment}.log"
            # Which CTest tests decided each mutant's step (none: a script, or no test runs its executable).
            ledger = log[:-len(".log")] + ".jsonl" if ledgers else None
            entry = {"catalog": catalog, "environment": environment, "ids": part, "log": log, "ledger": ledger,
                     "start": stamp(), "tests": {i: [t["name"] for t in checked[i]] for i in part}}
            variables = {**os.environ, **(gpu_environment(ICD_DIRECTORY, runtime) if gpu else {})}
            with open(out / log, "w", encoding="utf-8") as file:
                file.write(f"[{stamp()}] started {catalog} ({len(part)} mutants, {environment} step)\n")
                runner = subprocess.Popen(runner_command(catalog, part, gpu, directory, ledger and out / ledger),
                                          cwd=source, env=variables,
                                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                          errors="replace")
                for line in runner.stdout:
                    file.write(f"[{stamp()}] {line}")
                    file.flush()
                entry["exit"] = runner.wait()
            entry["end"] = stamp()
            record["runs"].append(entry)
            (out / "segment.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    record["finished"] = True
    (out / "segment.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")


# ---- command line -------------------------------------------------------------------------------------------------

def read_only_file(path):
    """{catalog: {id}} from a file of 'catalog id' lines."""
    only = {}
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        if line.strip():
            catalog, identifier = line.split()
            only.setdefault(catalog, set()).add(identifier)
    return only


def limits_of(args):
    return Limits(seed_jobs=args.seed_jobs, seed_cpus=args.seed_cpus, seed_memory_gib=args.seed_memory,
                  segment_cpus=args.segment_cpus, segment_memory_gib=args.segment_memory)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--context", default="gyo-linux")
    parser.add_argument("--evidence", help="where <name>/ goes (default: build/evidence of the main checkout)")
    parser.add_argument("--repository-url", default=REPOSITORY_URL, help="what the containers clone")
    commands = parser.add_subparsers(dest="command", required=True)
    plan = commands.add_parser("plan")
    plan.add_argument("--head", required=True)
    plan.add_argument("--base", help="default: the merge base of --head and --base-ref")
    plan.add_argument("--base-ref", help="default: origin's default branch (refs/remotes/origin/HEAD); none set is an "
                                         "error")
    plan.add_argument("--scope", choices=SCOPES, default="change")
    plan.add_argument("--build-dir", default=f"build/target/_build/{DEFAULT_BUILD}",
                      help="change: a build directory of this checkout configured at --head (the CMake File API)")
    plan.add_argument("--cmake", default="cmake", help="change: the cmake that configured --build-dir")
    selection_arguments(plan)
    plan.add_argument("--only-file", help="a file of 'catalog id' lines: keep only these of the selection")
    plan.add_argument("--in-container", action="store_true",
                      help="change: configure and plan the pushed head in a container on the Docker host "
                           "(--build-dir and --cmake are not used)")
    limits = argparse.ArgumentParser(add_help=False)
    limits.add_argument("--seed-jobs", type=int, help="the seed's build jobs (default: its --cpus)")
    limits.add_argument("--seed-cpus", type=float,
                        help="the seed container's --cpus (default: the host's CPUs less the local check's)")
    limits.add_argument("--seed-memory", type=int, metavar="GIB", help=f"the seed container's --memory (default: the host's memory - {HOST_MEMORY_GIB} GiB, "
                             "less the local check's when it fits beside the seed)")
    limits.add_argument("--segment-cpus", type=float,
                        help=f"each segment's --cpus (default: an even share of the host's CPUs - {HOST_CPUS})")
    limits.add_argument("--segment-memory", type=int, metavar="GIB",
                        help=f"each segment's --memory (default: an even share of the host's memory - "
                             f"{HOST_MEMORY_GIB} GiB)")
    timeout = argparse.ArgumentParser(add_help=False)
    timeout.add_argument("--timeout-hours", type=float, help="stop the segments still running after this long")
    commands.add_parser("start", parents=[limits]).add_argument(
        "--segments", type=int, help="at most this many segments (default: as many as the host and its disk hold)")
    commands.add_parser("wait", parents=[timeout])
    commands.add_parser("classify", parents=[limits, timeout])
    for name in ("collect", "clean"):
        commands.add_parser(name)
    guess = commands.add_parser("estimate")
    guess.add_argument("--sample", required=True)
    guess.add_argument("--segments", type=int, required=True)
    guess.add_argument("--contention", type=float, default=CONTENTION)
    for sub in commands.choices.values():
        sub.add_argument("--name", required=True)
    commands.add_parser("seed")
    commands.add_parser("segment").add_argument("--index", type=int, required=True)
    args = parser.parse_args()

    if args.command == "seed":
        return seed()
    if args.command == "segment":
        return segment(args.index)
    root = Path(args.evidence) if args.evidence else evidence_root()
    docker, state = Docker(args.context), State(root, args.name)
    if args.command == "plan":
        base = args.base or git("merge-base", args.head, args.base_ref or default_base_ref())
        if args.in_container:
            if args.scope != "change":
                parser.error("--in-container: only the scope change needs a configured build")
            plan_in_container(docker, state, args.head, base, args.clause, args.only_file, args.repository_url)
            return 0
        change = {"build_dir": REPOSITORY / args.build_dir, "cmake": args.cmake, "clauses": args.clause}
        make_plan(state, args.head, base, args.scope, read_only_file(args.only_file) if args.only_file else None,
                  change)
    elif args.command == "start":
        start(docker, state, dataclasses.replace(limits_of(args), segments=args.segments), args.repository_url)
    elif args.command == "wait":
        wait(docker, state, args.timeout_hours)
    elif args.command == "collect":
        return 0 if collect(docker, state)["valid"] else 1
    elif args.command == "estimate":
        sample = State(root, args.sample)
        means, first = group_means(sample.load("plan.json"), sample.load("summary.json"))
        target = state.load("plan.json")
        sizes = {}
        for groups in target["groups"].values():
            for name in groups.values():
                sizes[name] = sizes.get(name, 0) + 1
        seconds = estimate(means, sizes, args.segments, args.contention, first, len(target["groups"]) * args.segments)
        print(f"{state.name}: about {seconds / 3600:.1f} h on {args.segments} segments "
              f"(contention {args.contention}; the seed build is not included)")
    elif args.command == "classify":
        classify_run(docker, state, limits_of(args), args.repository_url, args.timeout_hours)
    elif args.command == "clean":
        clean(docker, state.name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
