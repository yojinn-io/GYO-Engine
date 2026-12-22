"""The mutation ledger's tools (Engine-owned; no product dependency). run_mutations.py appends one JSON line per
mutant run to build/evidence/mutation-history/<branch>/*.jsonl in the main checkout, and container_run.py brings a
Linux run's lines back there; this tool reads them (v8-arch-gyo2-harness-mutation-ledger 4.4, 4.5).

  classify      record a card's classification of a survivor (the judgement stays the card's; this is its
                structured copy) in <branch>/classifications.jsonl
  unclassified  list a branch's latest results, per platform, that are survivors or have no verdict (a time out, a
                check that could not run) and no classification (exit 1 when any, 2 when nothing was run)
  snapshot      merge the last snapshot, the given runs and their classifications into
                tests/common/mutation/history/snapshot.jsonl and summary.json: one line per mutant, its latest result
                from heads merged into master only, the stable fields only, sorted, so a milestone's diff is the
                mutants that changed; it needs the last snapshot (--previous) or --first
  miss-rate     the milestone's calibration: the survivors of a whole run classified as test gaps, on lines changed
                since the last milestone, that no pull request's ledger in between has; no number while a result of the
                whole run is not settled (exit 1 then, and on any miss; 2 when the run is not one clean run of every
                mutant at --until)

A result is its head's only when the runner recorded the checkout as clean ("clean": true): one without the field (from
before v8-arch-gyo2-harness-mutation-tool-fixes) is not known to be, and never counts as clean.

A ledger counts and never decides: no outcome of run_mutations.py depends on it.
"""
import argparse
import collections
import datetime
import functools
import json
import re
import statistics
import subprocess
import sys
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[3]
SNAPSHOT_DIRECTORY = REPOSITORY / "tests" / "common" / "mutation" / "history"
MILESTONES = REPOSITORY / "tools" / "milestones.json"
sys.path.insert(0, str(REPOSITORY / "build" / "ci" / "common"))
import ci_scope  # noqa: E402
from catalogs import catalogs_at, own_runner  # noqa: E402

TEST_GAP = "test-gap"
CLASSES = (TEST_GAP, "equivalent", "filterable", "out-of-contract")
CLASSIFICATIONS = "classifications.jsonl"
STABLE = ("catalog", "id", "file", "operator", "outcome", "killed_by", "classification")
# The fields of a catalog entry that only describe it.
DESCRIPTIVE = ("what", "note", "ran_as")
# A run that did not run the mutant says nothing about it.
NOT_RUN = ("skipped",)
# Nor does one that could not check it, but that is a defect of the entry, so the snapshot keeps it.
NOT_CHECKED = (*NOT_RUN, "stale", "no_case")
# The catalog name of the generated mutants: each lives as long as its changed line, so a snapshot has none.
AUTO = "auto"
# The ledger's platform (run_mutations.platform_name) as the catalogs name it in "platforms" (sys.platform prefixes).
SYSTEMS = {"linux": "linux", "macos": "darwin", "windows": "win32"}
# 10.8's stop condition 1: one file of the snapshot over 5 MB.
LIMIT_BYTES = 5 * 1024 * 1024


def git(*arguments, root=REPOSITORY):
    return subprocess.run(["git", "-C", str(root), *arguments], check=True, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True, encoding="utf-8").stdout


def git_ok(*arguments, root=REPOSITORY):
    return subprocess.run(["git", "-C", str(root), *arguments], stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL).returncode == 0


def history_root(root=REPOSITORY):
    common = Path(git("rev-parse", "--path-format=absolute", "--git-common-dir", root=root).strip())
    return common.parent / "build" / "evidence" / "mutation-history"


def current_branch(root=REPOSITORY):
    branch = git("rev-parse", "--abbrev-ref", "HEAD", root=root).strip()
    return "detached" if branch == "HEAD" else branch


def system_of(record):
    """The sys.platform prefix of the platform a record ran on, or None when it names none."""
    return SYSTEMS.get(str(record.get("platform")).split("-")[0])


def now():
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.%fZ")


def read_lines(path):
    return [json.loads(line) for line in Path(path).read_text(encoding="utf-8").splitlines() if line.strip()]


def run_files(directory):
    """The run ledgers under `directory`, its classifications left out."""
    return sorted(p for p in Path(directory).rglob("*.jsonl") if p.name != CLASSIFICATIONS)


def classification_files(directory):
    return sorted(Path(directory).rglob(CLASSIFICATIONS))


def executing(mutant):
    """A catalog entry without the fields that only describe it."""
    return {name: value for name, value in mutant.items() if name not in DESCRIPTIVE}


def key(record):
    return record["catalog"], record["id"]


def classifications(files):
    """{(catalog, id, head): classification}, the latest written for each."""
    found = {}
    for path in files:
        for entry in sorted(read_lines(path), key=lambda e: e["time"]):
            found[(entry["catalog"], entry["id"], entry["head"])] = entry["classification"]
    return found


def is_clean(record):
    return record.get("clean") is True


def latest(records, order=lambda record: record["time"], by=key, passed_over=NOT_RUN):
    """{by(record): the record `order` puts last}; one with a `passed_over` outcome loses to any without."""
    chosen = {}
    for record in sorted(records, key=lambda r: (r.get("outcome") not in passed_over, order(r))):
        chosen[by(record)] = record
    return chosen


def by_platform(record):
    return *key(record), record.get("platform")


# ---- classify, unclassified ---------------------------------------------------------------------------------------

def classify(directory, catalog, identifier, head, classification, note):
    if classification not in CLASSES:
        raise SystemExit(f"{classification!r} is not one of {', '.join(CLASSES)}")
    directory.mkdir(parents=True, exist_ok=True)
    entry = {"catalog": catalog, "id": identifier, "head": head, "classification": classification, "note": note,
             "time": now()}
    with open(directory / CLASSIFICATIONS, "a", encoding="utf-8") as file:
        file.write(json.dumps(entry, ensure_ascii=False, sort_keys=True) + "\n")


def open_results(directory, commits=None, records=None):
    """The results left to judge: of the latest results of each mutant on each platform the branch ran (`records`, read
    already), the survivors and those without a verdict that have no classification. Latest as in the snapshot: the
    latest head first, so a rerun of the base written after the head's run does not hide a survivor of the head. A run
    that could not check the mutant hides no survivor, and one not known clean hides no clean result, classified or
    not: what was judged there is the other checkout's. A mutant only such runs killed has no verdict either (Q11-A)."""
    commits = commits or Commits("HEAD")
    known = classifications(classification_files(directory))
    records = branch_records(directory) if records is None else records

    def order(record):
        return commits.time(record["head"]), record["time"]

    clean = [r for r in records if is_clean(r)]
    verified = {by_platform(r) for r in clean if r["outcome"] not in NOT_RUN}
    # A kill not known clean hides nothing, and is itself left to judge where no result is clean.
    telling = [r for r in records if is_clean(r) or r["outcome"] != "killed"]
    unverified = [r for r in records if by_platform(r) not in verified]

    def judged(record):
        return record["outcome"] in NOT_RUN or record["outcome"] == "killed" and is_clean(record)

    found = {}
    for among in (clean, telling, unverified):
        for passed_over in (NOT_CHECKED, NOT_RUN):
            for record in latest(among, order, by_platform, passed_over).values():
                item = *key(record), record["head"]
                if not judged(record) and item not in known:
                    found[(*item, str(record.get("platform")), record["outcome"])] = record
    return [found[item] for item in sorted(found)]


def unclassified(directory, commits=None, records=None):
    """The survivors among the open results."""
    return [r for r in open_results(directory, commits, records) if r["outcome"] == "survived"]


def branch_records(directory):
    return [r for path in run_files(directory) for r in read_lines(path)]


# ---- snapshot -----------------------------------------------------------------------------------------------------

class Commits:
    """What the snapshot asks git about heads, each once."""

    def __init__(self, master, assumed_merged=(), root=REPOSITORY):
        self.master, self.assumed, self.root = master, tuple(assumed_merged), root

    @functools.cache
    def merged(self, head):
        """Whether `head` is in master, or in a head taken as merged (a batch whose first snapshot is made before its
        own merge)."""
        return any(git_ok("merge-base", "--is-ancestor", head, tip, root=self.root)
                   for tip in (self.master, *self.assumed))

    @functools.cache
    def time(self, head):
        return int(git("show", "-s", "--format=%ct", head, root=self.root).strip())


class Catalogs:
    """The catalogs a snapshot holds its records to: those at one commit (--catalogs-at), and the entry each record
    ran, from the catalogs at its own head."""

    def __init__(self, at, root=REPOSITORY):
        self.at, self.root = at, root
        self.entries = self.entries_at(at)
        self.present = set(self.entries)
        # A catalog with a runner of its own keeps no ledger.
        self.recorded = {(catalog, m["id"]) for catalog, ms in catalogs_at(at, root=root).items()
                         if not own_runner(ms) for m in ms}

    @functools.cache
    def entries_at(self, head):
        """{(catalog, id): (what runs of the entry, the build its catalog asks for)} at `head`."""
        mutants, builds = catalogs_at(head, builds=True, root=self.root)
        return {(catalog, m["id"]): (executing(m), builds.get(catalog)) for catalog, ms in mutants.items() for m in ms}

    def unchanged_since(self, item, commit):
        """Whether the mutant at `commit` ran as the one there is now: its result of then still says something."""
        return self.entries_at(commit).get(item) == self.entries.get(item)

    def reasons(self, record):
        """Why the record says nothing about the mutant there is now (empty: it does). Its entry must be the same as
        the one it ran, its build the one the catalog asks for and its platform one the mutant runs on: a result of
        another find, another build or a platform the mutant is equivalent or not built on is no result of it."""
        item = key(record)
        if item not in self.entries:
            return []  # retired: dropped with the previous snapshot's lines of it, and counted (retired_since)
        entry, build = self.entries[item]
        reasons = []
        if self.entries_at(record["head"]).get(item, (None,))[0] != entry:
            reasons.append("entry")
        if record.get("build") != build:
            reasons.append("build")
        system = system_of(record)
        if entry.get("platforms") and not (system and system.startswith(tuple(entry["platforms"]))):
            reasons.append("platform")
        return reasons


def snapshot(previous, runs, classified, commits, catalogs=None, previous_at=None):
    """(lines, summary, left out): one record per mutant, the stable fields only, sorted by (catalog, id). A mutant's
    record is the previous snapshot's unless a run of a merged head has one that `catalogs` admits; of those the one
    at the latest head (commit time) wins, then the one written last; a run that did not run it (skipped) does not
    replace a result. A record not known clean is excluded, and with `catalogs` one of another entry, build or
    platform: it stays in its ledger, only the snapshot does not take it. With `catalogs`, a mutant retired since its
    record is dropped, and so is a line of the previous snapshot (its catalogs: those at commit `previous_at`) whose
    entry was edited since. A generated mutant is left out."""
    merged_heads, left_out, taken, excluded = [], [], [], {}
    generated = [r for r in runs if r["catalog"] == AUTO]
    for record in runs:
        if record["catalog"] != AUTO:
            (merged_heads if record["head"] and commits.merged(record["head"]) else left_out).append(record)
    for record in merged_heads:
        reasons = [] if is_clean(record) else ["not known clean"]
        reasons += catalogs.reasons(record) if catalogs is not None else []
        if reasons:
            label = f"{record['outcome']}: {'+'.join(reasons)}"
            excluded[label] = excluded.get(label, 0) + 1
        else:
            taken.append(record)
    chosen = latest(taken, lambda r: (commits.time(r["head"]), r["time"]))
    edited = {key(r) for r in previous if catalogs is not None and key(r) in catalogs.present
              and not catalogs.unchanged_since(key(r), previous_at)}
    merged = {key(r): r for r in previous if key(r) not in edited}
    for item, record in chosen.items():
        if record["outcome"] in NOT_RUN and item in merged:
            continue
        merged[item] = {**record, "classification": classified.get((record["catalog"], record["id"], record["head"]))}
    present = catalogs.present if catalogs is not None else None
    retired = sorted(item for item in merged if present is not None and item not in present)
    lines = [{field: merged[item].get(field) for field in STABLE} for item in sorted(merged)
             if present is None or item in present]
    sources = {}
    for record in chosen.values():
        sources.setdefault(record["head"], {})[record["catalog"]] = record.get("catalog_sha256")
    counts = {}
    for line in lines:
        counts[line["outcome"]] = counts.get(line["outcome"], 0) + 1
    seconds = {}
    for field in ("build_seconds", "test_seconds"):
        values = [r[field] for r in chosen.values() if isinstance(r.get(field), (int, float))
                  and r["outcome"] not in NOT_RUN]
        seconds[field] = {"median": statistics.median(values) if values else None, "of": len(values)}
    summary = {"mutants": len(lines), "outcomes": dict(sorted(counts.items())), "retired_since": len(retired),
               "edited_since": len(edited), "generated": len({key(r) for r in generated}),
               "without_result": len(present - set(merged)) if present is not None else None,
               "excluded": dict(sorted(excluded.items())), "platforms_differ": platforms_differ(taken),
               "with_killed_by": sum(1 for line in lines if line["killed_by"]),
               "seconds": seconds,
               "sources": [{"head": head, "catalogs": dict(sorted(per.items()))}
                           for head, per in sorted(sources.items())]}
    return lines, summary, left_out


def platforms_differ(records):
    """[(catalog, id, head)] of the mutants whose admitted results at one head differ by platform: the snapshot keeps
    one, so the choice is listed (a killer that depends on the platform is the milestone's miss rate to measure)."""
    outcomes = {}
    for record in records:
        if record["outcome"] not in NOT_RUN:
            outcomes.setdefault((record["catalog"], record["id"], record["head"]), {}).setdefault(
                record.get("platform"), set()).add(record["outcome"])
    return sorted([*item] for item, per in outcomes.items()
                  if len(per) > 1 and len({frozenset(v) for v in per.values()}) > 1)


def write_snapshot(directory, lines, summary):
    """Write snapshot.jsonl and summary.json; the files over 10.8's limit, by name."""
    directory.mkdir(parents=True, exist_ok=True)
    texts = {"snapshot.jsonl": "".join(json.dumps(line, ensure_ascii=False, sort_keys=True) + "\n" for line in lines),
             "summary.json": json.dumps(summary, ensure_ascii=False, indent=1, sort_keys=True) + "\n"}
    over = []
    for name, text in texts.items():
        data = text.encode("utf-8")
        (directory / name).write_bytes(data)
        if len(data) > LIMIT_BYTES:
            over.append(f"{name} {len(data)} bytes")
    return over


# ---- miss-rate ----------------------------------------------------------------------------------------------------

def changed_lines(base, head, path, root=REPOSITORY):
    """The lines of `path` at `head` that differ from `base` (an added or rewritten line; a deletion marks the line
    after it)."""
    lines = set()
    diff = git("diff", "--no-ext-diff", "--no-color", "-U0", base, head, "--", path, root=root)
    for match in re.finditer(r"^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@", diff, re.M):
        start, count = int(match.group(1)), int(match.group(2) if match.group(2) is not None else 1)
        lines.update(range(start, start + count) if count else (start, start + 1))
    return lines


def find_span(text, find):
    """The lines `find` takes in `text`, or None unless it is there exactly once."""
    if text is None or text.count(find) != 1:
        return None
    start = text.count("\n", 0, text.index(find)) + 1
    return set(range(start, start + find.removesuffix("\n").count("\n") + 1))


def show(commit, path, root=REPOSITORY):
    done = subprocess.run(["git", "-C", str(root), "show", f"{commit}:{path}"], stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, text=True, encoding="utf-8", errors="replace")
    return done.stdout if done.returncode == 0 else None


def catalog_entry(commit, catalog, identifier, root=REPOSITORY):
    text = show(commit, catalog, root)
    mutants = json.loads(text)["mutants"] if text else []
    return next((m for m in mutants if m["id"] == identifier), None)


def pull_requests(since, until, root=REPOSITORY):
    """[(merge, number, {commit of the pull request})] of the program-changing merges on the first-parent line."""
    found = []
    for line in git("log", "--first-parent", "--merges", "--format=%H %s", f"{since}..{until}", root=root).splitlines():
        merge, _, subject = line.partition(" ")
        number = re.match(r"^Merge pull request #(\d+) ", subject)
        if not number or ci_scope.docs_only(ci_scope.diff_paths(root, f"{merge}^1", merge)):
            continue
        commits = set(git("rev-list", f"{merge}^1..{merge}^2", root=root).split())
        found.append((merge, int(number.group(1)), commits))
    return found


def touched_by(merge, mutant, root=REPOSITORY):
    """Whether the pull request merged at `merge` changed the lines the mutant's find takes there."""
    span = find_span(show(merge, mutant["file"], root), mutant["find"])
    return bool(span and span & changed_lines(f"{merge}^1", merge, mutant["file"], root))


def whole_run(full):
    """[record] of the milestone's whole run, one per mutant: a survivor on any platform (a killer elsewhere does not
    guard it there), else a check without a verdict (a time out, one that could not run) on one, else a killer, else
    none was run."""
    weight = {"survived": 3, "killed": 1, **dict.fromkeys(NOT_RUN, 0)}
    chosen = {}
    for record in sorted(latest(full, by=by_platform).values(), key=lambda r: (weight.get(r["outcome"], 2), r["time"])):
        chosen[key(record)] = record
    return list(chosen.values())


def not_whole(records, catalogs):
    """Why `records` are not one clean run of every mutant of `catalogs` at its commit (empty: they are)."""
    if not any(r["outcome"] not in NOT_RUN for r in records):
        return ["the whole run ran no mutant"]
    problems = []
    unknown = sum(not is_clean(r) for r in records)
    if unknown:
        problems.append(f"{unknown} of {len(records)} results of the whole run are not known to be of a clean checkout")
    for head in sorted({r["head"] or "no head" for r in records} - {catalogs.at}):
        problems.append(f"the whole run has results of {head}, not of {catalogs.at}")
    missing = catalogs.recorded - {key(r) for r in records}
    if missing:
        problems.append(f"{len(missing)} mutants of the catalogs have no result in the whole run, one is "
                        f"{' '.join(min(missing))}")
    return problems


def miss_rate(full, ledgers, classified, since, until, root=REPOSITORY):
    """The misses of 10.8's calibration. `full` is the milestone's whole run, `ledgers` every ledger line there is. A
    pull request has a ledger when one of its own commits is a ledger head; which branch directory a line sits in says
    nothing (one branch can carry several pull requests). A gap counts as selected only when a pull request that
    changed its line ran it; whether that checkout was clean says nothing about the selection, so such a record counts
    and is numbered. The report is a rate only when it is settled()."""
    prs = pull_requests(since, until, root)
    heads = {record["head"] for record in ledgers}
    with_ledger = {number for _, number, commits in prs if commits & heads}
    # What each pull request's own ledger ran: a ledger of another time, or the milestone's whole run, did not select
    # anything for it.
    own = {number: [record for record in ledgers if record["head"] in commits and record["outcome"] not in NOT_CHECKED]
           for _, number, commits in prs}
    ran = {number: {key(record) for record in records} for number, records in own.items()}
    clean = {number: {key(record) for record in records if is_clean(record)} for number, records in own.items()}
    results = whole_run([r for r in full if r["catalog"] != AUTO])
    report = {"since": since, "until": until, "full": len(results),
              "survivors": sum(r["outcome"] == "survived" for r in results),
              "pull_requests": sorted(n for _, n, _ in prs),
              "without_ledger": sorted({n for _, n, _ in prs} - with_ledger),
              "unclassified": [], "no_verdict": [], "not_found": [], "skipped": [],
              "missed": [], "only_without_ledger": [], "not_by_a_pull_request": [], "selected": [],
              "selected_not_known_clean": 0}
    for record in sorted(results, key=key):
        item = {"catalog": record["catalog"], "id": record["id"]}
        outcome, class_ = record["outcome"], classified.get((record["catalog"], record["id"], record["head"]))
        if outcome == "killed":
            continue
        if outcome in NOT_RUN:
            report["skipped"].append(item)
            continue
        if class_ is None:
            report["unclassified" if outcome == "survived" else "no_verdict"].append({**item, "outcome": outcome})
            continue
        if class_ != TEST_GAP:
            continue
        mutant = catalog_entry(until, record["catalog"], record["id"], root)
        span = find_span(show(until, mutant["file"], root), mutant["find"]) if mutant and "find" in mutant else None
        if not span:
            report["not_found"].append(item)
            continue
        if not span & changed_lines(since, until, mutant["file"], root):
            continue  # a gap on a line no change touched was there before: not a miss of the selection
        item["by"] = sorted(n for merge, n, _ in prs if touched_by(merge, mutant, root))
        if any(key(record) in ran[number] for number in item["by"]):
            report["selected"].append(item)
            report["selected_not_known_clean"] += not any(key(record) in clean[number] for number in item["by"])
        elif not item["by"]:
            report["not_by_a_pull_request"].append(item)
        elif not set(item["by"]) & with_ledger:
            report["only_without_ledger"].append(item)
        else:
            report["missed"].append(item)
    return report


UNSETTLED = ("unclassified", "no_verdict", "not_found")


def settled(report):
    """Whether every result of the whole run is judged: before that, the misses found so far are not the number."""
    return not any(report[name] for name in UNSETTLED)


def last_milestone(path=MILESTONES):
    return json.loads(Path(path).read_text(encoding="utf-8"))["milestones"][-1]["commit"]


# ---- command line -------------------------------------------------------------------------------------------------

def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--history", type=Path, help="default: build/evidence/mutation-history of the main checkout")
    commands = parser.add_subparsers(dest="command", required=True)
    one = commands.add_parser("classify")
    one.add_argument("--branch", help="default: this checkout's branch")
    one.add_argument("--catalog", required=True)
    one.add_argument("--id", required=True)
    one.add_argument("--head", required=True, help="the head of the run that left the mutant alive")
    one.add_argument("--as", dest="classification", required=True, choices=CLASSES)
    one.add_argument("--note", default="")
    left = commands.add_parser("unclassified")
    left.add_argument("--branch", help="default: this checkout's branch")
    shot = commands.add_parser("snapshot")
    shot.add_argument("--runs", nargs="+", type=Path, required=True, help="run ledgers (JSON lines)")
    shot.add_argument("--classifications", nargs="*", type=Path,
                      help="default: every classifications.jsonl of the history")
    last = shot.add_mutually_exclusive_group(required=True)
    last.add_argument("--previous", type=Path,
                      help="the last snapshot.jsonl, its summary.json beside it: what it has is kept")
    last.add_argument("--first", action="store_true", help="there is no last snapshot; refused over an existing one")
    shot.add_argument("--out", type=Path, default=SNAPSHOT_DIRECTORY)
    shot.add_argument("--master", default="origin/master")
    shot.add_argument("--assume-merged", nargs="*", default=[],
                      help="heads taken as merged: a batch whose first snapshot is made before its own merge")
    shot.add_argument("--catalogs-at", help="the commit whose catalogs say which mutants there are (default: --master)."
                                            " A first snapshot made before its batch merges gives the batch's head,"
                                            " which merged master: --master does not have the batch's new mutants yet")
    miss = commands.add_parser("miss-rate")
    miss.add_argument("--full", nargs="+", type=Path, required=True, help="the milestone's whole run (JSON lines)")
    miss.add_argument("--until", default="origin/master")
    miss.add_argument("--since", help="default: the last milestone of tools/milestones.json")
    args = parser.parse_args(argv)
    history = args.history or history_root()

    if args.command == "classify":
        classify(history / (args.branch or current_branch()), args.catalog, args.id, git("rev-parse", args.head).strip(),
                 args.classification, args.note)
        return 0
    if args.command == "unclassified":
        directory = history / (args.branch or current_branch())
        try:
            files, records = run_files(directory), branch_records(directory)
            left = open_results(directory, records=records)
            # Of another head, so it settles nothing here: shown for whoever judges the mutant again.
            before = latest((e for p in classification_files(directory) for e in read_lines(p)), passed_over=())
        except (OSError, ValueError, KeyError, TypeError, subprocess.CalledProcessError) as error:
            print(f"cannot judge {directory}: {type(error).__name__}: {error}")
            return 2
        for record in left:
            print(f"{record['catalog']} {record['id']} on {record.get('platform')}: {record['outcome']}"
                  + ("" if is_clean(record) else ", not known to be of a clean checkout") + f" (head {record['head']})")
            if key(record) in before:
                entry = before[key(record)]
                print(f"  at {entry['head'][:9]} it was classified {entry['classification']}: {entry.get('note', '')}")
        unknown = sum(not is_clean(r) for r in records)
        print(f"{directory}: {len(files)} files, {len(records)} results"
              + (f", {unknown} results not known to be of a clean checkout" if unknown else ""))
        heads = collections.Counter(r["head"] or "no head" for r in records)
        print("results of each head: " + ", ".join(f"{head[:9]} {count}" for head, count in heads.items()))
        if all(r["outcome"] in NOT_RUN for r in records):
            print("nothing to judge: is this the branch, and did it keep a ledger of mutants that ran?")
            return 2
        survivors = sum(r["outcome"] == "survived" for r in left)
        print(f"{survivors} survivors and {len(left) - survivors} results without a verdict have no classification")
        return 1 if left else 0
    if args.command == "snapshot":
        previous, previous_at = [], None
        place = args.out / "snapshot.jsonl"
        if place.exists() and not (args.previous and place.samefile(args.previous)):
            print(f"{args.out} has a snapshot: give it (--previous), or its results are lost")
            return 2
        if args.previous:
            previous = read_lines(args.previous)
            beside = args.previous.with_name("summary.json")
            previous_at = json.loads(beside.read_text(encoding="utf-8")).get("catalogs_at")
            if not previous_at:
                print(f"{beside} has no catalogs_at: which entries its results are of is not known")
                return 2
        runs = [record for path in args.runs for record in read_lines(path)]
        classified = classifications(classification_files(history) if args.classifications is None
                                     else args.classifications)
        at = git("rev-parse", "--verify", (args.catalogs_at or args.master) + "^{commit}").strip()
        lines, summary, left_out = snapshot(previous, runs, classified, Commits(args.master, args.assume_merged),
                                            Catalogs(at), previous_at)
        summary["catalogs_at"] = at
        for head in sorted({r["head"] or "no head" for r in left_out}):
            print(f"left out: results of {head}, not merged into {args.master}")
        if not lines:
            print("no result is left: nothing is written")
            return 2
        over = write_snapshot(args.out, lines, summary)
        print(f"{len(lines)} mutants, {summary['with_killed_by']} with killed_by, in {args.out} "
              f"({summary['retired_since']} retired and {summary['edited_since']} edited since their result left out, "
              f"{summary['generated']} generated not taken)")
        print(f"{summary['without_result']} mutants of the catalogs have no result")
        for label, count in summary["excluded"].items():
            print(f"excluded (kept in its ledger): {count} {label}")
        for catalog, identifier, head in summary["platforms_differ"]:
            print(f"warning: {catalog} {identifier} differs by platform at {head}; the snapshot keeps one")
        print("10.8 stop condition 2, at the milestone after the commit: git diff <last milestone>..HEAD -- "
              "tests/common/mutation/history/ | gzip -c | wc -c (over 2 MB stops)")
        for item in over:
            print(f"10.8 stop condition 1: {item} is over {LIMIT_BYTES} bytes")
        return 1 if over else 0
    if args.command == "miss-rate":
        since = args.since or last_milestone()
        ledgers = [record for path in run_files(history) for record in read_lines(path)]
        full = [record for path in args.full for record in read_lines(path)]
        until = git("rev-parse", "--verify", args.until + "^{commit}").strip()
        problems = not_whole([record for record in full if record["catalog"] != AUTO], Catalogs(until))
        if problems:
            print("no rate: " + "; ".join(problems))
            return 2
        known = classifications(classification_files(history))
        report = miss_rate(full, ledgers, known, git("rev-parse", since).strip(), until)
        print(json.dumps(report, ensure_ascii=False, indent=1))
        print(f"whole run: {report['full']} mutants, {report['survivors']} survived, {len(report['skipped'])} not run "
              f"on its platforms")
        if not settled(report):
            print("no rate yet: " + ", ".join(f"{len(report[name])} {name}" for name in UNSETTLED))
            return 1
        gaps = sum(len(report[name]) for name in ("missed", "only_without_ledger", "not_by_a_pull_request", "selected"))
        print(f"missed {len(report['missed'])} of {gaps} test gaps on changed lines; pull requests without a ledger "
              f"{len(report['without_ledger'])} ({len(report['only_without_ledger'])} gaps on their lines alone left "
              f"out); {report['selected_not_known_clean']} selected by runs not known clean")
        return 1 if report["missed"] else 0
    return 2


if __name__ == "__main__":
    sys.exit(main())
