"""selection.py: which mutants a change runs (v8-arch-gyo2-harness-mutation-select). Each test writes a base
and a head commit of its own into a git repository the module shares (Store), and a build model by hand (what the CMake
File API would say)."""
import collections
import functools
import gc
import json
import re
import subprocess
import sys
import tempfile
import types
import unittest
import warnings
from pathlib import Path
from unittest import mock

import catalogs
import selection

LIBRARY = """#include "lib.hpp"
int Clamp(int value, int high) {
    if (value > high) value = high;
    return value;
}
bool Ready(int count) {
    return count > 2 && count < 9;
}
std::string Label(int n) {
    return "n=" + std::to_string(n);
}
int Step(int n) {
    int total = 0;
    total = n + 1;
    return total;
}
"""
TESTS = """#include "Support.hpp"
TEST_CASE("alpha") {
    CHECK(Ready(3));
}
static int Helper() { return 1; }
TEST_CASE("beta, with a comma") {
    CHECK(Helper() == 1);
}
TEST_CASE("Gamma [tag]") {
    CHECK(Clamp(5, 3) == 3);
}
"""
SETTINGS = {"cap_per_file": 7, "counted_extensions": [".cpp", ".hpp", ".py", ".sh"], "counted_names": ["CMakeLists.txt"],
            "fixture_ignored_extensions": [".py", ".md"], "fixture_ignored_names": ["CMakeLists.txt"],
            "operator_order": ["relational", "logical", "arithmetic", "constant", "return"],
            "usefulness_threshold": 20, "auto_timeout": 900, "test_directory_names": ["tests", "test"],
            "line_share": 0.5, "document_directories": ["docs"], "document_extensions": [".md"], "test_helpers": [], "file_targets": {}}


def model(extra_targets=(), tests=(("t", ["/b/tests/t/t_tests"]),), library_sources=("src/lib.cpp",)):
    return selection.BuildModel([
        selection.Target("lib", "STATIC_LIBRARY", "src", frozenset(library_sources), frozenset()),
        selection.Target("t_tests", "EXECUTABLE", "tests/t", frozenset({"tests/t/LibTests.cpp"}), frozenset({"lib"}),
                         frozenset({"/b/tests/t/t_tests"})),
        *extra_targets], list(tests))


def mutant(identifier, **fields):
    return {"id": identifier, "what": "w", "file": "src/lib.cpp", "target": "t_tests", "expect": "x", **fields}


class Written(selection.Repository):
    """The shared store's reader: it knows the files of a commit a Repo wrote, so no git process lists them (two per
    selection, and a process starts slowly on Windows). StoreFiles holds what it knows to what git lists."""
    def __init__(self, root):
        super().__init__(root)
        self.written = {}

    def _files(self, commit):
        return self.written[commit] if commit in self.written else super()._files(commit)


class Store:
    """A git repository whose commits one `git fast-import` writes and one selection.Repository reads. Every test of
    the module shares one (Store.shared): a repository per test, with its init, add, commit and rev-parse, was two
    thirds of the module's time on Windows, where a process starts slowly, and a busy runner took it to the time limit.

    A test sees nothing of another's: it names commits by id only, no commit of one Repo is a commit of another (the
    message holds the Repo's branch), everything the reader keeps is kept by commit, and nothing is checked out."""
    # In the working tree and the index, never in a commit: a selection that reads either, not the commits it is given,
    # finds these and fails.
    DECOYS = ("src/lib.cpp", "src/lib.hpp", "tests/t/LibTests.cpp", "cat/mutations.json",
              "decoy/only_in_the_index.cpp", "decoy/one space.txt")
    _shared = None

    def __init__(self):
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        self.branches = 0
        subprocess.run(["git", "init", "-q", "-b", "main", str(self.root)], check=True)
        with open(self.root / ".git" / "config", "a", encoding="utf-8") as config:
            config.write("[diff]\n\trenames = false\n")  # what the user's git is set to must not matter
        for path in self.DECOYS:
            (self.root / path).parent.mkdir(parents=True, exist_ok=True)
            (self.root / path).write_text("decoy\n", encoding="utf-8")
        subprocess.run(["git", "-C", str(self.root), "add", "-A"], check=True)
        # unpackLimit 0: a small pack stays a pack, without a git process per checkpoint that unpacks it.
        self.importer = subprocess.Popen(["git", "-C", str(self.root), "-c", "fastimport.unpackLimit=0", "fast-import",
                                          "--quiet"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.repository = Written(self.root)

    @classmethod
    def shared(cls):
        """The module's store, opened by the first test that needs it and closed after the module's last test."""
        if cls._shared is None:
            cls._shared = cls()
            unittest.addModuleCleanup(cls._close_shared)
        return cls._shared

    @classmethod
    def _close_shared(cls):
        store, cls._shared = cls._shared, None
        store.close()

    def close(self):
        # Both processes end before the directory goes: Windows does not delete a file a process holds open.
        self.repository.close()
        self.importer.communicate()
        self.directory.cleanup()

    def new_branch(self):
        self.branches += 1
        return f"line{self.branches}"

    def commit(self, branch, files, modes=()):
        """The id of a new commit on `branch`: its last commit (none: an empty tree) with `files` written (a plain file
        unless `modes` has the path), or removed where the content is None."""
        ref = message = branch.encode()  # the message keeps equal commits of two branches apart
        request = [b"commit refs/heads/%s\nmark :1\ncommitter t <t@example.com> 1700000000 +0000\ndata %d\n%s\n"
                   % (ref, len(message), message)]
        for path, content in files.items():
            if content is None:
                request.append(b"D %s\n" % path.encode())
                continue
            data = (content if isinstance(content, str) else json.dumps(content)).encode()
            mode = dict(modes).get(path, "100644").encode()
            request.append(b"M %s inline %s\ndata %d\n%s\n" % (mode, path.encode(), len(data), data))
        # The checkpoint writes the commit where other git processes find it; the mark's id is printed after it.
        request.append(b"\ncheckpoint\nget-mark :1\n")
        try:
            self.importer.stdin.write(b"".join(request))
            self.importer.stdin.flush()
        except OSError:
            pass  # it ended: no id comes back either
        identifier = self.importer.stdout.readline().decode().strip()
        if not identifier:
            raise RuntimeError(f"git fast-import wrote no commit on {branch}: it ended with exit code "
                               f"{self.importer.wait(10)} (git's message is on stderr, at the first test that failed so)")
        return identifier


class Repo:
    """One line of history in a store, the shared one unless given: its first commit has no parent."""

    def __init__(self, store=None, branch=None):
        self.store = store or Store.shared()
        self.branch = branch or self.store.new_branch()
        self.root, self.repository = self.store.root, self.store.repository
        self.paths = set()

    def commit(self, files, modes=()):
        removed = {path for path, content in files.items() if content is None}
        if removed - self.paths:  # fast-import removes a path that is not there without a word
            raise FileNotFoundError(f"not in the last commit, so not to be removed: {sorted(removed - self.paths)}")
        added = set(files) - removed
        # As git does: a file in the place of a directory takes away what was under it, and the other way round.
        self.paths = added | {path for path in self.paths - removed
                              if not any(path.startswith(a + "/") or a.startswith(path + "/") for a in added)}
        commit = self.store.commit(self.branch, files, modes)
        self.repository.written[commit] = frozenset(self.paths)
        return commit


def catalog(*mutants, build=None):
    data = {"mutants": list(mutants)}
    if build:
        data["build"] = build
    return data


BASE_FILES = {"src/lib.cpp": LIBRARY, "src/lib.hpp": "int Clamp(int, int);\n",
              "tests/t/LibTests.cpp": TESTS, "tests/t/Support.hpp": "#include \"lib.hpp\"\nint Twice(int);\n",
              "tests/t/data/golden.txt": "1\n"}


class Case(unittest.TestCase):
    def setUp(self):
        self.repo = Repo()

    def change(self, base_files, head_files, build=None, snapshot=None, **options):
        base = self.repo.commit({**BASE_FILES, **base_files})
        head = self.repo.commit(head_files)
        return self.select(base, head, build, snapshot, **options)

    def select(self, base, head, build=None, snapshot=None, **options):
        return selection.select(self.repo.repository, base, head, build or model(), settings_=SETTINGS,
                                snapshot=snapshot if snapshot is not None else {}, **options)

    def chosen(self, result):
        return {i for ids in result.run.values() for i in ids}


class Lines(Case):
    def test_a_mutant_on_a_changed_line_is_chosen_and_one_beside_it_is_not(self):
        mutants = catalog(mutant("on", find="value > high", replace="value >= high"),
                          mutant("off", find="count < 9", replace="count <= 9"))
        result = self.change({"cat/mutations.json": mutants},
                             {"src/lib.cpp": LIBRARY.replace("value = high;", "value = high; // clamped")})
        self.assertIn("on", self.chosen(result))
        self.assertNotIn("off", self.chosen(result))
        self.assertEqual(result.reasons[("cat/mutations.json", "on")][0].kind, "line")

    def test_a_catalog_under_a_path_that_is_not_ascii_is_read(self):
        listed = functools.partial(selection.Repository._files, self.repo.repository)
        self.enterContext(mock.patch.object(self.repo.repository, "files", listed))  # as git lists them
        mutants = catalog(mutant("on", find="value > high", replace="value >= high"))
        result = self.change({"données/mutations.json": mutants},
                             {"src/lib.cpp": LIBRARY.replace("value = high;", "value = high; // clamped")})
        self.assertEqual(self.chosen(result), {"on"})
        self.assertIn(("données/mutations.json", "on"), result.reasons)

    def test_a_find_of_several_lines_is_found_in_a_file_with_crlf_line_breaks(self):
        mutants = catalog(mutant("on", find="value = high;\n    return value;\n", replace="x\n"),
                          mutant("off", find="    int total = 0;\n    total = n + 1;\n", replace="x\n"))
        base, head = (text.replace("\n", "\r\n") for text in (LIBRARY, LIBRARY.replace("value > high", "value >= high")))
        result = self.change({"cat/mutations.json": mutants, "src/lib.cpp": base}, {"src/lib.cpp": head})
        self.assertEqual({i for c, i in result.reasons if c == "cat/mutations.json"}, {"on"})

    def test_a_deletion_touches_the_lines_around_it(self):
        mutants = catalog(mutant("after", find="    return value;\n", replace="x\n"))
        result = self.change({"cat/mutations.json": mutants},
                             {"src/lib.cpp": LIBRARY.replace("    if (value > high) value = high;\n", "")})
        self.assertIn("after", self.chosen(result))

    def test_a_find_not_there_once_in_a_changed_file_is_left_out_and_listed(self):
        for find in ("    nowhere();\n", "    return value;\n    return value;\n", "{\n"):
            with self.subTest(find=find):
                self.repo = Repo()
                entries = catalog(mutant("stale", find=find, replace="x\n", cases="alpha"),
                                  mutant("good", find="    return value;\n", replace="x\n", cases="alpha"))
                changed = {"src/lib.cpp": LIBRARY + "// more\n",
                           "tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")}
                result = self.change({"cat/mutations.json": entries}, changed)
                self.assertEqual(self.chosen(result), {"good"})
                self.assertEqual(list(result.unmatched), [("cat/mutations.json", "stale")])
                self.assertRegex("\n".join(result.summary()), "does not match .* stale: find is in src/lib.cpp . times")
                self.assertIn("stale", json.dumps(result.to_json()["unmatched"]))

    def test_an_entry_this_change_wrote_that_does_not_match_stops_the_selection(self):
        old = mutant("e", find="    return value;\n", replace="x\n")
        for before, wrong, why in (((), {"find": "nowhere\n"}, "find is in src/lib.cpp 0 times"),
                                   ((old,), {"find": "nowhere\n"}, "find is in src/lib.cpp 0 times"),
                                   ((), {"cases": "beta, with a comma"}, "' with a comma' selects no test case")):
            with self.subTest(why, before=before):
                self.repo = Repo()
                with self.assertRaises(selection.Unresolved) as stopped:
                    self.change({"cat/mutations.json": catalog(*before)},
                                {"cat/mutations.json": catalog({**old, **wrong})})
                self.assertIn(why, str(stopped.exception))

    def test_a_chosen_mutant_an_earlier_change_left_behind_is_not_run_but_listed(self):
        tests = {"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")}
        clause = {"cat/new/mutations.json": catalog(mutant("new", find="    return value;\n", replace="x\n",
                                                           guards=["decl 1"]))}
        ok = {"find": "    return value;\n", "replace": "x\n", "guards": ["decl 1"]}
        for wrong in ({"find": "nowhere\n"}, {"file": "src/gone.cpp"}, {"cases": "alpha,gone"}):
            for changed in (tests, clause):
                with self.subTest(wrong, changed=list(changed)):
                    self.repo = Repo()
                    result = self.change({"cat/mutations.json": catalog(mutant("old", **{**ok, **wrong}),
                                                                        mutant("good", **ok))}, changed)
                    self.assertEqual(self.chosen(result) & {"old", "good"}, {"good"})
                    self.assertEqual(list(result.unmatched), [("cat/mutations.json", "old")])

    def test_a_mutant_that_does_not_match_and_was_not_met_is_not_listed(self):
        result = self.change({"cat/mutations.json": catalog(mutant("stale", find="nowhere\n", replace="x\n"))},
                             {"tests/t/data/other.md": "x\n"})
        self.assertEqual(result.unmatched, {})

    def test_a_case_whose_name_a_macro_writes_is_not_taken_for_a_missing_one(self):
        each = catalog(mutant("each", find="return value;", replace="x;", cases="each: int"))
        result = self.change({"cat/mutations.json": each, "tests/t/Each.hpp": '#define EACH(T) TEST_CASE("each: " #T)\n'},
                             {"src/lib.cpp": LIBRARY.replace("return value;", "return value; // v")})
        self.assertIn("each", self.chosen(result))

    def test_a_mutant_of_a_removed_file_is_left_out_and_listed(self):
        mutants = catalog(mutant("gone", file="src/old.cpp", find="int a;\n", replace="x\n"))
        result = self.change({"cat/mutations.json": mutants, "src/old.cpp": "int a;\n"}, {"src/old.cpp": None})
        self.assertNotIn("gone", self.chosen(result))
        self.assertIn(("cat/mutations.json", "gone"), result.unmatched)


    def test_a_renamed_file_counts_only_the_lines_it_changed(self):
        base = self.repo.commit(BASE_FILES)
        head = self.repo.commit({"src/lib.cpp": None, "src/moved.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")})
        result = self.select(base, head, model(library_sources=("src/moved.cpp",)))
        self.assertEqual([m["find"] for m in result.auto["mutants"]], ["    return count > 3 && count < 9;\n"])

    def test_a_file_a_commit_does_not_have_is_none_whatever_its_name(self):
        base = self.repo.commit(BASE_FILES)
        for path in Store.DECOYS[4:]:  # both in the working tree and the index
            with self.subTest(path):
                self.assertTrue((self.repo.root / path).exists())
                self.assertIsNone(self.repo.repository.text(base, path))
        self.assertEqual(self.repo.repository.text(base, "src/lib.hpp"), BASE_FILES["src/lib.hpp"])


class Entries(Case):
    def test_a_new_entry_and_an_edited_one_are_chosen_a_reworded_one_is_not(self):
        old = [mutant("same", find="    return value;\n", replace="x\n"),
               mutant("reworded", find="    return value;\n", replace="y\n"),
               mutant("edited", find="    return value;\n", replace="z\n")]
        new = [old[0], {**old[1], "what": "said again"}, {**old[2], "expect": "other"},
               mutant("added", find="    return value;\n", replace="w\n")]
        result = self.change({"cat/mutations.json": catalog(*old)}, {"cat/mutations.json": catalog(*new)})
        self.assertEqual(self.chosen(result), {"edited", "added"})

    def test_a_renamed_catalog_keeps_its_mutants(self):
        mutants = catalog(*(mutant(f"m{n}", find="    return value;\n", replace=f"{n}\n") for n in range(5)))
        base = self.repo.commit({**BASE_FILES, "cat/mutations.json": mutants})
        head = self.repo.commit({"cat/mutations.json": None, "cat/renamed_mutations.json": mutants})
        result = self.select(base, head)
        self.assertEqual(self.chosen(result), set())


class Tests(Case):
    def cases(self, *specs):
        return catalog(*(mutant(i, find="    return value;\n", replace=f"{n}\n", cases=c)
                         for n, (i, c) in enumerate(specs)))

    def test_a_change_inside_a_case_chooses_the_mutants_that_name_it(self):
        mutants = self.cases(("a", "alpha"), ("b", "beta\\, with a comma"), ("g", "gamma*"))
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")})
        self.assertEqual(self.chosen(result), {"a"})

    def test_doctest_matching_ignores_case_takes_brackets_literally_and_unescapes_commas(self):
        mutants = self.cases(("g", "gamma [tag]"), ("b", "beta\\, with*"), ("n", "gamma [t]"))
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("Helper() == 1", "Helper() == 2").replace(
                                 "Clamp(5, 3) == 3", "Clamp(6, 3) == 3")})
        self.assertEqual(self.chosen(result), {"g", "b"})

    def test_a_change_between_cases_touches_every_case_of_the_file(self):
        mutants = self.cases(("a", "alpha"), ("g", "Gamma*"))
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("return 1; }", "return 2; }")})
        self.assertEqual(self.chosen(result), {"a", "g"})

    def test_a_comment_between_cases_touches_none(self):
        mutants = self.cases(("a", "alpha"),)
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("static int", "// helper\nstatic int")})
        self.assertEqual(self.chosen(result), set())

    def test_a_helper_header_touches_every_case_of_the_test_files_that_include_it(self):
        mutants = self.cases(("a", "alpha"), ("b", "beta*"))
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/Support.hpp": "#include \"lib.hpp\"\nint Twice(int value);\n"})
        self.assertEqual(self.chosen(result), {"a", "b"})

    def two_test_files(self):
        """A build whose t_tests has a second test file, which does not include Support.hpp, and a helper source; the
        u_tests beside it has neither."""
        return model((selection.Target(
            "t_tests", "EXECUTABLE", "tests/t", frozenset({"tests/t/LibTests.cpp", "tests/t/MoreTests.cpp",
                                                           "tests/t/Helper.cpp"}), frozenset({"lib"}),
            frozenset({"/b/tests/t/t_tests"})),
            selection.Target("u_tests", "EXECUTABLE", "tests/t", frozenset({"tests/t/OtherTests.cpp"}),
                             frozenset({"lib"}), frozenset({"/b/tests/t/u_tests"}))),
            tests=(("t", ["/b/tests/t/t_tests"]), ("u", ["/b/tests/t/u_tests"])))

    def test_a_helper_does_not_touch_the_cases_of_a_test_file_that_does_not_include_it(self):
        mutants = self.cases(("a", "alpha"), ("m", "more"))
        result = self.change({"cat/mutations.json": mutants, "tests/t/MoreTests.cpp": 'TEST_CASE("more") {\n}\n'},
                             {"tests/t/Support.hpp": "#include \"lib.hpp\"\nint Twice(int value);\n"},
                             self.two_test_files())
        self.assertEqual(self.chosen(result), {"a"})

    def test_a_helper_no_test_file_includes_touches_every_case_of_the_executable_that_builds_it(self):
        # Included by nothing, and by a source without cases only.
        for path, text in (("tests/t/Helper.cpp", "int Twice(int n) { return n; }\n"),
                           ("tests/t/Helper.hpp", "int Twice(int n);\n")):
            with self.subTest(path):
                self.repo = Repo()
                mutants = self.cases(("a", "alpha"), ("m", "more"))
                other = catalog(mutant("o", find="    return value;\n", replace="o\n", cases="other", target="u_tests"))
                result = self.change({"cat/mutations.json": mutants, "cat/other_mutations.json": other,
                                      "tests/t/OtherTests.cpp": 'TEST_CASE("other") {\n}\n',
                                      "tests/t/Helper.hpp": "int Twice(int);\n",
                                      "tests/t/MoreTests.cpp": 'TEST_CASE("more") {\n}\n',
                                      "tests/t/Helper.cpp": '#include "Helper.hpp"\n'},
                                     {path: text}, self.two_test_files())
                self.assertEqual(self.chosen(result), {"a", "m"})

    def test_a_quoted_include_is_the_file_beside_its_includer(self):
        # Two directories have a Support.hpp of their own: a change of one touches no test of the other.
        head = self.repo.commit({
            "tests/t/LibTests.cpp": '#include "Support.hpp"\n#include "../common/Clock.hpp"\n#include <Support.hpp>\n',
            "tests/z/Z.cpp": '#include "Support.hpp"\n#include "lib.hpp"\n',
            "tests/t/Support.hpp": "", "tests/z/Support.hpp": "", "tests/common/Clock.hpp": "",
            "other/common/Clock.hpp": "", "src/lib.hpp": ""})
        with selection.Repository(self.repo.root) as repository:
            includes = repository.includes(head)
        self.assertEqual(includes["tests/z/Z.cpp"], {"tests/z/Support.hpp", "src/lib.hpp"})
        self.assertEqual(includes["tests/t/LibTests.cpp"],
                         {"tests/t/Support.hpp", "tests/common/Clock.hpp", "tests/z/Support.hpp"})

    def test_a_fixture_touches_every_case_of_its_test_executable(self):
        mutants = self.cases(("a", "alpha"), ("g", "Gamma*"))
        result = self.change({"cat/mutations.json": mutants}, {"tests/t/data/golden.txt": "2\n"})
        self.assertEqual(self.chosen(result), {"a", "g"})

    def test_a_deleted_case_is_touched_by_its_base_name(self):
        mutants = self.cases(("a", "alpha"), ("g", "Gamma*"))
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace('TEST_CASE("alpha") {\n    CHECK(Ready(3));\n}\n', "")})
        self.assertEqual((self.chosen(result), list(result.unmatched)), (set(), [("cat/mutations.json", "a")]))

    def test_the_ledger_killers_narrow_a_wide_filter_and_without_them_the_filter_decides(self):
        mutants = self.cases(("wide", "*"), ("known", "*"))
        snapshot = {("cat/mutations.json", "known"): {"Gamma [tag]"}}
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")},
                             snapshot=snapshot)
        self.assertEqual(self.chosen(result), {"wide"})

    def test_a_killer_renamed_since_falls_back_to_the_entrys_cases(self):
        # The snapshot says a case of an old name killed both; the case of the new name is emptied.
        mutants = self.cases(("wide", "*"), ("narrow", "Gamma*"))
        snapshot = {("cat/mutations.json", i): {"alpha as it was named"} for i in ("wide", "narrow")}
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "")}, snapshot=snapshot)
        self.assertEqual(self.chosen(result), {"wide"})

    def test_a_killer_this_change_renames_is_still_the_killer(self):
        mutants = self.cases(("killed", "Gamma*"),)
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace('"alpha"', '"alpha two"')},
                             snapshot={("cat/mutations.json", "killed"): {"alpha"}})
        self.assertEqual(self.chosen(result), {"killed"})

    def test_a_command_with_a_case_that_changed_itself_is_not_put_with_those_a_helper_reaches(self):
        # The first command's case is only reached, the second's changed.
        both = mutant("both", find="    return value;\n", replace="x\n", command=["{exe:t_tests}", "-tc=alpha"],
                      then=[["{exe:t_tests}", "-tc=Gamma*"]])
        result = self.change({"cat/mutations.json": catalog(both)},
                             {"tests/t/Support.hpp": "#include \"lib.hpp\"\nint Twice(int value);\n",
                              "tests/t/LibTests.cpp": TESTS.replace("Clamp(5, 3) == 3", "Clamp(6, 3) == 3")})
        [reason] = result.reasons[("cat/mutations.json", "both")]
        self.assertEqual((reason.through, "Gamma" in reason.detail), ("", True))

    def test_a_snapshot_of_a_commit_this_clone_does_not_have_gives_no_killers(self):
        line = {"catalog": "cat/mutations.json", "id": "wide", "outcome": "killed", "killed_by": ["Gamma [tag]"]}
        base = self.repo.commit({
            **BASE_FILES, "tests/common/mutation/history/snapshot.jsonl": json.dumps(line) + "\n",
            "tests/common/mutation/history/summary.json": {"catalogs_at": "0" * 40},
            "cat/mutations.json": self.cases(("wide", "*"))})
        head = self.repo.commit({"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(true);")})
        result = selection.select(self.repo.repository, base, head, model(), settings_=SETTINGS)
        self.assertEqual(self.chosen(result), {"wide"})

    def test_the_killers_of_an_edited_entry_are_not_used(self):
        same, edited = self.cases(("same", "*"), ("edited", "*"))["mutants"]
        then = self.repo.commit({**BASE_FILES, "cat/mutations.json": catalog(same, edited)})
        lines = "".join(json.dumps({"catalog": "cat/mutations.json", "id": i, "outcome": "killed",
                                    "killed_by": ["Gamma [tag]"]}) + "\n" for i in ("same", "edited"))
        weakened = {"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(true);")}
        found = {}
        for name, summary in (("dated", {"catalogs_at": then}), ("undated", {})):
            base = self.repo.commit({
                "tests/t/LibTests.cpp": TESTS, "tests/common/mutation/history/snapshot.jsonl": lines,
                "tests/common/mutation/history/summary.json": summary,
                "cat/mutations.json": catalog({**same, "what": "said again"}, {**edited, "replace": "other\n"})})
            head = self.repo.commit(weakened)
            found[name] = self.chosen(selection.select(self.repo.repository, base, head, model(), settings_=SETTINGS))
        self.assertEqual(found, {"dated": {"edited"}, "undated": {"same", "edited"}})

    def test_a_target_without_cases_is_chosen_by_any_changed_case_of_it(self):
        mutants = catalog(mutant("whole", find="    return value;\n", replace="x\n"))
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")})
        self.assertEqual(self.chosen(result), {"whole"})

    def test_a_command_is_chosen_by_its_executable_its_filters_its_ctest_names_and_its_paths(self):
        mutants = catalog(
            mutant("exe", find="    return value;\n", replace="1\n", command=["{exe:t_tests}", "-tc=alpha"]),
            mutant("exe-other", find="    return value;\n", replace="2\n", command=["{exe:t_tests}", "-tc=Gamma*"]),
            mutant("ctest", find="    return value;\n", replace="3\n", command=["ctest", "-R", "^t$"]),
            mutant("path", find="    return value;\n", replace="4\n",
                   command=["{python}", "-B", "-m", "unittest", "discover", "-s", "tests/t", "-p", "test_*.py"]))
        result = self.change({"cat/mutations.json": mutants},
                             {"tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")})
        self.assertEqual(self.chosen(result), {"exe", "ctest", "path"})

    def test_a_ctest_command_joining_the_root_with_a_doubled_slash_names_the_directory_under_it(self):
        # object_fps_pvp.match_process passes GYO_PVP_CONTENT=<root>//assets/object_fps_pvp to its test.
        build = model(tests=(("t", ["/b/tests/t/t_tests"]),
                             ("content", ["/usr/bin/go", "test", f"CONTENT={self.repo.root}//assets/game"])))
        mutants = catalog(mutant("ctest", find="    return value;\n", replace="1\n", command=["ctest", "-R", "^content$"]))
        result = self.change({"cat/mutations.json": mutants, "assets/game/menu.json": "{}"},
                             {"assets/game/menu.json": "{\"a\": 1}"}, build=build)
        self.assertEqual([str(r) for r in result.reasons[("cat/mutations.json", "ctest")]], ["test: ctest content changed"])


class FirstCases(Case):
    """The cases that killed a file's mutants before are written into its generated ones, to be run first."""

    def first(self, *kills, after="", **fields):
        with tempfile.TemporaryDirectory() as directory:
            (Path(directory) / "run.jsonl").write_text("".join(json.dumps(
                {"catalog": "auto", "id": "i", "file": "src/lib.cpp", "outcome": "killed", "killed_by": killed,
                 **fields}) + "\n" for killed in kills) + after, encoding="utf-8")
            [mutant] = self.change({}, {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")},
                                   ledger_root=directory).auto["mutants"]
        return mutant.get("first_cases")

    def test_few_cases_that_between_them_killed_all_that_was_killed(self):
        self.assertEqual(self.first(["alpha"], ["alpha", "Gamma [tag]"], ["beta, with a comma"],
                                    ["Gamma [tag]", "alpha"]), ["alpha", "beta, with a comma"])

    def test_a_ledger_line_that_cannot_be_read_is_passed_over(self):
        for after in ('{"catalog": "auto", "id": "j", "fi', "null\n[]\n"):
            with self.subTest(after):
                self.assertEqual(self.first(["alpha"], after=after), ["alpha"])

    def test_a_case_the_executable_no_longer_has_is_left_out(self):
        self.assertEqual(self.first(["alpha as it was named"], ["alpha as it was named", "Gamma [tag]"]),
                         ["Gamma [tag]"])
        self.assertIsNone(self.first(["alpha as it was named"]))

    def test_other_files_and_other_outcomes_give_none(self):
        self.assertIsNone(self.first(["alpha"], file="src/other.cpp"))
        self.assertIsNone(self.first(["alpha"], outcome="survived"))


class Generated(Case):
    def test_a_changed_line_of_a_tested_source_gets_one_mutant_against_the_test_executable(self):
        result = self.change({}, {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")})
        auto = result.auto["mutants"]
        self.assertEqual(len(auto), 1)
        self.assertEqual(auto[0]["target"], "t_tests")
        self.assertEqual(auto[0]["operator"], "relational")
        self.assertEqual(auto[0]["expect"], "")
        self.assertEqual(auto[0]["find"], "    return count > 3 && count < 9;\n")
        self.assertTrue(auto[0]["id"].startswith("auto:src/lib.cpp:"))

    def test_the_identity_holds_the_line_text_not_its_number(self):
        first = self.change({}, {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")})
        self.repo = Repo()
        moved = self.change({}, {"src/lib.cpp": "// a new first line\n" + LIBRARY.replace(
            "count > 2 &&", "count > 3 &&")})
        ids = {m["id"] for m in moved.auto["mutants"]}
        self.assertTrue({m["id"] for m in first.auto["mutants"]} <= ids)

    def test_a_string_concatenation_is_not_made_a_subtraction(self):
        result = self.change({}, {"src/lib.cpp": LIBRARY.replace('"n=" +', '"count=" +')})
        self.assertEqual([m["operator"] for m in result.auto["mutants"]], ["return"])

    def test_an_initial_value_and_a_bound_writing_the_same_value_come_last(self):
        operators = selection.CxxOperators(SETTINGS["operator_order"])
        made = operators.mutants("void f() {\n    int total = 0;\n    if (value > high) value = high;\n"
                                 "    if (!ready && value > high) value = high;\n    x = y + 1;\n}\n")
        self.assertTrue(made[2][2])
        self.assertTrue(made[3][2])
        self.assertEqual(made[4][0], "logical")
        self.assertFalse(made[4][2])
        self.assertEqual(made[5][0], "arithmetic")

    def test_a_demoted_mutant_is_taken_after_the_others(self):
        changed = LIBRARY.replace("int total = 0;", "int total = 1;").replace("total = n + 1;", "total = n + 2;")
        result = self.change({}, {"src/lib.cpp": changed})
        operators = [m["operator"] for m in result.auto["mutants"]]
        self.assertEqual(operators, ["arithmetic", "constant"])

    def test_the_target_of_the_files_catalog_mutants_comes_first(self):
        mutants = catalog(mutant("own", find="    return value;\n", replace="x\n", target="own_tests"))
        build = model(extra_targets=[selection.Target("own_tests", "EXECUTABLE", "tests/own", frozenset(),
                                                      frozenset())])
        result = self.change({"cat/mutations.json": mutants},
                             {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")}, build=build)
        self.assertEqual({m["target"] for m in result.auto["mutants"]}, {"own_tests"})

    def test_a_product_only_a_smoke_run_builds_is_listed_as_untested(self):
        main = "int main(int count, char**) {\n    return count > 2;\n}\n"
        build = model(extra_targets=[executable("app", "src", "src/main.cpp")],
                      tests=[("t", ["/b/tests/t/t_tests"]), ("app.smoke", ["/b/app", "--smoke"])])
        result = self.change({"src/main.cpp": main}, {"src/main.cpp": main.replace("> 2", "> 3")}, build=build)
        self.assertEqual((result.untested, result.auto["mutants"]), ({"src/main.cpp": [2]}, []))
        self.assertTrue(any("src/main.cpp" in line for line in result.summary()))

    def test_a_product_header_only_tests_include_gets_mutants(self):
        header = "inline bool Few(int n) {\n    return n < 2;\n}\n"
        result = self.change({"src/few.hpp": header, "tests/t/LibTests.cpp": '#include "few.hpp"\n' + TESTS},
                             {"src/few.hpp": header.replace("< 2", "< 3")})
        self.assertEqual([(m["file"], m["target"]) for m in result.auto["mutants"]], [("src/few.hpp", "t_tests")])
        self.assertEqual(result.to_json()["checked_by"], {"src/few.hpp": ["t_tests"]})
        self.assertIn("  generated mutants of src/few.hpp run t_tests", result.summary())

    def app(self, depends=("lib", "extra")):
        return model(extra_targets=[
            selection.Target("aaa_app", "EXECUTABLE", "apps", frozenset({"apps/main.cpp"}), frozenset(depends),
                             frozenset({"/b/apps/aaa_app"})),
            selection.Target("extra", "STATIC_LIBRARY", "extra", frozenset(), frozenset())],
            tests=(("t", ["/b/tests/t/t_tests"]), ("app.smoke", ["/b/apps/aaa_app", "--smoke"])))

    def test_of_the_test_executables_that_depend_on_the_file_the_most_focused_runs_it(self):
        result = self.change({}, {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")}, build=self.app())
        self.assertEqual({m["target"] for m in result.auto["mutants"]}, {"t_tests"})
        self.assertEqual(result.outside_tests, {})

    def test_a_generated_mutant_that_runs_an_executable_outside_the_test_directories_is_listed(self):
        # A test with a main of its own: CTest runs it without arguments.
        build = selection.BuildModel([t for t in self.app().targets.values() if t.name != "t_tests"],
                                     [("app", ["/b/apps/aaa_app"])])
        result = self.change({}, {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")}, build=build)
        self.assertEqual({m["target"] for m in result.auto["mutants"]}, {"aaa_app"})
        self.assertEqual(result.outside_tests, {"src/lib.cpp": "aaa_app"})
        self.assertTrue(any("src/lib.cpp" in line and "aaa_app" in line for line in result.summary()))

    def test_the_target_the_settings_name_for_a_file_comes_before_its_catalogs_and_the_nearest(self):
        # Only the settings say that far_tests is a test executable: CTest does not run it here.
        far = selection.Target("far_tests", "EXECUTABLE", "tests/far", frozenset({"tests/far/Far.cpp"}),
                               frozenset({"lib"}), frozenset({"/b/far_tests"}))
        mutants = catalog(mutant("c", find="return value", replace="return 9"))
        for named, expected in (({"target": "far_tests"}, ("far_tests", None)),
                                ({"target": "far_tests", "platforms": [sys.platform]}, ("far_tests", [sys.platform])),
                                ({"target": "gone_tests"}, ("t_tests", None))):
            with self.subTest(named):
                self.repo = Repo()
                base = self.repo.commit({**BASE_FILES, "cat/mutations.json": mutants,
                                         "tests/far/Far.cpp": 'TEST_CASE("far") {\n}\n'})
                head = self.repo.commit({"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")})
                [auto] = selection.select(self.repo.repository, base, head, model(extra_targets=[far]), snapshot={},
                                          settings_={**SETTINGS, "file_targets": {"src/lib.cpp": named}}).auto["mutants"]
                self.assertEqual((auto["target"], auto.get("platforms")), expected)

    def test_a_file_the_settings_name_several_targets_for_runs_them_in_that_order(self):
        far = selection.Target("far_tests", "EXECUTABLE", "src/far", frozenset({"src/far/Far.cpp"}),
                               frozenset({"lib"}), frozenset({"/b/far_tests"}))
        # The ledgers' killers become first_cases whichever of the two executables holds them.
        killed = [{"file": "src/lib.cpp", "outcome": "killed", "killed_by": [name]} for name in ("far", "Gamma [tag]", "gone")]
        for named, others, checked, outside in (
                (["t_tests", "far_tests"], ["far_tests"], ["t_tests", "far_tests"], {"src/lib.cpp": "far_tests"}),
                (["gone_tests", "t_tests"], None, ["t_tests"], {}), (["t_tests"], None, ["t_tests"], {})):
            with self.subTest(named):
                self.repo = Repo()
                base = self.repo.commit({**BASE_FILES, "src/far/Far.cpp": 'TEST_CASE("far") {\n}\n'})
                head = self.repo.commit({"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")})
                with mock.patch.object(selection, "recorded", lambda root: killed):
                    result = selection.select(self.repo.repository, base, head, model(extra_targets=[far]), snapshot={},
                                              settings_={**SETTINGS, "file_targets": {
                                                  "src/lib.cpp": {"target": named, "platforms": [sys.platform]}}})
                [auto] = result.auto["mutants"]
                self.assertEqual((auto["target"], auto.get("other_targets"), auto["platforms"]),
                                 ("t_tests", others, [sys.platform]))
                self.assertEqual((result.checked_by, result.outside_tests), ({"src/lib.cpp": checked}, outside))
                self.assertEqual(auto["first_cases"], ["Gamma [tag]"] + (["far"] if others else []))

    def test_a_catalog_target_this_build_lacks_is_passed_over_for_the_generated_ones(self):
        mutants = catalog(*(mutant(f"w{n}", find="return value", replace=f"return {n}", target="win_only_tests",
                                   platforms=["win32"]) for n in range(3)),
                          mutant("o", find="return value", replace="return 9"))
        result = self.change({"cat/mutations.json": mutants},
                             {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")})
        self.assertEqual({m["target"] for m in result.auto["mutants"]}, {"t_tests"})

    def test_a_changed_source_no_test_depends_on_is_listed_not_an_error(self):
        build = model(extra_targets=[selection.Target("tool", "EXECUTABLE", "src", frozenset({"src/tool.cpp"}),
                                                      frozenset())])
        result = self.change({"src/tool.cpp": "int Main(int a) {\n    return a < 2;\n}\n"},
                             {"src/tool.cpp": "int Main(int a) {\n    return a < 3;\n}\n"}, build=build)
        self.assertEqual(result.untested, {"src/tool.cpp": [2]})
        self.assertEqual(result.auto["mutants"], [])

    def test_a_changed_source_this_platform_does_not_build_is_listed(self):
        result = self.change({"src/win.cpp": "int F(int a) {\n    return a < 2;\n}\n"},
                             {"src/win.cpp": "int F(int a) {\n    return a < 3;\n}\n"})
        self.assertEqual(result.not_built, {"src/win.cpp": [2]})

    def test_a_catalog_target_the_build_does_not_define_leaves_its_mutant_out_and_lists_it(self):
        mutants = catalog(mutant("lost", find="return value", replace="return 0", target="no_such_tests"))
        for changed in ({"src/lib.cpp": LIBRARY.replace("return value;", "return value; // v")}, {"docs/a.md": "a\n"}):
            with self.subTest(changed=list(changed)):
                self.repo = Repo()
                result = self.change({"cat/mutations.json": mutants}, changed)
                self.assertNotIn("lost", self.chosen(result))
                self.assertIn("no_such_tests", result.unmatched["cat/mutations.json", "lost"])

    def test_an_executable_a_command_names_that_the_build_does_not_define_stops_the_selection(self):
        mutants = catalog(mutant("lost", find="return value", replace="return 0", command=["{exe:no_such_tests}"]),
                          mutant("elsewhere", find="return value", replace="return 1", platforms=["win32"],
                                 command=["{exe:win_only_tests}"]))
        with self.assertRaises(selection.Unresolved) as stopped:
            self.change({}, {"cat/mutations.json": mutants}, platform="darwin")
        self.assertIn("no_such_tests", str(stopped.exception))
        self.assertNotIn("win_only_tests", str(stopped.exception))

    def test_an_executable_a_later_command_names_is_one_the_build_must_have(self):
        then = mutant("lost", find="return value", replace="return 0", command=["{exe:t_tests}"],
                      then=[["{exe:no_such_tests}"]])
        with self.assertRaises(selection.Unresolved) as stopped:
            self.change({}, {"cat/mutations.json": catalog(then)})
        self.assertIn("no_such_tests", str(stopped.exception))

    def test_an_executable_only_a_later_command_names_is_a_test_executable(self):
        # CTest runs it with arguments, so only the catalog says it is one.
        later = mutant("later", find="return value", replace="return 0", command=["{python}", "check.py"],
                       then=[["{exe:own_tests}", "-tc=own"]])
        own = '#include "lib.hpp"\nTEST_CASE("own") {\n    CHECK(1);\n}\n'
        build = model(extra_targets=[selection.Target(
            "own_tests", "EXECUTABLE", "tests/own", frozenset({"tests/own/Own.cpp"}), frozenset({"lib"}),
            frozenset({"/b/own_tests"}))])
        result = self.change({"cat/mutations.json": catalog(later), "tests/own/Own.cpp": own},
                             {"tests/own/Own.cpp": own.replace("CHECK(1)", "CHECK(2)")}, build=build)
        self.assertEqual(self.chosen(result), {"later"})

    def test_a_line_a_catalog_mutant_covers_gets_no_generated_one(self):
        mutants = catalog(mutant("on", find="    return count > 3 && count < 9;\n", replace="x\n"))
        result = self.change({}, {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&"),
                                  "cat/mutations.json": mutants})
        self.assertEqual(result.auto["mutants"], [])
        self.assertIn("on", self.chosen(result))

    def test_a_line_only_another_platforms_catalog_mutant_covers_gets_a_generated_one(self):
        mutants = catalog(mutant("on", find="    return count > 3 && count < 9;\n", replace="x\n", platforms=["win32"]),
                          mutant("everywhere", find="    return value;\n", replace="y\n"))
        change = {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&"), "cat/mutations.json": mutants}
        chosen = self.change({}, change, platform="darwin").auto["mutants"]
        self.assertEqual([selection.runs_on(m, "darwin") for m in chosen], [True])
        self.repo = Repo()
        self.assertNotIn("auto", self.change({}, change, platform="win32").run)

    def test_every_changed_line_of_an_untested_file_is_listed_whether_it_has_an_operator_or_not(self):
        main = "int main(int count, char**) {\n    Start();\n    return count > 2;\n}\n"
        build = model(extra_targets=[executable("app", "src", "src/main.cpp")],
                      tests=[("t", ["/b/tests/t/t_tests"]), ("app.smoke", ["/b/app", "--smoke"])])
        for head, lines in ((main.replace("Start()", "StartWithoutChecks()"), [2]),
                            (main.replace("    Start();\n", ""), [1, 2]),
                            (main.replace("Start()", "Run()").replace("> 2", "> 3"), [2, 3])):
            with self.subTest(head):
                self.repo = Repo()
                result = self.change({"src/main.cpp": main}, {"src/main.cpp": head}, build=build)
                self.assertEqual(result.untested, {"src/main.cpp": lines})

    def test_the_changed_lines_of_code_no_mutant_changes_are_listed(self):
        mutants = catalog(mutant("on", find="    total = n + 1;", replace="x"))
        changed = (LIBRARY.replace("std::string Label(int n) {", "std::string Label(int m) {")
                   .replace("count > 2 &&", "count > 3 &&").replace("int total = 0;", "long total = 0; // wide")
                   .replace("total = n + 1;", "total = n + 1; // one"))
        result = self.change({"cat/mutations.json": mutants}, {"src/lib.cpp": changed})
        # Line 7 has a generated mutant, line 14 one of its own, line 15 a catalog mutant: only line 9 has none.
        self.assertEqual(result.to_json()["no_mutant"], {"src/lib.cpp": [9]})
        self.assertTrue(any("no mutant changes: 1 in 1 files" in line for line in result.summary()))
        self.repo = Repo()
        self.assertEqual(self.change({}, {"src/lib.cpp": LIBRARY.replace("    return value;\n", "")}).no_mutant,
                         {"src/lib.cpp": [3, 4]})
        self.repo = Repo()
        self.assertEqual(self.change({}, {"src/lib.cpp": "// a comment\n" + LIBRARY}).no_mutant, {})
        self.repo = Repo()
        self.assertEqual(self.change({"src/lib.cpp": "// a comment\n" + LIBRARY}, {"src/lib.cpp": LIBRARY}).no_mutant,
                         {})

    def test_code_that_went_is_listed_by_the_code_around_it_whatever_lies_between(self):
        source = "int a = 1;\n\n// of b\nint b = 2;\n\n// of c\nint c = 3;\n"
        for gone, head in (("deleted between blank and comment lines", source.replace("// of b\nint b = 2;\n", "")),
                           ("turned into a comment", source.replace("int b", "// int b"))):
            with self.subTest(gone):
                self.repo = Repo()
                result = self.change({"src/lib.cpp": source}, {"src/lib.cpp": head})
                lines = [n for n, line in enumerate(head.split("\n"), 1) if line.startswith("int")]
                self.assertEqual(result.no_mutant, {"src/lib.cpp": lines})

    def test_a_generated_mutant_the_platform_would_skip_is_listed_not_chosen(self):
        on = mutant("on", find="    return value;\n", replace="x\n", platforms=["darwin"])
        files = {"cat/mutations.json": catalog(on)}
        change = {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")}
        result = self.change(files, change, platform="linux")
        self.assertNotIn("auto", result.run)
        self.assertEqual((result.to_json()["other_platform"], result.not_built), ({"src/lib.cpp": [7]}, {}))
        self.assertTrue(any("run on another platform only: src/lib.cpp" in line for line in result.summary()))
        self.repo = Repo()
        self.assertEqual(len(self.change(files, change, platform="darwin").run["auto"]), 1)

    def test_a_changed_file_no_mutant_is_generated_for_is_listed(self):
        mutants = catalog(mutant("own", file="tool/b.go", find="var b = 2", replace="var b = 0"))
        result = self.change({"tool/a.go": "var a = 1\n", "cat/mutations.json": mutants, "tool/b.go": "var b = 1\n"},
                             {"tool/a.go": "var a = 2\n", "docs/a.txt": "x\n", "src/README.md": "x\n",
                              "tests/t/data/golden.txt": "2\n", "tool/b.go": "var b = 2\n"})
        self.assertEqual(result.to_json()["no_language"], ["tool/a.go"])
        self.assertTrue(any("tool/a.go" in line for line in result.summary()))

    def test_a_line_a_clause_entry_covers_gets_no_generated_one(self):
        mutants = catalog(mutant("on", find="    return count > 3 && count < 9;\n", replace="x\n", guards=["decl 3"]))
        result = self.change({"cat/mutations.json": mutants},
                             {"src/lib.cpp": LIBRARY.replace("count > 2 &&", "count > 3 &&")}, clauses=["decl 3"])
        self.assertEqual(result.layers[("cat/mutations.json", "on")], "clause")
        self.assertEqual(result.auto["mutants"], [])


class FakeRepository:
    """The files of one commit, read without git."""

    def __init__(self, files):
        self.contents, self.root = files, Path("/repository")

    def files(self, commit):
        return frozenset(self.contents)

    def text(self, commit, path):
        return self.contents.get(path)

    def catalogs(self, commit):
        return {p: c["mutants"] for p, c in self.contents.items() if selection.is_catalog(p)}

    def includes(self, commit):
        named = {Path(p).name: p for p in self.contents}
        return collections.defaultdict(set, {
            p: {named[i] for i in re.findall(r'#include "([^"]+)"', c) if i in named}
            for p, c in self.contents.items() if p.endswith(selection.CXX)})


def executable(name, directory, *sources, depends=("lib",)):
    return selection.Target(name, "EXECUTABLE", directory, frozenset(sources), frozenset(depends),
                            frozenset({f"/b/{name}"}))


class CxxTarget(unittest.TestCase):
    """Which executable the generated mutants of a C++ file run."""

    def run_of(self, files, *executables, tests=None, library="src/lib.cpp", without=()):
        """The Run of `library` in a build of t_tests and `executables` (all but `without`), each run by CTest without
        arguments unless `tests` says otherwise."""
        build = model(extra_targets=executables, library_sources=(library,))
        build = selection.BuildModel(
            [t for t in build.targets.values() if t.name not in without],
            [("t", ["/b/tests/t/t_tests"])] + ([(e.name, [f"/b/{e.name}"]) for e in executables] if tests is None
                                               else tests))
        repository = FakeRepository({**BASE_FILES, library: LIBRARY, **files})
        with mock.patch.object(selection, "read_diff", lambda *_: selection.Diff("b", "h")):
            chooser = selection.Chooser(repository, "b", "h", build, SETTINGS, {})
        return selection.Cxx().target_of(chooser, library)

    def target(self, *arguments, **options):
        return self.run_of(*arguments, **options).fields["target"]

    def test_a_program_that_needs_arguments_is_no_target(self):
        # It holds no case and CTest gives it arguments: run bare it fails, and the whole batch with it.
        tool = executable("a_tool", "src", "src/tool.cpp")
        for command in (["/b/a_tool", "--check"], ["/usr/bin/cmake", "-DTOOL=/b/a_tool", "-P", "cli.cmake"]):
            with self.subTest(command):
                tests = [("tool.cli", command)]
                self.assertEqual(self.target({}, tool, tests=tests), "t_tests")
                self.assertIsNone(self.run_of({}, tool, tests=tests, without=("t_tests",)))

    def test_a_test_run_without_arguments_or_cases_is_one(self):
        # A test with a main of its own.
        self.assertEqual(self.target({"src/t/main.cpp": "int main() { return Ready(3); }\n"},
                                     executable("own_main", "src", "src/t/main.cpp")), "own_main")

    def test_one_without_cases_gives_way_to_a_test_that_includes_the_file(self):
        # A probe of one thing includes it nearest; it stays the choice where the other includes nothing of it.
        probe = executable("probe", "tests/t", "tests/t/probe.cpp")
        files = {"tests/t/probe.cpp": '#include "lib.hpp"\nint main() { return Ready(3); }\n'}
        far = {"tests/t/LibTests.cpp": '#include "Far.hpp"\nTEST_CASE("one") {}\n', "tests/t/Far.hpp":
               '#include "lib.hpp"\n'}
        self.assertEqual(self.target({**files, **far}, probe), "t_tests")
        self.assertEqual(self.target({**files, "tests/t/LibTests.cpp": 'TEST_CASE("one") {}\n'}, probe), "probe")

    def test_a_suite_with_a_main_of_its_own_is_no_probe(self):
        suite = executable("suite", "tests/t", "tests/t/main.cpp", "tests/t/Lib.cpp")
        self.assertEqual(self.target({
            "tests/t/main.cpp": "int main() { return RunLib(); }\n", "tests/t/Lib.cpp": '#include "lib.hpp"\n',
            "tests/t/LibTests.cpp": '#include "Far.hpp"\nTEST_CASE("one") {}\n',
            "tests/t/Far.hpp": '#include "lib.hpp"\n'}, suite), "suite")

    def test_the_executable_of_the_files_own_directory_is_chosen(self):
        # Of tests/lib/deep and one with fewer dependencies elsewhere, the first shares two directories with the file.
        more = selection.Target("more", "STATIC_LIBRARY", "more", frozenset(), frozenset({"lib"}))
        case = 'TEST_CASE("one") {}\n'
        self.assertEqual(self.target({"tests/lib/deep/A.cpp": case, "tests/other/B.cpp": case}, more,
                                     executable("z_deep", "tests/lib/deep", "tests/lib/deep/A.cpp", depends=("more",)),
                                     executable("a_other", "tests/other", "tests/other/B.cpp"),
                                     library="src/lib/deep/lib.cpp"), "z_deep")

    def test_an_include_breaks_the_tie_of_directories(self):
        cases = "".join(f'TEST_CASE("case {n}") {{}}\n' for n in range(4))
        self.assertEqual(self.target({
            "tests/t/LibTests.cpp": 'TEST_CASE("none of it") {}\n',
            "tests/z/Z.cpp": '#include "lib.hpp"\nTEST_CASE("one") {}\n',
            "tests/a/A.cpp": '#include "around.hpp"\n' + cases, "tests/a/around.hpp": '#include "lib.hpp"\n'},
            executable("z_near", "tests/z", "tests/z/Z.cpp"), executable("a_far", "tests/a", "tests/a/A.cpp")), "z_near")

    def test_the_cases_break_the_tie_of_includes(self):
        source = '#include "lib.hpp"\n'
        self.assertEqual(self.target({
            "tests/z/Z.cpp": source + "".join(f'TEST_CASE("case {n}") {{}}\n' for n in range(9)),
            "tests/t/LibTests.cpp": source + 'TEST_CASE("one") {}\n'},
            executable("z_more", "tests/z", "tests/z/Z.cpp")), "z_more")

    def test_a_command_entry_teaches_no_target(self):
        for fields in ({"command": ["{python}", "check.py", "{exe:probe}"]}, {"expect_build_failure": True}):
            with self.subTest(fields):
                self.assertEqual(self.target({"cat/mutations.json": catalog(
                    mutant("c", find="    return value;\n", replace="x\n", target="probe", **fields))},
                    executable("probe", "tests/probe", "tests/probe/main.cpp"),
                    tests=[("probe", ["/usr/bin/python3", "check.py", "/b/probe"])]), "t_tests")

    def test_it_runs_on_the_platforms_all_the_files_catalog_mutants_name(self):
        on = [mutant(f"d{n}", find="    return value;\n", replace=f"{n}\n", platforms=["darwin"]) for n in range(2)]
        more = mutant("more", find="    return value;\n", replace="x\n")
        for mutants, platforms in ((on, ["darwin"]), ([*on, more], None), ([*on, {**more, "platforms": ["win32"]}], None)):
            with self.subTest(platforms=platforms, mutants=len(mutants)):
                self.assertEqual(self.run_of({"cat/mutations.json": catalog(*mutants)}).platforms, platforms)


class Languages(Case):
    """The selection asks a language object, found by the file's extension, for the things a language answers
    differently: its operator table, its code lines, whether a file is test code, how a mutant runs, and which test
    files a command loads."""

    class StandIn:
        """A stand-in language (not any real one's rules): a line is code unless it starts with "#", no file is test
        code, "exit 0" is its one operator, and it reads no command."""
        operator_names = ("return",)

        def claims(self, path):
            return path.endswith(".sh")

        def operators(self, order):
            return types.SimpleNamespace(mutants=lambda text: {
                number: ("return", line.replace("exit 0", "exit 1"), False)
                for number, line in enumerate(text.split("\n"), 1) if "exit 0" in line})

        def reads(self, text):
            return True

        def code_lines(self, text):
            return {n for n, line in enumerate(text.split("\n"), 1) if line and not line.startswith("#")}

        def is_test_source(self, chooser, path):
            return False

        def target_of(self, chooser, path):
            return selection.Run({"target": "t_tests"}, ["linux"])

        def tests_run_by(self, chooser, command):
            return None

    def test_a_file_of_a_language_object_gets_its_mutants_its_way(self):
        with mock.patch.object(selection, "LANGUAGES", (selection.Cxx(), self.StandIn())):
            result = self.change({"tool.sh": "#!/bin/sh\nexit 0\n"},
                                 {"tool.sh": "#!/bin/sh\n# exit 0\ntrue && exit 0\n"}, platform="linux")
        auto = result.auto["mutants"]
        self.assertEqual([(m["find"], m["replace"], m["target"], m["platforms"]) for m in auto],
                         [("true && exit 0\n", "true && exit 1\n", "t_tests", ["linux"])])

    def test_a_file_no_language_claims_gets_no_generated_mutant(self):
        result = self.change({"tool.sh": "#!/bin/sh\nexit 0\n"}, {"tool.sh": "#!/bin/sh\n# exit 0\ntrue && exit 0\n"})
        self.assertEqual(result.auto["mutants"], [])
        self.assertIsNone(selection.language_of("tool.sh"))
        self.assertIsInstance(selection.language_of("src/lib.cpp"), selection.Cxx)


class Cap(Case):
    def test_half_the_cap_is_kept_for_the_lines_and_the_rest_takes_what_they_leave(self):
        self.assertEqual(selection.capped(4, ["l1", "l2", "l3"], ["t1", "t2", "t3"], 0.5),
                         (["l1", "l2", "t1", "t2"], ["l3", "t3"]))
        self.assertEqual(selection.capped(4, ["l1"], ["t1", "t2", "t3", "t4"], 0.5),
                         (["l1", "t1", "t2", "t3"], ["t4"]))
        self.assertEqual(selection.capped(4, ["l1", "l2", "l3", "l4", "l5"], ["t1"], 0.5),
                         (["l1", "l2", "l3", "t1"], ["l4", "l5"]))
        self.assertEqual(selection.capped(4, ["l1", "l2", "l3"], ["t1", "t2", "t3"], 0.75),
                         (["l1", "l2", "l3", "t1"], ["t2", "t3"]))

    def test_a_case_changed_itself_comes_before_those_a_helper_or_a_fixture_reaches(self):
        # By their names the ones only reached would take the whole cap.
        at = {"find": "return value;", "replace": "x;"}
        reached = [mutant(f"a{n:02}", cases="beta*", **at) for n in range(20)]
        for path, text in (("tests/t/Support.hpp", '#include "lib.hpp"\nint Twice(int value);\n'),
                           ("tests/t/data/golden.txt", "2\n")):
            with self.subTest(path):
                result = self.change(
                    {"cat/mutations.json": catalog(*reached, mutant("z", cases="alpha", **at),
                                                    mutant("zz", cases="*", **at))},
                    {path: text, "tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")})
                self.assertEqual(result.cap, 14)
                self.assertEqual(result.run["cat/mutations.json"], ["z", "zz", *(f"a{n:02}" for n in range(12))])
                self.assertEqual(result.to_json()["cut"],
                                 [{"catalog": "cat/mutations.json", "id": f"a{n:02}", "through": path}
                                  for n in range(12, 20)])
                self.assertIn(f"  cut, reached only through {path}: 8", result.summary())
                self.assertIn(f"which uses {path}, changed", str(result.reasons[("cat/mutations.json", "a00")][0]))

    def test_changed_lines_over_the_cap_are_said_first(self):
        def of(count):
            return self.change({"cat/mutations.json": catalog(*(
                mutant(f"m{n}", find="return value;", replace=f"return {n};") for n in range(count)))},
                {"src/lib.cpp": LIBRARY.replace("return value;", "return value;  ")})
        over, within = of(9), of(7)
        self.assertEqual(over.cap, 7)
        self.assertEqual(over.summary()[0],
                         "CHANGED LINES NOT CHECKED: 2 mutants on changed lines are over the cap and do not run")
        self.assertTrue(within.summary()[0].startswith("change "))

    def test_the_cap_counts_program_files_and_the_clauses_of_this_change_are_outside_it(self):
        old = [mutant(f"old{n}", find="    return value;\n", replace=f"{n}\n", cases="alpha", guards=["decl 1"])
               for n in range(20)]
        new = old + [mutant("new", find="    return value;\n", replace="new\n", cases="beta*", guards=["decl 2"])]
        others = [mutant(f"o{n}", find="    return value;\n", replace=f"o{n}\n", cases="alpha", guards=["decl 2"])
                  for n in range(3)]
        result = self.change({"cat/mutations.json": catalog(*old, *others)},
                             {"cat/mutations.json": catalog(*new, *others),
                              "tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")})
        self.assertEqual(result.files, 2)
        self.assertEqual(result.cap, 14)
        clause = {k[1] for k, layer in result.layers.items() if layer == "clause"}
        self.assertEqual(clause, {"new", "o0", "o1", "o2"})
        self.assertEqual(len(self.chosen(result)), 4 + 14)
        self.assertEqual(len(result.cut), 6)

    def test_every_entry_with_a_clause_of_this_change_is_taken_whether_or_not_the_diff_reaches_it(self):
        held = mutant("held", file="src/lib.hpp", find="int Clamp(int, int);\n", replace="x\n", guards=["decl 3"])
        named = mutant("named", file="src/lib.hpp", find="int Clamp(int, int);\n", replace="y\n", guards=["decl 4"])
        other = mutant("other", file="src/lib.hpp", find="int Clamp(int, int);\n", replace="z\n", guards=["decl 5"])
        added = mutant("added", find="return value", replace="return 2", guards=["decl 3"])
        result = self.change({"cat/mutations.json": catalog(held, named, other)},
                             {"cat/mutations.json": catalog(held, named, other, added)}, clauses=["decl 4"])
        clause = {k[1] for k, layer in result.layers.items() if layer == "clause"}
        self.assertEqual(clause, {"added", "held", "named"})
        self.assertEqual(self.chosen(result), {"added", "held", "named"})

    def test_the_cap_counts_fixtures_and_catalogs_but_not_documents(self):
        result = self.change({"docs/a.md": "a\n", "docs/s/x_mutations.json": catalog()},
                             {"docs/a.md": "b\n", "docs/s/x_mutations.json": catalog(
                                 mutant("n", find="return value", replace="return 0")),
                              "tests/t/data/golden.txt": "2\n", "src/notes.txt": "x\n"})
        self.assertEqual(result.files, 2)
        self.assertEqual(result.cap, 14)

    def test_a_data_file_with_catalog_mutants_counts(self):
        rules = '{\n  "limit": 3,\n  "other": 4\n}\n'
        mutants = catalog(mutant("limit", file="assets/rules.json", find='"limit": 3', replace='"limit": 4'))
        own = {"mutants": [{"id": "z", "file": "assets/own.json", "find": "a", "replace": "b"}]}
        result = self.change({"cat/mutations.json": mutants, "assets/rules.json": rules, "assets/plain.json": "{}",
                              "own/mutations.json": own, "assets/own.json": "a"},
                             {"assets/rules.json": rules.replace('"limit": 3,', '"limit": 3 ,'),
                              "assets/plain.json": "[]", "assets/own.json": "a "})
        self.assertEqual((result.files, result.cap), (1, 7))
        self.assertEqual(self.chosen(result), {"limit"})

    def test_an_entry_edited_off_the_changed_lines_goes_before_a_mutant_whose_test_changed(self):
        # More mutants whose test changed than the cap (the catalog and the test file: 2 files, 14) takes.
        mutants = [mutant(f"t{n}", find="    return value;\n", replace=f"{n}\n", cases="alpha") for n in range(20)]
        edited = mutant("e", find="    return value;\n", replace="e\n", cases="beta*")
        result = self.change({"cat/mutations.json": catalog(*mutants, edited)},
                             {"cat/mutations.json": catalog(*mutants, {**edited, "replace": "e2\n"}),
                              "tests/t/LibTests.cpp": TESTS.replace("CHECK(Ready(3));", "CHECK(Ready(4));")})
        self.assertEqual(result.cap, 14)
        self.assertEqual(len(result.cut), 7)
        self.assertIn("e", self.chosen(result))
        self.assertEqual(result.layers[("cat/mutations.json", "e")], "entry")
        self.assertIn("clause 0, line 0 (cut 0), entry 1 (cut 0), test 13 (cut 7)", result.summary()[1])


class Deleted(Case):
    def test_a_mutant_whose_replacement_uses_a_name_the_change_removed_is_left_out_and_listed(self):
        mutants = catalog(mutant("uses", file="src/lib.hpp", find="int Clamp(int, int);\n",
                                 replace="int Clamp(int, int); int OldName();\n", target="t_tests"))
        base = {"src/other.cpp": "int OldName() { return 1; }\n", "cat/mutations.json": mutants}
        result = self.change(base, {"src/other.cpp": "int NewName() { return 1; }\n"})
        self.assertIn("OldName", result.unmatched["cat/mutations.json", "uses"])

    def test_a_name_still_in_the_code_is_not_listed_and_one_kept_only_by_a_catalog_or_docs_is(self):
        mutants = catalog(mutant("uses", file="src/lib.hpp", find="int Clamp(int, int);\n",
                                 replace="int Clamp(int, int); int OldName();\n"))
        base = {"src/other.cpp": "int OldName() { return 1; }\n", "cat/mutations.json": mutants,
                "docs/notes.md": "OldName\n"}
        result = self.change({**base, "src/third.cpp": "int UseIt() { return OldName(); }\n"},
                             {"src/other.cpp": "int NewName() { return 1; }\n"})
        self.assertEqual(result.unmatched, {})
        self.repo = Repo()
        result = self.change(base, {"src/other.cpp": "int NewName() { return 1; }\n"})
        self.assertEqual(list(result.unmatched), [("cat/mutations.json", "uses")])


    def test_a_catalog_with_its_own_runner_is_not_held_to_the_removed_names(self):
        own = {"mutants": [{"id": "z", "file": "scan.py", "find": "a", "replace": "OldName"}]}
        base = {"src/other.cpp": "int OldName() { return 1; }\n", "own/mutations.json": own}
        result = self.change(base, {"src/other.cpp": "int NewName() { return 1; }\n"})
        self.assertEqual(result.own_runner, ["own/mutations.json"])


class Settled(Case):
    def test_a_catalog_with_its_own_runner_is_left_out_and_named(self):
        own = {"mutants": [{"id": "z", "file": "scan.py", "find": "a", "replace": "b"}]}
        result = self.change({"own/mutations.json": own}, {"own/mutations.json": {"mutants": [
            {"id": "z", "file": "scan.py", "find": "a", "replace": "c"}]}})
        self.assertEqual(result.own_runner, ["own/mutations.json"])
        self.assertEqual(result.run, {})

    def test_a_build_directory_of_another_head_is_an_error(self):
        store = Store()  # its own: the only test that reads HEAD
        self.addCleanup(store.close)
        repo = Repo(store, "main")
        first = repo.commit(BASE_FILES)
        repo.commit({"src/x.cpp": "int x;\n"})
        with tempfile.TemporaryDirectory() as build:
            (Path(build) / "CMakeCache.txt").write_text(f"CMAKE_HOME_DIRECTORY:INTERNAL={repo.root}\n", encoding="utf-8")
            with self.assertRaises(selection.Unresolved) as stopped:
                selection.read_model(build, "cmake", first)
        self.assertIn("not at the head", str(stopped.exception))


class StoreFiles(Case):
    def test_the_files_the_store_knows_are_those_git_lists(self):
        commits = [self.repo.commit({**BASE_FILES, "donn\u00e9es/a b.txt": "1\n", "dir/x.txt": "1\n",
                                     "file": "1\n", "run.sh": "1\n", "link": "run.sh"},
                                    {"run.sh": "100755", "link": "120000"}),
                   self.repo.commit({"src/lib.cpp": None, "src/renamed.cpp": LIBRARY}),
                   self.repo.commit({"dir": "1\n", "file/x.txt": "1\n"}),
                   self.repo.commit({"run.sh": "1\n", "link": "2\n"}, {"run.sh": "100644", "link": "100755"})]
        with selection.Repository(self.repo.root) as git:
            for number, commit in enumerate(commits):
                with self.subTest(number):
                    self.assertIn(commit, self.repo.repository.written)
                    self.assertEqual(self.repo.repository.files(commit), git.files(commit))
        self.assertEqual(self.repo.paths, set(BASE_FILES) - {"src/lib.cpp"} | {
            "src/renamed.cpp", "donn\u00e9es/a b.txt", "dir", "file/x.txt", "run.sh", "link"})


class Closing(Case):
    def test_a_closed_repository_leaves_no_pipe_of_its_git_open(self):
        base = self.repo.commit(BASE_FILES)
        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always", ResourceWarning)
            with selection.Repository(self.repo.root) as repository:
                self.assertEqual(repository.text(base, "src/lib.hpp"), BASE_FILES["src/lib.hpp"])
            del repository  # collected now: what it left open warns here, whatever ran before this test
            gc.collect()
        self.assertEqual([str(w.message) for w in caught if issubclass(w.category, ResourceWarning)], [])


class OperatorOrder(unittest.TestCase):
    def ledgers(self, directory, survivors):
        """survivors: {operator: (classified survivors, of which test gaps)}; each run twice at its head."""
        branch = Path(directory) / "b"
        branch.mkdir(parents=True)
        runs, classified = [], []
        for operator, (count, gaps) in survivors.items():
            for n in range(count):
                record = {"catalog": "auto", "id": f"auto:f:{operator}{n}:{operator}", "head": "h",
                          "outcome": "survived", "operator": operator, "platform": "linux-x64"}
                runs += [{**record, "time": "2026-12-21T00:00:00.000000Z"},
                         {**record, "time": "2026-12-21T00:00:01.000000Z"}]
                classified.append({"catalog": "auto", "id": record["id"], "head": "h",
                                   "classification": "test-gap" if n < gaps else "equivalent",
                                   "time": "2026-12-21T00:00:02.000000Z"})
        (branch / "run.jsonl").write_text("".join(json.dumps(r) + "\n" for r in runs), encoding="utf-8")
        (branch / "classifications.jsonl").write_text("".join(json.dumps(c) + "\n" for c in classified),
                                                      encoding="utf-8")

    def test_each_operator_with_enough_classified_survivors_is_ranked_by_usefulness_in_the_places_of_those(self):
        settings = {**SETTINGS, "usefulness_threshold": 4}
        with tempfile.TemporaryDirectory() as directory:
            self.ledgers(directory, {"relational": (4, 1), "arithmetic": (4, 3), "return": (4, 2),
                                     "logical": (3, 3)})
            order = selection.operator_order(settings, directory)
        # logical (3 survivors) and constant (none) keep their places; the other three take the places of those three
        # by the share of test gaps: arithmetic 3/4, return 2/4, relational 1/4 (a mutant run twice counts once).
        self.assertEqual(order, ["arithmetic", "logical", "return", "constant", "relational"])


def quoted(text):
    """text as CMake writes it in a quoted argument of a generated file (cmOutputConverter::EscapeForCMake): a Windows
    build directory (C:\\...\\Temp\\tmpXXX) put in unescaped would lose its backslashes, \\t becoming a tab."""
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"').replace("$", "\\$") + '"'


class CTestFiles(unittest.TestCase):
    """What CMake wrote for ctest, read whether or not the executables are built (ctest --show-only=json-v1 leaves
    the command out of a test whose executable is not there yet)."""

    def test_every_add_test_reachable_through_subdirs_is_read_with_its_arguments_unescaped(self):
        with tempfile.TemporaryDirectory() as build:
            root = Path(build)
            windows = quoted("-DW=C:\\b\\t$x")  # a Windows path, read the same on every platform
            (root / "CTestTestfile.cmake").write_text('subdirs("tests/a")\n', encoding="utf-8")
            (root / "tests" / "a").mkdir(parents=True)
            (root / "tests" / "a" / "CTestTestfile.cmake").write_text(
                f'add_test("a_tests" {quoted(f"{build}/tests/a/a_tests")})\n'
                'set_tests_properties("a_tests" PROPERTIES  LABELS "cpu")\n'
                f'add_test([=[a.probe]=] "/usr/bin/cmake" {quoted(f"-DPROBE={build}/tests/a/a_probe")} "-DQ=\\"x\\""'
                f' {windows} "-P" "s.cmake")\n',
                encoding="utf-8")
            (root / "_deps" / "other").mkdir(parents=True)
            (root / "_deps" / "other" / "CTestTestfile.cmake").write_text('add_test("unreached" "x")\n')
            tests = selection.ctest_tests(root)
        self.assertEqual(tests, [("a_tests", [f"{build}/tests/a/a_tests"]),
                                 ("a.probe", ["/usr/bin/cmake", f"-DPROBE={build}/tests/a/a_probe", '-DQ="x"',
                                              "-DW=C:\\b\\t$x", "-P", "s.cmake"])])

    def test_an_executable_a_test_runs_or_names_in_an_argument_is_a_test_executable(self):
        build = selection.BuildModel([
            selection.Target("a_tests", "EXECUTABLE", "tests/a", frozenset(), frozenset(), frozenset({"/b/a_tests"})),
            selection.Target("a_probe", "EXECUTABLE", "tests/a", frozenset(), frozenset(), frozenset({"/b/a_probe"})),
            selection.Target("tool", "EXECUTABLE", "tools", frozenset(), frozenset(), frozenset({"/b/tool"}))],
            [("a_tests", ["/b/a_tests"]), ("a.probe", ["/usr/bin/cmake", "-DPROBE=/b/a_probe", "-P", "s.cmake"])])
        self.assertEqual(build.test_executables, {"a_tests", "a_probe"})
        self.assertEqual(build.runs["a.probe"], {"a_probe"})


class Reply(unittest.TestCase):
    """parse_reply: the File API reply and the CTest files of a build directory, written out by hand."""

    def write(self, build, configurations):
        reply = build / ".cmake" / "api" / "v1" / "reply"
        reply.mkdir(parents=True)
        (reply / "index-1.json").write_text(json.dumps(
            {"objects": [{"kind": "cache", "jsonFile": "cache.json"},
                         {"kind": "codemodel", "jsonFile": "codemodel.json"}]}), encoding="utf-8")
        targets = [
            {"id": "lib::@1", "name": "lib", "type": "STATIC_LIBRARY", "paths": {"source": "src"},
             "sources": [{"path": "src/lib.cpp"}, {"path": "/elsewhere/dep.cpp"}]},
            {"id": "t_tests::@2", "name": "t_tests", "type": "EXECUTABLE", "paths": {"source": "tests/t"},
             "sources": [{"path": "tests/t/LibTests.cpp"}], "dependencies": [{"id": "lib::@1"}],
             "artifacts": [{"path": "tests/t/t_tests"}]},
            {"id": "app::@3", "name": "app", "type": "EXECUTABLE", "paths": {"source": "app"},
             "sources": [{"path": "app/main.cpp"}], "dependencies": [{"id": "lib::@1"}],
             "artifacts": [{"path": "app/app"}]}]
        for target in targets:
            (reply / f"{target['name']}.json").write_text(json.dumps(target), encoding="utf-8")
        (reply / "codemodel.json").write_text(json.dumps({"configurations": [
            {"targets": [{"jsonFile": f"{t['name']}.json"} for t in targets]}] * configurations}), encoding="utf-8")
        (build / "CTestTestfile.cmake").write_text(f'add_test(t {quoted(f"{build}/tests/t/t_tests")} "-s")\n',
                                                   encoding="utf-8")

    def test_targets_sources_dependencies_and_the_executables_tests_run_are_read(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            build = root / "build"
            self.write(build, 1)
            model = selection.parse_reply(build, root)
        self.assertEqual(set(model.targets), {"lib", "t_tests", "app"})
        self.assertEqual(model.targets["lib"].sources, frozenset({"src/lib.cpp"}))
        self.assertEqual(model.targets["t_tests"].dependencies, frozenset({"lib"}))
        self.assertEqual(model.holding["tests/t/LibTests.cpp"], {"t_tests"})
        self.assertEqual(model.test_executables, {"t_tests"})
        self.assertEqual(model.dependents_of({"lib"}) & model.test_executables, {"t_tests"})

    def test_a_reply_of_more_than_one_configuration_is_an_error(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            self.write(root / "build", 2)
            with self.assertRaises(selection.Unresolved) as stopped:
                selection.parse_reply(root / "build", root)
        self.assertIn("2 configurations", str(stopped.exception))


class Settings(unittest.TestCase):
    def test_the_settings_file_is_complete_and_a_missing_value_or_an_unknown_operator_is_an_error(self):
        selection.settings()
        with self.assertRaises(selection.Unresolved) as stopped:
            selection.checked_settings({**SETTINGS, "operator_order": ["relational", "bitwise"],
                                        "line_share": 2, "cap_per_file": None})
        message = str(stopped.exception)
        self.assertIn("cap_per_file is missing", message)
        with self.assertRaises(selection.Unresolved) as stopped:
            selection.checked_settings({**SETTINGS, "operator_order": ["relational", "bitwise"], "line_share": 2})
        self.assertIn("bitwise", str(stopped.exception))
        self.assertIn("line_share", str(stopped.exception))
        for named in ("t_tests", {}, {"target": "t_tests", "platforms": "linux"}, {"target": "t_tests", "platform": []},
                      {"target": "t_tests", "platforms": ["windows"]}, {"target": []}, {"target": ["t_tests", 1]},
                      {"target": ["t_tests", "t_tests"]}):
            with self.subTest(named), self.assertRaises(selection.Unresolved) as stopped:
                selection.checked_settings({**SETTINGS, "file_targets": {"src/lib.cpp": named}})
            self.assertIn("file_targets of src/lib.cpp", str(stopped.exception))

    def test_the_files_and_the_targets_of_file_targets_are_in_this_repository(self):
        # A renamed one would silently fall back to the nearest executable, which the table is there to correct.
        # Read at HEAD: L1's build without the SDL Plugins runs this with the products gone from the tree and the index.
        listed = set(selection.git("ls-tree", "-r", "-z", "--name-only", "HEAD").split("\0"))
        cmake = "\n".join(re.sub(r"#.*", "", text) for text in catalogs.blobs_at(
            "HEAD", sorted(path for path in listed if path.endswith((".cmake", "CMakeLists.txt")))).values())
        words = set(re.findall(r"\w+", cmake))
        # A name put together, such as gyo_model_${suite}_tests: what fills it must be a word there too.
        built = set(re.findall(r"(\w+)\$\{\w+\}(\w+)", cmake))
        targets = words | {before + word + after for before, after in built for word in words}
        for path, named in selection.settings()["file_targets"].items():
            with self.subTest(path):
                self.assertTrue(path in listed, "the file is gone")
                self.assertLessEqual(set(selection.named_executables(named)), targets, "no CMake file names the target")


class Parsing(unittest.TestCase):
    def test_cases_cover_their_body_and_a_scenario_is_named_as_doctest_names_it(self):
        text = ('TEST_CASE("a" "b" * doctest::timeout(5)) {\n  x();\n}\n'
                'TEST_CASE_FIXTURE(F, "fixed") {\n}\nSCENARIO("s") {\n  // }\n  y("}");\n}\n')
        self.assertEqual(selection.cases_of(text), [selection.Case("ab", 1, 3), selection.Case("fixed", 4, 5),
                                                    selection.Case("  Scenario: s", 6, 9)])

    def test_masking_keeps_digit_separators_and_raw_strings_apart(self):
        text = 'int a = 1\'000; char c = \'"\'; auto r = R"x(he said ")" )x"; // c\n'
        masked = selection.mask(text)
        self.assertEqual(len(masked), len(text))
        self.assertIn("1'000", masked)
        self.assertNotIn("he said", masked)
        self.assertNotIn("// c", masked)


    def test_a_removed_line_starting_with_dashes_is_not_read_as_a_header(self):
        patch = ("diff --git a/f.lua b/f.lua\n--- a/f.lua\n+++ b/f.lua\n@@ -2,2 +2,1 @@\n--- old comment\n"
                 "-x = 1\n+x = 2\n")
        diff = selection.parse_diff("b", "h", "M\0f.lua\0", patch)
        self.assertEqual(diff.base_lines, {"f.lua": {2, 3}})
        self.assertEqual(diff.head_lines, {"f.lua": {2}})
        self.assertEqual([t for _, t in diff.removed], ["-- old comment", "x = 1"])


if __name__ == "__main__":
    unittest.main()
