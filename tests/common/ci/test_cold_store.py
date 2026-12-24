"""Pin the cold store: which documents leave the working tree, what the index records, and how they are read back."""

import contextlib
import io
from pathlib import Path
import shutil
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[3]
for folder in ("build", "tools"):
    sys.path.insert(0, str(ROOT / folder))
from workspace import TemporaryDirectory
import cold_lookup
import cold_store

BATCH = "v8-test-cold"
UNIQUE = "zq-cold-unique-7f3a"
DECLARATION = "docs/v2/cold-test-declaration.md"
LOG = "docs/dev_logs/2026_01_01_cold_test.md"
SPEC = "docs/v2/net.md"
OTHER = "docs/v2/other-declaration.md"


def git(path, *args):
    return subprocess.run(["git", *args], cwd=path, check=True, capture_output=True, text=True).stdout.strip()


class Repository:
    """A repository whose HEAD is on origin/master, holding one test batch, a spec it changed and another batch."""

    def __init__(self):
        self.temporary = TemporaryDirectory()
        self.root = Path(self.temporary.name)
        git(self.root, "init", "-q", "-b", "master")
        git(self.root, "config", "user.email", "t@example.invalid")
        git(self.root, "config", "user.name", "t")
        # The bytes written are the bytes committed on every platform (Windows runners convert line ends).
        git(self.root, "config", "core.autocrlf", "false")
        self.write(DECLARATION, f"<!-- batch: {BATCH} -->\n# declaration\n{UNIQUE}\n")
        self.write(LOG, f"<!-- batch: {BATCH} -->\n" + "".join(f"line {n}\n" for n in range(1, 451)))
        self.write(SPEC, f"<!-- spec -->\n# net\nchanged by {BATCH}\n")
        self.write(OTHER, "<!-- batch: v8-other -->\n# other\n")
        self.write("docs/v2/readme.md", f"# readme\nsee `{DECLARATION}` and `docs/v2/gone.md`\n")
        self.commit("base")

    def write(self, path, text):
        target = self.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8", newline="\n")

    def commit(self, message, publish=True):
        git(self.root, "add", "-A")
        git(self.root, "commit", "-q", "--allow-empty", "-m", message)
        head = git(self.root, "rev-parse", "HEAD")
        if publish:
            git(self.root, "update-ref", "refs/remotes/origin/master", head)
        return head

    def move(self, *batches):
        output = io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            code = cold_store.main(["--root", str(self.root), "move", *(batches or (BATCH,))])
        return code, output.getvalue()

    def lookup(self, *args):
        output = io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            code = cold_lookup.main(["--root", str(self.root), *args])
        return code, output.getvalue()

    def status(self):
        return git(self.root, "status", "--porcelain")

    def close(self):
        self.temporary.cleanup()


class StoreTest(unittest.TestCase):
    def setUp(self):
        self.repo = Repository()
        self.addCleanup(self.repo.close)


class MoveTests(StoreTest):
    def test_marked_documents_leave_the_tree_and_are_indexed_at_the_commit_before_removal(self):
        before = git(self.repo.root, "rev-parse", "HEAD")
        original = (self.repo.root / DECLARATION).read_bytes()
        code, _ = self.repo.move()
        self.assertEqual(0, code)
        self.assertFalse((self.repo.root / DECLARATION).exists())
        self.assertFalse((self.repo.root / LOG).exists())
        rows = cold_store.read_index(self.repo.root)
        self.assertEqual({(BATCH, DECLARATION, before), (BATCH, LOG, before)},
                         {(row.batch, row.path, row.commit) for row in rows})
        shown = subprocess.run(["git", "show", f"{before}:{DECLARATION}"], cwd=self.repo.root, check=True,
                               capture_output=True).stdout
        self.assertEqual(original, shown)

    def test_the_index_has_its_header_and_tab_separated_rows(self):
        self.repo.move()
        lines = (self.repo.root / cold_store.INDEX).read_text("utf-8").splitlines()
        self.assertEqual("batch\tpath\tcommit", lines[0])
        self.assertEqual(3, len(lines[1].split("\t")))

    def test_unmarked_specs_and_other_batches_stay(self):
        self.repo.move()
        self.assertTrue((self.repo.root / SPEC).exists())
        self.assertTrue((self.repo.root / OTHER).exists())
        self.assertNotIn(SPEC, {row.path for row in cold_store.read_index(self.repo.root)})

    def test_a_marker_below_the_first_line_does_not_count(self):
        self.repo.write("docs/v2/late.md", f"# late\n<!-- batch: {BATCH} -->\n")
        self.repo.commit("late")
        self.repo.move()
        self.assertTrue((self.repo.root / "docs/v2/late.md").exists())

    def test_a_marker_with_trailing_blanks_counts(self):
        self.repo.write("docs/v2/trailing.md", f"<!-- batch: {BATCH} --> \t\n# trailing\n")
        self.repo.commit("trailing")
        self.repo.move()
        self.assertFalse((self.repo.root / "docs/v2/trailing.md").exists())

    def test_a_path_with_glob_characters_moves_only_itself(self):
        self.repo.write("docs/v2/a[1].md", f"<!-- batch: {BATCH} -->\n")
        self.repo.write("docs/v2/a1.md", "# not marked\n")
        self.repo.commit("glob")
        code, output = self.repo.move()
        self.assertEqual(0, code, output)
        self.assertFalse((self.repo.root / "docs/v2/a[1].md").exists())
        self.assertTrue((self.repo.root / "docs/v2/a1.md").exists())
        self.assertNotIn("a1.md", git(self.repo.root, "status", "--porcelain"))

    def test_an_unrelated_file_name_holding_a_line_separator_does_not_stop_the_move(self):
        self.repo.write("docs/v2/odd\u2028name.md", "<!-- batch: v8-unrelated -->\n")
        self.repo.commit("odd")
        code, output = self.repo.move()
        self.assertEqual(0, code, output)

    def test_an_index_without_its_last_line_break_is_appended_to_cleanly(self):
        self.repo.move()
        index = self.repo.root / cold_store.INDEX
        index.write_bytes(index.read_bytes().rstrip(b"\n"))
        self.repo.commit("index without its last line break")
        code, output = self.repo.move("v8-other")
        self.assertEqual(0, code, output)
        self.assertEqual([BATCH, BATCH, "v8-other"], [row.batch for row in cold_store.read_index(self.repo.root)])

    def test_a_longer_batch_name_is_another_batch(self):
        self.repo.write("docs/v2/longer.md", f"<!-- batch: {BATCH}-2 -->\n")
        self.repo.commit("longer")
        self.repo.move()
        self.assertTrue((self.repo.root / "docs/v2/longer.md").exists())

    def test_the_move_is_staged_not_committed(self):
        before = git(self.repo.root, "rev-parse", "HEAD")
        self.repo.move()
        self.assertEqual(before, git(self.repo.root, "rev-parse", "HEAD"))
        staged = git(self.repo.root, "diff", "--cached", "--name-status")
        self.assertIn(f"D\t{DECLARATION}", staged)
        self.assertIn(f"A\t{cold_store.INDEX}", staged)
        self.assertEqual("", git(self.repo.root, "diff", "--name-only"))

    def test_a_second_batch_appends_to_the_index(self):
        self.repo.move()
        self.repo.commit("first move")
        code, _ = self.repo.move("v8-other")
        self.assertEqual(0, code)
        self.assertEqual([BATCH, BATCH, "v8-other"], [row.batch for row in cold_store.read_index(self.repo.root)])

    def assert_refused(self, *batches):
        before = self.repo.status()
        code, output = self.repo.move(*batches)
        self.assertEqual(1, code, output)
        self.assertEqual(before, self.repo.status())
        self.assertTrue((self.repo.root / SPEC).exists())
        return output

    def test_several_batches_move_together_at_one_commit(self):
        before = git(self.repo.root, "rev-parse", "HEAD")
        code, output = self.repo.move(BATCH, "v8-other")
        self.assertEqual(0, code, output)
        rows = cold_store.read_index(self.repo.root)
        self.assertEqual([BATCH, BATCH, "v8-other"], [row.batch for row in rows])
        self.assertEqual({before}, {row.commit for row in rows})
        self.assertFalse((self.repo.root / OTHER).exists())

    def test_one_batch_without_documents_stops_them_all(self):
        self.assertIn("v8-no-such-batch", self.assert_refused(BATCH, "v8-no-such-batch"))
        self.assertTrue((self.repo.root / DECLARATION).exists())

    def test_no_marked_document_is_an_error(self):
        self.assertIn("no tracked Markdown file", self.assert_refused("v8-no-such-batch"))

    def test_an_uncommitted_change_to_a_marked_document_is_refused(self):
        self.repo.write(DECLARATION, f"<!-- batch: {BATCH} -->\nedited\n")
        self.assert_refused()
        self.assertTrue((self.repo.root / DECLARATION).exists())

    def test_a_staged_change_to_a_marked_document_is_refused(self):
        self.repo.write(LOG, f"<!-- batch: {BATCH} -->\nstaged\n")
        git(self.repo.root, "add", LOG)
        self.assert_refused()

    def test_an_uncommitted_change_to_the_index_is_refused(self):
        self.repo.move()
        self.repo.commit("first move")
        with open(self.repo.root / cold_store.INDEX, "a", encoding="utf-8") as index:
            index.write("v8-hand\tdocs/x.md\t0000000000000000000000000000000000000000\n")
        self.assert_refused("v8-other")
        self.assertTrue((self.repo.root / OTHER).exists())

    def test_a_head_not_on_origin_master_is_refused(self):
        self.repo.write("docs/v2/unmerged.md", "# on a branch that is not merged\n")
        self.repo.commit("unmerged", publish=False)
        self.assertIn("origin/master", self.assert_refused())
        self.assertTrue((self.repo.root / DECLARATION).exists())

    def test_no_origin_master_to_compare_with_is_refused(self):
        git(self.repo.root, "update-ref", "-d", "refs/remotes/origin/master")
        self.assertIn("cannot tell", self.assert_refused())

    def test_a_head_behind_origin_master_moves(self):
        self.repo.commit("ahead on master")
        git(self.repo.root, "reset", "-q", "--hard", "HEAD~1")
        code, output = self.repo.move()
        self.assertEqual(0, code, output)

    def test_a_marker_removed_but_not_committed_still_holds_the_file_and_stops_the_move(self):
        self.repo.write(DECLARATION, "# marker taken out, not committed\n")
        self.assert_refused()
        self.assertTrue((self.repo.root / LOG).exists())

    def test_a_name_the_index_cannot_hold_is_refused(self):
        self.repo.write("docs/v2/tab.md", "<!-- batch: v8\tbad -->\n")
        self.repo.commit("tab")
        self.assertIn("cannot hold", self.assert_refused("v8\tbad"))
        self.assertTrue((self.repo.root / "docs/v2/tab.md").exists())


class LookupTests(StoreTest):
    def setUp(self):
        super().setUp()
        self.before = git(self.repo.root, "rev-parse", "HEAD")
        code, output = self.repo.move()
        self.assertEqual(0, code, output)
        self.repo.commit("move")

    def test_ordinary_searches_no_longer_reach_the_content(self):
        found = subprocess.run(["git", "grep", "-l", UNIQUE], cwd=self.repo.root, capture_output=True, text=True)
        self.assertEqual("", found.stdout)
        self.assertEqual([], list(self.repo.root.rglob(Path(DECLARATION).name)))

    @unittest.skipUnless(shutil.which("rg"), "ripgrep, which Claude Code's Grep runs, is not installed here")
    def test_ripgrep_no_longer_reaches_the_content(self):
        ripgrep = subprocess.run(["rg", "-l", UNIQUE, "."], cwd=self.repo.root, capture_output=True, text=True)
        self.assertEqual("", ripgrep.stdout)

    def test_a_file_name_search_meets_only_the_index_row(self):
        found = git(self.repo.root, "grep", "-l", Path(DECLARATION).name)
        self.assertEqual({cold_store.INDEX, "docs/v2/readme.md"}, set(found.splitlines()))

    def test_the_original_path_reads_the_document(self):
        code, output = self.repo.lookup(DECLARATION)
        self.assertEqual(0, code, output)
        self.assertIn(UNIQUE, output)
        self.assertIn(f"# {BATCH} {DECLARATION} @ {self.before[:12]}", output)

    def test_the_pages_put_together_are_the_original_document(self):
        original = (git(self.repo.root, "show", f"{self.before}:{LOG}") + "\n").splitlines()
        heading = f"# {BATCH} {LOG} @ {self.before[:12]}"
        read, page = [], 1
        while True:
            code, output = self.repo.lookup(LOG, "--page", str(page), "--lines", "7")
            if code:
                break
            lines = output.splitlines()
            self.assertRegex(lines[-1], rf"^page {page}/\d+$")
            read.extend(line for line in lines[:-1] if line != heading)
            page += 1
        self.assertGreater(page, 2)
        self.assertEqual(original, read)

    def test_the_batch_reads_every_document(self):
        code, output = self.repo.lookup(BATCH, "--lines", "1000")
        self.assertEqual(0, code, output)
        self.assertIn(UNIQUE, output)
        self.assertIn("line 450", output)

    def test_the_last_page_holds_the_end_of_a_long_document(self):
        code, output = self.repo.lookup(LOG, "--page", "3")
        self.assertEqual(0, code, output)
        lines = output.splitlines()
        self.assertEqual("line 450", lines[-2])
        self.assertEqual("page 3/3", lines[-1])
        self.assertNotIn("line 398\n", output)

    def test_pages_hold_the_given_number_of_lines(self):
        code, output = self.repo.lookup(LOG, "--page", "1", "--lines", "10")
        self.assertEqual(0, code, output)
        lines = output.splitlines()
        self.assertEqual(11, len(lines))
        self.assertEqual("page 1/46", lines[-1])

    def test_a_page_past_the_end_is_an_error(self):
        code, _ = self.repo.lookup(LOG, "--page", "4")
        self.assertEqual(1, code)

    def test_a_path_not_in_the_cold_store_is_an_error(self):
        code, output = self.repo.lookup("docs/v2/gone.md")
        self.assertEqual(1, code)
        code, output = self.repo.lookup(SPEC)
        self.assertEqual(1, code)
        self.assertIn("working tree", output)

    def test_the_latest_row_of_a_path_is_read_and_earlier_ones_are_named(self):
        self.repo.write(DECLARATION, f"<!-- batch: {BATCH} -->\nsecond life\n")
        second = self.repo.commit("again")
        self.assertEqual(0, self.repo.move()[0])
        self.repo.commit("moved again")
        code, output = self.repo.lookup(DECLARATION)
        self.assertEqual(0, code, output)
        self.assertIn("second life", output)
        self.assertNotIn(UNIQUE, output)
        self.assertIn(second[:12], output)
        self.assertIn(self.before[:12], output)
        code, output = self.repo.lookup(BATCH, "--lines", "1000")
        self.assertEqual(0, code, output)
        self.assertIn(f"# {BATCH} {DECLARATION} @ {second[:12]} (earlier: {self.before[:12]})", output)

    def test_a_path_holding_a_line_separator_other_than_newline_reads_back(self):
        index = self.repo.root / cold_store.INDEX
        with index.open("a", encoding="utf-8", newline="\n") as stream:
            stream.write(f"v8-odd\tdocs/v2/odd\u2028name.md\t{self.before}\n")
        rows = cold_store.read_index(self.repo.root)
        self.assertEqual(("v8-odd", "docs/v2/odd\u2028name.md"), (rows[-1].batch, rows[-1].path))


class KnownTests(StoreTest):
    def test_a_path_in_the_tree_or_in_the_index_is_known_and_neither_is_reported(self):
        self.repo.move()
        self.repo.commit("move")
        self.assertTrue(cold_lookup.known(self.repo.root, DECLARATION))
        self.assertTrue(cold_lookup.known(self.repo.root, "./" + SPEC))
        self.assertTrue(cold_lookup.known(self.repo.root, "docs/v2"))
        self.assertTrue(cold_lookup.known(self.repo.root, "docs"))
        self.assertFalse(cold_lookup.known(self.repo.root, "docs/v2/gone.md"))
        code, output = self.repo.lookup("--check", DECLARATION, SPEC, "docs/v2/gone.md")
        self.assertEqual(1, code)
        self.assertEqual(["docs/v2/gone.md"], output.splitlines())

    def test_untracked_files_and_paths_out_of_the_repository_are_not_known(self):
        self.repo.write("docs/v2/local-only.md", "untracked\n")
        self.assertFalse(cold_lookup.known(self.repo.root, "docs/v2/local-only.md"))
        self.assertFalse(cold_lookup.known(self.repo.root, "../" + Path(self.repo.root).name + "/" + SPEC))
        self.assertFalse(cold_lookup.known(self.repo.root, str(self.repo.root / SPEC)))

    def test_every_reference_known_passes(self):
        self.repo.move()
        self.repo.commit("move")
        code, output = self.repo.lookup("--check", DECLARATION, SPEC)
        self.assertEqual(0, code, output)
        self.assertEqual("", output)

    def test_no_index_means_an_empty_cold_store(self):
        self.assertEqual([], cold_store.read_index(self.repo.root))
        self.assertFalse(cold_lookup.known(self.repo.root, "docs/v2/gone.md"))
        self.assertEqual(1, self.repo.lookup(DECLARATION)[0])


if __name__ == "__main__":
    unittest.main()
