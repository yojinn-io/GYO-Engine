"""Whether every entry of every mutation catalog applies at a commit (HEAD by default) the way the runner applies it:
find_replace.mutate on the bytes of the entry's file, its find there exactly once. An entry that does not is a test
that tests nothing, and the runner and the selection only report it when they reach it; this check fails the change
that made it so, naming the catalog, the entry, the file and how many times the find is there
(v8-arch-gyo2-harness-catalog-find-check 3, 9).

An entry whose "cases" has a filter that selects no test case fails too: the runner would not run it (no_case). The
usual cause is a comma of a case's name not written \\, which doctest splits at; another is a case renamed since
(v8-arch-gyo2-mutation-speed 2). The filters are compared with the names of every tracked C++ source's cases, not only
the entry's executable's: which sources an executable has is not known without a configured build, where the runner
asks the executable itself.

It reads the commit's blobs, never the working tree: the runner mutates the working tree without committing, so no
mutant makes this check fail but a mutant of the check itself (or of what it imports). A catalog is what
catalogs.is_catalog and catalogs.catalogs_in say one is; every entry's file is relative to the repository root.
It is stricter than the runner in two ways, both with no instance today: a file that is not UTF-8 fails even when
its find is ASCII (catalogs.blobs_at decodes), and an entry's file must be the path git lists it at ("./src/a.cpp"
is not at the commit, though the runner would open it).
The CI workflow's catalogs job runs this script on every event, the documentation-only ones that skip L1 included,
and the CI gate requires its success; CTest also runs it as mutation.catalogs_at_head, so the local check's
ctest -L cpu reports a stale find before a push. It is not a test_*.py module, so no unittest discover of a mutant's
command loads it.

Usage: python3 -B tests/common/mutation/catalog_finds.py [--commit REV | --tree TREE]
--tree checks a tree no commit holds yet: tools/merge_step.py catalogs gives it the tree git merge-tree writes, so
the merge step sees an entry that each side's own merge commit passes but their merge strands.
Exit status: 0 when every entry applies, 3 (a verdict) when one does not; anything else is an error of the check
(1 for an unexpected one, such as a git failure; 2 for wrong arguments), never a verdict.
"""
import argparse
import dataclasses
import functools
import json
import re
import subprocess
import sys
import typing

import catalogs
import find_replace
import selection

# The fields the runner reads to apply an entry (run_mutations.py, authority_scan/run_mutations.py).
FIELDS = ("file", "find", "replace")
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
    catalogs: int
    entries: int
    files: int


def case_patterns(text):
    """({name}, {pattern}) of the doctest cases of a C++ source: the names written out as string literals, and for a
    name partly made by something else (a macro's parameter, a template case's type) a filter with * for that part. A
    macro that wraps TEST_CASE is read where it is defined, so the cases it makes are known by its pattern."""
    names, patterns = set(), set()
    masked = selection.mask(text)
    for macro in selection.CASE_MACRO.finditer(masked):
        opened = macro.end() - 1
        closed, depth, stops = selection.matching(masked, opened, "(", ")"), 0, []
        for index in range(opened + 1, closed):
            depth += (masked[index] in "([{<") - (masked[index] in ")]}>")
            if masked[index] == "," and depth == 0:
                stops.append(index)
        bounds = [opened, *stops, closed]
        at = 1 if macro.group(1) == "TEST_CASE_FIXTURE" and stops else 0
        start, end = bounds[at] + 1, bounds[at + 1]
        decorated = masked.find("*", start, end)  # TEST_CASE("name" * doctest::skip())
        end = end if decorated < 0 else decorated
        name, made, last = "", False, start
        for literal in selection.LITERAL.finditer(text, start, end):
            gap = bool(masked[last:literal.start()].strip())
            name += ("*" if gap else "") + selection.unescape(literal.group(1))
            made, last = made or gap, literal.end()
        if masked[last:end].strip():
            name, made = name + "*", True
        if macro.group(1) == "TEST_CASE_TEMPLATE":
            name, made = name + "<*>", True
        if macro.group(1) == "SCENARIO":
            name = "  Scenario: " + name
        (patterns if made else names).add(name)
    return names, patterns


class CaseNames:
    """The test cases of a commit's C++ sources ({path: text}), to ask whether a filter selects one."""

    def __init__(self, texts):
        found = [case_patterns(text) for text in texts.values()]
        self.names = "\n".join(sorted(set().union(*(names for names, _ in found))))
        self.patterns = sorted(set().union(*(patterns for _, patterns in found)))
        self.selects = functools.cache(self.selects)

    def selects(self, case_filter):
        expression = "".join(".*" if c == "*" else "." if c == "?" else re.escape(c) for c in case_filter)
        return re.search(f"^{expression}$", self.names, re.I | re.M) is not None or any(
            catalogs.overlap(case_filter, pattern) for pattern in self.patterns)


def case_failure_of(mutant, cases):
    """Why the runner would not run a doctest entry for its "cases", or None."""
    if "command" in mutant or not isinstance(mutant.get("cases"), str):
        return None
    filters = catalogs.doctest_filters(mutant["cases"])
    missing = [f for f in filters if not cases.selects(f)]
    if not missing:
        return None
    comma = ' ("cases" is split at each comma: one in a case\'s name is written \\,)' if len(filters) > 1 else ""
    return f"cases: {', '.join(map(repr, missing))} selects no test case{comma}"


def check(catalog_texts, read, present, catalogs_not_utf8=frozenset(), cases=None):
    """The Result of a commit's catalogs against the files they name.

    catalog_texts: {path: text} of the files named as catalogs that are UTF-8; catalogs_not_utf8: those that are not;
    read: a set of paths -> Read, called once with every file an entry names that is at the commit; present: every
    path at the commit; cases: the CaseNames of the commit (None: the "cases" are not looked at)."""
    failures = [Failure(path, None, "is not UTF-8") for path in catalogs_not_utf8]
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
            reason = failure_of(mutant, present, files) or (cases and case_failure_of(mutant, cases))
            if reason:
                failures.append(Failure(path, identity(mutant, index), reason))
    return Result(tuple(sorted(failures, key=Failure.key)), len(found), sum(map(len, found.values())),
                  len(files.contents) + len(files.not_utf8))


def identity(mutant, index):
    """An entry's id, or its place in the catalog when it has none."""
    if isinstance(mutant, dict) and "id" in mutant:
        return str(mutant["id"])
    return f"#{index}"


def failure_of(mutant, present, files):
    """Why the runner cannot apply a mutant at the commit, or None."""
    if not isinstance(mutant, dict):
        return "the entry is not an object"
    missing = [field for field in FIELDS if not isinstance(mutant.get(field), str)]
    if missing:
        return f"lacks {', '.join(missing)}"
    path = mutant["file"]
    if path not in present:
        return f"{path} is not at the commit"
    if path in files.not_utf8:
        return f"{path} is not UTF-8"
    try:
        find_replace.mutate(files.contents[path], mutant["find"], mutant["replace"])
    except find_replace.Stale as stale:
        return f"find is in {path} {stale.count} times, not once"
    return None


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


def report(failures, where):
    lines = [f"{len(failures)} failures at {where}: mutation catalog entries the runner cannot apply "
             f"(find_replace.mutate), or catalogs it cannot read:"]
    lines += [f"  {f.catalog}:  {f.reason}" if f.mutant is None else f"  {f.catalog}  {f.mutant}:  {f.reason}"
              for f in failures]
    lines.append("Rewrite the entry's find and replace to the code, or its cases to the tests, at this commit, or "
                 "retire the entry, in this change.")
    return "\n".join(lines)


def main(argv=None, root=catalogs.REPOSITORY):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    where = parser.add_mutually_exclusive_group()
    where.add_argument("--commit", default="HEAD")
    where.add_argument("--tree")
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
    sources, _ = texts_at(treeish, case_sources(treeish, root), root)
    result = check(texts, read, present, not_utf8, CaseNames(sources))
    if result.failures:
        print(report(result.failures, label))
    print(f"checked at {label}: {result.catalogs} catalogs, {result.entries} entries, {result.files} files")
    return VERDICT if result.failures else 0


if __name__ == "__main__":
    sys.exit(main())
