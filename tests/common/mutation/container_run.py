"""Whole mutation reruns in Docker containers on another machine, so a long rerun leaves this checkout and this
machine alone (Engine-owned; no product dependency).

Every Docker call goes through one context (--context, default gyo-linux): named volumes only, no host path is
mounted. A container clones the repository at a commit and builds it once (the "test" preset); that volume is copied
into one volume per segment, each mounted at the same path, so every copy keeps the same absolute paths and up-to-date
build. Each segment runs that commit's own run_mutations.py on its share of the selected mutants, with no network.
The runner edits sources in place, which is why every segment has its own checkout. The image is this checkout's
build/ci/linux-toolchain/Dockerfile (the L1 linux-x64 toolchain), whatever commit is tested.

Subcommands, run from this checkout (results go to <evidence>/<name>/, by default build/evidence of the main checkout):
  plan      choose the mutants of a commit (--scope changed-files | catalogs | all, against --base, by default the
            merge base with --base-ref) and write plan.json; reads git only
  start     make the image if the host lacks it, build the commit, copy it per segment, start the segments (run.json)
  wait      block until every segment has stopped (docker wait)
  collect   fetch every segment's logs, judge whether the run counts, write summary.json and summary.txt
  estimate  predict a plan's time from a sample run's per-mutant times
  classify  rerun the mutants that were not killed, alone at the head and alone at the base, and classify each
  clean     remove the containers and volumes of a name and of its classify reruns
"seed" and "segment" run inside the containers.

A run counts only when every selected mutant has exactly one result, the runner's "X/Y killed" agrees with them, Y is
not 0, no baseline failed and every segment finished at the planned head; a mutant is killed only as run_mutations.py
decides.
"""
import argparse
import datetime
import hashlib
import io
import json
import math
import os
import re
import subprocess
import sys
import tarfile
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[3]
DOCKERFILE = REPOSITORY / "build" / "ci" / "linux-toolchain" / "Dockerfile"
REPOSITORY_URL = "https://github.com/yojinn-io/GYO-Engine.git"
BASE_REF = "origin/gyo2"
PRESET = "test"
BUILD_DIR = f"build/target/_build/{PRESET}"  # the binaryDir of CMakePresets.json's base preset for PRESET
WORK = Path("/work")
# The tool's place in a container keeps its place in the repository, so REPOSITORY stays defined there.
TOOL = (WORK / "tool" / Path(__file__).resolve().relative_to(REPOSITORY)).as_posix()
LABEL = "gyo.mutation.name"
SCOPES = ("changed-files", "catalogs", "all")
RERUNS = ("alone", "base")
# What one segment needs, and what the host keeps for itself.
SEGMENT_CPUS, SEGMENT_MEMORY_GIB = 2, 4
HOST_CPUS, HOST_MEMORY_GIB = 2, 4
# Disk the host keeps free after every segment's copy of the built tree.
DISK_MARGIN_GIB = 5
# How much slower a mutant runs next to the other segments than alone.
CONTENTION = 1.2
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


def split(selection, segments):
    """Deal the selected mutants, in (catalog, id) order, round robin into at most `segments` segments."""
    pairs = sorted((catalog, identifier) for catalog, ids in selection.items() for identifier in ids)
    parts = [{} for _ in range(min(segments, len(pairs)))]
    for index, (catalog, identifier) in enumerate(pairs):
        parts[index % len(parts)].setdefault(catalog, []).append(identifier)
    return parts


def segment_count(cpus, memory_gib):
    """How many segments a host of `cpus` and `memory_gib` holds next to what it keeps for itself."""
    return max(1, min((cpus - HOST_CPUS) // SEGMENT_CPUS, int((memory_gib - HOST_MEMORY_GIB) // SEGMENT_MEMORY_GIB)))


def disk_count(tree_gib, free_gib):
    """How many segments fit the disk: the seed's built tree is the first, each other one copies it, and
    DISK_MARGIN_GIB stays free."""
    return max(1, 1 + int((free_gib - DISK_MARGIN_GIB) // tree_gib))


def group(mutant):
    """What a mutant's time depends on: its target, or the program its command runs."""
    if "command" in mutant:
        return "command:" + Path(mutant["command"][0]).name.strip("{}")
    return mutant["target"]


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
        problems.append("baseline failed (exit 2)")
    missing = [i for i in ids if i not in outcomes]
    if missing:
        problems.append(f"no result for {len(missing)}: {' '.join(missing[:10])}")
    if total is None:
        problems.append("no 'X/Y killed' line: the run did not finish")
    else:
        killed, counted, skipped = int(total.group(1)), int(total.group(2)), int(total.group(3) or 0)
        if counted == 0:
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
    for index, part in enumerate(run["segments"]):
        record = records[index] or {"runs": []}
        entry = {"index": index, "head": record.get("head"), "finished": record.get("finished", False), "runs": []}
        if entry["head"] != plan["head"]:
            summary["problems"].append(f"seg{index}: head {entry['head']} is not {plan['head']}")
        if not entry["finished"]:
            summary["problems"].append(f"seg{index}: did not finish")
        ran = {r["catalog"]: r for r in record["runs"]}
        for catalog, ids in part.items():
            if catalog not in ran:
                summary["problems"].append(f"seg{index} {catalog}: not run")
                continue
            text = logs(index, ran[catalog]["log"])
            outcomes, problems = read_run(ids, ran[catalog]["exit"], text)
            summary["problems"] += [f"seg{index} {catalog}: {p}" for p in problems]
            summary["outcomes"].setdefault(catalog, {}).update(outcomes)
            seconds = durations(text)
            summary["seconds"].setdefault(catalog, {}).update(seconds)
            if seconds:
                summary["first"].setdefault(catalog, []).append(next(iter(seconds)))
            entry["runs"].append({"catalog": catalog, "exit": ran[catalog]["exit"],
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


def git(*arguments):
    return output(["git", "-C", str(REPOSITORY), *arguments])


def evidence_root():
    common = Path(git("rev-parse", "--path-format=absolute", "--git-common-dir"))
    return common.parent / "build" / "evidence"


def catalogs_at(commit):
    """{catalog path: mutants} of the tracked mutation catalogs at a commit."""
    found = {}
    for path in git("ls-tree", "-r", "--name-only", commit).splitlines():
        if path.endswith(".json") and "mutations" in Path(path).name:
            data = json.loads(git("show", f"{commit}:{path}"))
            if isinstance(data, dict) and isinstance(data.get("mutants"), list):
                found[path] = data["mutants"]
    return found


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


def make_plan(state, head, base, scope, only=None):
    """Write the plan of `state`: the selected mutants of `head` against `base`, kept to `only` ({catalog: ids})
    when given."""
    head = git("rev-parse", "--verify", head + "^{commit}")
    base = git("rev-parse", "--verify", base + "^{commit}")
    at_head, at_base = catalogs_at(head), catalogs_at(base)
    changed = set(git("diff", "--name-only", base, head).splitlines())
    selection = select(at_head, at_base, changed, scope)
    if only is not None:
        selection = {c: [i for i in ids if i in only.get(c, ())] for c, ids in selection.items()}
        selection = {c: ids for c, ids in selection.items() if ids}
    by_id = {c: {m["id"]: m for m in at_head[c]} for c in selection}
    not_on_linux = {c: [i for i in ids if by_id[c][i].get("platforms")
                        and not any(p.startswith("linux") for p in by_id[c][i]["platforms"])]
                    for c, ids in selection.items()}
    plan = {"name": state.name, "head": head, "base": base, "scope": scope, "selection": selection,
            "groups": {c: {i: group(by_id[c][i]) for i in ids} for c, ids in selection.items()},
            "not_on_linux": {c: ids for c, ids in not_on_linux.items() if ids}}
    state.save("plan.json", plan)
    size = sum(len(ids) for ids in selection.values())
    print(f"{state.name}: {size} mutants in {len(selection)} catalogs ({scope}, {base[:9]}..{head[:9]})")
    for catalog, ids in sorted(selection.items()):
        print(f"  {catalog}: {len(ids)}")
    for catalog, ids in plan["not_on_linux"].items():
        print(f"  not on Linux, run them on their platform: {catalog}: {' '.join(ids)}")
    return plan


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

    def image(self, dockerfile):
        """The image of a Dockerfile, built on the host from stdin (no build context) when missing."""
        tag = "gyo-linux-toolchain:df-" + sha256(dockerfile)[:12]
        if subprocess.run(self.command("image", "inspect", tag), stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL).returncode != 0:
            self.run("build", "-t", tag, "-", input=dockerfile)
        return tag, self.output("image", "inspect", "--format", "{{.Id}}", tag)

    def labelled(self, kind, name):
        listing = ("ps", "-a") if kind == "container" else ("volume", "ls")
        return self.output(*listing, "--filter", f"label={LABEL}={name}", "--format",
                           "{{.Names}}" if kind == "container" else "{{.Name}}").split()

    def put(self, volume, image, path, data):
        """Write bytes into a volume through a container's stdin (no host path is mounted)."""
        self.run("run", "--rm", "-i", "-v", f"{volume}:/work", image, "sh", "-c",
                 f'mkdir -p "$(dirname {path})" && cat > {path}', input=data)

    def fetch(self, container, path, destination):
        """Unpack a container's directory into a local one from `docker cp`'s tar stream."""
        stream = subprocess.run(self.command("cp", f"{container}:{path}", "-"), check=True,
                                stdout=subprocess.PIPE).stdout
        destination.mkdir(parents=True, exist_ok=True)
        with tarfile.open(fileobj=io.BytesIO(stream)) as archive:
            archive.extractall(destination, filter="data")


def resource(name, index):
    """The name of segment `index`'s container and of its volume."""
    return f"gyo-mut-{name}-{index}"


def start(docker, state, segments, repository_url):
    plan = state.load("plan.json")
    if docker.labelled("container", state.name) or docker.labelled("volume", state.name):
        raise SystemExit(f"{state.name} already has containers or volumes on {docker.context}; clean it first")
    cpus, memory_gib = docker.output("info", "--format", "{{.NCPU}} {{.MemTotal}}").split()
    cpus, memory_gib = int(cpus), int(memory_gib) / 2**30
    dockerfile, tool = DOCKERFILE.read_bytes(), Path(__file__).read_bytes()
    image, image_id = docker.image(dockerfile)
    label = f"{LABEL}={state.name}"
    environment = ["-e", "GOTOOLCHAIN=local", "-e", "HOME=/work/home"]
    seed_volume = resource(state.name, 0)
    task = {"head": plan["head"], "repository": repository_url}
    docker.run("volume", "create", "--label", label, seed_volume, stdout=subprocess.DEVNULL)
    docker.put(seed_volume, image, TOOL, tool)
    docker.put(seed_volume, image, "/work/tool/run.json", json.dumps(task).encode())
    docker.run("run", "--rm", "--label", label, "-v", f"{seed_volume}:/work", *environment,
               "-e", f"CMAKE_BUILD_PARALLEL_LEVEL={max(1, cpus - HOST_CPUS)}",
               image, "python3", "-B", TOOL, "seed")
    tree_kib, free_kib = map(int, docker.output(
        "run", "--rm", "-v", f"{seed_volume}:/work", image, "sh", "-c",
        "du -sk /work | cut -f1; df -k --output=avail /work | tail -1").split())
    tree_gib, free_gib = tree_kib / 2**20, free_kib / 2**20
    fit = min(segment_count(cpus, memory_gib), disk_count(tree_gib, free_gib))
    parts = split(plan["selection"], min(segments, fit) if segments else fit)
    share_cpus = max(1.0, (cpus - HOST_CPUS) / len(parts))
    share_memory = max(SEGMENT_MEMORY_GIB // 2, int((memory_gib - HOST_MEMORY_GIB) / len(parts)))
    run_record = {"context": docker.context, "repository": repository_url, "image": image, "image_id": image_id,
                  "dockerfile_sha256": sha256(dockerfile), "tool_sha256": sha256(tool),
                  "host": {"cpus": cpus, "memory_gib": round(memory_gib, 1), "tree_gib": round(tree_gib, 1),
                           "free_gib_after_seed": round(free_gib, 1)},
                  "per_segment": {"cpus": round(share_cpus, 1), "memory_gib": share_memory}, "segments": parts}
    state.save("run.json", run_record)
    print(f"{state.name}: {len(parts)} segments (asked {segments}, fit {fit}) on {cpus} CPUs, {memory_gib:.1f} GiB, "
          f"built tree {tree_gib:.1f} GiB, {free_gib:.1f} GiB free")
    docker.put(seed_volume, image, "/work/tool/run.json", json.dumps({**task, "segments": parts}).encode())
    for index in range(1, len(parts)):
        docker.run("volume", "create", "--label", label, resource(state.name, index), stdout=subprocess.DEVNULL)
        docker.run("run", "--rm", "-v", f"{seed_volume}:/from:ro", "-v", f"{resource(state.name, index)}:/to", image,
                   "cp", "-a", "/from/.", "/to/")
    for index in range(len(parts)):
        docker.run("run", "-d", "--name", resource(state.name, index), "--label", label, "--network", "none",
                   "--cpus", f"{share_cpus:.1f}", "--memory", f"{share_memory}g",
                   "-v", f"{resource(state.name, index)}:/work", *environment,
                   "-e", f"CMAKE_BUILD_PARALLEL_LEVEL={math.ceil(share_cpus)}", image,
                   "python3", "-B", TOOL, "segment", "--index", str(index),
                   stdout=subprocess.DEVNULL)
    print(f"{state.name}: started; `wait` blocks until they stop, then `collect`")


def wait(docker, state):
    docker.run("wait", *[resource(state.name, i) for i in range(len(state.load("run.json")["segments"]))])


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
    versions = state.directory / "seed" / "seed" / "versions.json"
    summary["versions"] = json.loads(versions.read_text(encoding="utf-8")) if versions.exists() else None
    state.save("summary.json", summary)
    text = summary_text(plan, summary)
    (state.directory / "summary.txt").write_text(text, encoding="utf-8")
    print(text, end="")
    return summary


def summary_text(plan, summary):
    lines = [f"{summary['name']}: head {summary['head']}, base {summary['base']}, scope {summary['scope']}",
             f"run {summary['run']}", f"toolchain {summary['versions']}",
             "VALID" if summary["valid"] else "NOT VALID: " + "; ".join(summary["problems"]),
             "counts " + ", ".join(f"{k} {v}" for k, v in summary["counts"].items())]
    for entry in summary["segments"]:
        for r in entry["runs"]:
            lines.append(f"seg{entry['index']} {r['catalog']}: exit {r['exit']}, "
                         + ", ".join(f"{k} {v}" for k, v in r["counts"].items()))
    for catalog, outcomes in sorted(summary["outcomes"].items()):
        for identifier, outcome in sorted(outcomes.items()):
            if outcome != "killed":
                lines.append(f"{outcome}: {catalog} {identifier}")
    for catalog, ids in plan["not_on_linux"].items():
        lines.append(f"not on Linux (run on their platform): {catalog}: {' '.join(ids)}")
    means, first = group_means(plan, summary)
    lines.append("seconds per mutant: " + ", ".join(f"{g} {s:.0f}" for g, s in sorted(means.items()))
                 + f"; first of a run (with the baseline) {first:.0f}")
    return "\n".join(lines) + "\n"


def classify_run(docker, state, repository_url):
    """Rerun the mutants not killed, alone at the head and alone at the base (only those the base has with the same
    contents), and classify each; the reruns' containers and volumes are removed afterwards."""
    summary = state.load("summary.json")
    if not summary["valid"]:
        raise SystemExit(f"{state.name}: the run does not count, nothing to classify")
    plan = state.load("plan.json")
    failing = {c: {i: o for i, o in per.items() if o not in NOT_FAILURES} for c, per in summary["outcomes"].items()}
    failing = {c: per for c, per in failing.items() if per}
    at_head, at_base = catalogs_at(plan["head"]), catalogs_at(plan["base"])
    head_by_id = {c: {m["id"]: m for m in at_head[c]} for c in failing}
    base_by_id = {c: {m["id"]: m for m in at_base.get(c, [])} for c in failing}
    same_at_base = {c: [i for i in per if base_by_id[c].get(i) == head_by_id[c][i]] for c, per in failing.items()}
    results = {suffix: {} for suffix in RERUNS}
    for suffix, commit, only in (("alone", plan["head"], {c: list(per) for c, per in failing.items()}),
                                 ("base", plan["base"], same_at_base)):
        if not any(only.values()):
            continue
        sub = State(state.root, f"{state.name}-{suffix}")
        clean(docker, sub.name)
        make_plan(sub, commit, plan["base"], "all", only)
        try:
            start(docker, sub, 1, repository_url)
            wait(docker, sub)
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
    print(f"[{stamp()}] configure", flush=True)
    logged(["cmake", "--preset", PRESET], logs / "configure.log", source)
    print(f"[{stamp()}] build", flush=True)
    logged(["cmake", "--build", "--preset", PRESET], logs / "build.log", source)
    versions = {name: first_line(command) for name, command in (
        ("cxx", [os.environ.get("CXX", "c++"), "--version"]), ("cmake", ["cmake", "--version"]),
        ("ninja", ["ninja", "--version"]), ("python", [sys.executable, "--version"]), ("go", ["go", "version"]),
        ("head", ["git", "-C", str(source), "rev-parse", "HEAD"]))}
    (logs / "versions.json").write_text(json.dumps(versions, indent=2) + "\n", encoding="utf-8")
    print(f"[{stamp()}] built {versions}", flush=True)


def segment(index):
    task = json.loads((WORK / "tool" / "run.json").read_text(encoding="utf-8"))
    source, out = WORK / "src", WORK / "out"
    out.mkdir(exist_ok=True)
    head = subprocess.run(["git", "-C", str(source), "rev-parse", "HEAD"], stdout=subprocess.PIPE,
                          text=True).stdout.strip()
    record = {"index": index, "head": head, "runs": [], "finished": False}
    for catalog, ids in task["segments"][index].items():
        log = re.sub(r"[^A-Za-z0-9]+", "_", catalog) + ".log"
        entry = {"catalog": catalog, "log": log, "start": stamp()}
        with open(out / log, "w", encoding="utf-8") as file:
            file.write(f"[{stamp()}] started {catalog} ({len(ids)} mutants)\n")
            # -u: the runner's lines come as they are printed, so each one's time stamp is when it was printed.
            runner = subprocess.Popen([sys.executable, "-B", "-u", "tests/common/mutation/run_mutations.py",
                                       "--build-dir", BUILD_DIR, "--catalog", catalog, "--only", *ids],
                                      cwd=source, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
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


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--context", default="gyo-linux")
    parser.add_argument("--evidence", help="where <name>/ goes (default: build/evidence of the main checkout)")
    parser.add_argument("--repository-url", default=REPOSITORY_URL, help="what the containers clone")
    commands = parser.add_subparsers(dest="command", required=True)
    plan = commands.add_parser("plan")
    plan.add_argument("--head", required=True)
    plan.add_argument("--base", help="default: the merge base of --head and --base-ref")
    plan.add_argument("--base-ref", default=BASE_REF)
    plan.add_argument("--scope", choices=SCOPES, default="changed-files")
    plan.add_argument("--only-file", help="a file of 'catalog id' lines: keep only these of the selection")
    commands.add_parser("start").add_argument("--segments", type=int)
    for name in ("wait", "collect", "classify", "clean"):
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
        base = args.base or git("merge-base", args.head, args.base_ref)
        make_plan(state, args.head, base, args.scope, read_only_file(args.only_file) if args.only_file else None)
    elif args.command == "start":
        start(docker, state, args.segments, args.repository_url)
    elif args.command == "wait":
        wait(docker, state)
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
        classify_run(docker, state, args.repository_url)
    elif args.command == "clean":
        clean(docker, state.name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
