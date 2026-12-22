#!/usr/bin/env python3
"""The mechanical parts of the main session's merge step. It never merges, never commits and never writes the HANDOFF.

``rule-class``  whether a change may be merged under the standing permission, or waits for the user (exit 3).
``milestone``   how many merged pull requests changed programs since the last milestone (exit 3 when one is due).
``catalogs``    whether every mutation catalog entry's find is there once in the tree the merge would make (exit 3
                when one is not). Each pull request's own merge commit may pass while their merge does not: a
                documentation-only change, which card-flow 5.2 lets a later merge reuse L1 over, can add an entry on
                a line another pull request rewrites.
``cold-store``  move a finished batch's documents to the cold store (tools/cold_store.py move): the removal and the
                index are staged for the main session to commit with the batch's HANDOFF row.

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


def code_merges(root: Path, since: str, head: str) -> list[int]:
    """Pull requests merged on the first-parent line after `since` whose merge changed more than documentation."""
    if subprocess.run(["git", "merge-base", "--is-ancestor", since, head], cwd=root, timeout=60).returncode != 0:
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
        print(f"catalogs: merging {arguments.head} would leave a stale find on {arguments.base}")
    return check.returncode if check.returncode in (0, VERDICT) else 1


def run_cold_store(root: Path, arguments) -> int:
    store = root / "tools" / "cold_store.py"
    # Any failure of the store, a missing store included, is an error, never a verdict.
    return 1 if subprocess.run([sys.executable, str(store), "move", *arguments.batches], cwd=root).returncode else 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=HERE.parent)
    parser.add_argument("--rules", type=Path, help="default: tools/rule_paths.json at the merge base (rule-class)"
                        " or at --head (milestone)")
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
    cold = commands.add_parser("cold-store")
    cold.add_argument("batches", nargs="+", metavar="batch")
    cold.set_defaults(run=run_cold_store)
    arguments = parser.parse_args(argv)
    return arguments.run(arguments.root.resolve(), arguments)


if __name__ == "__main__":
    sys.exit(main())
