#!/usr/bin/env python3
"""Run a CMake command again when its output shows that a dependency download failed.

CMake's FetchContent and ExternalProject downloads retry only connection
errors (curl codes 6, 7, 8, 15, 28 and 35, Modules/ExternalProject/download.cmake.in).
An HTTP error, such as the 618 "jwt:expired" a GitHub release download can
answer for a moment, fails the configure at once with "Each download failed!".
Running the configure again resumes it: a finished download is kept, checked
against its URL_HASH and not fetched again, so only the failed one is retried.

The command's output passes through unchanged, stdout and stderr merged. A
failure whose output names no download failure returns its exit code at once;
a download failure is retried up to the attempt limit, each retry announced
as a GitHub warning that quotes CMake's reason.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time

# CMake's own messages when every URL of a download failed, and when a git
# clone failed after its own retries (Modules/ExternalProject/gitclone.cmake.in).
DOWNLOAD_FAILURES = ("Each download failed!", "Failed to clone repository")
# The lines of CMake's report that say what failed and why.
REASON = re.compile(r"error: downloading '[^']+' failed|status_code: \d+|status_string: .*"
                    r"|The requested URL returned error: \d+|Failed to clone repository:\s*'[^']+'")


def run_once(command: list[str]) -> tuple[int, str]:
    """Run command, copy its merged output to stdout as it comes and return (exit code, output)."""
    out = sys.stdout.buffer
    captured = bytearray()
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as process:
        for line in process.stdout:
            out.write(line)
            out.flush()
            captured += line
    return process.returncode, captured.decode("utf-8", errors="replace")


def download_failure(output: str) -> str | None:
    """CMake's reason when output reports a download failure, else None."""
    if not any(marker in output for marker in DOWNLOAD_FAILURES):
        return None
    reasons = []
    for match in REASON.finditer(output):
        text = " ".join(match.group(0).split())
        if text not in reasons:
            reasons.append(text)
    return "; ".join(reasons) or "CMake reported a failed download"


def run(command: list[str], attempts: int, delay: float, sleep=time.sleep, run_command=run_once) -> int:
    for attempt in range(1, attempts + 1):
        code, output = run_command(command)
        if code == 0:
            if attempt > 1:
                print(f"Download retry: attempt {attempt}/{attempts} succeeded.", flush=True)
            return 0
        reason = download_failure(output)
        if reason is None:
            return code
        if attempt == attempts:
            print(f"::error::A dependency download failed in all {attempts} attempts: {reason}", flush=True)
            return code
        print(f"::warning::Attempt {attempt}/{attempts} failed to download a dependency ({reason}); "
              f"running the command again in {delay:g} s.", flush=True)
        sleep(delay)
    raise AssertionError("unreachable")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--attempts", type=int, default=3)
    parser.add_argument("--delay", type=float, default=15.0, help="seconds between attempts")
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args(argv)
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not command:
        parser.error("a command is required")
    if args.attempts < 1:
        parser.error("--attempts must be at least 1")
    return run(command, args.attempts, args.delay)


if __name__ == "__main__":
    sys.exit(main())
