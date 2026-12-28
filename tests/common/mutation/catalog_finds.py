"""Which entries of the mutation catalogs no longer match the program at a commit (HEAD by default), and whether the
catalogs can be read at all.

An entry matches when the runner can apply it: its file is there, its find is in it exactly once (find_replace.mutate)
and each filter of its "cases" selects a test case. One that does not tests nothing. It is listed and fails nothing:
a change of the program goes on without it, and before a release the list is worked off, each entry repaired or
retired (v8-arch-gyo2-mutation-retirement; card-flow 4.3 and 9). Nothing records it: this script finds the same list
again at any commit.

What fails is what would hide entries or cannot be meant: a catalog that is not UTF-8 or not JSON, an entry without a
field the runner reads, a file that is there but not UTF-8, more than MOST_ENTRIES entries in all the catalogs.

The usual causes of a filter that selects nothing are a comma of a case's name not written \\, which doctest splits
at, and a case renamed since (v8-arch-gyo2-mutation-speed 2). The filters are compared with the names of every tracked
C++ source's cases, not only the entry's executable's: which sources an executable has is not known without a
configured build, where the runner asks the executable itself.

It reads the commit's blobs, never the working tree: the runner mutates the working tree without committing, so no
mutant makes this check fail but a mutant of the check itself (or of what it imports). A catalog is what
catalogs.is_catalog and catalogs.catalogs_in say one is; every entry's file is relative to the repository root.
It is stricter than the runner in two ways, both with no instance today: a file that is not UTF-8 fails even when
its find is ASCII (catalogs.blobs_at decodes), and an entry's file must be the path git lists it at ("./src/a.cpp"
is not at the commit, though the runner would open it).
The CI workflow's catalogs job runs this script on every event, the documentation-only ones that skip L1 included,
and the CI gate requires its success; CTest also runs it as mutation.catalogs_at_head. It is not a test_*.py module, so no unittest discover of a mutant's
command loads it.

Usage: python3 -B tests/common/mutation/catalog_finds.py [--commit REV | --tree TREE] [--since REV]
--tree checks a tree no commit holds yet: tools/merge_step.py catalogs gives it the tree git merge-tree writes, so
the merge step sees an entry that each side's own merge commit passes but their merge strands.
--since adds how many entries more or fewer than at REV there are.
Exit status: 0 whether or not entries are listed, 3 (a verdict) when something fails; anything else is an error of the
check (1 for an unexpected one, such as a git failure; 2 for wrong arguments), never a verdict.
"""
import argparse
import dataclasses
import json
import re
import subprocess
import sys
import typing

import catalogs
import find_replace
import selection

# The fields the runner reads to apply an entry (run_mutations.py).
FIELDS = ("file", "find", "replace")
# The most entries all catalogs may hold together: without a limit they grew by 1,525 in 67 merges, and running them
# all took days. It is the user's limit, not an aim (2026-12-28, card-flow 4.3): at it, one more takes the place of
# another. The program reads the number here only.
MOST_ENTRIES = 1000
# A verdict, as tools/merge_step.py's: an uncaught error exits 1 and must not read as one.
VERDICT = 3


@dataclasses.dataclass(frozen=True)
class Failure:
    catalog: str
    mutant: typing.Optional[str]  # None when the catalog as a whole fails; "#N" for the N-th entry without an id
    reason: str

    def key(self):
        return self.catalog, self.mutant or ""


@dataclasses.dataclass(frozen=True)
class Read:
    """Files read at a commit: their bytes, and the paths whose bytes are not UTF-8 (not read)."""
    contents: dict
    not_utf8: frozenset


@dataclasses.dataclass(frozen=True)
class Result:
    failures: tuple
    unmatched: tuple  # Failures of the entries that do not match the program: listed, no verdict
    catalogs: int
    entries: int
    files: int


class CaseNames:
    """The test cases of a commit's C++ sources ({path: text}), to ask whether a filter selects one. A name partly made
    by something else than a literal (a macro's parameter, a template case's type) is known by a filter with * for
    that part; a macro that wraps TEST_CASE is read where it is defined, so its cases are known by that filter. A name
    with nothing written, or that selection does not read, is in `unread` ("path:line") and selects nothing: as * it would pass every entry unseen."""

    def __init__(self, texts):
        names, patterns, self.unread, self.known = set(), set(), [], {}
        for path, text in sorted(texts.items()):
            for case in selection.case_macros(text):
                template = case.macro == "TEST_CASE_TEMPLATE"
                if not (case.read and any(case.written)):
                    self.unread.append(f"{path}:{case.first}")
                elif template or None in case.written:
                    patterns.add(case.name("*") + ("<*>" if template else ""))
                else:
                    names.add(case.name())
        self.names, self.patterns = "\n".join(sorted(names)), sorted(patterns)

    def selects(self, case_filter):
        if case_filter not in self.known:
            expression = "".join(".*" if c == "*" else "." if c == "?" else re.escape(c) for c in case_filter)
            self.known[case_filter] = bool(re.search(f"^{expression}$", self.names, re.I | re.M)) or any(
                catalogs.overlap(case_filter, pattern) for pattern in self.patterns)
        return self.known[case_filter]


def case_failure_of(mutant, cases):
    """Why the runner would not run a doctest entry for its "cases", or None."""
    if "command" in mutant or not isinstance(mutant.get("cases"), str):
        return None
    filters = catalogs.doctest_filters(mutant["cases"])
    missing = [f for f in filters if not cases.selects(f)]
    if not missing:
        return None
    comma = ' ("cases" is split at each comma: one in a case\'s name is written \\,)' if len(filters) > 1 else ""
    unread = f" that can be read; these names cannot: {', '.join(cases.unread)}" if cases.unread else ""
    return f"cases: {', '.join(map(repr, missing))} selects no test case of the commit{unread}{comma}"


def check(catalog_texts, read, present, catalogs_not_utf8=frozenset(), cases=None):
    """The Result of a commit's catalogs against the files they name.

    catalog_texts: {path: text} of the files named as catalogs that are UTF-8; catalogs_not_utf8: those that are not;
    read: a set of paths -> Read, called once with every file an entry names that is at the commit; present: every
    path at the commit; cases: the CaseNames of the commit (None: the "cases" are not looked at)."""
    failures, unmatched = [Failure(path, None, "is not UTF-8") for path in catalogs_not_utf8], []
    found = {}
    for path, text in catalog_texts.items():
        try:
            found.update(catalogs.catalogs_in({path: text})[0])
        except json.JSONDecodeError as error:
            failures.append(Failure(path, None, f"is not JSON ({error})"))
    named = {m["file"] for mutants in found.values() for m in mutants
             if isinstance(m, dict) and isinstance(m.get("file"), str)}
    files = read(named & present)
    for path, mutants in found.items():
        for index, mutant in enumerate(mutants, 1):
            if reason := failure_of(mutant, files):
                failures.append(Failure(path, identity(mutant, index), reason))
            elif reason := mismatch_of(mutant, present, files) or (cases and case_failure_of(mutant, cases)):
                unmatched.append(Failure(path, identity(mutant, index), reason))
    entries = sum(map(len, found.values()))
    if entries > MOST_ENTRIES:
        failures.append(Failure("all catalogs", None, f"{entries} entries, more than the {MOST_ENTRIES} there may be: "
                                                      f"take out as many as you add"))
    return Result(tuple(sorted(failures, key=Failure.key)), tuple(sorted(unmatched, key=Failure.key)), len(found),
                  entries, len(files.contents) + len(files.not_utf8))


def identity(mutant, index):
    """An entry's id, or its place in the catalog when it has none."""
    if isinstance(mutant, dict) and "id" in mutant:
        return str(mutant["id"])
    return f"#{index}"


def failure_of(mutant, files):
    """Why an entry cannot be read, whatever the program is, or None."""
    if not isinstance(mutant, dict):
        return "the entry is not an object"
    missing = [field for field in FIELDS if not isinstance(mutant.get(field), str)]
    if missing:
        return f"lacks {', '.join(missing)}"
    return f"{mutant['file']} is not UTF-8" if mutant["file"] in files.not_utf8 else None


def mismatch_of(mutant, present, files):
    """Why an entry that can be read does not match the program at the commit, or None."""
    path = mutant["file"]
    if path not in present:
        return f"{path} is not at the commit"
    try:
        find_replace.mutate(files.contents[path], mutant["find"], mutant["replace"])
    except find_replace.Stale as stale:
        return f"find is in {path} {stale.count} times, not once"
    return None


def entries_at(commit, root):
    """How many entries all the catalogs of a commit hold together."""
    return sum(map(len, catalogs.catalogs_at(commit, root=root).values()))


def texts_at(commit, paths, root):
    """({path: text}, {paths that are not UTF-8}) of files at a commit. One `git cat-file --batch` reads them all;
    only when one is not UTF-8 is each read again on its own, to name it."""
    try:
        return catalogs.blobs_at(commit, paths, root=root), frozenset()
    except UnicodeDecodeError:
        texts, not_utf8 = {}, set()
        for path in paths:
            try:
                texts.update(catalogs.blobs_at(commit, [path], root=root))
            except UnicodeDecodeError:
                not_utf8.add(path)
        return texts, frozenset(not_utf8)


def case_sources(treeish, root):
    """The C++ sources at a commit or tree that may define a test case."""
    done = subprocess.run(["git", "-C", str(root), "grep", "-l", "-z", "-E", "TEST_CASE|SCENARIO", treeish, "--",
                           *(f"*{extension}" for extension in selection.CXX)], stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True, encoding="utf-8")
    if done.returncode not in (0, 1):  # 1: none
        raise subprocess.CalledProcessError(done.returncode, done.args, stderr=done.stderr)
    return [path.removeprefix(f"{treeish}:") for path in done.stdout.split("\0") if path]


def report(title, failures):
    return "\n".join([title, *(f"  {f.catalog}:  {f.reason}" if f.mutant is None else
                               f"  {f.catalog}  {f.mutant}:  {f.reason}" for f in failures)])


def main(argv=None, root=catalogs.REPOSITORY):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    where = parser.add_mutually_exclusive_group()
    where.add_argument("--commit", default="HEAD")
    where.add_argument("--tree")
    parser.add_argument("--since", help="a commit to count the entries of too")
    args = parser.parse_args(argv)
    if args.tree is None:
        treeish = catalogs.git("rev-parse", "--verify", f"{args.commit}^{{commit}}", root=root)
        label = treeish
    else:
        treeish = catalogs.git("rev-parse", "--verify", f"{args.tree}^{{tree}}", root=root)
        label = f"tree {treeish}"
    present = {p for p in catalogs.git("ls-tree", "-r", "-z", "--name-only", treeish, root=root).split("\0") if p}
    texts, not_utf8 = texts_at(treeish, sorted(p for p in present if catalogs.is_catalog(p)), root)

    def read(paths):
        contents, bad = texts_at(treeish, sorted(paths), root)
        return Read({p: text.encode("utf-8") for p, text in contents.items()}, bad)
    sources, unread = texts_at(treeish, case_sources(treeish, root), root)
    cases = CaseNames(sources)
    cases.unread += sorted(unread)
    result = check(texts, read, present, not_utf8, cases)
    if result.unmatched:
        print(report(f"{len(result.unmatched)} entries do not match the program at {label}: not run, and repaired or "
                     f"retired before the next release (card-flow 9)", result.unmatched))
    if result.failures:
        print(report(f"{len(result.failures)} failures at {label}: to be repaired in this change", result.failures))
    since = "" if args.since is None else f" ({result.entries - entries_at(args.since, root):+} since {args.since})"
    print(f"checked at {label}: {result.catalogs} catalogs, {result.entries} of at most {MOST_ENTRIES} entries{since}, "
          f"{result.files} files, "
          f"{len(cases.unread)} test case names not readable{''.join(f' {place}' for place in cases.unread)}")
    return VERDICT if result.failures else 0


if __name__ == "__main__":
    sys.exit(main())
