"""Exercise the L1 warning gate on log lines of the three compilers."""

import io
import json
from contextlib import redirect_stdout
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build/ci/common"))
import warning_gate  # noqa: E402

LINUX_ROOT = "/home/runner/work/GYO-Engine/GYO-Engine"
WINDOWS_ROOT = "D:\\a\\GYO-Engine\\GYO-Engine"

GCC = (f"{LINUX_ROOT}/engine/a/src/A.cpp:12:5: warning: unused variable 'x' [-Wunused-variable]")
GCC_OTHER_TU = (f"{LINUX_ROOT}/engine/a/src/A.cpp:12:5: warning: unused variable 'x' [-Wunused-variable]")
GCC_STD = ("/usr/include/c++/14/bits/stl_vector.h:105:24: warning: '...' may be used uninitialized "
           "[-Wmaybe-uninitialized]")
GCC_DOTS = f"{LINUX_ROOT}/tests/game/client/../world/Support.hpp:210:3: warning: missing initializer [-Wmissing-field-initializers]"
GCC_DEPS = (f"{LINUX_ROOT}/build/target/_build/ci-linux/_deps/doctest-src/doctest/doctest.h:9:1: "
            "warning: something [-Wshadow]")
CLANG = ("2026-11-29T06:40:01.1234567Z /Users/runner/work/GYO-Engine/GYO-Engine/engine/b/B.cpp:7:9: "
         "\x1b[0;1;35mwarning: \x1b[0mcase not handled [-Wswitch]\x1b[0m")
MSVC = (f"{WINDOWS_ROOT}\\engine\\c\\src\\C.cpp(40,9): warning C4189: 'y': local variable is initialized "
        "but not referenced")
MSVC_STD = ("C:\\Program Files\\Microsoft Visual Studio\\2022\\Enterprise\\VC\\Tools\\MSVC\\14.52\\include\\utility"
            "(250): warning C4244: 'initializing': conversion from 'int' to 'float'")
NOT_WARNINGS = [
    f"{LINUX_ROOT}/engine/a/src/A.cpp: In member function 'void A::f()':",
    f"{LINUX_ROOT}/engine/a/src/A.cpp:30:7: note: 'x' was declared here",
    "    inlined from 'void f()' at /home/runner/work/GYO-Engine/GYO-Engine/engine/a/src/A.cpp:31:9,",
    "CMake Warning (dev) at CMakeLists.txt:3 (project):",
    "ld: warning: ignoring duplicate libraries: 'libgyo_kernel.a'",
    "[doctest] test case printed: warning: expected in this test",
]


def parse(*lines, root=LINUX_ROOT):
    return warning_gate.parse(list(lines), root)


class ParseTests(unittest.TestCase):
    def test_each_compiler_reads_file_line_and_kind(self):
        self.assertEqual([(w.file, w.line, w.kind) for w in parse(GCC)],
                         [("engine/a/src/A.cpp", 12, "-Wunused-variable")])
        self.assertEqual([(w.file, w.line, w.kind) for w in parse(CLANG, root="/Users/runner/work/GYO-Engine/GYO-Engine")],
                         [("engine/b/B.cpp", 7, "-Wswitch")])
        self.assertEqual([(w.file, w.line, w.kind) for w in parse(MSVC, root=WINDOWS_ROOT)],
                         [("engine/c/src/C.cpp", 40, "C4189")])

    def test_system_and_fetched_headers_drop_the_install_path(self):
        self.assertEqual(parse(GCC_STD)[0].file, "<std>/c++/14/bits/stl_vector.h")
        self.assertEqual(parse(MSVC_STD, root=WINDOWS_ROOT)[0].file, "<std>/utility")
        self.assertEqual(parse(GCC_DEPS)[0].file, "_deps/doctest-src/doctest/doctest.h")

    def test_a_path_through_dot_dot_is_the_same_file(self):
        same = parse(GCC_DOTS, GCC_DOTS.replace("client/../", ""))
        self.assertEqual([(w.file, w.line) for w in same], [("tests/game/world/Support.hpp", 210)])

    def test_one_file_line_kind_counts_once_across_translation_units(self):
        self.assertEqual(len(parse(GCC, GCC_OTHER_TU)), 1)

    def test_context_notes_and_messages_without_a_file_line_are_not_warnings(self):
        self.assertEqual(parse(*NOT_WARNINGS), [])

    def test_a_relative_include_path_is_not_taken_for_a_system_header(self):
        relative = "../../engine/a/include/engine/a/A.hpp:3:1: warning: w [-Wshadow]"
        self.assertEqual(parse(relative)[0].file, "../../engine/a/include/engine/a/A.hpp")


class CompareTests(unittest.TestCase):
    def test_counts_are_distinct_lines_per_file_and_kind(self):
        warnings = parse(GCC, GCC.replace(":12:", ":13:"), GCC_STD)
        self.assertEqual(warning_gate.counts(warnings), {("engine/a/src/A.cpp", "-Wunused-variable"): 2,
                                                         ("<std>/c++/14/bits/stl_vector.h", "-Wmaybe-uninitialized"): 1})

    def test_within_the_baseline_passes_even_when_the_line_moved(self):
        allowed = {("engine/a/src/A.cpp", "-Wunused-variable"): 1}
        result = warning_gate.compare(parse(GCC.replace(":12:", ":80:")), allowed)
        self.assertEqual((len(result.new), len(result.known), result.lower), (0, 1, []))

    def test_a_kind_or_file_not_in_the_baseline_is_new(self):
        allowed = {("engine/a/src/A.cpp", "-Wunused-variable"): 1}
        result = warning_gate.compare(parse(GCC, GCC_STD), allowed)
        self.assertEqual([w.file for w in result.new], ["<std>/c++/14/bits/stl_vector.h"])
        self.assertEqual([w.file for w in result.known], ["engine/a/src/A.cpp"])

    def test_more_lines_than_allowed_makes_every_line_of_that_file_and_kind_new(self):
        allowed = {("engine/a/src/A.cpp", "-Wunused-variable"): 1}
        result = warning_gate.compare(parse(GCC, GCC.replace(":12:", ":13:")), allowed)
        self.assertEqual(sorted(w.line for w in result.new), [12, 13])

    def test_fewer_than_allowed_passes_and_says_the_baseline_can_be_lowered(self):
        allowed = {("engine/a/src/A.cpp", "-Wunused-variable"): 2, ("gone.cpp", "C4456"): 1}
        result = warning_gate.compare(parse(GCC), allowed)
        self.assertEqual(result.new, [])
        self.assertEqual(result.lower, [("engine/a/src/A.cpp", "-Wunused-variable", 1, 2), ("gone.cpp", "C4456", 0, 1)])


class AnnotationTests(unittest.TestCase):
    def test_new_are_errors_known_are_warnings_lower_is_a_notice(self):
        allowed = {("engine/a/src/A.cpp", "-Wunused-variable"): 1, ("gone.cpp", "C4456"): 1}
        lines = warning_gate.annotations(warning_gate.compare(parse(GCC, GCC_STD), allowed), "linux-x64")
        self.assertEqual([line.split(" ", 1)[0] for line in lines], ["::error", "::warning", "::notice"])
        self.assertTrue(lines[1].startswith("::warning file=engine/a/src/A.cpp,line=12,"), lines[1])
        # A system header cannot be linked; it is named in the message instead.
        self.assertNotIn("file=", lines[0])
        self.assertIn("<std>/c++/14/bits/stl_vector.h:105", lines[0])

    def test_each_level_stops_at_the_per_step_limit(self):
        many = [GCC.replace(":12:", f":{line}:") for line in range(1, 30)]
        lines = warning_gate.annotations(warning_gate.compare(parse(*many), {}), "linux-x64")
        self.assertEqual(len(lines), warning_gate.ANNOTATIONS_PER_LEVEL)

    def test_properties_and_data_are_escaped(self):
        warning = warning_gate.Diagnostic("a,b:c.cpp", 1, "-Wx", "100% bad\nnext")
        line = warning_gate.annotation("error", warning, "t")
        self.assertIn("file=a%2Cb%3Ac.cpp", line)
        self.assertTrue(line.endswith("::[-Wx] 100%25 bad%0Anext"), line)


class CommandTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.path = Path(self.directory.name)
        self.baseline = self.path / "baseline.json"
        self.baseline.write_text(json.dumps({"version": 1, "platforms": {"linux-x64": [
            {"file": "<std>/c++/14/bits/stl_vector.h", "kind": "-Wmaybe-uninitialized", "count": 1,
             "reason": "kept"}]}}), encoding="utf-8")
        self.build = self.path / "build.log"
        self.core = self.path / "core-build.log"

    def run_check(self, *logs):
        arguments = ["check", "--baseline", str(self.baseline), "--platform", "linux-x64", "--root", LINUX_ROOT,
                     "--summary", str(self.path / "summary.md")]
        for log in logs:
            arguments += ["--log", str(log)]
        output = io.StringIO()
        with redirect_stdout(output):
            code = warning_gate.main(arguments)
        return code, output.getvalue()

    def test_check_passes_on_the_baseline_and_fails_on_a_new_warning_in_any_log(self):
        self.build.write_text(GCC_STD + "\n", encoding="utf-8")
        self.core.write_text("\n".join(NOT_WARNINGS) + "\n", encoding="utf-8")
        self.assertEqual(self.run_check(self.build, self.core)[0], 0)
        self.core.write_text(GCC + "\n", encoding="utf-8")
        code, output = self.run_check(self.build, self.core)
        self.assertEqual(code, 1)
        self.assertIn("::error file=engine/a/src/A.cpp,line=12,", output)
        self.assertIn("New: **1**, in the baseline: 1.", (self.path / "summary.md").read_text(encoding="utf-8"))

    def test_the_same_warning_in_both_logs_counts_once(self):
        self.build.write_text(GCC_STD + "\n", encoding="utf-8")
        self.core.write_text(GCC_STD + "\n", encoding="utf-8")
        self.assertEqual(self.run_check(self.build, self.core)[0], 0)

    def test_an_unknown_platform_stops(self):
        self.build.write_text("", encoding="utf-8")
        with self.assertRaises(SystemExit):
            warning_gate.main(["check", "--baseline", str(self.baseline), "--platform", "beos", "--log",
                               str(self.build), "--summary", ""])

    def test_update_writes_counts_and_keeps_the_reasons(self):
        self.build.write_text("\n".join([GCC_STD, GCC_STD.replace(":105:", ":106:"), GCC]) + "\n", encoding="utf-8")
        warning_gate.main(["update", "--baseline", str(self.baseline), "--platform", "linux-x64", "--root",
                           LINUX_ROOT, "--log", str(self.build)])
        written = json.loads(self.baseline.read_text(encoding="utf-8"))["platforms"]["linux-x64"]
        self.assertEqual(written, [
            {"file": "<std>/c++/14/bits/stl_vector.h", "kind": "-Wmaybe-uninitialized", "count": 2, "reason": "kept"},
            {"file": "engine/a/src/A.cpp", "kind": "-Wunused-variable", "count": 1, "reason": ""}])


class RepositoryBaselineTests(unittest.TestCase):
    def test_the_baseline_names_every_l1_platform_and_gives_each_entry_a_reason(self):
        baseline = warning_gate.load_baseline(ROOT / "build/ci/common/warning_baseline.json")
        self.assertEqual(sorted(baseline["platforms"]), ["linux-x64", "macos-arm64", "windows-x64"])
        for platform, entries in baseline["platforms"].items():
            for entry in entries:
                with self.subTest(platform=platform, file=entry["file"]):
                    self.assertGreater(entry["count"], 0)
                    self.assertTrue(entry["reason"])


if __name__ == "__main__":
    unittest.main()
