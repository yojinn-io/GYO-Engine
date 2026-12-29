"""What a mutation catalog is, and what the tools that read catalogs share: container_run.py, selection.py,
run_mutations.py and ledger.py import it, and it imports nothing of theirs (the standard library and git only), so
container_run.py ships it into its containers beside itself (v8-arch-gyo2-harness-mutation-select, review 12-21)."""
import fnmatch
import functools
import json
import subprocess
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[3]
DEFAULT_BUILD = "test"
# A catalog is a tracked JSON file whose name matches this and that holds a "mutants" list.
CATALOG_NAME = "*mutations*.json"
CASE_OPTIONS = ("--test-case=", "-tc=")


def git(*arguments, root=REPOSITORY):
    return subprocess.run(["git", "-C", str(root), *arguments], check=True, stdout=subprocess.PIPE,
                          text=True, encoding="utf-8").stdout.strip()


def is_catalog(path):
    """Whether a repository path is named as a catalog is (its content is not read)."""
    return fnmatch.fnmatchcase(Path(path).name, CATALOG_NAME)


def blobs_at(commit, paths, root=REPOSITORY):
    """{path: text} of files at a commit, read by one `git cat-file --batch` (a process per file costs most of the
    time where starting one is slow, as on Windows)."""
    request = "".join(f"{commit}:{path}\n" for path in paths).encode("utf-8")
    output = subprocess.run(["git", "-C", str(root), "cat-file", "--batch"], input=request, check=True,
                            stdout=subprocess.PIPE).stdout
    texts, offset = {}, 0
    for path in paths:
        end = output.index(b"\n", offset)
        header = output[offset:end].split()
        if header[-1] == b"missing":
            raise subprocess.CalledProcessError(128, ["git", "cat-file", f"{commit}:{path}"])
        size = int(header[2])
        texts[path] = output[end + 1:end + 1 + size].decode("utf-8")
        offset = end + 1 + size + 1
    return texts


def catalogs_in(texts):
    """({catalog path: mutants}, {catalog path: the build it asks for}) of the files named as catalogs ({path: text}):
    those that hold a "mutants" list."""
    found, asked = {}, {}
    for path, text in texts.items():
        data = json.loads(text)
        if isinstance(data, dict) and isinstance(data.get("mutants"), list):
            found[path] = data["mutants"]
            asked[path] = data.get("build", DEFAULT_BUILD)
    return found, asked


def catalogs_at(commit, builds=False, root=REPOSITORY):
    """{catalog path: mutants} of the tracked mutation catalogs at a commit of the repository at `root`; with
    `builds`, also {catalog path: the build it asks for}."""
    named = [path for path in git("ls-tree", "-r", "-z", "--name-only", commit, root=root).split("\0")
             if path and is_catalog(path)]
    found, asked = catalogs_in(blobs_at(commit, named, root=root))
    return (found, asked) if builds else found


def own_runner(mutants):
    """Whether a catalog's mutants are run by a runner of its own (none names a target or a command): no scope takes
    them, the selection does not look at them, and the plan names the catalog (v8-arch-gyo2-harness-mutation-select
    (a), Q12)."""
    return bool(mutants) and all("target" not in m and "command" not in m for m in mutants)


def doctest_filters(text):
    """The filters of one -tc value as doctest's parseCommaSepArgs makes them: split at each comma not escaped with a
    backslash, a backslash before a comma or a backslash dropped, empty ones dropped."""
    filters, current, escaped = [], "", False
    for character in text:
        if escaped:
            escaped = False
            if character not in ",\\":
                current += "\\"
            current += character
        elif character == "\\":
            escaped = True
        elif character == ",":
            filters.append(current)
            current = ""
        else:
            current += character
    filters.append(current + ("\\" if escaped else ""))
    return [f for f in filters if f]


def doctest_filters_of(arguments):
    """The case filters of a doctest executable's arguments, or None when they filter nothing (every case runs)."""
    return [f for a in arguments for o in CASE_OPTIONS if a.startswith(o) for f in doctest_filters(a[len(o):])] or None


def overlap(first, second):
    """Whether two doctest case filters (wildcards * and ?, case ignored, as doctest matches) select a name in
    common."""
    first, second = first.lower(), second.lower()

    @functools.cache
    def from_(i, j):
        if i < len(first) and first[i] == "*":
            return from_(i + 1, j) or (j < len(second) and from_(i, j + 1))
        if j < len(second) and second[j] == "*":
            return from_(i, j + 1) or (i < len(first) and from_(i + 1, j))
        if i == len(first) or j == len(second):
            return i == len(first) and j == len(second)
        return (first[i] == second[j] or "?" in (first[i], second[j])) and from_(i + 1, j + 1)

    return from_(0, 0)


def default_base_ref(root=REPOSITORY):
    """origin's default branch (refs/remotes/origin/HEAD); none set stops the plan, never another name ((c))."""
    done = subprocess.run(["git", "-C", str(root), "symbolic-ref", "--quiet", "refs/remotes/origin/HEAD"],
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    if done.returncode != 0 or not done.stdout.strip():
        raise SystemExit("refs/remotes/origin/HEAD is not set: give --base-ref (or run "
                         "`git remote set-head origin --auto`)")
    return done.stdout.strip().removeprefix("refs/remotes/")


def selection_arguments(parser):
    """The options of a selection (selection.py and container_run.py plan --scope change)."""
    parser.add_argument("--clause", action="append", default=[], metavar="LABEL",
                        help="a guards label of this change's declaration: every entry that carries it is taken, "
                             "outside the cap")
