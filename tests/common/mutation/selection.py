"""Which mutants a change runs: the scope "change" of container_run.py plan, and the selection file this command line
writes for run_mutations.py --selection (Engine-owned; no product dependency). v8-arch-gyo2-harness-mutation-select,
after harness proposal 2.1 and 10.8. The selection is made once; what runs is what it chose.

A change is checked where it changed, and nowhere else (card-flow 4.3, -1217-mutation-principle). Four sources, each
from the diff of a base and a head:
  line   a catalog mutant whose find lies on a line the change touched (a hunk that only deletes touches the lines
         around it); its find must be in its file exactly once, or the selection fails and names it
  entry  a catalog mutant the change added or edited (any field but "what"; a catalog renamed keeps its mutants)
  test   a catalog mutant whose killing test the change edited: the doctest cases a change touches (a line outside
         every case touches every case of its file; a helper touches every case of the test files that include it;
         a fixture touches every case of its test executable), met by the mutant's ledger killers when the snapshot
         has them, else by its "cases" filters as doctest matches them; a command check by the executables, case
         filters, ctest names and repository paths it names
  auto   a mutant generated on a changed line of a source under test (one per line, the operator table of the
         language its extension names), run the way that language's tests run: C and C++ against the test executable
         of the same file's catalog mutants, else the nearest, by directory and includes, of those the build says
         depend on the file; Python by the most focused unittest command of the build's tests whose test modules
         import it, then by the others that reach it through test files; never written to a catalog
Which test executable holds a file, and which depends on a library, comes from the build itself: the CMake File API
(codemodel-v2) of a build directory configured at the head. A file this platform does not build is listed, not
guessed; a changed source no test executable depends on is listed, not an error. What cannot be resolved (a find not
there once, a catalog target the build does not define, a build directory of another head, a replacement that uses
a name the change deleted from the code) stops the selection with every such message.

What runs is capped at cap_per_file (select.json) times the program files the change touched (10.8): every entry
that carries a clause of this change (a guards label of an entry it adds, or --clause) is taken, outside the cap; at
least line_share of it goes to the changed lines, catalog mutants first, then the generated ones in operator order;
the rest to the entries edited off the changed lines, then the mutants whose killing test changed: those of a
case that changed itself before those only a helper or a fixture reaches. What a branch ran at an
earlier head is run again: nothing recorded says that all its test read is still the same
(v8-arch-gyo2-harness-mutation-tool-fixes 11).
"""
import argparse
import ast
import bisect
import collections
import copy
import dataclasses
import fnmatch
import functools
import hashlib
import io
import json
import math
import os
import posixpath
import re
import subprocess
import sys
import tokenize
import typing
from pathlib import Path

import find_replace
import ledger
from catalogs import (CATALOG_NAME, DEFAULT_BUILD, catalogs_at, catalogs_in, default_base_ref, doctest_filters,
                      doctest_filters_of, is_catalog, own_runner, selection_arguments)

REPOSITORY = Path(__file__).resolve().parents[3]
SETTINGS = Path(__file__).resolve().with_name("select.json")
SNAPSHOT = "tests/common/mutation/history/snapshot.jsonl"
SNAPSHOT_SUMMARY = "tests/common/mutation/history/summary.json"
# The catalog name of the generated mutants, in the ledger.
AUTO = ledger.AUTO
CXX = (".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".inl", ".ipp", ".mm")
LINE, ENTRY, TEST, GENERATED, CLAUSE = "line", "entry", "test", "auto", "clause"
REQUIRED = {"cap_per_file": int, "line_share": float, "counted_extensions": list, "counted_names": list,
            "fixture_ignored_extensions": list, "fixture_ignored_names": list, "operator_order": list,
            "usefulness_threshold": int, "auto_timeout": int, "test_directory_names": list,
            "document_directories": list, "document_extensions": list, "test_helpers": list, "file_targets": dict}


class Reason(typing.NamedTuple):
    """Why a mutant was chosen: its source (LINE, ENTRY, TEST, GENERATED or CLAUSE), what it met there, and for a
    case that did not change itself, the helper or fixture that did."""
    kind: str
    detail: str
    through: str = ""

    def __str__(self):
        return f"{self.kind}: {self.detail}"


class Unresolved(Exception):
    """The selection cannot be made; each message names one thing that failed."""

    def __init__(self, messages):
        self.messages = sorted(set(messages))
        super().__init__("\n".join(self.messages))


def settings(path=SETTINGS):
    """select.json, checked once: every value there, of its type, and only operators a language knows."""
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    return checked_settings(data, path)


def named_executables(named):
    """The test executables an entry of file_targets names, in the order they run: its target is a name, or a list."""
    return [named["target"]] if isinstance(named["target"], str) else named["target"]


def is_file_target(named):
    if not isinstance(named, dict) or not isinstance(named.get("target"), (str, list)):
        return False
    names = named_executables(named)
    return (set(named) <= {"target", "platforms"} and names and all(isinstance(name, str) for name in names)
            and len(set(names)) == len(names)
            and isinstance(named.get("platforms", []), list) and set(named.get("platforms", [])) <= {"linux", "darwin", "win32"})


def checked_settings(data, where="settings"):
    # bool is an int to isinstance; a setting of true is no number.
    problems = [f"{name} is missing or not a {kind.__name__}" for name, kind in REQUIRED.items()
                if isinstance(data.get(name), bool)
                or not isinstance(data.get(name), (kind, int) if kind is float else kind)]
    if not problems:
        unknown = sorted(set(data["operator_order"]) - known_operators())
        problems += [f"operator_order names operators no language knows: {', '.join(unknown)}"] if unknown else []
        problems += [] if data["cap_per_file"] >= 1 else ["cap_per_file is below 1"]
        problems += [] if 0 <= data["line_share"] <= 1 else ["line_share is not between 0 and 1"]
        problems += [] if data["usefulness_threshold"] >= 1 else ["usefulness_threshold is below 1"]
        problems += [f"file_targets of {path} is not {{target (a name, or a list of different ones), and "
                     f"platforms when only those build the file}}"
                     for path, named in data["file_targets"].items() if not is_file_target(named)]
    if problems:
        raise Unresolved([f"{where}: {problem}" for problem in problems])
    return data


# ---- git ----------------------------------------------------------------------------------------------------------

def git(*arguments, root=REPOSITORY):
    return subprocess.run(["git", "-C", str(root), *arguments], check=True, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True, encoding="utf-8", errors="replace").stdout


class Repository:
    """What the selection asks git, each once."""

    def __init__(self, root=REPOSITORY):
        self.root = Path(root)
        self._batch = None
        # Per instance, so a closed repository and what it read go together.
        self.files = functools.cache(self._files)
        self.blob = functools.cache(self._blob)
        self.catalogs = functools.cache(self._catalogs)
        self.includes = functools.cache(self._includes)
        # What a language object reads of a commit once, by (its name, commit).
        self.memo = {}

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def git(self, *arguments):
        return git(*arguments, root=self.root)

    def commit(self, ref):
        return self.git("rev-parse", "--verify", ref + "^{commit}").strip()

    def _files(self, commit):
        # -z: without it git quotes a path that is not ASCII ("donn\303\251es/..."), and a catalog there is not found.
        return frozenset(filter(None, self.git("ls-tree", "-r", "-z", "--name-only", commit).split("\0")))

    def _blob(self, commit, path):
        """The bytes of path at commit, or None when it is not there (one cat-file --batch for every read: a git
        process per file cost a third of the #510 selection)."""
        if self._batch is None:
            self._batch = subprocess.Popen(["git", "-C", str(self.root), "cat-file", "--batch"],
                                           stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self._batch.stdin.write(f"{commit}:{path}\n".encode())
        self._batch.stdin.flush()
        # "<object> <type> <size>"; for what is not there "<commit>:<path> missing", whose path may hold spaces.
        header = re.fullmatch(rb"[0-9a-f]+ (\w+) (\d+)\n", self._batch.stdout.readline())
        if not header:
            return None
        data = self._batch.stdout.read(int(header.group(2)) + 1)[:-1]
        return data if header.group(1) == b"blob" else None

    def close(self):
        if self._batch is not None:
            # communicate closes stdin (git then exits), reads what is left, waits, and closes stdout: wait alone left
            # the read end of the pipe to the garbage collector.
            self._batch.communicate()
            self._batch = None

    def text(self, commit, path):
        data = self.blob(commit, path)
        return None if data is None else data.decode("utf-8", errors="replace")

    def _catalogs(self, commit):
        # Through the files and the batch already open: no git process of its own.
        named = sorted(path for path in self.files(commit) if is_catalog(path))
        return catalogs_in({path: self.text(commit, path) for path in named})[0]

    def _includes(self, commit):
        """{path: {the repository files it includes}} of the C/C++ files at commit: a quoted include is the file at
        that path from the includer's directory, as the compiler looks there first; any other, every file whose path
        ends with it."""
        done = subprocess.run(["git", "-C", str(self.root), "grep", "-I", "-E",
                               r"^[[:space:]]*#[[:space:]]*(include|import)[[:space:]]*[<\"]", commit, "--",
                               *(f"*{suffix}" for suffix in CXX)], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              text=True, encoding="utf-8", errors="replace")
        if done.returncode not in (0, 1):
            raise Unresolved([f"git grep of the includes at {commit[:9]} failed: {done.stderr.strip()}"])
        by_name, files = collections.defaultdict(set), self.files(commit)
        for path in files:
            parts = path.split("/")
            for start in range(len(parts)):
                by_name["/".join(parts[start:])].add(path)
        found = collections.defaultdict(set)
        for line in done.stdout.splitlines():
            _, path, text = line.split(":", 2)
            match = re.search(r"#\s*(?:include|import)\s*([<\"])([^>\"]+)[>\"]", text)
            if match:
                beside = posixpath.normpath(posixpath.join(posixpath.dirname(path), match.group(2)))
                found[path] |= ({beside} if match.group(1) == '"' and beside in files
                                else by_name.get(match.group(2).lstrip("./"), set()))
        return found


# ---- the diff -----------------------------------------------------------------------------------------------------

@dataclasses.dataclass
class Diff:
    """The change from base to head: files by status, and per file the lines it touched on each side."""
    base: str
    head: str
    added: set = dataclasses.field(default_factory=set)        # paths only at head
    deleted: set = dataclasses.field(default_factory=set)      # paths only at base
    renamed: dict = dataclasses.field(default_factory=dict)    # base path: head path
    head_lines: dict = dataclasses.field(default_factory=dict)  # head path: lines added or changed
    around: dict = dataclasses.field(default_factory=dict)     # head path: the lines around a deletion
    hunks: dict = dataclasses.field(default_factory=dict)       # head path: [(base path, base lines, head lines)]
    base_lines: dict = dataclasses.field(default_factory=dict)  # base path: lines removed or changed
    removed: list = dataclasses.field(default_factory=list)    # (base path, text) of each removed line

    @property
    def paths(self):
        """Every path the change touched, on either side."""
        return set(self.head_lines) | set(self.base_lines) | self.added | self.deleted | set(self.renamed) | set(
            self.renamed.values()) | set(self.around)

    def touched(self, path):
        """The head lines of path a catalog mutant's find counts as on: added or changed, or around a deletion."""
        return self.head_lines.get(path, set()) | self.around.get(path, set())


HUNK = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")


def parse_diff(base, head, name_status, patch):
    """A Diff from `git diff --name-status -z -M` and `git diff -U0 -M` of base..head."""
    diff = Diff(base, head)
    fields = name_status.split("\0")
    index = 0
    while index < len(fields) - 1:
        status = fields[index]
        if not status:
            break
        if status[0] in "RC":
            old, new = fields[index + 1], fields[index + 2]
            index += 3
            if status[0] == "R":
                diff.renamed[old] = new
            else:
                diff.added.add(new)
        else:
            path = fields[index + 1]
            index += 2
            if status[0] == "A":
                diff.added.add(path)
            elif status[0] == "D":
                diff.deleted.add(path)
            else:
                diff.head_lines.setdefault(path, set())
    old = new = None
    lines = patch.split("\n")
    at = 0
    while at < len(lines):
        line = lines[at]
        at += 1
        if line.startswith("--- "):
            old = None if line[4:] == "/dev/null" else line[4:].removeprefix("a/")
        elif line.startswith("+++ "):
            new = None if line[4:] == "/dev/null" else line[4:].removeprefix("b/")
        elif line.startswith("@@ "):
            match = HUNK.match(line)
            old_start, old_count = int(match.group(1)), int(match.group(2) if match.group(2) is not None else 1)
            new_start, new_count = int(match.group(3)), int(match.group(4) if match.group(4) is not None else 1)
            if new is not None:
                # Without new lines the hunk lies after new_start.
                first = new_start if new_count else new_start + 1
                diff.hunks.setdefault(new, []).append(
                    (old, range(old_start, old_start + old_count), range(first, first + new_count)))
                if new_count:
                    diff.head_lines.setdefault(new, set()).update(range(new_start, new_start + new_count))
                else:
                    diff.around.setdefault(new, set()).update((new_start, new_start + 1))
            if old is not None and old_count:
                diff.base_lines.setdefault(old, set()).update(range(old_start, old_start + old_count))
            # The hunk's own lines, counted, so a removed line that starts with "--" is not read as a header.
            left = old_count + new_count
            while left and at < len(lines):
                body = lines[at]
                at += 1
                if body.startswith("\\"):
                    continue
                left -= 1
                if body.startswith("-") and old is not None:
                    diff.removed.append((old, body[1:]))
    return diff


def read_diff(repository, base, head):
    name_status = repository.git("diff", "--name-status", "-z", "-M", base, head)
    patch = repository.git("-c", "core.quotePath=false", "diff", "--no-color", "--no-ext-diff", "-M", "-U0",
                           "--src-prefix=a/", "--dst-prefix=b/", base, head)
    return parse_diff(base, head, name_status, patch)


# ---- C/C++ text ---------------------------------------------------------------------------------------------------

def mask(text, strings=True):
    """text with comments (and, with `strings`, the contents of string and character literals) turned into spaces,
    line breaks kept, so every index and line number stays where it was."""
    out, at, size = list(text), 0, len(text)

    def blank(start, end):
        for index in range(start, end):
            if out[index] != "\n":
                out[index] = " "

    while at < size:
        if text.startswith("//", at):
            end = text.find("\n", at)
            end = size if end < 0 else end
            blank(at, end)
            at = end
        elif text.startswith("/*", at):
            end = text.find("*/", at + 2)
            end = size if end < 0 else end + 2
            blank(at, end)
            at = end
        elif text[at] == '"' or (text[at] == "'" and not re.search(r"(?<![\w.])\d[\w'.]*$", text[max(0, at - 40):at])):
            raw = text[at] == '"' and re.search(r"(?:\b|^)(?:u8|u|U|L)?R$", text[max(0, at - 3):at])
            if raw:
                delimiter = text[at + 1:text.find("(", at)]
                end = text.find(")" + delimiter + '"', at)
                end = size if end < 0 else end + len(delimiter) + 2
            else:
                quote, end = text[at], at + 1
                while end < size and text[end] != quote and text[end] != "\n":
                    end += 2 if text[end] == "\\" else 1
                end = min(end + 1, size)
            if strings:
                blank(at + 1, end - 1)
            at = end
        else:
            at += 1
    return "".join(out)


def line_starts(text):
    return [0] + [index + 1 for index, character in enumerate(text) if character == "\n"]


def line_of(starts, index):
    return bisect.bisect_right(starts, index)


def matching(text, at, opening, closing):
    """The index of the bracket that closes the one at `at` in masked text, or len(text)."""
    depth = 0
    for index in range(at, len(text)):
        if text[index] == opening:
            depth += 1
        elif text[index] == closing:
            depth -= 1
            if depth == 0:
                return index
    return len(text)


CASE_MACRO = re.compile(r"\b((?:DOCTEST_)?(?:TEST_CASE|SCENARIO)(?:_\w+)?)\s*\(")
READ_MACROS = ("TEST_CASE_FIXTURE", "TEST_CASE_TEMPLATE", "TEST_CASE", "SCENARIO")
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')


@dataclasses.dataclass(frozen=True)
class Case:
    name: str
    first: int
    last: int


def unescape(literal):
    return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t"}.get(m.group(1), m.group(1)), literal)


@dataclasses.dataclass(frozen=True)
class CaseMacro:
    macro: str
    written: tuple  # its name: the text of each string literal, and None where something else makes a part of it
    first: int
    last: int
    read: bool  # False: not one of READ_MACROS, or a raw string, a coded character or a comment is in the name

    def name(self, unwritten=""):
        """The name as doctest reports it, `unwritten` in the place of each part that no literal writes."""
        name = "".join(unwritten if part is None else part for part in self.written)
        return "  Scenario: " + name if self.macro == "SCENARIO" else name


def case_macros(text):
    """The doctest case macros of a C++ source, each with its name and the lines from it to the end of its body."""
    masked = mask(text)
    starts = line_starts(text)
    cases = []
    for match in CASE_MACRO.finditer(masked):
        opened = match.end() - 1
        closed = matching(masked, opened, "(", ")")
        arguments, depth, split = [], 0, opened + 1
        for index in range(opened + 1, closed):
            depth += masked[index] in "([{<"
            depth -= masked[index] in ")]}>"
            if masked[index] == "," and depth == 0:
                arguments.append((split, index))
                split = index + 1
        arguments.append((split, closed))
        start, end = arguments[1 if match.group(1) == "TEST_CASE_FIXTURE" and len(arguments) > 1 else 0]
        decorated = masked.find("*", start, end)
        end = end if decorated < 0 else decorated
        written, at = [], start
        for literal in LITERAL.finditer(text[start:end]):
            if masked[at:start + literal.start()].strip():
                written.append(None)
            written.append(unescape(literal.group(1)))
            at = start + literal.end()
        if masked[at:end].strip():
            written.append(None)
        body = masked.find("{", closed)
        last = matching(masked, body, "{", "}") if body >= 0 else closed
        read = match.group(1) in READ_MACROS and not re.search(r"\\[xuU0-7]", text[start:end]) \
            and not re.search(r'R""|/[/*]', LITERAL.sub('""', text[start:end]))
        cases.append(CaseMacro(match.group(1), tuple(written), line_of(starts, match.start()),
                               line_of(starts, min(last, len(text) - 1)), read))
    return cases


def cases_of(text):
    """The doctest cases of a C++ source: each one's name as doctest reports it and the lines from its macro to the
    end of its body."""
    return [Case(macro.name(), macro.first, macro.last) for macro in case_macros(text) if macro.macro in READ_MACROS]


def code_lines(text):
    """The line numbers of text that hold something besides comments and white space."""
    return {number for number, line in enumerate(mask(text, strings=False).split("\n"), 1) if line.strip()}


def touched_cases(text, lines):
    """The names of the cases of a test source that `lines` touch: a line in a case touches it, a line of code
    outside every case touches every case of the file; comments and blank lines touch nothing."""
    cases = cases_of(text)
    names = set()
    for line in lines & code_lines(text):
        owners = [case.name for case in cases if case.first <= line <= case.last]
        names.update(owners or (case.name for case in cases))
    return names


# ---- doctest filters ----------------------------------------------------------------------------------------------

def wildcard(name, pattern):
    """doctest's wildcmp: * and ? only, case ignored (its default)."""
    return _wildcard_regex(pattern).fullmatch(name.lower()) is not None


@functools.lru_cache(maxsize=None)
def _wildcard_regex(pattern):
    return re.compile("".join(".*" if c == "*" else "." if c == "?" else re.escape(c) for c in pattern.lower()), re.S)


# ---- the build (CMake File API) -----------------------------------------------------------------------------------

@dataclasses.dataclass(frozen=True)
class Target:
    name: str
    kind: str
    directory: str
    sources: frozenset
    dependencies: frozenset
    artifacts: frozenset = frozenset()  # the absolute paths of the files it builds


def same_path(path):
    return os.path.normcase(os.path.normpath(path))


def compared_form(path):
    """A path as this system compares them, with forward slashes (a drive letter's case does not count on Windows)."""
    return os.path.normcase(str(path)).replace("\\", "/")


class BuildModel:
    """The targets of a configured build and the executables its tests run."""

    def __init__(self, targets, tests=(), extra_tests=(), root=None):
        self.targets = {t.name: t for t in targets}
        self.root = root  # the checkout it was configured from: the tests' commands name its files by absolute path
        self.tests = list(tests)  # [(ctest name, command)]
        built = {same_path(a): n for n, t in self.targets.items() if t.kind == "EXECUTABLE" for a in t.artifacts}
        # A test runs the executable its command starts with, and one it names in an argument (a script that drives a
        # probe: cmake -DPROBE=<probe> -P <script>).
        self.runs = {name: {built[same_path(token)] for part in command for token in (part, part.split("=", 1)[-1])
                            if same_path(token) in built} for name, command in self.tests}
        executables = {n for n, t in self.targets.items() if t.kind == "EXECUTABLE"}
        self.test_executables = (set().union(*self.runs.values()) | set(extra_tests)) & executables
        # Those a test runs without arguments, as the runner runs a target.
        self.run_bare = set().union(*(self.runs[name] for name, command in self.tests if len(command) == 1))
        self.holding = collections.defaultdict(set)
        for target in self.targets.values():
            for source in target.sources:
                self.holding[source].add(target.name)
        self.dependents = collections.defaultdict(set)
        for target in self.targets.values():
            for dependency in target.dependencies:
                self.dependents[dependency].add(target.name)

    def with_tests(self, names):
        """The model with `names` (catalog targets) counted as test executables too."""
        return BuildModel(self.targets.values(), self.tests, set(self.test_executables) | set(names), self.root)

    def dependents_of(self, targets):
        """`targets` and every target that depends on one of them, directly or not."""
        seen, todo = set(targets), list(targets)
        while todo:
            found = self.dependents[todo.pop()] - seen
            seen |= found
            todo.extend(found)
        return seen

    def nearest_test_executables(self, path):
        """The test executables whose directory is the longest that holds path."""
        best, chosen = -1, set()
        for name in self.test_executables:
            directory = self.targets[name].directory
            if directory in ("", ".") or path.startswith(directory.rstrip("/") + "/"):
                length = 0 if directory in ("", ".") else len(directory)
                if length > best:
                    best, chosen = length, {name}
                elif length == best:
                    chosen.add(name)
        return chosen


def read_model(build_dir, cmake, head, repository_root=REPOSITORY):
    """The BuildModel of a build directory configured from a checkout at `head`: a query of the CMake File API's
    codemodel-v2 is written and the build directory configured again (cmake writes the reply), then parse_reply."""
    build = Path(build_dir).resolve()
    cache = build / "CMakeCache.txt"
    if not cache.is_file():
        raise Unresolved([f"{build} is not a configured build directory (no CMakeCache.txt)"])
    home = next((line.split("=", 1)[1] for line in cache.read_text(encoding="utf-8", errors="replace").splitlines()
                 if line.startswith("CMAKE_HOME_DIRECTORY:")), None)
    if home is None:
        raise Unresolved([f"{cache} names no CMAKE_HOME_DIRECTORY"])
    at = git("rev-parse", "HEAD", root=home).strip()
    if at != head:
        raise Unresolved([f"{build} was configured from {home} at {at[:9]}, not at the head {head[:9]}"])
    dirty = git("status", "--porcelain", "--", "*CMakeLists.txt", "*.cmake", root=home).strip()
    if dirty:
        raise Unresolved([f"{home} has CMake files not committed at the head:\n{dirty}"])
    query = build / ".cmake" / "api" / "v1" / "query" / "codemodel-v2"
    query.parent.mkdir(parents=True, exist_ok=True)
    query.touch()
    configured = subprocess.run([cmake, str(build)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                errors="replace")
    if configured.returncode != 0:
        raise Unresolved([f"{cmake} {build}: exit {configured.returncode}\n{configured.stdout[-2000:]}"])
    return parse_reply(build, Path(home).resolve())


def parse_reply(build, root):
    """The BuildModel of the File API reply of a build directory (its one configuration) and of the CTest files CMake
    wrote there (ctest_tests); source paths are taken relative to `root`, the checkout it was configured from."""
    build = Path(build)
    reply = build / ".cmake" / "api" / "v1" / "reply"
    indexes = sorted(reply.glob("index-*.json"))
    if not indexes:
        raise Unresolved([f"{reply} has no reply index"])
    index = json.loads(indexes[-1].read_text(encoding="utf-8"))
    model = next((o for o in index["objects"] if o["kind"] == "codemodel"), None)
    if model is None:
        raise Unresolved([f"{indexes[-1]} has no codemodel"])
    configurations = json.loads((reply / model["jsonFile"]).read_text(encoding="utf-8"))["configurations"]
    if len(configurations) != 1:
        raise Unresolved([f"{build} has {len(configurations)} configurations; configure one (a single-config "
                          f"generator) to select against"])
    configuration = configurations[0]
    by_id, raw = {}, []
    for entry in configuration["targets"]:
        data = json.loads((reply / entry["jsonFile"]).read_text(encoding="utf-8"))
        by_id[data["id"]] = data["name"]
        raw.append(data)
    targets = []
    for data in raw:
        sources = set()
        for source in data.get("sources", []):
            path = Path(source["path"])
            path = path if path.is_absolute() else root / path
            try:
                sources.add(path.resolve().relative_to(root).as_posix())
            except ValueError:
                pass  # outside the repository (a fetched dependency, a generated file)
        artifacts = frozenset(str(build / a["path"]) if not Path(a["path"]).is_absolute() else a["path"]
                              for a in data.get("artifacts", []))
        targets.append(Target(data["name"], data["type"], data["paths"]["source"], frozenset(sources),
                              frozenset(by_id[d["id"]] for d in data.get("dependencies", []) if d["id"] in by_id),
                              artifacts))
    return BuildModel(targets, ctest_tests(build), root=root)


ADD_TEST = re.compile(r"^\s*add_test\((.*)\)\s*$", re.M)
SUBDIRS = re.compile(r"^\s*subdirs\((.*)\)\s*$", re.M)
CMAKE_ARGUMENT = re.compile(r'"((?:[^"\\]|\\.)*)"|\[(=*)\[(.*?)\]\2\]|([^\s()"]+)', re.S)


def cmake_arguments(text):
    return [unescape(m.group(1)) if m.group(1) is not None else m.group(3) if m.group(3) is not None else m.group(4)
            for m in CMAKE_ARGUMENT.finditer(text)]


def ctest_tests(build):
    """[(name, command)] of the tests of a build directory as CMake wrote them for ctest (CTestTestfile.cmake, from
    the top one through its subdirs), whether or not their executables are built: ctest --show-only=json-v1 leaves
    the command out of a test whose executable is not there yet, and a plan runs before the build."""
    tests, todo = [], [Path(build)]
    while todo:
        directory = todo.pop(0)
        file = directory / "CTestTestfile.cmake"
        if not file.is_file():
            continue
        text = file.read_text(encoding="utf-8", errors="replace")
        for match in ADD_TEST.finditer(text):
            arguments = cmake_arguments(match.group(1))
            tests.append((arguments[0], arguments[1:]))
        todo.extend(directory / sub for match in SUBDIRS.finditer(text) for sub in cmake_arguments(match.group(1)))
    return tests


# ---- generated mutants --------------------------------------------------------------------------------------------

def swaps(pairs):
    return [(re.compile(a), b) for a, b in pairs]


def first_kept(candidates):
    """The first (operator, replacement line, demoted) not demoted, else the first one: a demoted mutant is taken only
    when nothing else on its line applies (harness proposal 10.3, v8-arch-gyo2-harness-mutation-select 4.3)."""
    first = None
    for candidate in candidates:
        if not candidate[2]:
            return candidate
        first = first or candidate
    return first


class CxxOperators:
    """The operator table of C and C++ sources (harness proposal 10.3, after the control group's generator): one mutant
    per line, the first operator that applies in the order of `order`; concatenating a string is never turned into a
    subtraction; a constant on a declaration's initial value, and a bound whose equal case writes the same value, are
    demoted (taken only when nothing else on the line applies, and ranked last)."""
    CLASSES = {
        "relational": swaps([(r"(?<= )<=(?= )", "<"), (r"(?<= )>=(?= )", ">"), (r"(?<= )<(?= )", "<="),
                             (r"(?<= )>(?= )", ">="), (r"(?<= )==(?= )", "!="), (r"(?<= )!=(?= )", "==")]),
        "logical": swaps([(r"(?<= )&&(?= )", "||"), (r"(?<= )\|\|(?= )", "&&"), (r"!(?=[A-Za-z_(])", "")]),
        "arithmetic": swaps([(r"(?<= )\+(?= )", "-"), (r"(?<= )-(?= )", "+"), (r"\+\+", "--"), (r"--", "++")]),
        "constant": swaps([(r"\btrue\b", "false"), (r"\bfalse\b", "true"), (r"(?<![\w.])0(?![\w.'])", "1"),
                           (r"(?<![\w.])1(?![\w.'])", "0")]),
    }
    RETURN = re.compile(r"^(\s*)return\s+(?!\{\})[^;]+;\s*$")
    DEFAULTABLE = re.compile(r"^(?:static\s+|inline\s+|constexpr\s+|\[\[nodiscard\]\]\s+)*"
                             r"(bool|int|unsigned|float|double|std::size_t|size_t|std::u?int(?:8|16|32|64)_t|"
                             r"std::string|std::optional<.*>|std::vector<.*>)\s+[\w:~]+\s*\(")
    TOPLEVEL = re.compile(r"^[A-Za-z_\[][^;=]*\)\s*(const\s*)?(noexcept\s*)?(->\s*[^{]+)?\{?\s*$")
    SKIPPED = re.compile(r"\b(static_)?assert\s*\(|GYO_ASSERT|GYO_DEBUG_ASSERT")
    DECLARED = re.compile(r"^\s*(?:(?:const|constexpr|static|volatile|unsigned|signed|long|short)\s+)*"
                          r"(?!return\b|else\b|case\b|delete\b)[A-Za-z_][\w:<>,]*\s*[*&]?\s+[A-Za-z_]\w*\s*"
                          r"(?:=\s*[^;]+|\{[^;]*\})\s*;\s*$")
    STRING_LEFT = re.compile(r'(?:"\s*|std::(?:to_)?string\s*\([^()]*\)\s*)$')
    STRING_RIGHT = re.compile(r'^\s*(?:"|u8"|L"|std::(?:to_)?string\s*\()')

    def __init__(self, order):
        self.order = list(order)

    def same_value_written(self, raw, start, end):
        """Whether the comparison at raw[start:end] guards writing one side into the other (if (A < B) A = B;), so its
        equal case changes nothing."""
        condition = re.match(r"^\s*(?:else\s+)?if\s*\((.*)\)\s*\{?\s*([^=;]+?)\s*=\s*([^=;]+?)\s*;\s*\}?\s*$", raw)
        if not condition:
            return False
        left = re.split(r"\|\||&&|\(", raw[:start])[-1]
        right = re.split(r"\|\||&&|\)", raw[end:])[0]

        def bare(text):
            return re.sub(r"\s+", "", text).lstrip("*")

        return {bare(left), bare(right)} == {bare(condition.group(2)), bare(condition.group(3))}

    def demoted(self, name, raw, start, end):
        if name == "constant":
            return bool(self.DECLARED.match(raw))
        if name == "relational" and raw[start:end] in ("<", "<=", ">", ">="):
            return self.same_value_written(raw, start, end)
        return False

    def concatenates(self, name, raw, start, end):
        return name == "arithmetic" and raw[start:end] in ("+", "-") and (
            self.STRING_LEFT.search(raw[:start].rstrip()) or self.STRING_RIGHT.search(raw[end:]))

    def mutants(self, text):
        """{line number: (operator, replacement line, demoted)} of the lines of text a mutant can be made on."""
        found, function = {}, None
        masked_text = mask(text)
        for number, (raw, masked) in enumerate(zip(text.split("\n"), masked_text.split("\n")), 1):
            stripped = masked.strip()
            if self.TOPLEVEL.match(raw) and not raw.startswith((" ", "\t")):
                function = raw
            if not stripped or stripped.startswith("#") or self.SKIPPED.search(raw):
                continue
            chosen = first_kept(self.line_candidates(raw, masked, function))
            if chosen:
                found[number] = chosen
        return found

    def line_candidates(self, raw, masked, function):
        """The (operator, replacement line, demoted) of one line, in operator order."""
        for name in self.order:
            for pattern, replacement in self.CLASSES.get(name, ()):
                for match in pattern.finditer(masked):
                    start, end = match.span()
                    if not self.concatenates(name, raw, start, end):
                        yield name, raw[:start] + replacement + raw[end:], self.demoted(name, raw, start, end)
            if name == "return" and function and self.DEFAULTABLE.match(function):
                returned = self.RETURN.match(raw)
                if returned:
                    yield "return", f"{returned.group(1)}return {{}};", False


@dataclasses.dataclass(frozen=True)
class Run:
    """How the generated mutants of a file run: the fields their entries carry for the runner ({"target": T,
    "other_targets": [...]} or {"command": [...], "then": [...]}), the platforms they run on (None: every one), what they run when that lies
    outside the test directories (listed, not an error), and the names of what checks them, in turn."""
    fields: dict
    platforms: list = None
    outside: str = None
    names: tuple = ()


# What target_of gives for a file this platform's build does not build (listed, not run).
NOT_BUILT = "not built"


class Cxx:
    """C and C++: what the selection asks of a language (Q9-A, user 12-21; Q1-A, user 12-22). The places a language
    answers differently are its interface: whether it can read a file, the operator table of its lines, which of its
    lines are code, whether a file is test code, how a generated mutant of a file runs, and which test files a command
    loads. The cases of a C and C++ test (doctest's, through the includes) the selection still reads itself (Q9-A's
    least version)."""
    extensions = CXX
    operator_names = (*CxxOperators.CLASSES, "return")

    def claims(self, path):
        return path.endswith(self.extensions)

    def operators(self, order):
        return CxxOperators(order)

    def reads(self, text):
        return True

    def code_lines(self, text):
        return code_lines(text)

    def is_test_source(self, chooser, path):
        """Whether a file is test code: it has doctest cases, or it lies in a test directory. Which targets build it
        says nothing: CTest runs applications too, and only their smoke run builds their main
        (v8-arch-gyo2-harness-mutation-tool-fixes 1)."""
        text = chooser.repository.text(chooser.head, path) or chooser.repository.text(chooser.base, path) or ""
        return bool(cases_of(text)) or is_test_path(path, chooser.test_names)

    def named_targets(self, chooser, path):
        """(targets, their platforms) file_targets of the settings names for a file, else the one most of its catalog
        mutants run, the platforms when they all name the same; None when neither names a target of this build."""
        chosen = chooser.settings["file_targets"].get(path)
        built = [name for name in named_executables(chosen) if name in chooser.model.targets] if chosen else []
        if built:
            return built, chosen.get("platforms")
        targets, platforms = collections.Counter(), set()
        for mutants in chooser.at_head.values():
            for mutant in mutants:
                # A target this build does not define (built on another platform only) cannot run here; that of a
                # command or of an expected build failure is only built, so it need not run bare.
                if (mutant.get("file") == path and mutant.get("target") in chooser.model.targets
                        and "command" not in mutant and not mutant.get("expect_build_failure")):
                    targets[mutant["target"]] += 1
                    platforms.add(tuple(mutant.get("platforms") or ()))
        if not targets:
            return None
        return ([min(targets, key=lambda t: (-targets[t], t))],
                list(platforms.pop()) if len(platforms) == 1 and () not in platforms else None)

    def target_of(self, chooser, path):
        """The Run of a generated mutant of path: named_targets', else the test executable that is about the file,
        of all that depend on what builds it; None when no test executable does, NOT_BUILT when this platform's build
        does not build it."""
        model = chooser.model
        known = self.named_targets(chooser, path)
        if known:
            targets, platforms = known
        else:
            held = chooser.holders(path)
            if not held:
                return NOT_BUILT
            # One the runner can run: it holds cases, or CTest runs it without arguments (a test with its own main). A
            # program or a probe that needs arguments fails on the unmutated tree, and stops the whole batch.
            tests = [t for t in model.dependents_of(held) & model.test_executables
                     if chooser.cases_in(t) or t in model.run_bare]
            if not tests:
                return None
            # In whose directory it lies first, then how near its sources include the file; of those that include it at
            # all, a probe of one thing (one source, no cases) comes last. Of the 462 files with catalog mutants this
            # gives the target of 441, the fewest dependencies 235 (declaration 2).
            directories = set(path.split("/")[:-1])

            def closeness(test):
                distance, cases = chooser.include_distance(test, path), len(chooser.cases_in(test))
                probe = not cases and sum(p.endswith(CXX) for p in model.targets[test].sources) == 1
                return (-len(directories & set(model.targets[test].directory.split("/"))), distance == math.inf,
                        probe, distance, -cases, test)

            targets, platforms = [min(tests, key=closeness)], None
        outside = [t for t in targets if not is_test_path(model.targets[t].directory + "/", chooser.test_names)]
        first, *others = targets
        return Run({"target": first, **({"other_targets": others} if others else {})}, platforms,
                   ", ".join(outside) or None, tuple(targets))

    def tests_run_by(self, chooser, command):
        """None: a C or C++ test is an executable ({exe:NAME}), whose cases the selection reads itself."""
        return None


# ---- Python ---------------------------------------------------------------------------------------------------------

def concatenates(node):
    """Whether a + is a concatenation: a string, bytes or f-string literal, or a list or tuple display, on a side."""
    if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Add):
        return concatenates(node.left) or concatenates(node.right)
    return isinstance(node, (ast.JoinedStr, ast.List, ast.Tuple, ast.ListComp)) or (
        isinstance(node, ast.Constant) and isinstance(node.value, (str, bytes)))


def main_guard(test):
    """Whether an if's test is `__name__ == "__main__"`: never true when a test imports the module."""
    return (isinstance(test, ast.Compare) and isinstance(test.left, ast.Name) and test.left.id == "__name__"
            and len(test.ops) == 1 and isinstance(test.ops[0], ast.Eq)
            and isinstance(test.comparators[0], ast.Constant) and test.comparators[0].value == "__main__")


def python_parsed(text):
    """(syntax tree, tokens) of a Python source, or None when it does not parse."""
    try:
        return ast.parse(text), list(tokenize.generate_tokens(io.StringIO(text).readline))
    except (SyntaxError, ValueError, tokenize.TokenError):
        return None


class PythonOperators:
    """The operator table of Python sources (harness proposal 10.3's five classes), read from the syntax tree, as
    mutmut (libcst) and cosmic-ray (parso) do, so strings and comments are never changed and `for x in` is no
    comparison. Each operator becomes its one counterpart, as in mutmut's _operator_mapping and _keyword_mapping:
    one mutant per line, the first that applies in the order of `order`. A + or - next to a string, bytes or f-string
    literal or a list or tuple display (concatenation) is left alone; a 0, 1, True or False that only sets an initial
    value (a plain assignment, a parameter default; not a call's keyword argument, a switch of what the call does) is
    demoted (taken only when nothing else on the line applies, and ranked last); the lines of an assert, an import, a
    decorator and the `if __name__ == "__main__":` guard get none."""
    NAMES = ("relational", "logical", "arithmetic", "constant", "return")
    COMPARE = {ast.Lt: ("<", "<="), ast.LtE: ("<=", "<"), ast.Gt: (">", ">="), ast.GtE: (">=", ">"),
               ast.Eq: ("==", "!="), ast.NotEq: ("!=", "=="), ast.Is: ("is", "is not"), ast.IsNot: ("is not", "is"),
               ast.In: ("in", "not in"), ast.NotIn: ("not in", "in")}
    BOOLEAN = {ast.And: ("and", "or"), ast.Or: ("or", "and")}
    ARITHMETIC = {ast.Add: ("+", "-"), ast.Sub: ("-", "+")}

    def __init__(self, order):
        self.order = list(order)

    @staticmethod
    def skipped(tree):
        rows = set()
        for node in ast.walk(tree):
            if isinstance(node, (ast.Assert, ast.Import, ast.ImportFrom)):
                rows.update(range(node.lineno, node.end_lineno + 1))
            elif isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
                for decorator in node.decorator_list:
                    rows.update(range(decorator.lineno, decorator.end_lineno + 1))
            elif isinstance(node, ast.If) and main_guard(node.test):
                rows.update(range(node.test.lineno, node.test.end_lineno + 1))
        return rows

    def candidates(self, tree, tokens, lines):
        """{line: [(operator, first column, end column, replacement, demoted)]}, columns in characters."""
        tokens = [t for t in tokens if t.type in (tokenize.OP, tokenize.NAME, tokenize.NUMBER)]
        starts = [t.start for t in tokens]
        at = {t.start: t for t in tokens}

        def column(row, offset):  # ast counts UTF-8 bytes, tokenize characters
            return len(lines[row - 1].encode("utf-8")[:offset].decode("utf-8", errors="ignore"))

        def start(node):
            return node.lineno, column(node.lineno, node.col_offset)

        def end(node):
            return node.end_lineno, column(node.end_lineno, node.end_col_offset)

        def operator(after, before, words):
            """The first and last token of the words between two places, or None."""
            index, between = bisect.bisect_left(starts, after), []
            while index < len(tokens) and tokens[index].start < before:
                between.append(tokens[index])
                index += 1
            strings = [t.string for t in between]
            for first in range(len(between) - len(words) + 1):
                if strings[first:first + len(words)] == list(words):
                    return between[first], between[first + len(words) - 1]
            return None

        found = collections.defaultdict(list)
        skipped = self.skipped(tree)

        def add(name, first, last, replacement, demoted=False):
            if first and last and first.start[0] == last.end[0] and first.start[0] not in skipped:
                found[first.start[0]].append((name, first.start[1], last.end[1], replacement, demoted))

        # A constant that only sets an initial value (assigned, a parameter default) is demoted; a keyword argument
        # of a call is a switch of what it does (check=True), so it is not (revision 3, D3-B).
        written = {id(node.value) for node in ast.walk(tree)
                   if isinstance(node, (ast.Assign, ast.AnnAssign)) and isinstance(node.value, ast.Constant)}
        written |= {id(value) for node in ast.walk(tree) if isinstance(node, ast.arguments)
                    for value in (*node.defaults, *node.kw_defaults) if isinstance(value, ast.Constant)}
        for node in ast.walk(tree):
            if isinstance(node, ast.Compare):
                left = node.left
                for op, right in zip(node.ops, node.comparators):
                    text, swapped = self.COMPARE[type(op)]
                    add("relational", *(operator(end(left), start(right), text.split()) or (None, None)), swapped)
                    left = right
            elif isinstance(node, ast.BoolOp):
                text, swapped = self.BOOLEAN[type(node.op)]
                for left, right in zip(node.values, node.values[1:]):
                    add("logical", *(operator(end(left), start(right), [text]) or (None, None)), swapped)
            elif isinstance(node, ast.UnaryOp) and isinstance(node.op, ast.Not):
                found_not = operator(start(node), start(node.operand), ["not"])
                if found_not and found_not[0].start[0] == node.operand.lineno and found_not[0].start[0] not in skipped:
                    # `not x` -> `x`: the keyword and the space after it go, a parenthesis after them stays.
                    row, after = found_not[0].start[0], found_not[0].end[1]
                    gone = after + len(lines[row - 1][after:]) - len(lines[row - 1][after:].lstrip(" \t"))
                    found[row].append(("logical", found_not[0].start[1], gone, "", False))
            elif isinstance(node, ast.BinOp) and type(node.op) in self.ARITHMETIC:
                if not (concatenates(node.left) or concatenates(node.right)):
                    text, swapped = self.ARITHMETIC[type(node.op)]
                    add("arithmetic", *(operator(end(node.left), start(node.right), [text]) or (None, None)), swapped)
            elif isinstance(node, ast.AugAssign) and type(node.op) in self.ARITHMETIC:
                if not concatenates(node.value):
                    text, swapped = self.ARITHMETIC[type(node.op)]
                    add("arithmetic", *(operator(end(node.target), start(node.value), [text + "="]) or (None, None)),
                        swapped + "=")
            elif isinstance(node, ast.Constant) and (isinstance(node.value, bool) or (
                    type(node.value) is int and node.value in (0, 1))):
                token = at.get(start(node))
                swapped = {"True": "False", "False": "True", "0": "1", "1": "0"}.get(token.string if token else "")
                if swapped:
                    add("constant", token, token, swapped, id(node) in written)
            elif isinstance(node, ast.Return) and node.value is not None and node.value.lineno == node.value.end_lineno \
                    and not (isinstance(node.value, ast.Constant) and node.value.value is None):
                row = node.value.lineno
                if row not in skipped:
                    found[row].append(("return", start(node.value)[1], end(node.value)[1], "None", False))
        return found

    def mutants(self, text):
        """{line number: (operator, replacement line, demoted)} of the lines of text a mutant can be made on."""
        parsed = python_parsed(text)
        if parsed is None:
            return {}
        lines = text.split("\n")
        result = {}
        for row, candidates in self.candidates(*parsed, lines).items():
            raw = lines[row - 1]
            chosen = first_kept((name, raw[:begin] + replacement + raw[finish:], demoted) for name in self.order
                                for _, begin, finish, replacement, demoted in sorted(c for c in candidates if c[0] == name))
            if chosen:
                result[row] = chosen
        return result


def python_code_lines(text):
    """The line numbers of a Python source that hold something besides comments, white space and docstrings (none
    when it does not parse)."""
    parsed = python_parsed(text)
    if parsed is None:
        return set()
    tree, tokens = parsed
    documents = set()
    for node in ast.walk(tree):
        body = getattr(node, "body", None)
        if isinstance(node, (ast.Module, ast.ClassDef, ast.FunctionDef, ast.AsyncFunctionDef)) and body and isinstance(
                body[0], ast.Expr) and isinstance(body[0].value, ast.Constant) and isinstance(body[0].value.value, str):
            documents.update(range(body[0].lineno, body[0].end_lineno + 1))
    blank = (tokenize.COMMENT, tokenize.NL, tokenize.NEWLINE, tokenize.INDENT, tokenize.DEDENT, tokenize.ENCODING,
             tokenize.ENDMARKER)
    rows = set()
    for token in tokens:
        if token.type not in blank:
            rows.update(range(token.start[0], token.end[0] + 1))
    return rows - documents


def python_imports(repository, commit):
    """{path: the repository .py files it imports} of the Python files at commit. A module resolves as an include
    does: in the importing file's directory first, else to every file whose path ends with it (tests put directories
    such as build/ci/common on sys.path, which is not followed)."""
    files = sorted(p for p in repository.files(commit) if p.endswith(".py"))
    present = set(files)
    by_suffix = collections.defaultdict(set)
    for path in files:
        parts = path.split("/")
        for start in range(len(parts)):
            by_suffix["/".join(parts[start:])].add(path)
    graph = {}
    for path in files:
        try:
            tree = ast.parse(repository.text(commit, path) or "")
        except (SyntaxError, ValueError):
            graph[path] = set()
            continue
        here = path.rsplit("/", 1)[0] if "/" in path else ""
        names = []  # (the package directory of a relative import, or None; the dotted module)
        for node in ast.walk(tree):
            if isinstance(node, ast.Import):
                names += [(None, alias.name) for alias in node.names]
            elif isinstance(node, ast.ImportFrom):
                base = None
                if node.level:
                    base = here
                    for _ in range(node.level - 1):
                        base = base.rsplit("/", 1)[0] if "/" in base else ""
                module = node.module or ""
                names += [(base, module)] if module else []
                names += [(base, f"{module}.{alias.name}" if module else alias.name) for alias in node.names]
        imported = set()
        for base, dotted in names:
            relative = dotted.replace(".", "/")
            candidates = (relative + ".py", relative + "/__init__.py")
            if base is not None:
                imported |= {f"{base}/{c}".lstrip("/") for c in candidates} & present
                continue
            local = {f"{here}/{c}".lstrip("/") for c in candidates} & present
            imported |= local or set().union(*(by_suffix.get(c, set()) for c in candidates))
        graph[path] = imported - {path}
    return graph


def python_command(command, relative):
    """What a command runs under Python: ("discover", start directory, pattern) for unittest discover, ("script",
    path) for a script, or None for no Python command or one that runs neither. relative(part) is the repository path
    a path part names, or None."""
    if not command or not (command[0] == "{python}" or Path(command[0]).name.lower().startswith("python")):
        return None
    at = 1
    while at < len(command) and command[at].startswith("-") and command[at] not in ("-m", "-c"):
        at += 2 if command[at] in ("-X", "-W") else 1
    if at >= len(command) or command[at] == "-c":
        return None
    if command[at] != "-m":
        return "script", relative(command[at])
    if command[at + 1:at + 3] != ["unittest", "discover"]:
        return None
    try:
        parsed, _ = DISCOVER.parse_known_args(command[at + 3:])
    except ValueError:
        return None
    return "discover", relative(parsed.start or "."), parsed.pattern or "test*.py"


class CommandParser(argparse.ArgumentParser):
    """An argument parser that raises ValueError on a command it cannot read, instead of exiting."""

    def error(self, message):
        raise ValueError(message)


def discover_parser():
    """The arguments of `python -m unittest discover`, as unittest's own parser takes them (CPython
    Lib/unittest/main.py, _getParentArgParser and _getDiscoveryArgParser): the options that take a value are known,
    so a value is never read as the start directory or the pattern."""
    parser = CommandParser(add_help=False)
    for flags in (("-v", "--verbose"), ("-q", "--quiet"), ("--locals",), ("-f", "--failfast"), ("-c", "--catch"),
                  ("-b", "--buffer"), ("-h", "--help")):
        parser.add_argument(*flags, action="store_true")
    parser.add_argument("--durations")
    parser.add_argument("-k", action="append")
    parser.add_argument("-s", "--start-directory", dest="start")
    parser.add_argument("-p", "--pattern", dest="pattern")
    parser.add_argument("-t", "--top-level-directory", dest="top")
    for name in ("start", "pattern", "top"):
        parser.add_argument(name, nargs="?", default=argparse.SUPPRESS)
    return parser


DISCOVER = discover_parser()


class Python:
    """Python: the same places as Cxx. A test is a unittest module (test*.py, or what a test's discover pattern
    loads) or a test helper the settings name; a generated mutant runs the most focused of the build's unittest
    discover tests whose modules import the file, as the runner runs a command."""
    extensions = (".py",)
    operator_names = PythonOperators.NAMES

    def claims(self, path):
        return path.endswith(self.extensions)

    def operators(self, order):
        return PythonOperators(order)

    def reads(self, text):
        return python_parsed(text) is not None

    def code_lines(self, text):
        return python_code_lines(text)

    @staticmethod
    def imports(chooser):
        key = ("python imports", chooser.head)
        if key not in chooser.repository.memo:
            chooser.repository.memo[key] = python_imports(chooser.repository, chooser.head)
        return chooser.repository.memo[key]

    @staticmethod
    def discovered(files, start, pattern):
        """The modules unittest discover finds under `start` (a repository directory, "" for the top) by `pattern`:
        those in it, and in the packages (directories with __init__.py) under it."""
        prefix = start + "/" if start else ""
        found = set()
        for path in files:
            if not path.endswith(".py") or not path.startswith(prefix):
                continue
            parts = path[len(prefix):].split("/")
            if fnmatch.fnmatchcase(parts[-1], pattern) and all(
                    prefix + "/".join(parts[:depth + 1]) + "/__init__.py" in files for depth in range(len(parts) - 1)):
                found.add(path)
        return found

    def ctest_modules(self, chooser):
        """{test name: (its command as the runner runs it, the modules it loads)} of the build's unittest discover
        tests: CTest's command with the runner's interpreter, -B, and the checkout's paths made the repository's."""
        key = ("python tests", chooser.head, tuple(chooser.roots),
               tuple((name, tuple(command)) for name, command in chooser.model.tests))
        if key in chooser.repository.memo:
            return chooser.repository.memo[key]
        files = chooser.repository.files(chooser.head)
        tests = {}
        for name, command in chooser.model.tests:
            parsed = python_command(command, chooser.relative)
            if not parsed or parsed[0] != "discover" or parsed[1] is None:
                continue
            modules = self.discovered(files, parsed[1], parsed[2])
            if modules:
                flags = command[1:command.index("-m")]
                run = ["{python}", *([] if "-B" in flags else ["-B"]), *map(chooser.in_repository, command[1:])]
                tests[name] = (run, modules)
        chooser.repository.memo[key] = tests
        return tests

    def is_test_module(self, chooser, path):
        return fnmatch.fnmatchcase(Path(path).name, "test*.py") or any(
            path in modules for _, modules in self.ctest_modules(chooser).values())

    def is_test_source(self, chooser, path):
        """Whether a file is test code: a test module, or a test helper the settings name. A file only tests import
        is a product otherwise (a guard, a tool under tests/ is imported by its own test only too): a helper left
        unnamed gets mutants one sees, a tool taken for a helper would get none unseen (revision 3, Q5-B). This says
        only which files get no generated mutants; which files a command checks with is tests_run_by's (D1-A')."""
        return self.is_test_module(chooser, path) or any(
            fnmatch.fnmatchcase(path, pattern) for pattern in chooser.settings["test_helpers"])

    def target_of(self, chooser, path):
        """The Run of a generated mutant of path: the unittest discover test of the build whose modules reach it
        through imports, the most focused one (Q5-A): one with a test_<name>.py that imports it first, then the
        fewest imports away, then the fewest modules loaded, then by name; None when no such test does. After it, in
        the same order, every other test whose modules reach the file through test files alone, so it is about the file
        too: a survivor of one module may be what another checks (v8-arch-gyo2-harness-mutation-tool-fixes 2)."""
        imports, own = self.imports(chooser), f"test_{Path(path).stem}.py"
        found = []
        for name, (command, modules) in self.ctest_modules(chooser).items():
            hops = self.import_distance(imports, modules, path)
            if hops:
                found.append(((not any(Path(m).name == own and path in imports.get(m, ()) for m in modules), hops,
                               len(modules), name), command, modules))
        if not found:
            return None
        found.sort(key=lambda entry: entry[0])
        checks = {}  # one of each command: a build can register it twice
        for key, command, modules in found:
            if not checks or self.import_distance(imports, modules, path,
                                                  lambda m: is_test_path(m, chooser.test_names)):
                checks.setdefault(tuple(command), key[-1])
        first, *others = map(list, checks)
        return Run({"command": first, **({"then": others} if others else {})}, names=tuple(checks.values()))

    @staticmethod
    def import_distance(imports, modules, path, through=lambda module: True):
        """How many imports away from `modules` path is, by way of modules `through` takes; None when it is not
        reached, 0 when it is one of them."""
        hops, layer, seen = 0, set(modules), set(modules)
        while layer and path not in layer:
            hops += 1
            layer = set().union(*(imports.get(m, set()) for m in layer if through(m))) - seen
            seen |= layer
        return hops if path in layer else None

    def tests_run_by(self, chooser, command):
        """The files a Python command checks with, a deleted one too: what it loads (the test modules unittest
        discover finds, or the script it runs: a guard over the repository is the check of the mutants it kills) and
        the modules in a test directory those import, at any depth. A module there is part of a check whether or not
        it is a test (a guard is a product with tests of its own too); test_helpers only says which get no generated
        mutants (revision 3, D1-A'). None for a command that is not Python's."""
        parsed = python_command(command, chooser.relative)
        if parsed is None:
            return None
        files = chooser.repository.files(chooser.head) | chooser.repository.files(chooser.base)
        if parsed[0] == "discover":
            loaded = self.discovered(files, parsed[1], parsed[2]) if parsed[1] is not None else set()
        else:
            loaded = {parsed[1]} if parsed[1] else set()
        imports, todo = self.imports(chooser), list(loaded)
        while todo:
            for imported in imports.get(todo.pop(), ()):
                if imported not in loaded and is_test_path(imported, chooser.test_names):
                    loaded.add(imported)
                    todo.append(imported)
        return loaded


LANGUAGES = (Cxx(), Python())


def language_of(path):
    """The language object of a file by its extension, or None for a file nothing is generated on."""
    return next((language for language in LANGUAGES if language.claims(path)), None)


def known_operators():
    """The operator names some language's table has: those operator_order may name."""
    return set().union(*(language.operator_names for language in LANGUAGES))


def generated(path, text, lines, operators):
    """The generated mutants of text's `lines` (no catalog fields yet but file, find, replace, operator, line_sha,
    demoted), and how many of those lines had a mutant whose find is not there once."""
    made, skipped, every = [], 0, text.split("\n")
    for number, (operator, replacement, demoted) in sorted(operators.mutants(text).items()):
        if number not in lines:
            continue
        line = every[number - 1]
        find = line + "\n"
        if text.count(find) != 1:
            skipped += 1
            continue
        digest = hashlib.sha256(line.encode("utf-8")).hexdigest()
        made.append({"id": f"auto:{path}:{digest[:12]}:{operator}", "file": path, "find": find,
                     "replace": replacement + "\n", "operator": operator, "line_sha": digest, "line": number,
                     "demoted": demoted})
    return made, skipped


def recorded(ledger_root):
    """Every line of the run ledgers under ledger_root that can be read; none without one."""
    if ledger_root is None or not Path(ledger_root).is_dir():
        return []
    return [record for path in ledger.run_files(ledger_root) for record in ledger.readable_lines(path)]


def first_cases(kills, names):
    """Few of the cases `names` that between them killed every mutant of `kills` ([the cases that killed one]) that a
    case of `names` killed: the one that killed most, then the one that killed most of the rest, and so on. All of them
    would take longer than they save: 45.4 h against 43.5 h on 990 recorded mutants of the pvp client."""
    named = {name.rstrip(): name for name in names}  # as run_mutations.CASE_NAME reads a killer
    left, chosen = [killed for killed in (named.keys() & set(kill) for kill in kills) if killed], []
    while left:
        count = collections.Counter(name for killed in left for name in killed)
        best = min(count, key=lambda name: (-count[name], name))
        chosen.append(named[best])
        left = [killed for killed in left if best not in killed]
    return sorted(chosen)


def operator_order(settings_, ledger_root=None):
    """The order generated mutants are taken in. Each operator with at least usefulness_threshold classified survivors
    in the ledgers (the latest result of each mutant) is ranked by the share of those that were test gaps, highest
    first, in the places the fixed order of select.json gives the ranked ones; the others keep their places."""
    fixed = list(settings_["operator_order"])
    records = [r for r in recorded(ledger_root) if r.get("catalog") == AUTO and r.get("head")]
    if not records:
        return fixed
    known = ledger.classifications(ledger.classification_files(ledger_root))
    survivors, gaps = collections.Counter(), collections.Counter()
    for record in ledger.latest(records).values():
        classification = known.get((record["catalog"], record["id"], record["head"]))
        if record["outcome"] == "survived" and classification:
            survivors[record.get("operator")] += 1
            gaps[record.get("operator")] += classification == ledger.TEST_GAP
    ranked = [o for o in fixed if survivors[o] >= settings_["usefulness_threshold"]]
    best = iter(sorted(ranked, key=lambda o: (-gaps[o] / survivors[o], fixed.index(o))))
    return [next(best) if o in ranked else o for o in fixed]


# ---- choosing -----------------------------------------------------------------------------------------------------

@dataclasses.dataclass
class Found:
    """What one diff selects before the cap: reasons per (catalog, id), and what it could not resolve or run."""
    reasons: dict = dataclasses.field(default_factory=lambda: collections.defaultdict(list))
    spans: dict = dataclasses.field(default_factory=dict)       # (catalog, id): (file, first line, last line)
    auto: dict = dataclasses.field(default_factory=dict)        # id: generated mutant
    errors: list = dataclasses.field(default_factory=list)
    unmatched: dict = dataclasses.field(default_factory=dict)   # (catalog, id): why it does not match the program
    untested: dict = dataclasses.field(default_factory=lambda: collections.defaultdict(set))
    not_built: dict = dataclasses.field(default_factory=lambda: collections.defaultdict(set))
    other_platform: dict = dataclasses.field(default_factory=dict)  # path: changed lines whose mutants run elsewhere
    no_mutant: dict = dataclasses.field(default_factory=dict)   # path: changed lines of code none is generated on
    no_language: dict = dataclasses.field(default_factory=dict)  # path: the changed lines of a file no language reads
    skipped_lines: int = 0
    own_runner: list = dataclasses.field(default_factory=list)
    new_labels: set = dataclasses.field(default_factory=set)
    outside_tests: dict = dataclasses.field(default_factory=dict)  # path: the executable outside the test directories
    checked_by: dict = dataclasses.field(default_factory=dict)  # path: what checks its generated mutants, in turn


def span_of(data, find):
    """(first line, last line) of the one occurrence of find in data (bytes, line breaks as find_replace matches
    them), or the number of occurrences when it is not one."""
    if find_replace.uses_crlf(data):
        find = find_replace.as_crlf(find)
    needle = find.encode("utf-8")
    count = data.count(needle)
    if count != 1:
        return count
    start = data.index(needle)
    first = data.count(b"\n", 0, start) + 1
    body = needle[:-1] if needle.endswith(b"\n") else needle
    return first, first + body.count(b"\n")


def is_test_path(path, names):
    return any(part in names for part in path.split("/")[:-1])


@dataclasses.dataclass
class Touched:
    """The test cases a change touched: {test executable: case names}, and the changed lines of test sources with
    cases that no test executable of this build holds (another platform's), {path: lines}. `through` is, of the
    cases, those that did not change themselves: {test executable: {case name: the helper or fixture that did}}."""
    cases: dict
    unmapped: dict
    through: dict


def commands_of(mutant):
    """The commands that check a mutant, in turn; none for one its target checks."""
    return [mutant["command"], *mutant.get("then", ())] if mutant.get("command") else []


def executables_named(mutant):
    """[(part, NAME)] of the executables of the build ({exe:NAME}) a mutant's commands name."""
    return [(part, part[len("{exe:"):-1]) for command in commands_of(mutant) for part in command
            if part.startswith("{exe:") and part.endswith("}")]


def runs_on(mutant, platform):
    return not mutant.get("platforms") or platform.startswith(tuple(mutant["platforms"]))


class Chooser:
    """The selection of one base..head: the four sources, before the cap."""

    def __init__(self, repository, base, head, model, settings_, snapshot=None):
        self.repository, self.base, self.head, self.model = repository, base, head, model
        self.settings = settings_
        self.diff = read_diff(repository, base, head)
        self.at_head, self.at_base = repository.catalogs(head), repository.catalogs(base)
        self.killers = snapshot if snapshot is not None else self.read_snapshot()
        names = {m["target"] for ms in self.at_head.values() for m in ms if "target" in m}
        names |= {name for ms in self.at_head.values() for m in ms for _, name in executables_named(m)}
        names |= {name for chosen in settings_["file_targets"].values() for name in named_executables(chosen)}
        self.model = model.with_tests(names & set(model.targets))
        self.test_names = set(settings_["test_directory_names"])
        self.documents = tuple(d.rstrip("/") + "/" for d in settings_["document_directories"])
        self.reachers = functools.cache(self.reachers)
        self.cases_in = functools.cache(self.cases_in)
        # The tests' commands name files by absolute path in the checkout the build was configured from, as given or
        # resolved (a temporary directory on Windows has a short name and a long one).
        self.roots = sorted({compared_form(p) for r in (repository.root, model.root) if r is not None
                             for p in (Path(r), Path(r).resolve())}, key=len, reverse=True)

    def root_of(self, text):
        """The checkout root a path (with forward slashes) lies under, or None."""
        compared = compared_form(text)
        return next((r for r in self.roots if compared == r or compared.startswith(r + "/")), None)

    def in_repository(self, part):
        """A command part with a path under the checkout made the repository's ("." for the top); others as they
        are."""
        if part.startswith("-") and "=" in part:
            option, value = part.split("=", 1)
            return f"{option}={self.in_repository(value)}"
        return (self.relative(part) or ".") if self.root_of(part.replace("\\", "/")) else part

    def relative(self, part):
        """The repository path a command part names ("" for the top), or None for one outside it or a stand-in."""
        text = part.replace("\\", "/")
        root = self.root_of(text)
        # A root can be joined with a doubled slash ("<root>//assets/x").
        if root is not None:
            text = text[len(root):].lstrip("/") or "."
        elif "{" in text or text.startswith("/") or re.match(r"^[A-Za-z]:/", text):
            return None
        text = os.path.normpath(text).replace("\\", "/")
        return "" if text == "." else text

    def in_documents(self, path):
        return path.startswith(self.documents)

    def read_snapshot(self):
        """{(catalog, id): the cases that killed it} of the snapshot at the head, for the entries that still run as at
        the commit whose catalogs it was made with; none when it does not name one this clone has."""
        text = self.repository.text(self.head, SNAPSHOT) or ""
        at = json.loads(self.repository.text(self.head, SNAPSHOT_SUMMARY) or "{}").get("catalogs_at")
        if not text or not at or not ledger.git_ok("cat-file", "-e", at + "^{commit}", root=self.repository.root):
            return {}
        then, now = ({(catalog, m["id"]): ledger.executing(m) for catalog, mutants in catalogs.items() for m in mutants}
                     for catalogs in (self.repository.catalogs(at), self.at_head))
        killers = {}
        for line in text.splitlines():
            record = json.loads(line) if line.strip() else None
            if record and record.get("outcome") == "killed" and record.get("killed_by"):
                item = (record["catalog"], record["id"])
                if item in then and then[item] == now.get(item):
                    killers[item] = set(record["killed_by"])
        return killers

    # -- what kind of file --

    def reachers(self, path):
        """The files that include path, directly or not, path itself included."""
        includes = self.repository.includes(self.head)
        includers = collections.defaultdict(set)
        for source, included in includes.items():
            for target in included:
                includers[target].add(source)
        seen, todo = {path}, [path]
        while todo:
            for source in includers[todo.pop()] - seen:
                seen.add(source)
                todo.append(source)
        return frozenset(seen)

    def holders(self, path):
        """The targets that build path, or build a file that includes it."""
        held = set(self.model.holding.get(path, ()))
        if not held:
            for reacher in self.reachers(path):
                held |= self.model.holding.get(reacher, set())
        return held

    def include_distance(self, target, path):
        """How many includes away from the sources of `target` the file is, or, for a source, the header of its name
        it includes; more than any when they do not reach it."""
        includes = self.repository.includes(self.head)
        goals = {path} | {i for i in includes.get(path, ()) if Path(i).stem == Path(path).stem}
        layer = {s for s in self.model.targets[target].sources if s.endswith(CXX)}
        seen, hops = set(layer), 0
        while layer and not layer & goals:
            hops += 1
            layer = set().union(*(includes.get(source, set()) for source in layer)) - seen
            seen |= layer
        return hops if layer else math.inf

    def is_test_source(self, path):
        language = language_of(path)
        return language is not None and language.is_test_source(self, path)

    # -- the cases a change touched --

    def cases_in(self, executable):
        names = set()
        for source in self.model.targets[executable].sources:
            if source.endswith(CXX):
                names.update(c.name for c in cases_of(self.repository.text(self.head, source) or ""))
        return frozenset(names)

    @functools.cached_property
    def touched(self):
        """The Touched of this change."""
        touched, unmapped = collections.defaultdict(set), collections.defaultdict(set)
        reached = collections.defaultdict(dict)
        ignored_ext = tuple(self.settings["fixture_ignored_extensions"])
        ignored_names = set(self.settings["fixture_ignored_names"])
        for path in sorted(self.diff.paths):
            if self.in_documents(path) or is_catalog(path):
                continue
            if path.endswith(CXX):
                self.touch_source(path, touched, unmapped, reached)
            elif not path.endswith(ignored_ext) and Path(path).name not in ignored_names and is_test_path(
                    path, self.test_names):
                for executable in self.model.nearest_test_executables(path):
                    reached[executable].update(dict.fromkeys(self.cases_in(executable) - reached[executable].keys(),
                                                             path))
        through = {e: {name: path for name, path in names.items() if name not in touched.get(e, ())}
                   for e, names in reached.items()}
        for executable, names in through.items():
            touched[executable] |= names.keys()
        return Touched(touched, unmapped, through)

    def executables_of(self, path):
        held = self.model.holding.get(path, set()) & self.model.test_executables
        return held or self.model.nearest_test_executables(path)

    def touch_source(self, path, touched, unmapped, reached):
        head_text = self.repository.text(self.head, path)
        base_path = next((old for old, new in self.diff.renamed.items() if new == path), path)
        base_text = self.repository.text(self.base, base_path)
        texts = [(head_text, self.diff.head_lines.get(path, set()) if path not in self.diff.added else None),
                 (base_text, self.diff.base_lines.get(base_path, set()) if path not in self.diff.deleted else None)]
        if any(t is not None and cases_of(t) for t, _ in texts):
            if not self.executables_of(path):
                unmapped[path] |= self.diff.head_lines.get(path, set())
            for executable in self.executables_of(path):
                for text, lines in texts:
                    if text is not None:
                        everything = set(range(1, text.count("\n") + 2))
                        touched[executable] |= touched_cases(text, everything if lines is None else lines)
            return
        if not self.is_test_source(path):
            return
        # A helper: every case of the test files that include it; one no test file includes, every case of the
        # test executables that build it, or of the nearest.
        def reach(executable, names):
            reached[executable].update(dict.fromkeys(names - reached[executable].keys(), path))

        including = [r for r in self.reachers(path) if r != path and r.endswith(CXX)
                     and cases_of(self.repository.text(self.head, r) or "")]
        for source in including:
            for executable in self.executables_of(source):
                reach(executable, {c.name for c in cases_of(self.repository.text(self.head, source))})
        if not including:
            for executable in (self.holders(path) & self.model.test_executables) or self.executables_of(path):
                reach(executable, self.cases_in(executable))

    # -- the four sources --

    def mutant_of_changed_file(self, mutant):
        path = mutant.get("file")
        return path in self.diff.paths

    def check_find(self, catalog, mutant, found):
        """The span of a catalog mutant's find at the head, or None with the mutant put in found.unmatched."""
        path = mutant["file"]
        data = self.repository.blob(self.head, path)
        if data is None:
            found.unmatched[catalog, mutant["id"]] = f"{path} is not at the head (removed or renamed)"
            return None
        span = span_of(data, mutant["find"])
        if isinstance(span, int):
            found.unmatched[catalog, mutant["id"]] = f"find is in {path} {span} times at the head, not once"
            return None
        return span

    def leave_unmatched(self, found):
        """Puts each chosen mutant that stopped matching the program in an earlier change in found.unmatched too: no
        check keeps the entries of the files this change left alone up to date."""
        for catalog, mutants in self.at_head.items():
            for mutant in mutants:
                if found.reasons.get((catalog, mutant["id"])):
                    if "file" in mutant:
                        self.check_find(catalog, mutant, found)
                    if why := self.no_case(mutant):
                        found.unmatched[catalog, mutant["id"]] = why

    def no_case(self, mutant):
        """Why a filter of a mutant's "cases" selects no test case, or None. The cases of its target answer for nearly
        all; a name that a macro writes is only known from every source."""
        target = self.model.targets.get(mutant.get("target"))
        if target and all(any(wildcard(name, f) for name in self.cases_in(mutant["target"]))
                          for f in doctest_filters(mutant.get("cases", ""))):
            return None
        import catalog_finds  # Here: it imports this module
        return catalog_finds.case_failure_of(mutant, self.case_names)

    @functools.cached_property
    def case_names(self):
        import catalog_finds
        texts = {p: self.repository.text(self.head, p) for p in self.repository.files(self.head) if p.endswith(CXX)}
        return catalog_finds.CaseNames({p: t for p, t in texts.items() if re.search("TEST_CASE|SCENARIO", t)})

    def catalog_sources(self, found):
        renamed = {new: old for old, new in self.diff.renamed.items()}
        for catalog, mutants in sorted(self.at_head.items()):
            if own_runner(mutants):
                found.own_runner.append(catalog)
                continue
            before = {m["id"]: ledger.executing(m) for m in self.at_base.get(renamed.get(catalog, catalog), [])}
            for mutant in mutants:
                key = (catalog, mutant["id"])
                new = mutant["id"] not in before
                edited = new or before[mutant["id"]] != ledger.executing(mutant)
                if new:
                    found.new_labels.update(mutant.get("guards") or ())
                if edited or self.mutant_of_changed_file(mutant):
                    span = self.check_find(catalog, mutant, found) if "file" in mutant else None
                    if span:
                        found.spans[key] = (mutant["file"], *span)
                        if set(range(span[0], span[1] + 1)) & self.diff.touched(mutant["file"]):
                            found.reasons[key].append(Reason(LINE, f"{mutant['file']}:{span[0]}"))
                if edited:
                    found.reasons[key].append(Reason(ENTRY, "new" if new else "edited"))
                reason = self.test_reason(catalog, mutant)
                if reason:
                    found.reasons[key].append(reason)

    def test_reason(self, catalog, mutant):
        touched = self.touched.cases
        commands = commands_of(mutant)
        if commands:
            reasons = [r for r in (self.command_reason(c, touched, mutant.get("file")) for c in commands) if r]
            # A case that changed itself says more than one a helper reaches, whichever command runs it.
            return min(reasons, key=lambda r: bool(r.through), default=None)
        names = touched.get(mutant.get("target"), set())
        if not names:
            return None
        killers = {k.strip() for k in self.killers.get((catalog, mutant["id"])) or ()}
        # A killer that is no case of the executable any more, nor one this change touched, was renamed or removed
        # since: which case kills the mutant now is not known.
        if killers and killers <= {n.strip() for n in names | self.cases_in(mutant["target"])}:
            met = {n for n in names if n.strip() in killers}
            return self.changed_reason(mutant["target"], "killer", met) if met else None
        filters = doctest_filters(mutant.get("cases", "")) or None
        return self.case_reason(mutant["target"], names, filters)

    def case_reason(self, executable, names, filters):
        met = names if filters is None else {n for n in names if any(wildcard(n, f) for f in filters)}
        return self.changed_reason(executable, "case", met) if met else None

    def changed_reason(self, executable, what, names):
        """The Reason of the `names` of an executable's cases a change touched: one that changed itself, if any."""
        through = self.touched.through.get(executable, {})
        name = min(names, key=lambda n: (n in through, n))
        path = through.get(name, "")
        return Reason(TEST, f"{what} {name.strip()!r}{f', which uses {path},' if path else ''} changed", path)

    def command_reason(self, command, touched, own=None):
        """Why a command mutant is chosen again because its test changed. `own`, the mutated file, is never its
        test: a change of it is the changed lines' (as a C++ source's change reselects only its own lines)."""
        named = [n for n, part in enumerate(command) if part.startswith("{exe:") and part.endswith("}")]
        for at in named:
            executable = command[at][len("{exe:"):-1]
            names = touched.get(executable, set())
            if names:
                reason = self.case_reason(executable, names, doctest_filters_of(command[at + 1:]))
                if reason:
                    return reason
        if command[0] == "ctest" and "-R" in command:
            pattern = command[command.index("-R") + 1]
            for name, test_command in self.model.tests:
                if re.search(pattern, name) and test_command and (
                        any(touched.get(e) for e in self.model.runs.get(name, ()))
                        or self.test_changed(test_command)):
                    return Reason(TEST, f"ctest {name} changed")
        path = self.test_changed(command, own)
        return Reason(TEST, f"{path} changed") if path else None

    def is_fixture(self, path, readers):
        """Whether a changed file under a directory a command names is an input of its test: not a document, a
        catalog or code of a language that read the command (`readers`: that language says which of its files the
        command loads). A CMake file is one, a test may read them (revision 3, Q4-A)."""
        return not (self.in_documents(path) or path.endswith(tuple(self.settings["document_extensions"]))
                    or is_catalog(path) or language_of(path) in readers)

    def test_changed(self, command, own=None):
        """A changed path that is the test of a command: a file it checks with, as a language reads the command;
        else a file it names itself, of no language that read it; else a fixture under a directory it names
        (v8-arch-gyo2-harness-mutation-python 4.2, revision 3)."""
        changed = sorted(self.diff.paths)
        readers = {}
        for language in LANGUAGES:
            files = language.tests_run_by(self, command)
            if files is not None:
                readers[language] = files
        tests = set().union(*readers.values()) - {own}
        hit = next((path for path in changed if path in tests), None)
        if hit:
            return hit
        for part in command:
            for token in re.split(r"[=,]", part):
                token = self.relative(token)
                if not token or token.startswith("-") or ("/" not in token and "." not in token):
                    continue
                for path in changed:
                    if path == token and language_of(path) not in readers:
                        return path
                    if path.startswith(token + "/") and self.is_fixture(path, readers):
                        return path
        return None

    # -- generated mutants --

    def changed_code(self, path, language, text):
        """The lines of code of a file at the head that the change added or changed; where it left none of the code it
        took away (deleted, or turned into a comment), the nearest line of code on each side."""
        code = language.code_lines(text)
        ordered, before, changed = sorted(code), {}, set()
        for old, gone, new in self.diff.hunks.get(path, ()):
            lines = code & set(new)
            if not lines and gone:
                if old not in before:
                    before[old] = language.code_lines(self.repository.text(self.base, old) or "")
                if before[old] & set(gone):
                    at = bisect.bisect_left(ordered, new.start)
                    lines = set(ordered[max(at - 1, 0):at + 1])
            changed |= lines
        return changed

    def generated_source(self, found, order, platform):
        """The generated mutants that run on `platform`, and every changed line of a product that has none: a line is
        checked or listed."""
        for path in sorted(self.diff.paths):
            text = self.repository.text(self.head, path)
            if text is None or self.in_documents(path) or is_catalog(path):
                continue
            language = language_of(path)
            if language is None or not language.reads(text):
                if not (is_test_path(path, self.test_names)
                        or path.endswith(tuple(self.settings["document_extensions"]))):
                    found.no_language[path] = self.diff.touched(path)
                continue
            if language.is_test_source(self, path):
                continue
            changed = self.changed_code(path, language, text)
            if not changed:
                continue
            mutants, skipped = generated(path, text, self.diff.head_lines.get(path, set()) & changed,
                                         language.operators(order))
            found.skipped_lines += skipped
            run = language.target_of(self, path)
            # The runner would skip a mutant of another platform: chosen, it would pass for a check of its line.
            if isinstance(run, Run) and not runs_on({"platforms": run.platforms}, platform):
                found.other_platform[path] = changed
                continue
            if run is None or run is NOT_BUILT:
                (found.not_built if run is NOT_BUILT else found.untested)[path] |= changed
                continue
            found.no_mutant[path] = changed - {m["line"] for m in mutants}
            if not mutants:
                continue
            if run.outside:
                found.outside_tests[path] = run.outside
            found.checked_by[path] = list(run.names)
            for mutant in mutants:
                mutant.update({**copy.deepcopy(run.fields), "expect": "", "timeout": self.settings["auto_timeout"]})
                if run.platforms:
                    mutant["platforms"] = run.platforms
                found.auto[mutant["id"]] = mutant
                found.reasons[(AUTO, mutant["id"])].append(Reason(GENERATED, f"{path}:{mutant['line']} "
                                                                              f"{mutant['operator']}"))

    # -- the names the change deleted (Q2-A) --

    def deleted_names(self, found):
        """Every catalog mutant whose replacement brings in a name the change removed from the code and the head no
        longer has (outside the catalogs and the documents, whose replacement strings would keep it). A catalog with a
        runner of its own is not looked at, as it is by no other source (Q12)."""
        removed = set()
        for path, text in self.diff.removed:
            if not self.in_documents(path) and not is_catalog(path):
                removed.update(re.findall(r"\b[A-Za-z_]\w{2,}\b", text))
        if not removed:
            return
        users = collections.defaultdict(list)
        for catalog, mutants in self.at_head.items():
            if own_runner(mutants):
                continue
            for mutant in mutants:
                brought = set(re.findall(r"\b[A-Za-z_]\w{2,}\b", mutant.get("replace", ""))) - set(
                    re.findall(r"\b[A-Za-z_]\w{2,}\b", mutant.get("find", "")))
                for name in brought & removed:
                    users[name].append((catalog, mutant["id"]))
        if not users:
            return
        present = self.words_at_head(sorted(users), found)
        for name in sorted(set(users) - present):
            for user in users[name]:
                found.unmatched[user] = f"its replace uses {name}, which this change removed from the code"

    def words_at_head(self, names, found):
        """The names that are a whole word of a text file at the head outside the documents and the catalogs. One grep lists
        the files holding any of them, and their words are read once (a grep per name took minutes on #510)."""
        listed = subprocess.run(["git", "-C", str(self.repository.root), "grep", "-I", "-l", "-w", "-F", "--null",
                                 "-f", "-", self.head, "--", ".", *(f":(exclude){d}" for d in self.documents),
                                 f":(exclude)**/{CATALOG_NAME}"],
                                input="\n".join(names), stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                                encoding="utf-8", errors="replace")
        if listed.returncode not in (0, 1):
            found.errors.append(f"git grep of the removed names failed: {listed.stderr.strip()}")
            return set(names)
        paths = [entry.split(":", 1)[1] for entry in listed.stdout.split("\0") if entry]
        if not paths:
            return set()
        blobs = subprocess.run(["git", "-C", str(self.repository.root), "cat-file", "--batch"],
                               input="".join(f"{self.head}:{path}\n" for path in paths).encode(),
                               stdout=subprocess.PIPE, check=True).stdout
        return {word.decode() for word in set(re.findall(rb"[A-Za-z_]\w{2,}", blobs))} & set(names)

    def find(self, order, platform=sys.platform):
        """The Found of this diff, for mutants run on `platform`."""
        found = Found()
        self.catalog_sources(found)
        self.generated_source(found, order, platform)
        self.deleted_names(found)
        for path, lines in self.touched.unmapped.items():
            found.not_built[path] |= lines
        return found


# ---- the cap ------------------------------------------------------------------------------------------------------

@dataclasses.dataclass(kw_only=True)
class Selection:
    base: str
    head: str
    run: dict           # catalog: [ids], AUTO for the generated
    reasons: dict       # (catalog, id): [reasons]
    layers: dict        # (catalog, id): clause | line | entry | test
    cut: list           # [(catalog, id)] over the cap
    cap: int
    files: int
    auto: dict          # the generated catalog ({"name": AUTO, "mutants": [...]})
    untested: dict      # path: [lines] of changed code no test executable runs
    not_built: dict     # path: [lines] this platform does not build
    other_platform: dict  # path: [lines] of a file whose catalog mutants all run on another platform only
    no_mutant: dict     # path: [lines] of changed code that a test runs and no mutant of this selection changes
    no_language: list   # the changed files no mutant is generated for, but those whose own mutants cover the change
    own_runner: list
    unmatched: dict     # (catalog, id): why it is not run: this change met it and it does not match, or it is not built
    skipped_lines: int
    clauses: list
    outside_tests: dict  # path: the executable outside the test directories its generated mutants run
    checked_by: dict     # path: what checks its generated mutants, in turn: test executables, or CTest tests

    def to_json(self):
        def keyed(mapping):
            return [{"catalog": c, "id": i, "value": v} for (c, i), v in sorted(mapping.items())]
        return {"base": self.base, "head": self.head, "cap": self.cap, "files": self.files,
                "run": self.run, "reasons": keyed({k: [str(r) for r in v] for k, v in self.reasons.items()}),
                "layers": keyed(self.layers),
                "cut": [{"catalog": c, "id": i, **({"through": self.through((c, i))} if self.through((c, i)) else {})}
                        for c, i in self.cut],
                "untested": self.untested, "not_built": self.not_built, "other_platform": self.other_platform,
                "no_mutant": self.no_mutant, "no_language": self.no_language, "own_runner": self.own_runner,
                "unmatched": keyed(self.unmatched), "skipped_lines": self.skipped_lines, "clauses": self.clauses,
                "outside_tests": self.outside_tests, "checked_by": self.checked_by}

    def through(self, key):
        """The helper or fixture a mutant was chosen through; "" when anything else chose it too."""
        reasons = self.reasons.get(key) or [Reason("", "")]
        return reasons[0].through if all(r.through for r in reasons) else ""

    def summary(self):
        count = sum(len(ids) for ids in self.run.values())
        lines = [f"change {self.base[:9]}..{self.head[:9]}: {count} to run, cap {self.cap} "
                 f"({self.files} program files)"]
        taken = collections.Counter(self.layers[(c, i)] for c, ids in self.run.items() for i in ids)
        cut = collections.Counter(self.layers[key] for key in self.cut)
        lines.append("  " + ", ".join(f"{layer} {taken[layer]}" + (f" (cut {cut[layer]})" if layer != CLAUSE else "")
                                      for layer in LAYERS))
        if cut[LINE]:
            lines.insert(0, f"CHANGED LINES NOT CHECKED: {cut[LINE]} mutants on changed lines are over the cap and do "
                            f"not run")
        for path, number in sorted(collections.Counter(filter(None, map(self.through, self.cut))).items()):
            lines.append(f"  cut, reached only through {path}: {number}")
        for path, numbers in sorted(self.untested.items()):
            lines.append(f"  no test runs the changed lines of {path}: {len(numbers)} ({_ranges(numbers)})")
        for path, numbers in sorted(self.not_built.items()):
            lines.append(f"  not built on this platform: {path}: {len(numbers)} changed lines")
        for path, numbers in sorted(self.other_platform.items()):
            lines.append(f"  mutants run on another platform only: {path}: {len(numbers)} changed lines")
        if self.no_mutant:
            lines.append(f"  changed lines of code no mutant changes: {sum(map(len, self.no_mutant.values()))} in "
                         f"{len(self.no_mutant)} files (which: no_mutant of the selection file)")
        if self.no_language:
            lines.append(f"  changed files no mutant is generated for: {', '.join(self.no_language)}")
        for path, names in sorted(self.checked_by.items()):
            lines.append(f"  generated mutants of {path} run {', then '.join(names)}"
                         + (", outside the test directories" if path in self.outside_tests else ""))
        for catalog in self.own_runner:
            lines.append(f"  run by its own runner, not here: {catalog}")
        for (catalog, identifier), why in sorted(self.unmatched.items()):
            lines.append(f"  not run, does not match the program any more: {catalog} {identifier}: {why}")
        if self.skipped_lines:
            lines.append(f"  changed lines whose generated find is not once in its file: {self.skipped_lines}")
        return lines


LAYERS = (CLAUSE, LINE, ENTRY, TEST)


def _ranges(numbers):
    numbers, parts = sorted(numbers), []
    for number in numbers:
        if parts and number == parts[-1][1] + 1:
            parts[-1][1] = number
        else:
            parts.append([number, number])
    return ", ".join(str(a) if a == b else f"{a}-{b}" for a, b in parts)


def program_files(diff, repository, settings_):
    """The files the cap counts: sources and tests the change touched and the head still has. A test is any file
    under a test directory (a fixture too) or a catalog, so a change of only tests, fixtures or catalog entries still
    runs the mutants they choose (10.8: sources and tests, so that a test-only change is not capped at 0). A file of
    any kind with catalog mutants of its own (a data file) is a source."""
    extensions = tuple(settings_["counted_extensions"])
    names = set(settings_["counted_names"])
    directories = settings_["test_directory_names"]
    documents = tuple(d.rstrip("/") + "/" for d in settings_["document_directories"])
    head_files = repository.files(diff.head)
    mutated = {m.get("file") for ms in repository.catalogs(diff.head).values() if not own_runner(ms) for m in ms}
    return sorted(p for p in diff.paths if p in head_files and (is_catalog(p) or p in mutated or (
        not p.startswith(documents)
        and (p.endswith(extensions) or Path(p).name in names or is_test_path(p, directories)))))


def take_clauses(chooser, found, labels):
    """Every catalog entry that carries a label of this change's clauses is taken, whether the diff reaches it or not
    (4.4 layer 0: every entry with these labels counts)."""
    for catalog, mutants in chooser.at_head.items():
        if own_runner(mutants):
            continue
        for mutant in mutants:
            held = sorted(set(mutant.get("guards") or ()) & labels)
            if held and not found.reasons.get((catalog, mutant["id"])):
                found.reasons[(catalog, mutant["id"])].append(Reason(CLAUSE, held[0]))


def unbuilt_names(at_head, model, platform):
    """{(catalog, id): what a catalog mutant that runs on `platform` names and the build does not define}: a target, or
    an executable of a command ({exe:NAME}). Chosen or not: nothing else says so before a release runs them all."""
    unbuilt = {}
    for catalog, mutants in sorted(at_head.items()):
        for mutant in mutants:
            if not runs_on(mutant, platform):
                continue
            if mutant.get("target") and mutant["target"] not in model.targets:
                unbuilt[catalog, mutant["id"]] = f"target {mutant['target']} is not a target of the build"
            for part, name in executables_named(mutant):
                if name not in model.targets:
                    unbuilt[catalog, mutant["id"]] = f"{part} names no target of the build"
    return unbuilt


def covered_lines(found, chooser, platform):
    """{(file, line)} of the finds of the catalog mutants chosen by a changed line that run on `platform`: whichever
    layer takes one, it runs, so its lines need no generated mutant. One of another platform checks nothing here."""
    mutants = {(c, m["id"]): m for c, ms in chooser.at_head.items() for m in ms}
    return {(found.spans[key][0], line) for key, reasons in found.reasons.items()
            if key in found.spans and any(r.kind == LINE for r in reasons) and runs_on(mutants[key], platform)
            for line in range(found.spans[key][1], found.spans[key][2] + 1)}


def uncovered(lines, covered):
    """{path: sorted lines} of `lines` without the `covered` ones; no path with none left."""
    left = {path: sorted(n for n in numbers if (path, n) not in covered) for path, numbers in lines.items()}
    return {path: numbers for path, numbers in left.items() if numbers}


def layered(found, chooser, labels, order, covered):
    """The keys in the order the cap takes them: the clauses (outside the cap), the changed lines (catalog mutants,
    then the generated ones in operator order), the entries this change edited off its lines, the mutants whose
    killing test changed: first those of a case that changed itself, then those only a helper or a fixture reaches,
    which one change of a widely included helper makes many."""
    mutants = {(c, m["id"]): m for c, ms in chooser.at_head.items() for m in ms}
    clause, line, edited, test = [], [], [], []
    for key in sorted(found.reasons, key=lambda k: (found.spans.get(k, ("", 0))[:2], k)):
        if key[0] == AUTO:
            continue
        reasons = found.reasons[key]
        on_line = any(r.kind == LINE for r in reasons)
        if set(mutants[key].get("guards") or ()) & labels:
            clause.append(key)
        elif on_line:
            line.append(key)
        elif any(r.kind == ENTRY for r in reasons):
            edited.append(key)
        else:
            test.append(key)
    test.sort(key=lambda key: all(r.through for r in found.reasons[key]))
    rank = {name: index for index, name in enumerate(order)}
    generated_keys = sorted(
        ((AUTO, i) for i, m in found.auto.items() if (m["file"], m["line"]) not in covered),
        key=lambda k: (found.auto[k[1]]["demoted"], rank.get(found.auto[k[1]]["operator"], len(rank)),
                       found.auto[k[1]]["file"], found.auto[k[1]]["line"]))
    return clause, line + generated_keys, edited, test


def capped(cap, line, rest, line_share):
    """(taken, cut) of the line and the rest layers: at least line_share of the cap for the lines, what one layer
    leaves to the other."""
    reserve = math.ceil(cap * line_share)
    take_rest = min(len(rest), cap - min(len(line), reserve))
    take_line = min(len(line), cap - take_rest)
    return line[:take_line] + rest[:take_rest], line[take_line:] + rest[take_rest:]


def select(repository, base, head, model, *, settings_=None, clauses=(), ledger_root=None,
           snapshot=None, platform=sys.platform):
    """The Selection of base..head (commits) against a BuildModel of the head, for mutants run on `platform` (a
    sys.platform value); Unresolved when it cannot be made."""
    settings_ = checked_settings(settings_) if settings_ is not None else settings()
    order = operator_order(settings_, ledger_root)
    chooser = Chooser(repository, base, head, model, settings_, snapshot)
    found = chooser.find(order, platform)
    labels = set(clauses) | found.new_labels
    take_clauses(chooser, found, labels)
    chooser.leave_unmatched(found)
    found.unmatched.update(unbuilt_names(chooser.at_head, model, platform))
    # One the program moved away from is left out and listed (card-flow 4.3); one this change wrote has to match.
    found.errors.extend(f"{catalog} {identifier}: {why}; this change added or edited it"
                        for (catalog, identifier), why in found.unmatched.items()
                        if any(r.kind == ENTRY for r in found.reasons.get((catalog, identifier), ())))
    if found.errors:
        raise Unresolved(found.errors)
    for key in found.unmatched:
        found.reasons.pop(key, None)
    files = program_files(chooser.diff, repository, settings_)
    cap = settings_["cap_per_file"] * len(files)
    covered = covered_lines(found, chooser, platform)
    clause, line, edited, test = layered(found, chooser, labels, order, covered)
    taken, cut = capped(cap, line, edited + test, settings_["line_share"])
    layers = ({k: CLAUSE for k in clause} | {k: LINE for k in line} | {k: ENTRY for k in edited}
              | {k: TEST for k in test})
    run = collections.defaultdict(list)
    for catalog, identifier in clause + taken:
        run[catalog].append(identifier)
    auto_mutants = [{k: v for k, v in found.auto[i].items() if k not in ("line", "demoted")}
                    | {"what": "generated on a changed line (v8-arch-gyo2-harness-mutation-select 4.3)"}
                    for i in run.get(AUTO, [])]
    kills = collections.defaultdict(list)
    for record in recorded(ledger_root) if auto_mutants else ():
        if record.get("outcome") == "killed" and record.get("killed_by"):
            kills[record.get("file")].append(record["killed_by"])
    for mutant in auto_mutants:
        names = [mutant["target"], *mutant.get("other_targets", ())] if "target" in mutant else []
        cases = first_cases(kills[mutant["file"]], frozenset().union(*map(chooser.cases_in, names)))
        if cases:
            mutant["first_cases"] = cases
    return Selection(
        base=base, head=head, run=dict(run), reasons=dict(found.reasons), layers=layers, cut=cut,
        cap=cap, files=len(files), auto={"name": AUTO, "build": DEFAULT_BUILD, "mutants": auto_mutants},
        untested={p: sorted(v) for p, v in found.untested.items()},
        not_built={p: sorted(v) for p, v in found.not_built.items()},
        other_platform=uncovered(found.other_platform, covered),
        no_mutant=uncovered(found.no_mutant, covered),
        no_language=sorted(p for p, v in found.no_language.items() if not v or uncovered({p: v}, covered)),
        own_runner=found.own_runner, unmatched=found.unmatched,
        skipped_lines=found.skipped_lines, clauses=sorted(labels), outside_tests=dict(found.outside_tests),
        checked_by=dict(found.checked_by))


def select_change(root, base, head, build_dir, cmake, *, clauses=(), platform=sys.platform,
                  ledger_root=None):
    """The Selection of base..head in the checkout at `root`, against its build directory configured at head; the
    ledgers default to the checkout's."""
    with Repository(root) as repository:
        model = read_model(build_dir, cmake, head, root)
        return select(repository, base, head, model, clauses=clauses, platform=platform,
                      ledger_root=ledger.history_root(root) if ledger_root is None else ledger_root)


# ---- command line -------------------------------------------------------------------------------------------------

def selection_file(root, branch, head):
    """Where the command line writes the selection of a head by default: beside the ledgers of the main checkout."""
    return ledger.history_root(root).parent / "mutation-select" / branch / f"{head[:12]}.json"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--head", default="HEAD")
    parser.add_argument("--base", help="default: the merge base of --head and --base-ref")
    parser.add_argument("--base-ref", help="default: origin's default branch (refs/remotes/origin/HEAD)")
    parser.add_argument("--build-dir", default=f"build/target/_build/{DEFAULT_BUILD}",
                        help="a build directory configured at the head")
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--json", help="write the selection here (default: build/evidence/mutation-select/<branch>/"
                                       "<head>.json of the main checkout); the runner commands it prints read it")
    selection_arguments(parser)
    args = parser.parse_args(argv)
    head = git("rev-parse", "--verify", args.head + "^{commit}").strip()
    base = git("rev-parse", "--verify", (args.base or git(
        "merge-base", head, args.base_ref or default_base_ref(REPOSITORY)).strip()) + "^{commit}").strip()
    try:
        chosen = select_change(REPOSITORY, base, head, REPOSITORY / args.build_dir, args.cmake, clauses=args.clause)
    except Unresolved as error:
        print("the selection cannot be made:")
        for message in error.messages:
            print("  " + message)
        return 1
    path = Path(args.json).resolve() if args.json else selection_file(REPOSITORY, ledger.current_branch(), head)
    path.parent.mkdir(parents=True, exist_ok=True)
    auto_path = path.with_name(path.stem + "-auto.json")
    if chosen.auto["mutants"]:
        auto_path.write_text(json.dumps(chosen.auto, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    path.write_text(json.dumps(chosen.to_json(), indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print("\n".join(chosen.summary()))
    print(f"  selection: {path}")
    builds = catalogs_at(head, builds=True)[1]
    for catalog, ids in sorted(chosen.run.items()):
        build = DEFAULT_BUILD if catalog == AUTO else builds.get(catalog, DEFAULT_BUILD)
        print(f"  {len(ids):4d} {catalog} (build {build}):")
        print(f"       python3 -B tests/common/mutation/run_mutations.py --build-dir build/target/_build/{build} "
              f"--catalog {auto_path if catalog == AUTO else catalog} --selection {path}")
        for identifier in ids:
            print(f"         {identifier}: {'; '.join(map(str, chosen.reasons[(catalog, identifier)]))}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
