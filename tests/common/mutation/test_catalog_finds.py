"""catalog_finds: every entry of every mutation catalog applies to the file it names at HEAD, as the runner applies it
(find_replace.mutate), or the check fails and names the catalog, the entry, the file and how many times its find is
there."""
import io
import json
import subprocess
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

import catalog_finds


def catalog(*mutants):
    return json.dumps({"mutants": list(mutants)})


def mutant(identifier, file="src/a.cpp", find="return 1;", replace="return 2;", **fields):
    return {"id": identifier, "file": file, "find": find, "replace": replace, **fields}


def judged(catalogs, files, catalogs_not_utf8=frozenset()):
    """The failures of catalogs ({path: text}) against files ({path: bytes, or None when not UTF-8}) at a commit."""
    return list(checked(catalogs, files, catalogs_not_utf8).failures)


def listed(catalogs, files):
    """The entries that do not match the files, of catalogs nothing fails in."""
    result = checked(catalogs, files)
    assert not result.failures, result.failures
    return list(result.unmatched)


def checked(catalogs, files, catalogs_not_utf8=frozenset()):
    return catalog_finds.check(catalogs, lambda paths: catalog_finds.Read(
        {p: files[p] for p in paths if files[p] is not None},
        frozenset(p for p in paths if files[p] is None)), set(files), catalogs_not_utf8)


class Cases(unittest.TestCase):
    """An entry's "cases" select test cases of the commit's sources, or the entry is listed."""
    SOURCE = """TEST_CASE("client: settings: the picture, the volume and the keys") { CHECK(f("a", "b")); }
// TEST_CASE("client: a comment") {}
TEST_CASE("client: skipped" * doctest::skip()) {}
TEST_CASE_FIXTURE(Fixture<int, 2>, "client: "
                                   "a fixture") {}
"""

    def listed(self, cases, source=SOURCE, **fields):
        result = catalog_finds.check(
            {"m/mutations.json": catalog(mutant("a", target="t", cases=cases, **fields))},
            lambda paths: catalog_finds.Read({p: b"return 1;" for p in paths}, frozenset()), {"src/a.cpp"},
            cases=catalog_finds.CaseNames({"t.cpp": source, "empty.cpp": ""}))
        self.assertEqual(result.failures, ())
        return [f.reason for f in result.unmatched]

    def test_a_filter_that_selects_a_case_passes(self):
        for cases in ("client: skipped", "CLIENT: a fix*", "client: ?kipped,client: settings*", "client: a fixture",
                      r"client: settings: the picture\, the volume and the keys", r"client: settings: the picture\, *"):
            with self.subTest(cases):
                self.assertEqual(self.listed(cases), [])

    def test_a_comma_not_escaped_is_listed_and_says_so(self):
        [reason] = self.listed("client: settings: the picture, the volume*")
        self.assertIn("'client: settings: the picture', ' the volume*' selects no test case", reason)
        self.assertIn("one in a case's name is written \\,", reason)

    def test_one_filter_of_several_that_selects_none_is_listed(self):
        [reason] = self.listed("client: skipped,client: gone")
        self.assertIn("cases: 'client: gone' selects", reason)

    def test_a_case_that_is_gone_or_only_in_a_comment_is_listed(self):
        for cases in ("client: renamed", "client: a comment", "client: settings", "client: skipped once"):
            with self.subTest(cases):
                self.assertEqual(self.listed(cases), [f"cases: {cases!r} selects no test case of the commit"])

    def test_only_doctest_entries_are_looked_at(self):
        self.assertEqual(self.listed("gone", command=["x"]), [])
        self.assertEqual(self.listed(None), [])

    def test_a_name_a_macro_or_a_type_makes_is_known_by_its_written_part(self):
        source = """#define CLIENT_CASE(name, n) TEST_CASE("client: " name " #" #n) {}
TEST_CASE_TEMPLATE("codec: round trip", T, int, float) {}
SCENARIO("a walk") {}
"""
        for cases in ("client: made by the macro #1", "client: made*", "codec: round trip<int>", "codec:*", "*a walk"):
            with self.subTest(cases):
                self.assertEqual(self.listed(cases, source), [])
        for cases in ("client: made by the macro", "server: made #1", "codec: round trip"):
            with self.subTest(cases):
                self.assertEqual(len(self.listed(cases, source)), 1)

    def test_a_name_with_nothing_written_passes_no_entry_and_is_named(self):
        source = 'TEST_CASE("client: a") {}\n#define ANY_CASE(name) TEST_CASE(name)\n'
        self.assertEqual(self.listed("client: a", source), [])
        [reason] = self.listed("client: gone", source)
        self.assertIn("'client: gone' selects no test case of the commit that can be read", reason)
        self.assertIn("these names cannot: t.cpp:2", reason)

    def test_a_name_that_would_be_read_wrong_passes_no_entry_and_is_named(self):
        for macro in ('TEST_CASE(R"x(one)x")', r'TEST_CASE("o\x6ee")', 'TEST_CASE(/* "a" */ "one")',
                      'DOCTEST_TEST_CASE("one")', 'TEST_CASE_TEMPLATE_DEFINE("one", T, id)'):
            with self.subTest(macro):
                [reason] = self.listed("one", macro + " {}")
                self.assertIn("these names cannot: t.cpp:1", reason)


class Judge(unittest.TestCase):
    def test_an_entry_whose_find_is_in_its_file_once_passes(self):
        self.assertEqual(judged({"m/mutations.json": catalog(mutant("a"))}, {"src/a.cpp": b"int f() { return 1; }\n"}),
                         [])

    def test_a_find_that_is_not_there_once_is_listed_with_how_many_times_it_is(self):
        for text, count in ((b"return 0;\n", 0), (b"return 1;\nreturn 1;\n", 2)):
            with self.subTest(count=count):
                failures = listed({"m/mutations.json": catalog(mutant("a"))}, {"src/a.cpp": text})
                self.assertEqual([(f.catalog, f.mutant) for f in failures], [("m/mutations.json", "a")])
                self.assertIn(f"src/a.cpp {count} times", failures[0].reason)

    def test_line_breaks_are_matched_as_the_runner_matches_them(self):
        find = "if (a) {\n    return 1;\n"
        lf = b"if (a) {\n    return 1;\n}\n"
        crlf = lf.replace(b"\n", b"\r\n")
        mixed = b"if (a) {\r\n    return 1;\n}\n"
        for name, text, passes in (("lf", lf, True), ("crlf", crlf, True), ("mixed", mixed, False)):
            with self.subTest(name):
                failures = listed({"m/mutations.json": catalog(mutant("a", find=find))}, {"src/a.cpp": text})
                self.assertEqual(failures == [], passes, failures)

    def test_an_entry_whose_file_is_not_at_the_commit_is_listed(self):
        failures = listed({"m/mutations.json": catalog(mutant("a", file="src/gone.cpp"))}, {"src/a.cpp": b"return 1;"})
        self.assertEqual(len(failures), 1)
        self.assertIn("src/gone.cpp is not at", failures[0].reason)

    def test_a_file_that_is_not_utf8_fails_and_the_others_are_still_judged(self):
        catalogs = {"m/mutations.json": catalog(mutant("a", file="src/latin.cpp"), mutant("b", file="src/latin.cpp"),
                                                mutant("c"), mutant("d", find="absent"))}
        result = checked(catalogs, {"src/latin.cpp": None, "src/a.cpp": b"return 1;"})
        self.assertEqual([[f.mutant for f in found] for found in (result.failures, result.unmatched)], [["a", "b"], ["d"]])
        self.assertIn("src/latin.cpp is not UTF-8", result.failures[0].reason)
        # The count of files checked takes in the one that could not be read as text.
        self.assertEqual(result.files, 2)

    def test_an_entry_without_a_field_the_runner_reads_fails(self):
        for field in ("file", "find", "replace"):
            with self.subTest(field=field):
                entry = mutant("a")
                del entry[field]
                failures = judged({"m/mutations.json": catalog(entry)}, {"src/a.cpp": b"return 1;"})
                self.assertEqual(len(failures), 1)
                self.assertIn(field, failures[0].reason)

    def test_more_entries_than_there_may_be_in_all_the_catalogs_together_fail(self):
        texts = {f"{name}/mutations.json": json.dumps({"mutants": [
            {"id": f"{name}{n}", "file": "a.cpp", "find": "x", "replace": "y"} for n in range(2)]}) for name in "ab"}
        for most, failed in ((4, []), (3, ["all catalogs"])):
            with self.subTest(most), mock.patch.object(catalog_finds, "MOST_ENTRIES", most):
                result = catalog_finds.check(texts, lambda paths: catalog_finds.Read({"a.cpp": b"x"}, frozenset()),
                                             {"a.cpp"})
                self.assertEqual(([f.catalog for f in result.failures], result.entries), (failed, 4))

    def test_a_catalog_that_is_not_json_fails_by_its_path(self):
        failures = judged({"m/mutations.json": "{", "n/mutations.json": catalog(mutant("a"))}, {"src/a.cpp": b"return 1;"})
        self.assertEqual([(f.catalog, f.mutant) for f in failures], [("m/mutations.json", None)])
        self.assertIn("not JSON", failures[0].reason)

    def test_a_catalog_that_is_not_utf8_fails_by_its_path(self):
        failures = judged({"n/mutations.json": catalog(mutant("a"))}, {"src/a.cpp": b"return 1;"},
                          frozenset({"m/mutations.json"}))
        self.assertEqual([(f.catalog, f.mutant, f.reason) for f in failures], [("m/mutations.json", None, "is not UTF-8")])

    def test_an_entry_without_an_id_is_named_by_its_place(self):
        entry = mutant("a", find="absent")
        del entry["id"]
        result = checked({"m/mutations.json": catalog(mutant("ok"), entry, "not an entry")}, {"src/a.cpp": b"return 1;"})
        self.assertEqual([(f.mutant, f.reason) for f in result.unmatched + result.failures],
                         [("#2", "find is in src/a.cpp 0 times, not once"), ("#3", "the entry is not an object")])

    def test_a_file_named_as_a_catalog_without_mutants_is_not_one(self):
        self.assertEqual(judged({"m/mutations_notes.json": json.dumps({"notes": []})}, {}), [])

    def test_entries_for_a_platform_and_command_entries_are_judged_everywhere(self):
        catalogs = {"m/mutations.json": catalog(
            mutant("win", platforms=["win32"], target="t", find="absent"),
            mutant("cmd", command=["{python}", "x.py"], find="absent"),
            mutant("build", expect_build_failure=True, target="t", find="absent"))}
        failures = listed(catalogs, {"src/a.cpp": b"return 1;"})
        self.assertEqual(sorted(f.mutant for f in failures), ["build", "cmd", "win"])

    def test_the_entries_are_listed_in_catalog_and_id_order(self):
        catalogs = {"z/mutations.json": catalog(mutant("b", find="absent"), mutant("a", find="absent")),
                    "a/mutations.json": catalog(mutant("y", find="absent"), mutant("ok"))}
        failures = listed(catalogs, {"src/a.cpp": b"return 1;"})
        self.assertEqual([(f.catalog, f.mutant) for f in failures],
                         [("a/mutations.json", "y"), ("z/mutations.json", "a"), ("z/mutations.json", "b")])

    def test_each_file_is_read_once_for_all_the_entries_that_name_it(self):
        asked = []

        def read(paths):
            asked.append(sorted(paths))
            return catalog_finds.Read({p: b"return 1;" for p in paths}, frozenset())
        result = catalog_finds.check({"m/mutations.json": catalog(mutant("a"), mutant("b"), mutant("c", file="src/b.cpp"))},
                                     read, {"src/a.cpp", "src/b.cpp", "src/c.cpp"})
        self.assertEqual(asked, [["src/a.cpp", "src/b.cpp"]])
        self.assertEqual(result, catalog_finds.Result((), (), catalogs=1, entries=3, files=2))


class Report(unittest.TestCase):
    def test_the_report_names_the_catalog_the_entry_the_file_and_the_count(self):
        failures = listed({"m/mutations.json": catalog(mutant("a", find="absent"))}, {"src/a.cpp": b"return 1;"})
        failures.append(catalog_finds.Failure("n/mutations.json", None, "is not JSON (x)"))
        text = catalog_finds.report("at c0ffee", failures)
        self.assertIn("c0ffee", text)
        self.assertIn("m/mutations.json", text)
        self.assertIn("a:", text)
        self.assertIn("find is in src/a.cpp 0 times, not once", text)
        self.assertIn("  n/mutations.json:  is not JSON (x)", text)


class Main(unittest.TestCase):
    """The command on a git repository: it reads the commit, not the working tree."""

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.root = Path(self.directory.name)
        self.git("init", "-q")

    def tearDown(self):
        self.directory.cleanup()

    def git(self, *arguments):
        subprocess.run(["git", "-C", str(self.root), *arguments], check=True, stdout=subprocess.DEVNULL)

    def write(self, path, data):
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_bytes(data)

    def commit(self):
        self.git("add", "-A")
        self.git("-c", "user.name=t", "-c", "user.email=t@example.com", "commit", "-q", "-m", "c")

    def run_main(self, *argv):
        out = io.StringIO()
        with redirect_stdout(out):
            status = catalog_finds.main(list(argv), root=self.root)
        return status, out.getvalue()

    def test_a_valid_commit_passes_and_says_what_it_checked(self):
        self.write("src/a.cpp", b"return 1;\n")
        self.write("m/x_mutations.json", catalog(mutant("a")).encode())
        self.commit()
        status, out = self.run_main()
        self.assertEqual(status, 0, out)
        self.assertIn(f"1 catalogs, 1 of at most {catalog_finds.MOST_ENTRIES} entries, 1 files", out)

    def test_it_says_how_many_entries_there_are_more_or_fewer_than_at_a_commit(self):
        self.write("src/a.cpp", b"return 1;\n")
        for ids, change in (("a", "+0"), ("abc", "+2"), ("a", "-2")):
            self.write("m/x_mutations.json", catalog(*map(mutant, ids)).encode())
            self.write("ids", f"{ids}{change}".encode())
            self.commit()
            self.assertIn(f"entries ({change} since HEAD{'' if change == '+0' else '~1'})",
                          self.run_main("--since", "HEAD" if change == "+0" else "HEAD~1")[1])

    def test_an_entry_that_does_not_match_is_listed_with_its_catalog_and_id_and_fails_nothing(self):
        self.write("src/a.cpp", b"return 0;\n")
        self.write("m/x_mutations.json", catalog(mutant("a")).encode())
        self.commit()
        status, out = self.run_main()
        self.assertEqual(status, 0)
        self.assertIn("1 entries do not match the program", out)
        self.assertIn("m/x_mutations.json", out)
        self.assertIn("find is in src/a.cpp 0 times", out)

    def test_the_working_tree_is_not_read(self):
        # Neither a mutant the runner applied to the working tree nor an edit not committed is what the check judges.
        self.write("src/a.cpp", b"return 1;\n")
        self.write("m/x_mutations.json", catalog(mutant("a")).encode())
        self.commit()
        self.write("src/a.cpp", b"return 2;\n")
        self.assertNotIn("do not match", self.run_main()[1])
        self.commit()
        self.assertIn("1 entries do not match", self.run_main()[1])

    def test_a_file_that_is_not_utf8_at_the_commit_is_named(self):
        self.write("src/a.cpp", b"return 1;\n")
        self.write("src/latin.cpp", b"return 1; /* \xe9 */\n")
        self.write("m/x_mutations.json", catalog(mutant("a"), mutant("l", file="src/latin.cpp")).encode())
        self.commit()
        status, out = self.run_main()
        self.assertEqual(status, catalog_finds.VERDICT)
        self.assertIn("src/latin.cpp is not UTF-8", out)
        self.assertNotIn(" a:", out)

    def test_a_catalog_anywhere_in_the_tree_is_checked(self):
        # Documentation-only changes skip L1, so a catalog under docs/ is exactly one this check must not miss.
        self.write("src/a.cpp", b"return 0;\n")
        self.write("docs/architecture/v2/scripts/net_mutations.json", catalog(mutant("a")).encode())
        self.commit()
        status, out = self.run_main()
        self.assertEqual(status, 0, out)
        self.assertIn("docs/architecture/v2/scripts/net_mutations.json  a:", out)

    def test_the_commit_option_names_the_commit_checked(self):
        self.write("src/a.cpp", b"return 1;\n")
        self.write("m/x_mutations.json", catalog(mutant("a")).encode())
        self.commit()
        self.write("src/a.cpp", b"return 2;\n")
        self.commit()
        self.assertIn("1 entries do not match", self.run_main()[1])
        status, out = self.run_main("--commit", "HEAD~1")
        self.assertEqual(status, 0, out)
        self.assertNotIn("do not match", out)

    def test_the_tree_option_checks_a_tree_no_commit_holds(self):
        # The merge step checks the tree a merge would make (git merge-tree --write-tree) before any commit has it.
        self.write("src/a.cpp", b"return 1;\n")
        self.write("m/x_mutations.json", catalog(mutant("a")).encode())
        self.commit()
        self.write("src/a.cpp", b"return 2;\n")
        self.commit()
        before = subprocess.run(["git", "-C", str(self.root), "rev-parse", "HEAD~1^{tree}"], check=True,
                                capture_output=True, text=True).stdout.strip()
        status, out = self.run_main("--tree", before)
        self.assertEqual(status, 0, out)
        self.assertIn(f"checked at tree {before}:", out)
        self.assertNotIn("do not match", out)
        status, out = self.run_main("--tree", "HEAD")
        self.assertIn("1 entries do not match the program at tree ", out)

    def test_a_git_error_is_an_error_not_a_verdict(self):
        with self.assertRaises(subprocess.CalledProcessError), redirect_stderr(io.StringIO()):
            self.run_main("--commit", "no-such-revision")

    def test_an_untracked_catalog_is_not_read(self):
        self.write("src/a.cpp", b"return 1;\n")
        self.commit()
        self.write("m/x_mutations.json", catalog(mutant("a", find="absent")).encode())
        self.assertEqual(self.run_main()[0], 0)


if __name__ == "__main__":
    unittest.main()
