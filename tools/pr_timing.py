#!/usr/bin/env python3
"""Where the time and the tokens of recently merged pull requests went, recounted at each milestone.

It only reads what already exists (gh, git and the local Claude Code transcripts) and writes totals, never the
transcripts' text. Usage, from the repository root:

  fetch   --out DIR [--limit 30] [--base master]     the merged pull requests and every CI run since the oldest one
  phases  --data DIR [--since COMMIT]                time from the first commit to the merge, and what was waited on
  gaps    --data DIR [--since COMMIT]                the time before each commit, by the kind of that commit
  l1      --data DIR [--classes FILE]                failed L1 runs not yet in the class table (reading logs is human)
  tokens  --data DIR [--projects DIR] [--match TEXT] tokens by pull request, phase, model and kind (after phases)

The sample starts after the last milestone in tools/milestones.json unless --since says otherwise. The method and
its limits are in the harness proposal, sections 10.1 and 10.6 (python3 tools/cold_lookup.py v8-arch-gyo2-harness).
"""
from __future__ import annotations

import argparse
import collections
import csv
import json
import re
import statistics
import subprocess
import sys
import time
from datetime import datetime, timedelta
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent.parent
MILESTONES = ROOT / "tools" / "milestones.json"
TOKEN_KINDS = ("input_tokens", "cache_creation_input_tokens", "cache_read_input_tokens", "output_tokens")
MAIN_SESSION = "main-session"
OUTSIDE = "outside-sample"


class Settings(NamedTuple):
    """What the counting depends on: the definitions of 10.1 and 10.6, kept in one place and overridable."""
    workflow: str = "Cross-platform CI"
    remote: str = "origin"
    # A run shorter than this that did not fail only picked the scope or was cancelled; it is not an L1 that ran.
    real_run_minutes: float = 10
    long_gap_hours: float = 4
    # A pull request whose first commit to merge took less than this is not counted in the medians (10.1).
    median_floor_hours: float = 0.2
    main_branches: tuple[str, ...] = ("master", "gyo2", "HEAD")
    reviewer_types: tuple[str, ...] = ("pure-code-reviewer", "xhigh-reviewer")
    review_words: str = r"\b(review|adversarial|check)\b|審查|審査|敵對|敵対|檢查|検査"
    # First match wins; a subject matching none is "docs" when it touched only documentation, else "impl".
    commit_kinds: tuple[tuple[str, str], ...] = (
        ("mutation", r"突変|mutation|ミューテーション"),
        ("review", r"審査|レビュー|指摘|敵対|review|検査"),
        ("declaration", r"宣告|宣言|declaration|核准|承認"),
        ("ci-fix", r"L1|CI|MSVC|Windows|警告|warning|flaky|直す|修正"))


class Commit(NamedTuple):
    sha: str
    time: datetime
    parents: int
    subject: str


class Run(NamedTuple):
    id: str
    branch: str
    head_sha: str
    start: datetime
    end: datetime
    conclusion: str
    attempt: int


class ToolError(Exception):
    pass


def when(text: str) -> datetime:
    return datetime.fromisoformat(text.replace("Z", "+00:00"))


def run_command(arguments: list[str]) -> str:
    result = subprocess.run(arguments, capture_output=True, text=True)
    if result.returncode != 0:
        raise ToolError(f"{' '.join(arguments[:3])}: {result.stderr.strip() or result.returncode}")
    return result.stdout


def docs_only(files: list[str]) -> bool:
    # As 10.1: a change that touched nothing counts with the documentation changes.
    return all(name.startswith("docs/") or name.endswith(".md") for name in files)


class GitHistory:
    """The git questions the counting asks; tests answer them from a fixture."""

    def first_parent_merges(self, ref: str) -> dict[str, tuple[str, str]]:
        """Second parent (a merged head) → (merge commit, first parent), on the first-parent line of `ref`."""
        merged = {}
        for line in run_command(["git", "log", ref, "--first-parent", "--merges", "--format=%H %P"]).splitlines():
            merge, *parents = line.split()
            if len(parents) == 2:
                merged[parents[1]] = (merge, parents[0])
        return merged

    def is_ancestor(self, older: str, newer: str) -> bool:
        return subprocess.run(["git", "merge-base", "--is-ancestor", older, newer]).returncode == 0

    def fork_point(self, a: str, b: str) -> str:
        return run_command(["git", "merge-base", a, b]).strip()

    def line(self, base: str, head: str) -> list[Commit]:
        commits = []
        for row in run_command(["git", "log", "--first-parent", "--reverse", "--format=%H|%cI|%P|%s",
                                f"{base}..{head}"]).splitlines():
            sha, stamp, parents, subject = row.split("|", 3)
            commits.append(Commit(sha, when(stamp), len(parents.split()), subject))
        return commits

    def changed(self, base: str, head: str) -> list[str]:
        return run_command(["git", "diff", "--name-only", base, head]).split()

    def touched(self, sha: str) -> list[str]:
        return run_command(["git", "diff-tree", "--no-commit-id", "--name-only", "-r", sha]).split()


# --- fetch -----------------------------------------------------------------------------------------------------

# The run list stops at this many however large --limit is (the API's cap for a filtered list).
RUN_CAP = 1000


def runs_complete(runs: list[dict], since: str | None) -> bool:
    """Whether the runs reach back to `since`: fewer than the cap, or the oldest one started by then."""
    if len(runs) < RUN_CAP:
        return True
    oldest = min((raw["startedAt"] for raw in runs if raw.get("startedAt")), default=None)
    return since is not None and oldest is not None and oldest[:10] <= since


def fetch(out: Path, limit: int, base: str, gh: str, pause: float, since_date: str | None,
          settings: Settings) -> None:
    calls = 0

    def call(*arguments: str):
        nonlocal calls
        if calls:
            time.sleep(pause)  # Spread the calls: an earlier burst used up the API allowance for 13 minutes.
        calls += 1
        return json.loads(run_command([gh, *arguments]))

    prs = call("pr", "list", "--state", "merged", "--base", base, "--limit", str(limit), "--json",
               "number,title,headRefName,headRefOid,createdAt,mergedAt,changedFiles,additions,deletions")
    # Every run since a day before the oldest pull request merged after the milestone, so no pull request of the
    # sample loses its L1 runs.
    recent = [pr for pr in prs if not since_date or pr["mergedAt"][:10] >= since_date]
    since = (min(when(pr["createdAt"]) for pr in recent) - timedelta(days=1)).date().isoformat() if recent else None
    runs = call("run", "list", "--workflow", settings.workflow, "--limit", str(RUN_CAP),
                *(["--created", f">={since}"] if since else []), "--json",
                "databaseId,attempt,headBranch,headSha,conclusion,startedAt,updatedAt")
    complete = runs_complete(runs, since)
    out.mkdir(parents=True, exist_ok=True)
    (out / "prs.json").write_text(json.dumps(prs, ensure_ascii=False, indent=1), encoding="utf-8")
    (out / "runs.json").write_text(json.dumps(runs, ensure_ascii=False, indent=1), encoding="utf-8")
    (out / "meta.json").write_text(json.dumps({"base": base, "workflow": settings.workflow, "runs_since": since,
                                               "runs_complete": complete}, indent=1), encoding="utf-8")
    print(f"{len(prs)} pull requests, {len(runs)} runs since {since}, {calls} gh calls")
    if not complete:
        print(f"warning: {RUN_CAP} runs do not reach back to {since}; the L1 counts are left empty", file=sys.stderr)


# --- the sample --------------------------------------------------------------------------------------------------

class Data:
    def __init__(self, folder: Path, history: GitHistory, settings: Settings):
        self.folder, self.history, self.settings = folder, history, settings
        self.prs = json.loads((folder / "prs.json").read_text(encoding="utf-8"))
        meta_file = folder / "meta.json"
        self.meta = json.loads(meta_file.read_text(encoding="utf-8")) if meta_file.exists() else {}
        self.base = self.meta.get("base", "master")
        self.runs = [Run(str(raw["databaseId"]), raw.get("headBranch") or "", raw.get("headSha") or "",
                         when(raw["startedAt"]), when(raw["updatedAt"]), raw.get("conclusion") or "",
                         int(raw.get("attempt") or 1))
                     for raw in json.loads((folder / "runs.json").read_text(encoding="utf-8"))
                     if raw.get("startedAt") and raw.get("updatedAt")]

    def sample(self, since: str | None) -> tuple[list[tuple[dict, str]], list[dict]]:
        """(pull request, fork point) of each pull request counted, and the ones left out with why."""
        merges = self.history.first_parent_merges(f"{self.settings.remote}/{self.base}")
        counted, skipped = [], []
        for pr in self.prs:
            if pr["headRefOid"] not in merges:
                skipped.append({"pr": pr["number"], "why": "not merged by a merge commit on the base line"})
                continue
            merge, first_parent = merges[pr["headRefOid"]]
            if since and self.history.is_ancestor(merge, since):
                skipped.append({"pr": pr["number"], "why": f"merged at or before {since[:9]}"})
                continue
            counted.append((pr, self.history.fork_point(pr["headRefOid"], first_parent)))
        return counted, skipped

    def covered(self) -> bool:
        return bool(self.meta.get("runs_complete"))

    def l1_runs(self, pr: dict, commits: list[Commit]) -> list[Run]:
        """The runs that were an L1 of this pull request: its branch, one of its commits, before the merge."""
        merged = when(pr["mergedAt"])
        shas = {commit.sha for commit in commits}
        return sorted((run for run in self.runs if run.branch == pr["headRefName"] and run.head_sha in shas
                       and counts_as_l1(run, merged, self.settings)), key=lambda run: run.start)


def counts_as_l1(run: Run, merged: datetime, settings: Settings) -> bool:
    if run.start > merged:
        return False
    minutes = (run.end - run.start).total_seconds() / 60
    # A failure ran something even when it ended early (a compile error); a short success only picked the scope.
    return minutes > settings.real_run_minutes or run.conclusion == "failure"


# --- phases ------------------------------------------------------------------------------------------------------

def phases(data: Data, since: str | None) -> dict:
    counted, skipped = data.sample(since)
    covered = data.covered()
    rows = []
    for pr, fork in counted:
        commits = data.history.line(fork, pr["headRefOid"])
        own = [commit for commit in commits if commit.parents == 1]
        first = min((commit.time for commit in commits), default=when(pr["createdAt"]))
        last = max((commit.time for commit in own), default=first)
        end = when(pr["mergedAt"])
        runs = data.l1_runs(pr, commits) if covered else []
        rows.append({
            "pr": pr["number"], "branch": pr["headRefName"],
            "docs_only": docs_only(data.history.changed(fork, pr["headRefOid"])),
            "first": first.isoformat(), "last": last.isoformat(), "merged": end.isoformat(),
            # From each failed L1 to the next L1 (or the merge): the round trip a failure costs (10.6).
            "failed_l1": [[run.end.isoformat(), next_start(runs, run, end).isoformat()]
                          for run in runs if run.conclusion == "failure"],
            "commits": len(own), "catchup_merges": len(commits) - len(own),
            "lines": pr.get("additions", 0) + pr.get("deletions", 0),
            "total_h": hours(end - first), "work_h": hours(last - first), "tail_h": hours(end - last),
            "l1_runs": len(runs) if covered else None,
            "l1_fail": sum(1 for run in runs if run.conclusion == "failure") if covered else None,
            "l1_reruns": sum(run.attempt - 1 for run in runs) if covered else None,
            "l1_minutes": round(sum((run.end - run.start).total_seconds() for run in runs) / 60) if covered else None,
            "after_l1_h": hours(end - max(run.end for run in runs)) if runs else None,
        })
    return {"since": since, "skipped": skipped, "rows": rows, "median": median_summary(rows, data.settings)}


def next_start(runs: list[Run], failed: Run, merged: datetime) -> datetime:
    return min((run.start for run in runs if run.start > failed.end), default=merged)


def hours(span: timedelta) -> float:
    return round(span.total_seconds() / 3600, 1)


def median_summary(rows: list[dict], settings: Settings) -> dict:
    summary = {}
    for kind, label in ((False, "code"), (True, "docs")):
        group = [row for row in rows if row["docs_only"] == kind and row["total_h"] > settings.median_floor_hours]
        if not group:
            continue
        summary[label] = {"prs": len(group)}
        for column in ("total_h", "work_h", "tail_h", "commits", "catchup_merges", "l1_runs", "l1_reruns",
                       "l1_minutes", "after_l1_h"):
            values = [row[column] for row in group if row[column] is not None]
            if values:
                summary[label][column] = round(statistics.median(values), 1)
    return summary


# --- gaps --------------------------------------------------------------------------------------------------------

def commit_kind(subject: str, files: list[str], settings: Settings) -> str:
    for kind, pattern in settings.commit_kinds:
        if re.search(pattern, subject):
            return kind
    return "docs" if files and docs_only(files) else "impl"


def gaps(data: Data, since: str | None) -> dict:
    counted, skipped = data.sample(since)
    total, count, long = collections.Counter(), collections.Counter(), collections.Counter()

    def add(kind: str, span: timedelta):
        gap = span.total_seconds() / 3600
        total[kind] += gap
        count[kind] += 1
        if gap > data.settings.long_gap_hours:
            long[kind] += gap

    for pr, fork in counted:
        previous = None
        for commit in data.history.line(fork, pr["headRefOid"]):
            kind = ("catchup-merge" if commit.parents > 1
                    else commit_kind(commit.subject, data.history.touched(commit.sha), data.settings))
            if previous is not None:
                add(kind, commit.time - previous)
            previous = commit.time
        if previous is not None:
            add("to-merge", when(pr["mergedAt"]) - previous)
    return {"since": since, "skipped": skipped, "long_gap_hours": data.settings.long_gap_hours,
            "kinds": {kind: {"hours": round(total[kind], 1), "gaps": count[kind],
                             "hours_in_long_gaps": round(long[kind], 1)} for kind, _ in total.most_common()}}


# --- l1 ------------------------------------------------------------------------------------------------------------

def unclassified_failures(data: Data, classes: Path | None, since: str | None) -> dict:
    known = set()
    if classes and classes.exists():
        with classes.open(encoding="utf-8") as stream:
            known = {row["run"] for row in csv.DictReader(stream, delimiter="\t")}
    counted, skipped = data.sample(since)
    failed, rerun = [], []
    for pr, fork in counted:
        for run in data.l1_runs(pr, data.history.line(fork, pr["headRefOid"])):
            if run.id in known:
                continue
            if run.conclusion == "failure":
                failed.append({"pr": pr["number"], "run": run.id})
            elif run.attempt > 1:
                # gh shows the last attempt; an earlier one may have failed, and only its log says how.
                rerun.append({"pr": pr["number"], "run": run.id, "attempts": run.attempt})
    return {"since": since, "skipped": skipped, "failed": failed, "rerun": rerun}


# --- tokens --------------------------------------------------------------------------------------------------------

def transcripts(projects: Path, match: str):
    """(path, subagent metadata, or None for a main thread) of every transcript of a matching working directory."""
    for folder in sorted(projects.iterdir()):
        if not folder.is_dir() or match not in folder.name:
            continue
        for path in sorted(folder.glob("*.jsonl")):
            yield path, None
        for path in sorted(folder.glob("*/subagents/*.jsonl")):
            meta = path.with_suffix(".meta.json")
            yield path, json.loads(meta.read_text(encoding="utf-8")) if meta.exists() else {}


def role_of(meta: dict | None, settings: Settings) -> str:
    if meta is None:
        return "main-thread"
    if (meta.get("agentType") in settings.reviewer_types
            or re.search(settings.review_words, meta.get("description", ""), re.IGNORECASE)):
        return "review"
    return "subagent"


def owner(branch: str, prs_by_branch: dict[str, int], settings: Settings) -> str:
    # The main session merges and coordinates on the base line; spreading that into the pull requests would charge
    # every card for the main session's work (proposal 10.6, step 2).
    if branch in settings.main_branches:
        return MAIN_SESSION
    return str(prs_by_branch[branch]) if branch in prs_by_branch else OUTSIDE


def phase_of(moment: datetime, row: dict | None) -> str:
    if row is None:
        return "-"
    if moment < when(row["first"]):
        return "before-first-commit"
    if moment > when(row["merged"]):
        return "after-merge"
    if any(when(start) <= moment < when(stop) for start, stop in row["failed_l1"]):
        return "after-failed-l1"
    return "work" if moment <= when(row["last"]) else "tail"


def read_replies(projects: Path, match: str, settings: Settings) -> dict[str, dict]:
    """Each reply once. One reply is written as several lines; a line may carry zeros, so each kind takes its
    largest value."""
    replies: dict[str, dict] = {}
    for path, meta in transcripts(projects, match):
        role = role_of(meta, settings)
        with path.open(encoding="utf-8") as stream:
            for line in stream:
                try:
                    record = json.loads(line)
                except json.JSONDecodeError:
                    continue  # A line cut by a crash says nothing; the others still count.
                message = record.get("message") if isinstance(record.get("message"), dict) else {}
                usage, identity = message.get("usage"), message.get("id")
                if not usage or not identity or not record.get("timestamp"):
                    continue
                reply = replies.setdefault(identity, {
                    "time": when(record["timestamp"]), "branch": record.get("gitBranch") or "",
                    "model": message.get("model") or "?", "role": role, "usage": collections.Counter()})
                for kind in TOKEN_KINDS:
                    reply["usage"][kind] = max(reply["usage"][kind], int(usage.get(kind) or 0))
    return replies


def tokens(data: Data, projects: Path, match: str) -> dict:
    phases_file = data.folder / "phases.json"
    if not phases_file.exists():
        raise ToolError(f"{phases_file} not found: run phases first")
    counted = json.loads(phases_file.read_text(encoding="utf-8"))
    by_pr = {str(row["pr"]): row for row in counted["rows"]}
    prs_by_branch = {row["branch"]: row["pr"] for row in counted["rows"]}
    replies = read_replies(projects, match, data.settings)
    totals: dict[tuple, collections.Counter] = collections.defaultdict(collections.Counter)
    for reply in replies.values():
        who = owner(reply["branch"], prs_by_branch, data.settings)
        totals[(who, phase_of(reply["time"], by_pr.get(who)), reply["model"], reply["role"])].update(reply["usage"])
    table = [{"owner": who, "phase": phase, "model": model, "role": role, **dict(counter)}
             for (who, phase, model, role), counter in sorted(totals.items())]
    ratios = {}
    for who in by_pr:
        review, rest = collections.Counter(), collections.Counter()
        for row in table:
            if row["owner"] == who:
                (review if row["role"] == "review" else rest).update({kind: row.get(kind, 0) for kind in TOKEN_KINDS})
        ratios[who] = {kind: round(review[kind] / rest[kind], 3) if rest[kind] else None for kind in TOKEN_KINDS}
    earliest = min((reply["time"] for reply in replies.values()), default=None)
    return {"since": counted.get("since"), "earliest_record": earliest.isoformat() if earliest else None,
            "messages": len(replies),
            "not_in_sample": "cloud sessions, other machines, deleted or cleaned-up transcripts",
            "rows": table, "review_over_rest": ratios}


# --- command line --------------------------------------------------------------------------------------------------

def last_milestone(field: str = "commit") -> str | None:
    if not MILESTONES.exists():
        return None
    entries = json.loads(MILESTONES.read_text(encoding="utf-8")).get("milestones", [])
    return entries[-1].get(field) if entries else None


def write(folder: Path, name: str, result: dict) -> None:
    target = folder / f"{name}.json"
    target.write_text(json.dumps(result, ensure_ascii=False, indent=1), encoding="utf-8")
    print(json.dumps({key: value for key, value in result.items() if key != "rows"}, ensure_ascii=False, indent=1))
    print(f"written {target}", file=sys.stderr)


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--workflow", default=Settings._field_defaults["workflow"])
    parser.add_argument("--remote", default=Settings._field_defaults["remote"])
    parser.add_argument("--main-branches", default=",".join(Settings._field_defaults["main_branches"]))
    commands = parser.add_subparsers(dest="command", required=True)

    command = commands.add_parser("fetch")
    command.add_argument("--out", type=Path, required=True)
    command.add_argument("--limit", type=int, default=30)
    command.add_argument("--base", default="master")
    command.add_argument("--gh", default="gh")
    command.add_argument("--pause", type=float, default=2.0)
    command.add_argument("--since-date", help="YYYY-MM-DD; the default is the last milestone's date")
    command.set_defaults(handler=lambda a, s: fetch(a.out, a.limit, a.base, a.gh, a.pause,
                                                    a.since_date or last_milestone("date"), s))

    def analysis(name, count, **extra):
        sub = commands.add_parser(name)
        sub.add_argument("--data", type=Path, required=True)
        sub.add_argument("--since", help="a commit; the default is the last milestone")
        for flag, options in extra.items():
            sub.add_argument(flag, **options)

        def handler(a, s):
            data = Data(a.data, GitHistory(), s)
            write(a.data, name, count(a, data, a.since or last_milestone()))
        sub.set_defaults(handler=handler)

    analysis("phases", lambda a, d, since: phases(d, since))
    analysis("gaps", lambda a, d, since: gaps(d, since))
    analysis("l1", lambda a, d, since: unclassified_failures(d, a.classes, since), **{"--classes": {"type": Path}})
    analysis("tokens", lambda a, d, since: tokens(d, a.projects, a.match),
             **{"--projects": {"type": Path, "default": Path.home() / ".claude" / "projects"},
                "--match": {"default": "GYO-Engine"}})

    arguments = parser.parse_args(argv)
    settings = Settings(workflow=arguments.workflow, remote=arguments.remote,
                        main_branches=tuple(name for name in arguments.main_branches.split(",") if name))
    try:
        arguments.handler(arguments, settings)
    except ToolError as error:
        print(f"pr_timing: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
