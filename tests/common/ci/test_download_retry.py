"""Exercise the download retry of CI configure commands on real child processes."""

import io
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
import sys
import tempfile
import textwrap
import unittest

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build/ci/common"))
import download_retry  # noqa: E402

# CMake 4.5's report for the libunibreak download that failed on a macOS L1 row (run 46632360158), shortened.
DOWNLOAD_FAILED = textwrap.dedent("""\
    CMake Error at build/target/_build/ci-macos/CMakeFiles/fc-stamp/libunibreak/download-libunibreak.cmake:163 (message):
      Each download failed!

        error: downloading 'https://github.com/adah1972/libunibreak/releases/download/libunibreak_8_0_1/libunibreak-8.0.1.tar.gz' failed
              status_code: 22
              status_string: "HTTP response code said error"
              log:
              --- LOG BEGIN ---
      HTTP/1.1 618 jwt:expired
      The requested URL returned error: 618
    -- Configuring incomplete, errors occurred!
    """)
CLONE_FAILED = "CMake Error at gitclone.cmake:55 (message):\n  Failed to clone repository:\n  'https://github.com/doctest/doctest.git'\n"
OTHER_FAILURE = "CMake Error at CMakeLists.txt:3 (message):\n  Could not find a package configuration file\n"


class DownloadRetryTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.counter = Path(self.directory.name) / "attempts"

    def child(self, outputs):
        """A command whose n-th run prints outputs[n] (text, exit code); it counts its runs in a file."""
        script = Path(self.directory.name) / "child.py"
        script.write_text(textwrap.dedent(f"""\
            import pathlib, sys
            counter = pathlib.Path({str(self.counter)!r})
            run = int(counter.read_text()) if counter.exists() else 0
            counter.write_text(str(run + 1))
            outputs = {outputs!r}
            text, code = outputs[min(run, len(outputs) - 1)]
            sys.stderr.write(text)
            sys.exit(code)
            """), encoding="utf-8")
        return [sys.executable, str(script)]

    def run_retry(self, command, attempts=3):
        delays = []
        stdout = io.StringIO()
        stdout.buffer = io.BytesIO()
        with redirect_stdout(stdout):
            code = download_retry.run(command, attempts, 15, sleep=delays.append)
        return code, stdout.getvalue(), stdout.buffer.getvalue().decode("utf-8"), delays

    def runs(self):
        return int(self.counter.read_text())

    def test_a_failed_download_runs_the_command_again_until_it_succeeds(self):
        code, notes, output, delays = self.run_retry(self.child([(DOWNLOAD_FAILED, 1), ("configured\n", 0)]))
        self.assertEqual((code, self.runs(), delays), (0, 2, [15]))
        # The child's own output passes through, stderr included.
        self.assertIn("Each download failed!", output)
        self.assertIn("configured", output)
        self.assertIn("::warning::Attempt 1/3 failed to download a dependency (", notes)
        for reason in ("error: downloading 'https://github.com/adah1972/libunibreak/releases/download/"
                       "libunibreak_8_0_1/libunibreak-8.0.1.tar.gz' failed", "status_code: 22",
                       'status_string: "HTTP response code said error"', "The requested URL returned error: 618"):
            self.assertIn(reason, notes)
        self.assertIn("attempt 2/3 succeeded", notes)

    def test_a_download_that_keeps_failing_stops_at_the_attempt_limit_with_its_exit_code(self):
        code, notes, _, delays = self.run_retry(self.child([(DOWNLOAD_FAILED, 3)]), attempts=3)
        self.assertEqual((code, self.runs(), delays), (3, 3, [15, 15]))
        self.assertEqual(notes.count("::warning::"), 2)
        self.assertIn("::error::A dependency download failed in all 3 attempts: ", notes)

    def test_a_failed_git_clone_is_a_download_failure(self):
        code, notes, _, _ = self.run_retry(self.child([(CLONE_FAILED, 1), ("", 0)]))
        self.assertEqual((code, self.runs()), (0, 2))
        self.assertIn("(Failed to clone repository: 'https://github.com/doctest/doctest.git')", notes)

    def test_any_other_failure_returns_at_once(self):
        code, notes, output, delays = self.run_retry(self.child([(OTHER_FAILURE, 1), ("", 0)]))
        self.assertEqual((code, self.runs(), delays, notes), (1, 1, [], ""))
        self.assertIn("Could not find a package configuration file", output)

    def test_a_success_runs_once(self):
        code, notes, _, delays = self.run_retry(self.child([("", 0)]))
        self.assertEqual((code, self.runs(), delays, notes), (0, 1, [], ""))

    def test_the_command_follows_the_options_and_is_required(self):
        stdout = io.StringIO()
        stdout.buffer = io.BytesIO()
        with redirect_stdout(stdout):
            code = download_retry.main(["--attempts", "2", "--delay", "0", "--", *self.child([("", 0)])])
        self.assertEqual((code, self.runs()), (0, 1))
        with self.assertRaises(SystemExit), redirect_stderr(io.StringIO()):
            download_retry.main(["--attempts", "2"])


if __name__ == "__main__":
    unittest.main()
