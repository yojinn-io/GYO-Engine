#!/usr/bin/env python3
"""The mechanical parts of the main session's merge step. It never merges, never commits and never writes the HANDOFF.

``rule-class``  whether a change may be merged under the standing permission, or waits for the user (exit 3).
``milestone``   how many merged pull requests changed programs since the last milestone (exit 3 when one is due).
``catalogs``    whether every mutation catalog entry's find is there once in the tree the merge would make (exit 3
                when one is not). Each pull request's own merge commit may pass while their merge does not: a
                documentation-only change, which card-flow 5.2 lets a later merge reuse L1 over, can add an entry on
                a line another pull request rewrites.
``unclassified``  which mutation results of the pull request's branch have no classification yet (exit 3 when any), by
                the ledger's own command (tests/common/mutation/ledger.py), and which programs and tests changed after
                the last commit that has results. It shows, and blocks nothing: a result of an earlier commit counts
                as classified, and whether every chosen mutant ran is not known. That last commit may hold a run of a
                few mutants only: the ledger's count for each commit, printed above it, tells (skipped ones are
                counted too). A branch without a ledger is exit 1, not a pass: a wrong branch name and a change
                without mutants look the same. "killed, not known to be of a clean checkout" is an old record when its
                run is older than v8-arch-gyo2-harness-mutation-tool-fixes: the runner did not note it before. A line
                that says "survived" is a survivor, with that suffix or without.
``cold-store``  move a finished batch's documents to the cold store (tools/cold_store.py move): the removal and the
                index are staged for the main session to commit with the batch's HANDOFF row.
``leftovers``   what the steps after a merge (card-flow 5.3) still owe (exit 3 when anything is): a merged pull
                request without its HANDOFF row, a merged batch's documents still in the tree, a follow-up whose
                trigger has come. ``rule-class``, which runs before every merge, prints them too, whatever its verdict.

What ``leftovers`` cannot tell, by choice (a list with false entries stops being read):
- It does not ask a documentation-only pull request for a row, nor any merged up to handoff_rows_since
  (tools/rule_paths.json).
- A row that records several merges in one name (merge-476-495-491) counts for the first number only. None has been
  written that way since handoff_rows_since.
- A batch counts as over when no branch, local or remote, holds an unmerged commit titled with its code (and, for a
  trigger, master holds one that is). So a batch between two of its pull requests, or whose declaration another one merged ahead, is listed
  too early, and a batch whose branch keeps an unmerged commit is not listed: the last line names those.
- A trigger is read only as "#N 合併後" or "`<batch code>` 合併後" (or 合併時), and only when everything that clause
  names has merged. "The next time X is touched" and any other name are not judged, nor is a row any item of which is
  marked handled. The last line counts both.
- A pull request counts as merged by the title of its own merge commit. One that came in with another pull request
  (#499) has none and stays under "waiting for", as one still open does.
- Whatever stands in the trigger cell is read as the present trigger: do not quote a former one there.

Exit 0 and 3 are verdicts; anything else (1 for an unexpected error, 2 for wrong arguments) is not.
"""

import argparse
import fnmatch
import json
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "build" / "ci" / "common"))
import ci_scope  # noqa: E402

VERDICT = 3
RULES = HERE / "rule_paths.json"
MILESTONES = HERE / "milestones.json"
MERGE_SUBJECT = re.compile(r"^Merge pull request #(\d+) ")

LOCAL_CHECK = HERE.parent / "build" / "ci" / "local" / "local_check.json"
FEATURE_LINES = "docs/architecture/target/v2/feature-lines.zh-Hant.md"
FEATURE_TRIGGER = "觸發："
BATCH_MARKER = re.compile(r"<!-- batch: (\S+) -->\s*")
BATCH_CODE = r"v8-[A-Za-z0-9_.-]+"
# "#N 合併後，下一次動 X" waits for a second condition no program can read.
AFTER_MERGE = re.compile(rf"(?:#\d+|`{BATCH_CODE}`)[^#`；。，]{{0,12}}合併[後時](?!，(?:下一次|下次))")
HANDLED = re.compile(r"已(?:完成|處理|做|開卡)|\d{4}-\d\d-\d\d[^；。]{0,8}(?:開卡|另開|完成|做完|合併(?![後時]))")
TITLE_LENGTH = 60
LEDGER_HEADS = re.compile(r"^results of each head: (.*)$", re.MULTILINE)


def git(root: Path, *arguments: str) -> str:
    return subprocess.run(["git", *arguments], cwd=root, check=True, capture_output=True, text=True,
                          encoding="utf-8", timeout=60).stdout


def show(root: Path, revision: str, path: str) -> str | None:
    """A file at a revision, or None when the revision does not have it."""
    result = subprocess.run(["git", "show", f"{revision}:{path}"], cwd=root, capture_output=True, text=True,
                            encoding="utf-8", timeout=60)
    return result.stdout if result.returncode == 0 else None


def matches(path: str, entry: str) -> bool:
    if entry.endswith("/"):
        return path.startswith(entry)
    if "*" in entry:
        return fnmatch.fnmatchcase(path, entry)
    return path == entry


def mutants(text: str | None, where: str) -> dict[str, dict]:
    """The mutants of one list by id; an absent list has none. A list that does not parse is an error, not an
    empty list: reading it as empty would let every guard it held go unchecked."""
    if text is None:
        return {}
    try:
        entries = json.loads(text)["mutants"]
    except (ValueError, KeyError, TypeError) as error:
        raise ValueError(f"{where}: not a mutant list ({error})") from None
    found = {}
    for entry in entries:
        if entry["id"] in found:
            raise ValueError(f"{where}: mutant id {entry['id']} appears twice")
        found[entry["id"]] = entry
    return found


def guard_changes(root: Path, base: str, head: str, path: str, ignores) -> tuple[list[str], list[str]]:
    """(weakened, to review) for one mutant list. Deleting a guarding mutant, or taking any clause off its guards,
    always weakens the check. Any other changed field may tighten it, follow a rewrite of the code or loosen it; a
    program cannot tell which, so the main session judges each one before merging."""
    before = mutants(show(root, base, path), f"{base}:{path}")
    after = mutants(show(root, head, path), f"{head}:{path}")
    weakened, review = [], []
    for identifier, mutant in before.items():
        if not mutant.get("guards"):
            continue
        now = after.get(identifier)
        if now is None:
            weakened.append(f"{path}: guarding mutant {identifier} deleted")
            continue
        dropped = sorted(set(mutant["guards"]) - set(now.get("guards") or []))
        if dropped:
            weakened.append(f"{path}: mutant {identifier} no longer guards {dropped}")
        changed = sorted(key for key in set(mutant) | set(now) if key not in ignores and now.get(key) != mutant.get(key))
        if changed:
            review.append(f"{path}: {', '.join(changed)} of guarding mutant {identifier} changed")
    return weakened, review


def rule_reasons(root: Path, base: str, head: str, rules: dict) -> tuple[list[str], list[str]]:
    """(why the change is rule-class, guarding mutants the main session checks before merging)."""
    start = git(root, "merge-base", base, head).strip()
    reasons, review = [], []
    for path in ci_scope.diff_paths(root, start, head):
        if any(matches(path, entry) for entry in rules["review_paths"]):
            review.append(f"{path}: changed")
            continue
        for kind in ("rule_text", "rule_programs"):
            entry = next((entry for entry in rules[kind] if matches(path, entry)), None)
            if entry:
                reasons.append(f"{path}: {kind} ({entry})")
                break
        else:
            if fnmatch.fnmatchcase(Path(path).name, rules["mutant_lists"]):
                weakened, changed = guard_changes(root, start, head, path, rules["mutant_review_ignores"])
                reasons.extend(weakened)
                review.extend(changed)
    return reasons, review


def contains(root: Path, revision: str, commit: str) -> bool:
    return subprocess.run(["git", "merge-base", "--is-ancestor", commit, revision], cwd=root,
                          timeout=60).returncode == 0


def code_merges(root: Path, since: str, head: str) -> list[int]:
    """Pull requests merged on the first-parent line after `since` whose merge changed more than documentation."""
    if not contains(root, head, since):
        raise ValueError(f"the last milestone {since} is not an ancestor of {head}")
    numbers = []
    for line in git(root, "log", "--first-parent", "--merges", "--format=%H %s", f"{since}..{head}").splitlines():
        commit, _, subject = line.partition(" ")
        match = MERGE_SUBJECT.match(subject)
        if match and not ci_scope.docs_only(ci_scope.diff_paths(root, f"{commit}^1", commit)):
            numbers.append(int(match.group(1)))
    return sorted(numbers)


def milestone_due(root: Path, head: str, milestones: dict, every: int) -> tuple[bool, str]:
    if not milestones["milestones"]:
        raise ValueError("no milestone recorded to count from")
    last = milestones["milestones"][-1]
    merged = code_merges(root, last["commit"], head)
    summary = (f"{len(merged)}/{every} program-changing pull requests since {last['commit']} ({last['date']}): "
               f"{' '.join(f'#{n}' for n in merged) or 'none'}")
    return len(merged) >= every, summary


def document(root: Path, revision: str, path: str) -> str:
    """A record the leftovers are judged from; without it nothing can be said, which is not the same as none left."""
    text = show(root, revision, path)
    if text is None:
        raise ValueError(f"{path} is not at {revision}")
    return text


def cells(row: str) -> list[str]:
    return [cell.strip() for cell in re.split(r"(?<!\\)\|", row.strip().removeprefix("|").removesuffix("|"))]


def missing_rows(root: Path, handoff: str, since: str, master: str, head: str) -> list[str]:
    folder = handoff.rpartition("/")[0] + "/"
    archives = [path for path in git(root, "ls-tree", "--name-only", head, folder).splitlines()
                if fnmatch.fnmatchcase(path, folder + "handoff-*.md")]
    rows = [cells(line)[0] for path in (handoff, *archives) for line in document(root, head, path).splitlines()
            if line.startswith("|")]
    return [f"#{number}: no HANDOFF row (a decision named ...-merge-{number})"
            for number in code_merges(root, since, master)
            if not any(re.search(rf"merge-{number}(?!\d)", row) for row in rows)]


class Merged:
    """What has merged into master: pull requests by number, batches by the code in their commits' titles."""

    def __init__(self, root: Path, master: str, head: str):
        self.titles = git(root, "log", "--format=%s", master)
        self.unmerged = git(root, "log", "--format=%s", head, "--branches", "--remotes", "--not", master)
        self.numbers = [match[1] for title in self.titles.splitlines() if (match := MERGE_SUBJECT.match(title))]

    def names(self, titles: str, code: str) -> bool:
        # A title may add to the code ("（code 第 2 步）"); a longer code is another batch.
        return re.search(rf"(?<![A-Za-z0-9_.-]){re.escape(code)}(?![A-Za-z0-9_-])", titles) is not None

    def going(self, code: str) -> bool:
        return self.names(self.unmerged, code)

    def batch(self, code: str) -> bool:
        return self.names(self.titles, code) and not self.going(code)

    def missing(self, clause: str) -> set[str]:
        return ({f"#{number}" for number in re.findall(r"#(\d+)", clause) if number not in self.numbers}
                | {code for code in re.findall(rf"`({BATCH_CODE})`", clause) if not self.batch(code)})


def warm_batches(root: Path, merged: Merged, head: str) -> tuple[list[str], list[str]]:
    """(batches over whose documents are still in the tree, those an unmerged commit still names)."""
    marked: dict[str, list[str]] = {}
    listing = subprocess.run(["git", "grep", "-z", "-n", "--full-name", "-I", "-e", "^<!-- batch: ", head, "--", "*.md"],
                             cwd=root, capture_output=True, text=True, encoding="utf-8", timeout=60)
    if listing.returncode not in (0, 1):  # 1: no match at all
        raise ValueError(f"git grep: {listing.stderr.strip()}")
    for record in listing.stdout.split("\n"):
        if record:
            name, number, text = record.split("\0", 2)
            marker = BATCH_MARKER.fullmatch(text)
            if number == "1" and marker:
                marked.setdefault(marker[1], []).append(name.removeprefix(f"{head}:"))
    over = [f"{batch}: still in the tree, no unmerged commit names it (cold-store it once its card is done): "
            + " ".join(paths) for batch, paths in sorted(marked.items()) if not merged.going(batch)]
    return over, [batch for batch in sorted(marked) if merged.going(batch)]


def conditions(trigger: str | None) -> list[str] | None:
    """The clauses that wait for a merge, none when no clause is one a program can read; None for a handled row."""
    text = re.sub(r"~~.*?~~", "", trigger or "").replace("*", "")
    return (None if trigger is None or HANDLED.search(text)
            else [clause for clause in re.split("[；。]", text) if AFTER_MERGE.search(clause)])


def followups(root: Path, table: dict, head: str) -> list[tuple[str, str, str | None]]:
    """(where, item, trigger) of every open follow-up row and every feature line with a trigger, None once merged."""
    path, heading = table["file"], table["heading"]
    found, inside, tables = [], False, 0
    for number, line in enumerate(document(root, head, path).splitlines(), 1):
        if line.startswith("## "):
            inside = line.strip() == heading
        elif not inside or not line.startswith("|"):  # A blank line inside the table does not end it.
            continue
        elif set(line.strip()) <= set("|-: "):
            tables += 1
            if found and found[-1][0] == f"{path}:{number - 1}":  # The line above the rule is the header.
                found.pop()
        else:
            row = cells(line)
            if len(row) < 3:
                raise ValueError(f"{path}:{number}: not a row of item, source and when")
            if not row[0].startswith("~~"):
                # The last cell: an item's code may hold a bar.
                found.append((f"{path}:{number}", row[0], row[-1]))
    if not tables:
        raise ValueError(f"{path}: no table under {heading}")
    lines = document(root, head, FEATURE_LINES)
    if FEATURE_TRIGGER not in lines:
        raise ValueError(f"{FEATURE_LINES}: no line has {FEATURE_TRIGGER}")
    for number, line in enumerate(lines.splitlines(), 1):
        item, separator, trigger = line.partition(FEATURE_TRIGGER)
        if separator:
            found.append((f"{FEATURE_LINES}:{number}", item, None if "已合併" in item else trigger))
    return found


def title(item: str) -> str:
    return item.replace("*", "").strip(" │├└─")[:TITLE_LENGTH]


def leftovers(root: Path, rules: dict, master: str, head: str) -> tuple[list[str], str]:
    """(what is left, what the list covers)."""
    if not contains(root, head, master):
        raise ValueError(f"{head} does not contain {master}: its records are older than the merges, bring it up first")
    since = rules.get("handoff_rows_since")
    if since is None:
        raise ValueError("the rules read are older than handoff_rows_since; give --rules tools/rule_paths.json")
    settings = settings_at(root, head, None, LOCAL_CHECK)
    merged = Merged(root, master, head)
    warm, going = warm_batches(root, merged, head)
    found = [*missing_rows(root, settings["documents"]["handoff"], since, master, head), *warm]
    waiting, unread, named, handled = set(), 0, 0, 0
    for where, item, trigger in followups(root, settings["followups"], head):
        clauses = conditions(trigger)
        handled += clauses is None
        if clauses == []:
            unread += 1
            named += re.search(rf"#\d|`{BATCH_CODE}`", trigger) is not None
        missing = [merged.missing(clause) for clause in clauses or ()]
        waiting.update(*missing)
        if set() in missing:
            found.append(f"{where}: its trigger has come: {title(item)}")
    commit = git(root, "rev-parse", "--short", head).strip()
    return found, (f"leftovers: {len(found) or 'none'} at {commit} (merges up to #{next(iter(merged.numbers), 0)});"
                   f" waiting for {', '.join(sorted(waiting)) or 'none'}\nnot judged: {unread} triggers in no form this"
                   f" reads ({named} of them name a pull request or batch), {handled} rows marked handled;"
                   f" batches in the tree an unmerged commit still names: {', '.join(going) or 'none'}")


def read_json(path: Path) -> dict:
    return json.loads(path.read_text("utf-8"))


def settings_at(root: Path, revision: str, given: Path | None, default: Path) -> dict:
    """A settings file as the revision has it, so the change under judgement cannot rewrite its own rules; a file
    given on the command line wins, and the working tree's copy stands in only before the file has landed."""
    if given is not None:
        return read_json(given)
    text = show(root, revision, default.relative_to(HERE.parent).as_posix())
    return json.loads(text) if text is not None else read_json(default)


def run_rule_class(root: Path, arguments) -> int:
    start = git(root, "merge-base", arguments.base, arguments.head).strip()
    rules = settings_at(root, start, arguments.rules, RULES)
    reasons, review = rule_reasons(root, arguments.base, arguments.head, rules)
    for reason in reasons:
        print(reason)
    print("rule-class: wait for the user's word" if reasons else "not rule-class")
    if review:
        print("for the main session to judge before merging (tightened, rewritten with the code, or loosened;"
              " loosened makes it rule-class):")
        for item in review:
            print(f"  {item}")
    # Shown here because this step cannot be skipped, while the one that lists them after a merge can be forgotten.
    try:
        records = "HEAD" if contains(root, "HEAD", arguments.base) else arguments.base
        found, summary = leftovers(root, settings_at(root, records, arguments.rules, RULES), arguments.base, records)
        if found:
            print("owed from earlier merges, not about this change and no part of the verdict above:")
        for item in found:
            print(f"  {item}")
        print(summary)
        if records != "HEAD":
            print(f"records read at {records}: HEAD does not contain it, and what HEAD alone records is not seen")
    except Exception as error:  # Whatever fails here, the verdict above stands.
        print(f"leftovers: could not be read: {error}", file=sys.stderr)
    return VERDICT if reasons else 0


def run_milestone(root: Path, arguments) -> int:
    due, summary = milestone_due(root, arguments.head,
                                 settings_at(root, arguments.head, arguments.milestones, MILESTONES),
                                 settings_at(root, arguments.head, arguments.rules, RULES)["milestone_every_code_prs"])
    print(summary)
    if due:
        print("a milestone is due")
    return VERDICT if due else 0


def run_catalogs(root: Path, arguments) -> int:
    merged = subprocess.run(["git", "-C", str(root), "merge-tree", "--write-tree", arguments.base, arguments.head],
                            capture_output=True, text=True)
    if merged.returncode:
        # A conflict (or a git error) is not this step's verdict; the merge conditions judge it (card-flow 5.1).
        print(f"catalogs: {arguments.head} does not merge cleanly into {arguments.base}", file=sys.stderr)
        return 1
    tree = merged.stdout.split("\n", 1)[0].strip()
    # The target repository's own check, run as the CI job runs it; its 3 is a verdict, anything else an error.
    check = subprocess.run([sys.executable, "-B", str(root / "tests" / "common" / "mutation" / "catalog_finds.py"),
                            "--tree", tree], cwd=root, capture_output=True, text=True)
    print(check.stdout, end="")
    print(check.stderr, end="", file=sys.stderr)
    if check.returncode == VERDICT:
        print(f"catalogs: merging {arguments.head} would leave a stale find on {arguments.base}, or an entry "
              f"whose cases select no test")
    return check.returncode if check.returncode in (0, VERDICT) else 1


def changed_since_results(root: Path, base: str, head: str, listing: str, mutant_lists: str) -> str:
    """What the last commit with results did not have yet. The files that came with the base are only counted: following
    it does not call for another run, and their names would hide the ones that may."""
    line = LEDGER_HEADS.search(listing)
    if not line:
        return "the ledger did not say which commits its results are of"
    ran = [commit for commit in re.findall(r"\b([0-9a-f]{9}) \d+", line[1])
           if contains(root, head, commit)]
    if not ran:
        return f"the ledger names no commit with results that {head} contains"
    last = min(ran, key=lambda commit: int(git(root, "rev-list", "--count", f"{commit}..{head}")))
    # A catalog under docs/ is no document here: the entries it gained have not run.
    changed = [path for path in ci_scope.diff_paths(root, last, head)
               if not ci_scope.is_documentation(path) or fnmatch.fnmatchcase(Path(path).name, mutant_lists)]
    made = set(ci_scope.diff_paths(root, git(root, "merge-base", base, head).strip(), head))
    own = [path for path in changed if path in made]
    return (f"since {last}, the last commit with results, {len(own)} of the files this change makes differ: "
            f"{' '.join(own) or 'none'}; and {len(changed) - len(own)} it does not make")


def run_unclassified(root: Path, arguments) -> int:
    for revision in (arguments.base, arguments.head):
        if subprocess.run(["git", "rev-parse", "--verify", "--quiet", f"{revision}^{{commit}}"], cwd=root,
                          capture_output=True, timeout=60).returncode:
            print(f"unclassified: {revision} is not a commit here", file=sys.stderr)
            return 1
    ledger = root / "tests" / "common" / "mutation" / "ledger.py"
    result = subprocess.run([sys.executable, "-B", str(ledger), "unclassified", "--branch", arguments.branch], cwd=root,
                            capture_output=True, text=True, encoding="utf-8")
    print(result.stdout, end="")
    print(result.stderr, end="", file=sys.stderr)
    print(changed_since_results(root, arguments.base, arguments.head, result.stdout,
                                settings_at(root, arguments.base, arguments.rules, RULES)["mutant_lists"]))
    # The ledger's 1 is also what Python exits with when the ledger itself breaks; only then is there an error text.
    if result.returncode == 1 and not result.stderr:
        return VERDICT
    if result.returncode:
        print(f"unclassified: {arguments.branch} could not be judged", file=sys.stderr)
    return 1 if result.returncode else 0


def run_cold_store(root: Path, arguments) -> int:
    store = root / "tools" / "cold_store.py"
    # Any failure of the store, a missing store included, is an error, never a verdict.
    return 1 if subprocess.run([sys.executable, str(store), "move", *arguments.batches], cwd=root).returncode else 0


def run_leftovers(root: Path, arguments) -> int:
    try:
        rules = settings_at(root, arguments.head, arguments.rules, RULES)
        found, summary = leftovers(root, rules, arguments.master, arguments.head)
    except ValueError as error:
        print(f"leftovers: could not be read: {error}", file=sys.stderr)
        return 1
    print(*found, summary, sep="\n")
    return VERDICT if found else 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=HERE.parent)
    parser.add_argument("--rules", type=Path, help="default: tools/rule_paths.json at the merge base (rule-class),"
                        " at --base (unclassified) or at --head (milestone, leftovers)")
    commands = parser.add_subparsers(dest="command", required=True)
    rule = commands.add_parser("rule-class")
    rule.add_argument("--base", default="origin/master")
    rule.add_argument("--head", required=True)
    rule.set_defaults(run=run_rule_class)
    milestone = commands.add_parser("milestone")
    milestone.add_argument("--head", default="origin/master")
    milestone.add_argument("--milestones", type=Path, help="default: tools/milestones.json at --head")
    milestone.set_defaults(run=run_milestone)
    catalogs = commands.add_parser("catalogs")
    catalogs.add_argument("--base", default="origin/master")
    catalogs.add_argument("--head", required=True)
    catalogs.set_defaults(run=run_catalogs)
    results = commands.add_parser("unclassified")
    results.add_argument("--branch", required=True, help="the pull request's branch, as its card's worktree names it")
    results.add_argument("--base", default="origin/master")
    results.add_argument("--head", required=True, help="the commit to merge")
    results.set_defaults(run=run_unclassified)
    cold = commands.add_parser("cold-store")
    cold.add_argument("batches", nargs="+", metavar="batch")
    cold.set_defaults(run=run_cold_store)
    left = commands.add_parser("leftovers")
    left.add_argument("--master", default="origin/master", help="whose merges count (default: origin/master)")
    left.add_argument("--head", default="HEAD", help="where the records are read, so the main session can check its"
                      " commit before pushing it (default: HEAD)")
    left.set_defaults(run=run_leftovers)
    arguments = parser.parse_args(argv)
    return arguments.run(arguments.root.resolve(), arguments)


if __name__ == "__main__":
    sys.exit(main())
