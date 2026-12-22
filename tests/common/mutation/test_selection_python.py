"""selection.py on Python: the operator table, the code lines, the import graph, which unittest discover test a
generated mutant runs, and what a Python command loads (v8-arch-gyo2-harness-mutation-python 4.1, 4.2). Apart from
test_selection.py, so each module has a CTest time limit of its own (4.6)."""
import json
import os
import sys
import tempfile
import unittest

import selection
from test_selection import SETTINGS, Repo, catalog

HELPERS = {**SETTINGS, "test_helpers": ["tests/py/helper.py"]}


def mutated(text, order=selection.PythonOperators.NAMES):
    """{line number: (operator, replacement line, demoted)} of a Python text."""
    return selection.PythonOperators(order).mutants(text)


class Operators(unittest.TestCase):
    def test_each_comparison_becomes_its_counterpart(self):
        for line, expected in (("ok = a < b", "ok = a <= b"), ("ok = a >= b", "ok = a > b"),
                               ("ok = a == b", "ok = a != b"), ("ok = a is not None", "ok = a is None"),
                               ("ok = k not in d", "ok = k in d"), ("ok = k in d", "ok = k not in d")):
            with self.subTest(line=line):
                self.assertEqual(mutated(line + "\n"), {1: ("relational", expected, False)})

    def test_a_for_a_string_and_a_comment_are_no_comparison(self):
        text = "for x in items:\n    s = 'a < b'  # c < d\nm = 'a < b' if a < b else ''\n"
        self.assertEqual(mutated(text), {3: ("relational", "m = 'a < b' if a <= b else ''", False)})

    def test_and_or_and_not(self):
        self.assertEqual(mutated("ok = a and b\nif not ready:\n    pass\n"),
                         {1: ("logical", "ok = a or b", False), 2: ("logical", "if ready:", False)})

    def test_plus_and_minus_but_not_a_concatenation(self):
        text = "n = a + b\nn += c\ns = 'x' + name\nt = f'{a}' + b\nu = rest + (a,)\n"
        self.assertEqual(mutated(text), {1: ("arithmetic", "n = a - b", False), 2: ("arithmetic", "n -= c", False)})

    def test_a_constant_a_plain_assignment_writes_comes_only_when_nothing_else_does(self):
        text = "flag = True\nflag = False; n = a - b\nif count == 0:\n    pass\n"
        self.assertEqual(mutated(text), {1: ("constant", "flag = False", True),
                                         2: ("arithmetic", "flag = False; n = a + b", False),
                                         3: ("relational", "if count != 0:", False)})
        self.assertEqual(mutated(text, ("constant", "relational"))[3], ("constant", "if count == 1:", False))

    def test_a_parameter_default_is_demoted_and_a_keyword_argument_is_not(self):
        text = "run(x, flush=True)\ndef f(a=0, *, b=False):\n    pass\nrun(x, flush=True, n=a < b)\n"
        self.assertEqual(mutated(text), {1: ("constant", "run(x, flush=False)", False),
                                         2: ("constant", "def f(a=1, *, b=False):", True),
                                         4: ("relational", "run(x, flush=True, n=a <= b)", False)})

    def test_not_before_parentheses_keeps_them(self):
        self.assertEqual(mutated("if not (a or b):\n    pass\n"), {1: ("logical", "if (a or b):", False)})

    def test_a_return_gives_none_unless_it_already_does(self):
        text = "def f(a):\n    if a:\n        return\n    if a:\n        return None\n    return a\n"
        self.assertEqual(mutated(text), {6: ("return", "    return None", False)})

    def test_an_assert_an_import_a_decorator_and_the_main_guard_get_none(self):
        text = ("import a\nassert a < 1\n@wrap(a < 1)\ndef f():\n    pass\nif __name__ == \"__main__\":\n"
                "    run(a < 1)\n")
        self.assertEqual(mutated(text), {7: ("relational", "    run(a <= 1)", False)})

    def test_columns_count_characters_after_text_that_is_not_ascii(self):
        self.assertEqual(mutated("label = 'é'; ok = a < b\n"), {1: ("relational", "label = 'é'; ok = a <= b", False)})

    def test_a_source_that_does_not_parse_has_no_code_and_no_mutant(self):
        self.assertEqual(mutated("def (:\n"), {})
        self.assertEqual(selection.python_code_lines("def (:\n"), set())

    def test_code_lines_leave_out_docstrings_comments_and_blank_lines(self):
        text = '"""Module."""\n\n# note\ndef f():\n    """Doc\n    more."""\n    return 1\n'
        self.assertEqual(selection.python_code_lines(text), {4, 7})


class FakeRepository:
    def __init__(self, files):
        self.contents = files

    def files(self, commit):
        return set(self.contents)

    def text(self, commit, path):
        return self.contents.get(path)


class Imports(unittest.TestCase):
    def test_a_module_resolves_in_its_directory_first_then_by_the_end_of_its_path(self):
        graph = selection.python_imports(FakeRepository({
            "tools/a/main.py": "import util\nimport shared\n", "tools/a/util.py": "", "tools/b/util.py": "",
            "lib/shared.py": ""}), "c")
        self.assertEqual(graph["tools/a/main.py"], {"tools/a/util.py", "lib/shared.py"})

    def test_relative_imports_start_at_the_package(self):
        graph = selection.python_imports(FakeRepository({
            "pkg/sub/mod.py": "from . import near\nfrom ..top import name\n", "pkg/sub/near.py": "",
            "pkg/top.py": "", "pkg/sub/__init__.py": "", "pkg/__init__.py": ""}), "c")
        self.assertEqual(graph["pkg/sub/mod.py"], {"pkg/sub/near.py", "pkg/top.py"})

    def test_commands(self):
        same = lambda part: part  # noqa: E731
        start = ["{python}", "-B", "-m", "unittest", "discover"]
        self.assertEqual(selection.python_command(start + ["-s", "tests/py", "-p", "test_a.py"], same),
                         ("discover", "tests/py", "test_a.py"))
        self.assertEqual(selection.python_command(start + ["tests/py", "t*.py"], same), ("discover", "tests/py", "t*.py"))
        self.assertEqual(selection.python_command(start, same), ("discover", ".", "test*.py"))
        self.assertEqual(selection.python_command(["/usr/bin/python3", "tools/x.py"], same), ("script", "tools/x.py"))
        self.assertEqual(selection.python_command(start + ["-k", "fast", "tests/py"], same), ("discover", "tests/py", "test*.py"))
        # Options as unittest's own parser reads them: a joined value, and --durations taking one.
        self.assertEqual(selection.python_command(start + ["--pattern=t_*.py", "-stests/py"], same),
                         ("discover", "tests/py", "t_*.py"))
        self.assertEqual(selection.python_command(start + ["--durations", "5", "tests/py"], same),
                         ("discover", "tests/py", "test*.py"))
        for command in (["{python}", "-c", "pass"], ["go", "test"], ["{python}", "-m", "pytest"]):
            self.assertIsNone(selection.python_command(command, same))


CALC = "def clamp(value, high):\n    if value > high:\n        return high\n    return value\n"
FILES = {
    "tools/calc.py": CALC,
    "tools/guard.py": "def ok(n):\n    return n > 0\n",
    "tools/lonely.py": "def f(n):\n    return n > 0\n",
    "tests/py/test_calc.py": "import unittest\nimport calc\n",
    "tests/py/test_other.py": "import unittest\nimport calc\n",
    "tests/py/test_wide.py": "import unittest\nimport helper\n",
    "tests/py/test_guard.py": "import unittest\nimport guard\n",
    "tests/py/test_orphan.py": "import unittest\nimport lonely\n\nLIMIT = 1\n",
    "tests/py/helper.py": "import calc\n\ndef twice(n):\n    return n + n\n",
    "tests/py/data/golden.txt": "1\n",
    "tests/py/test_cli.py": "import unittest\nimport cli\n",
    "tests/py/cli.py": "def ok(n):\n    return n > 0\n",
    "tests/py/scan.py": "import scan_support\n\ndef scan(n):\n    return n > 0\n",
    "tests/py/scan_support.py": "def words(n):\n    return n > 0\n",
}


class Chosen(unittest.TestCase):
    """End to end on a repository: the build's unittest discover tests, as CTest gives their commands."""

    def setUp(self):
        self.repo = Repo()

    def discover(self, pattern, *flags):
        return [sys.executable, "-B", "-m", "unittest", "discover", "-s", f"{self.repo.root}/tests/py", "-p", pattern,
                *flags]

    def model(self):
        return selection.BuildModel([], [("py.a_other", self.discover("test_other.py")),
                                         ("py.all", self.discover("test_[cwg]*.py", "-v")),
                                         ("py.guard", self.discover("test_guard.py")),
                                         ("py.cli", self.discover("test_cli.py"))])

    def change(self, head_files, base_files=None, model=None, **options):
        base = self.repo.commit({**FILES, **(base_files or {})})
        head = self.repo.commit(head_files)
        return selection.select(self.repo.repository, base, head, model or self.model(), settings_=HELPERS,
                                snapshot={}, **options)

    @staticmethod
    def command_of(result, path):
        chosen = set(result.run.get("auto", ()))
        return [m["command"] for m in result.auto["mutants"] if m["id"] in chosen and m["file"] == path]

    def test_a_generated_mutant_runs_the_test_of_its_own_name_as_the_runner_runs_it(self):
        result = self.change({"tools/calc.py": CALC.replace("value > high", "value >= high")})
        self.assertEqual(self.command_of(result, "tools/calc.py"),
                         [["{python}", "-B", "-m", "unittest", "discover", "-s", "tests/py", "-p", "test_[cwg]*.py",
                           "-v"]])

    def test_a_product_script_only_its_test_imports_is_mutated_and_a_test_helper_is_not(self):
        result = self.change({"tools/guard.py": "def ok(n):\n    return n >= 0\n",
                              "tests/py/helper.py": "import calc\n\ndef twice(n):\n    return n - n\n"})
        self.assertEqual(self.command_of(result, "tools/guard.py"),
                         [["{python}", "-B", "-m", "unittest", "discover", "-s", "tests/py", "-p", "test_guard.py"]])
        self.assertEqual(self.command_of(result, "tests/py/helper.py"), [])

    def test_a_file_only_tests_import_is_a_product_unless_the_settings_name_it_a_test_helper(self):
        result = self.change({"tests/py/cli.py": "def ok(n):\n    return n >= 0\n",
                              "tests/py/helper.py": "import calc\n\ndef twice(n):\n    return n - n\n"})
        self.assertEqual(self.command_of(result, "tests/py/cli.py"),
                         [["{python}", "-B", "-m", "unittest", "discover", "-s", "tests/py", "-p", "test_cli.py"]])
        self.assertEqual(self.command_of(result, "tests/py/helper.py"), [])

    @staticmethod
    def patterns(mutant):
        """The modules' patterns of a mutant's command and of those after it."""
        return [c[c.index("-p") + 1] for c in (mutant["command"], *mutant.get("then", []))]

    def test_modules_that_reach_a_file_through_test_files_follow_the_best(self):
        # test_other.py imports calc, test_far.py imports test_other.py; test_product.py reaches it through a product.
        model = selection.BuildModel([], [
            ("py.a_far", self.discover("test_far.py")), ("py.product", self.discover("test_product.py")),
            ("py.b_other", self.discover("test_other.py")), ("py.calc", self.discover("test_calc.py")),
            ("py.calc_again", self.discover("test_calc.py")), ("py.guard", self.discover("test_guard.py"))])
        result = self.change({"tools/calc.py": CALC.replace("value > high", "value >= high")},
                             {"tests/py/test_far.py": "import test_other\n", "tools/user.py": "import calc\n",
                              "tests/py/test_product.py": "import user\n"}, model=model)
        [generated] = result.auto["mutants"]
        self.assertEqual(self.patterns(generated), ["test_calc.py", "test_other.py", "test_far.py"])
        self.assertEqual(result.checked_by, {"tools/calc.py": ["py.calc", "py.b_other", "py.a_far"]})

    def test_a_file_one_module_reaches_has_no_more_commands(self):
        [generated] = self.change({"tools/guard.py": "def ok(n):\n    return n >= 0\n"}).auto["mutants"]
        self.assertEqual(self.patterns(generated)[0], "test_guard.py")
        self.assertNotIn("test_calc.py", self.patterns(generated))

    def test_the_imports_are_read_anew_at_each_head(self):
        base = self.repo.commit(FILES)
        first = self.repo.commit({"tools/guard.py": "def ok(n):\n    return n >= 0\n"})
        dropped = self.repo.commit({"tests/py/test_guard.py": "import unittest\n"})
        model = selection.BuildModel([], [("py.guard", self.discover("test_guard.py"))])
        found = [selection.select(self.repo.repository, base, head, model, settings_=HELPERS, snapshot={}).untested
                 for head in (first, dropped)]
        self.assertEqual(found, [{}, {"tools/guard.py": [2]}])

    def test_a_generated_command_keeps_the_options_of_its_ctest_command(self):
        root = str(self.repo.root)
        model = selection.BuildModel([], [("py.guard", [sys.executable, "-m", "unittest", "discover", "-k", "fast", "-s",
                                                        f"{root}/tests/py", "-p", "test_guard.py", "-t", root])])
        result = self.change({"tools/guard.py": "def ok(n):\n    return n >= 0\n"}, model=model)
        self.assertEqual(self.command_of(result, "tools/guard.py"),
                         [["{python}", "-B", "-m", "unittest", "discover", "-k", "fast", "-s", "tests/py", "-p",
                           "test_guard.py", "-t", "."]])
        model = selection.BuildModel([], [("py.guard", [sys.executable, "-B", "-m", "unittest", "discover",
                                                        f"--start-directory={root}/tests/py", "--pattern=test_guard.py"])])
        result = self.change({"tools/guard.py": "def ok(n):\n    return n >= 0\n"}, model=model)
        self.assertEqual(self.command_of(result, "tools/guard.py"),
                         [["{python}", "-B", "-m", "unittest", "discover", "--start-directory=tests/py",
                           "--pattern=test_guard.py"]])

    def test_a_test_module_no_ctest_test_loads_is_still_a_test_and_its_module_is_listed_untested(self):
        result = self.change({"tests/py/test_orphan.py": "import unittest\nimport lonely\n\nLIMIT = 0\n",
                              "tools/lonely.py": "def f(n):\n    return n >= 0\n"})
        self.assertEqual(sorted(result.untested), ["tools/lonely.py"])
        self.assertEqual(self.command_of(result, "tests/py/test_orphan.py"), [])

    def reasons(self, result, identifier):
        return [str(r) for r in result.reasons.get(("tests/py/mutations.json", identifier), [])]

    def command_mutants(self):
        command = ["{python}", "-B", "-m", "unittest", "discover", "-s", "tests/py", "-p", "test_wide.py"]
        return {"tests/py/mutations.json": catalog(
            {"id": "wide", "what": "w", "file": "tools/calc.py", "find": "    return value\n",
             "replace": "    return high\n", "expect": "x", "command": command})}

    def test_a_command_is_chosen_by_the_test_files_it_loads_and_the_helpers_they_import(self):
        for path, content, expected in (
                ("tests/py/test_wide.py", "import unittest\nimport helper\n# more\n", ["test: tests/py/test_wide.py changed"]),
                ("tests/py/helper.py", "import calc\n\ndef twice(n):\n    return 2 * n\n",
                 ["test: tests/py/helper.py changed"]),
                ("tests/py/data/golden.txt", "2\n", ["test: tests/py/data/golden.txt changed"]),
                ("tests/py/test_other.py", "import unittest\nimport calc\n# more\n", []),
                ("tests/py/README.md", "x\n", []),
                ("tests/py/CMakeLists.txt", "x\n", ["test: tests/py/CMakeLists.txt changed"]),
                ("tests/py/rules.cmake", "x\n", ["test: tests/py/rules.cmake changed"]),
                ("tests/py/other.py", "x = 1\n", []),
                ("tests/py/more_mutations.json", "{}", [])):
            with self.subTest(path=path):
                self.repo = Repo()
                result = self.change({path: content}, self.command_mutants())
                self.assertEqual(self.reasons(result, "wide"), expected)

    def test_a_script_command_is_chosen_by_its_script_and_what_it_imports_in_a_test_directory(self):
        command = ["{python}", "-B", "tests/py/scan.py", "--root", "."]
        mutants = {"tests/py/mutations.json": catalog(
            {"id": "scan", "what": "w", "file": "tools/calc.py", "find": "    return value\n",
             "replace": "    return high\n", "expect": "x", "command": command})}
        for path, content in (("tests/py/scan.py", "import scan_support\n\ndef scan(n):\n    return n >= 0\n"),
                              ("tests/py/scan_support.py", "def words(n):\n    return n >= 0\n")):
            with self.subTest(path=path):
                self.repo = Repo()
                result = self.change({path: content}, mutants)
                self.assertEqual(self.reasons(result, "scan"), [f"test: {path} changed"])

    def test_a_command_checks_with_what_its_tests_import_in_a_test_directory_but_not_with_the_mutated_file(self):
        def mutant(identifier, path, find, command):
            return {"id": identifier, "what": "w", "file": path, "find": find, "replace": "x\n", "expect": "x",
                    "command": command}
        discover = ["{python}", "-B", "-m", "unittest", "discover", "-s", "tests/py", "-p", "test_cli.py"]
        script = ["{python}", "-B", "tests/py/scan.py"]
        mutants = {"tests/py/mutations.json": catalog(
            mutant("cli-other", "tools/calc.py", "    return value\n", discover),
            mutant("cli-own", "tests/py/cli.py", "def ok(n):\n", discover),
            mutant("scan-own", "tests/py/scan.py", "def scan(n):\n", script))}
        result = self.change({"tests/py/cli.py": "def ok(n):\n    return n >= 0\n",
                              "tests/py/scan.py": "import scan_support\n\ndef scan(n):\n    return n >= 0\n"}, mutants)
        # cli.py is no listed test helper (it gets generated mutants), yet test_cli.py checks with it.
        self.assertEqual(self.reasons(result, "cli-other"), ["test: tests/py/cli.py changed"])
        # A change of the mutated file itself is the changed lines' source, not a change of its check.
        self.assertEqual(self.reasons(result, "cli-own"), [])
        self.assertEqual(self.reasons(result, "scan-own"), [])

    def ledger(self, directory, identifier, head):
        branch = os.path.join(directory, "main")
        os.makedirs(branch)
        with open(os.path.join(branch, "run.jsonl"), "w", encoding="utf-8") as file:
            file.write(json.dumps({"time": "2026-12-22T00:00:00.000000Z", "outcome": "killed", "catalog": "auto",
                                   "platform": "macos-arm64", "clean": True, "id": identifier, "head": head}) + "\n")

    def test_a_generated_result_is_reused_until_a_test_module_its_command_loads_changes(self):
        base = self.repo.commit(FILES)
        earlier = self.repo.commit({"tools/guard.py": "def ok(n):\n    return n >= 0\n"})
        (identifier,) = selection.select(self.repo.repository, base, earlier, self.model(), settings_=HELPERS,
                                         snapshot={}, reuse=False).run["auto"]
        unrelated = self.repo.commit({"tests/py/test_other.py": "import unittest\nimport calc\n# more\n"})
        weakened = self.repo.commit({"tests/py/test_guard.py": "import unittest\nimport guard\n# less\n"})
        found = {}
        for name, head in (("unrelated", unrelated), ("weakened", weakened)):
            with tempfile.TemporaryDirectory() as ledgers:
                self.ledger(ledgers, identifier, earlier)
                found[name] = selection.select(self.repo.repository, base, head, self.model(), settings_=HELPERS,
                                               snapshot={}, ledger_root=ledgers, branch="main", platform="darwin")
        self.assertEqual(set(found["unrelated"].reused), {("auto", identifier)})
        self.assertEqual(found["weakened"].reused, {})
        self.assertIn(identifier, found["weakened"].run["auto"])


    def test_a_generated_result_is_run_again_when_the_test_of_a_later_command_changes(self):
        model = selection.BuildModel([], [("py.calc", self.discover("test_calc.py")),
                                          ("py.other", self.discover("test_other.py"))])
        base = self.repo.commit(FILES)
        earlier = self.repo.commit({"tools/calc.py": CALC.replace("value > high", "value >= high")})
        (identifier,) = selection.select(self.repo.repository, base, earlier, model, settings_=HELPERS, snapshot={},
                                         reuse=False).run["auto"]
        weakened = self.repo.commit({"tests/py/test_other.py": "import unittest\nimport calc\n# less\n"})
        with tempfile.TemporaryDirectory() as ledgers:
            self.ledger(ledgers, identifier, earlier)
            result = selection.select(self.repo.repository, base, weakened, model, settings_=HELPERS, snapshot={},
                                      ledger_root=ledgers, branch="main", platform="darwin")
        self.assertEqual(result.reused, {})


if __name__ == "__main__":
    unittest.main()
