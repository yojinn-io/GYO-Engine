"""Whether every entry of every mutation catalog applies at a commit (HEAD by default) the way the runner applies it:
find_replace.mutate on the bytes of the entry's file, its find there exactly once. An entry that does not is a test
that tests nothing, and the runner and the selection only report it when they reach it; this check fails the change
that made it so, naming the catalog, the entry, the file and how many times the find is there
(v8-arch-gyo2-harness-catalog-find-check 3, 9).

It reads the commit's blobs, never the working tree: the runner mutates the working tree without committing, so no
mutant makes this check fail but a mutant of the check itself (or of what it imports). A catalog is what
catalogs.is_catalog and catalogs.catalogs_in say one is; every entry's file is relative to the repository root.
CTest runs this script as mutation.catalogs_at_head; it is not a test_*.py module, so no unittest discover of a
mutant's command loads it.

Usage: python3 -B tests/common/mutation/catalog_finds.py [--commit REV]
Exit status: 0 when every entry applies, 1 otherwise.
"""
import argparse
import dataclasses
import json
import sys

import catalogs
import find_replace

# The fields the runner reads to apply an entry (run_mutations.py, authority_scan/run_mutations.py).
FIELDS = ("file", "find", "replace")


@dataclasses.dataclass(frozen=True)
class Failure:
    catalog: str
    mutant: str  # "" when the catalog as a whole fails
    reason: str


@dataclasses.dataclass(frozen=True)
class Read:
    """Files read at a commit: their bytes, and the paths whose bytes are not UTF-8 (not read)."""
    contents: dict
    not_utf8: set


class Check:
    """The entries of a commit's catalogs against the files they name.

    catalog_texts: {path: text} of the files named as catalogs; read: a set of paths -> Read, called once;
    present: every path at the commit."""

    def __init__(self, catalog_texts, read, present):
        self.catalog_texts = catalog_texts
        self.read = read
        self.present = present
        self.catalogs = {}
        self.files = Read({}, set())

    def failures(self):
        found = []
        for path, text in sorted(self.catalog_texts.items()):
            try:
                self.catalogs.update(catalogs.catalogs_in({path: text})[0])
            except json.JSONDecodeError as error:
                found.append(Failure(path, "", f"is not JSON ({error})"))
        named = {m["file"] for mutants in self.catalogs.values() for m in mutants
                 if isinstance(m, dict) and isinstance(m.get("file"), str)}
        self.files = self.read(named & self.present)
        for path, mutants in self.catalogs.items():
            for mutant in mutants:
                reason = self.failure_of(mutant)
                if reason:
                    found.append(Failure(path, str(mutant.get("id", "")) if isinstance(mutant, dict) else "", reason))
        return sorted(found, key=lambda f: (f.catalog, f.mutant))

    def failure_of(self, mutant):
        """Why the runner cannot apply a mutant, or None."""
        if not isinstance(mutant, dict):
            return "an entry is not an object"
        missing = [field for field in FIELDS if not isinstance(mutant.get(field), str)]
        if missing:
            return f"lacks {', '.join(missing)}"
        path = mutant["file"]
        if path not in self.present:
            return f"{path} is not at the commit"
        if path in self.files.not_utf8:
            return f"{path} is not UTF-8"
        try:
            find_replace.mutate(self.files.contents[path], mutant["find"], mutant["replace"])
        except find_replace.Stale as stale:
            return f"find is in {path} {stale.count} times, not once"
        return None

    def entries(self):
        return sum(len(mutants) for mutants in self.catalogs.values())


def texts_at(commit, paths, root):
    """({path: text}, {paths that are not UTF-8}) of files at a commit. One `git cat-file --batch` reads them all;
    only when one is not UTF-8 is each read again on its own, to name it."""
    try:
        return catalogs.blobs_at(commit, paths, root=root), set()
    except UnicodeDecodeError:
        texts, not_utf8 = {}, set()
        for path in paths:
            try:
                texts.update(catalogs.blobs_at(commit, [path], root=root))
            except UnicodeDecodeError:
                not_utf8.add(path)
        return texts, not_utf8


def report(failures, commit):
    lines = [f"{len(failures)} mutation catalog entries do not apply at {commit} the way the runner applies them "
             f"(find_replace.mutate):"]
    lines += [f"  {f.catalog}  {f.mutant}:  {f.reason}" if f.mutant else f"  {f.catalog}:  {f.reason}"
              for f in failures]
    lines.append("Rewrite the entry's find and replace to the code at this commit, or retire the entry, in this "
                 "change.")
    return "\n".join(lines)


def main(argv=None, root=catalogs.REPOSITORY):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--commit", default="HEAD")
    args = parser.parse_args(argv)
    commit = catalogs.git("rev-parse", "--verify", f"{args.commit}^{{commit}}", root=root)
    present = {p for p in catalogs.git("ls-tree", "-r", "-z", "--name-only", commit, root=root).split("\0") if p}
    texts, not_utf8 = texts_at(commit, sorted(p for p in present if catalogs.is_catalog(p)), root)

    def read(paths):
        contents, bad = texts_at(commit, sorted(paths), root)
        return Read({p: text.encode("utf-8") for p, text in contents.items()}, bad)
    check = Check(texts, read, present)
    failures = sorted([Failure(p, "", "is not UTF-8") for p in not_utf8] + check.failures(),
                      key=lambda f: (f.catalog, f.mutant))
    if failures:
        print(report(failures, commit))
    print(f"checked at {commit}: {len(check.catalogs)} catalogs, {check.entries()} entries, "
          f"{len(check.files.contents) + len(check.files.not_utf8)} files")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
