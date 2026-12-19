#!/usr/bin/env python3
"""The mechanical parts of the main session's merge step. Read-only: it never merges and never writes the HANDOFF.

``rule-class``  whether a change may be merged under the standing permission (exit 0) or waits for the user (exit 1).
``milestone``   how many merged pull requests changed programs since the last milestone (exit 1 when one is due).
``cold-store``  move a finished batch's documents to the cold store, once that tool exists.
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

MERGE_SUBJECT = re.compile(r"^Merge pull request #(\d+) ")


def git(root: Path, *arguments: str) -> str:
    return subprocess.run(["git", *arguments], cwd=root, check=True, capture_output=True, text=True,
                          encoding="utf-8").stdout


def show(root: Path, revision: str, path: str) -> str | None:
    result = subprocess.run(["git", "show", f"{revision}:{path}"], cwd=root, capture_output=True, text=True,
                            encoding="utf-8")
    return result.stdout if result.returncode == 0 else None


def matches(path: str, entry: str) -> bool:
    if entry.endswith("/"):
        return path.startswith(entry)
    if "*" in entry:
        return fnmatch.fnmatchcase(path, entry)
    return path == entry


def guarded(text: str | None) -> dict[str, dict]:
    """The mutants of one list that guard a clause, by id."""
    if not text:
        return {}
    try:
        mutants = json.loads(text).get("mutants", [])
    except (ValueError, AttributeError):
        return {}
    return {mutant["id"]: mutant for mutant in mutants if isinstance(mutant, dict) and mutant.get("guards")}


def guard_changes(root: Path, base: str, head: str, path: str) -> tuple[list[str], list[str]]:
    """(weakened, to review) for one mutant list. Deleting a guarding mutant, or dropping its guards, always weakens
    the check. A changed `find` or `expect` may tighten it, follow a rewrite of the code or loosen it; a program
    cannot tell which, so the main session judges each one before merging."""
    before = guarded(show(root, base, path))
    after_text = show(root, head, path)
    after = {mutant["id"]: mutant for mutant in (json.loads(after_text).get("mutants", []) if after_text else [])
             if isinstance(mutant, dict)}
    weakened, review = [], []
    for identifier, mutant in before.items():
        now = after.get(identifier)
        if now is None:
            weakened.append(f"{path}: guarding mutant {identifier} deleted")
        elif not now.get("guards"):
            weakened.append(f"{path}: mutant {identifier} no longer guards {mutant['guards']}")
        else:
            changed = [key for key in ("find", "expect") if now.get(key) != mutant.get(key)]
            if changed:
                review.append(f"{path}: {' and '.join(changed)} of guarding mutant {identifier} changed")
    return weakened, review


def rule_reasons(root: Path, base: str, head: str, rules: dict) -> tuple[list[str], list[str]]:
    """(why the change is rule-class, guarding mutants the main session checks before merging)."""
    start = git(root, "merge-base", base, head).strip()
    reasons, review = [], []
    for path in ci_scope.diff_paths(root, start, head):
        for kind in ("rule_text", "rule_programs"):
            entry = next((entry for entry in rules[kind] if matches(path, entry)), None)
            if entry:
                reasons.append(f"{path}: {kind} ({entry})")
                break
        else:
            if fnmatch.fnmatchcase(Path(path).name, rules["mutant_lists"]):
                weakened, changed = guard_changes(root, start, head, path)
                reasons.extend(weakened)
                review.extend(changed)
    return reasons, review


def code_merges(root: Path, since: str, head: str) -> list[int]:
    """Pull requests merged on the first-parent line after `since` whose merge changed more than documentation."""
    numbers = []
    for line in git(root, "log", "--first-parent", "--merges", "--format=%H %s", f"{since}..{head}").splitlines():
        commit, _, subject = line.partition(" ")
        match = MERGE_SUBJECT.match(subject)
        if match and not ci_scope.docs_only(ci_scope.diff_paths(root, f"{commit}^1", commit)):
            numbers.append(int(match.group(1)))
    return sorted(numbers)


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=HERE.parent)
    commands = parser.add_subparsers(dest="command", required=True)
    rule = commands.add_parser("rule-class")
    rule.add_argument("--base", default="origin/master")
    rule.add_argument("--head", required=True)
    rule.add_argument("--rules", type=Path, default=HERE / "rule_paths.json")
    milestone = commands.add_parser("milestone")
    milestone.add_argument("--head", default="origin/master")
    milestone.add_argument("--milestones", type=Path, default=HERE / "milestones.json")
    cold = commands.add_parser("cold-store")
    cold.add_argument("batch")
    arguments = parser.parse_args(argv)
    root = arguments.root.resolve()

    if arguments.command == "rule-class":
        reasons, review = rule_reasons(root, arguments.base, arguments.head,
                                       json.loads(arguments.rules.read_text("utf-8")))
        for reason in reasons:
            print(reason)
        print("rule-class: wait for the user's word" if reasons else "not rule-class")
        if review:
            print("for the main session to judge before merging (tightened, rewritten with the code, or loosened;"
                  " loosened makes it rule-class):")
            for item in review:
                print(f"  {item}")
        return 1 if reasons else 0
    if arguments.command == "milestone":
        settings = json.loads(arguments.milestones.read_text("utf-8"))
        last = settings["milestones"][-1]
        merged = code_merges(root, last["commit"], arguments.head)
        due = len(merged) >= settings["every_code_prs"]
        print(f"{len(merged)}/{settings['every_code_prs']} program-changing pull requests since {last['commit']}"
              f" ({last['date']}): {' '.join(f'#{n}' for n in merged) or 'none'}")
        if due:
            print("a milestone is due")
        return 1 if due else 0
    store = root / "tools" / "cold_store.py"
    if not store.exists():
        print("cold-store has not landed yet: skipped")
        return 0
    return subprocess.run([sys.executable, str(store), "move", arguments.batch], cwd=root).returncode


if __name__ == "__main__":
    sys.exit(main())
