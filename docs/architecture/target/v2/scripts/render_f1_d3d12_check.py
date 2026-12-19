#!/usr/bin/env python3
"""Render pipeline F1 on a real Windows machine: compressed textures and levels on Direct3D 12.

CI runs the GPU tests on Lavapipe (Vulkan) only, so the Direct3D 12 upload path (SDL realigns row pitches to 256
bytes and reads past a level's own bytes) has never run. This script builds the sdl_gpu tests from the PR branch and
runs them with SDL's Direct3D 12 driver and its validation layer.

Two steps, from an "x64 Native Tools Command Prompt for VS" (cl on PATH), with Python 3.10+, git, CMake and Ninja:

  python render_f1_d3d12_check.py prepare --repo C:\\path\\to\\GYO-Engine     (needs the network: git and CMake fetch)
  python render_f1_d3d12_check.py run                                        (offline)

prepare fetches the branch, makes a detached worktree next to the repository (gyo-render-f1-d3d12), configures the
test preset and builds gyo_sdl_gpu_tests. run runs the cases below and writes everything to one zip next to the
worktree; send that zip back. On macOS and Linux the same steps run with Metal and Vulkan (used to dry-run this
script).

Judged (summary.txt, verdict):
  1. main:    sdl_gpu texture compress:*  (BC7, BC7 sRGB, BC5, every level, trilinear) passes, at least one case run.
  2. bc5:     the lighting case of a BC5 normal map passes, at least one case run.
  3. Windows: the validation layer's messages, caught by sdl_gpu_d3d12_capture.py (the D3D12 pipeline batch's debugger:
              SDL does not pass them on, so without a debugger a run looks clean however many errors it makes). Its run
              is judged at all (its positive control #821 reached it, nothing dropped), and its rows of
              sdl_gpu.texture_compress and sdl_gpu.lighting exit 0 with no D3D12 ERROR and no #660.
              Elsewhere there is no such layer and 3 is "not run".
Recorded, not judged:
  4. control: the build without the upload reach (only the bytes the levels take are reserved): 1 and 2 again and, on
              Windows, the capture again, to see whether the layer reports the over-read. The source is restored.
  5. Windows: the capture's verdict over every gpu-labelled sdl_gpu test; elsewhere those tests under ctest.
"""
import argparse
import datetime
import os
import platform
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

BRANCH = "claude/gyo2-render-f-a2b51d"
WORKTREE_NAME = "gyo-render-f1-d3d12"
BUILD = Path("build/target/_build/test")
TARGET = "gyo_sdl_gpu_tests"
DEVICE_FILE = Path("plugins/sdl_gpu/src/adapters/sdl/GPUDevice.cpp")
# Without their line ending: a checkout on Windows may have CRLF (Git for Windows' core.autocrlf).
REACH_LINE = b"        const std::uint64_t need = std::max(frame.total, frame.reach);"
NO_REACH_LINE = b"        const std::uint64_t need = frame.total;"
CASES = {
    "main": "sdl_gpu texture compress:*",
    "bc5": "sdl_gpu lighting: a BC5 normal map*",
}
DRIVERS = {"win32": "direct3d12", "darwin": "metal"}
D3D12_ERROR = re.compile(r"D3D12 ERROR|CORRUPTION")
CAPTURE = Path("docs/architecture/target/v2/scripts/sdl_gpu_d3d12_capture.py")
F1_TESTS = ("sdl_gpu.texture_compress", "sdl_gpu.lighting")
CAPTURE_ROW = re.compile(r"^(?P<name>sdl_gpu\.\S+): exit (?P<exit>\S+?)(?P<none>, no test case ran)?, D3D12 ERROR (?P<errors>\d+), "
                         r"#660 (?P<linkage>\d+), #821 (?P<control>\d+)$")


def say(text):
    print(text, flush=True)


def run(command, cwd=None, env=None, timeout=None, log=None):
    """Runs command; prints it, tees its output to log (if given); returns (exit code, output)."""
    say("> " + " ".join(str(part) for part in command))
    try:
        done = subprocess.run([str(part) for part in command], cwd=cwd, env=env, timeout=timeout,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        code, output = done.returncode, done.stdout
    except subprocess.TimeoutExpired as expired:
        output = expired.stdout or ""
        if isinstance(output, bytes):
            output = output.decode(errors="replace")
        code, output = "timeout", output + f"\n[timed out after {timeout} s]\n"
    except FileNotFoundError as missing:
        code, output = "missing", f"{missing}\n"
    if log is not None:
        log.write_text(f"$ {' '.join(str(part) for part in command)}\n{output}\n[exit {code}]\n", encoding="utf-8")
    tail = output.strip().splitlines()[-15:]
    say("\n".join("  " + line for line in tail) + f"\n  [exit {code}]")
    return code, output


def need(code, what):
    if code != 0:
        sys.exit(f"stopped: {what} failed (exit {code}); see the output above")


def default_worktree(repo):
    return repo.resolve().parent / WORKTREE_NAME


def prepare(args):
    repo = Path(args.repo).resolve()
    worktree = Path(args.dir).resolve() if args.dir else default_worktree(repo)
    for tool in ("git", "cmake", "ninja"):
        need(run([tool, "--version"])[0], tool + " --version")
    if sys.platform == "win32" and shutil.which("cl") is None:
        sys.exit("stopped: cl is not on PATH; start an \"x64 Native Tools Command Prompt for VS\" and run this again")
    need(run(["git", "-C", repo, "fetch", "origin", BRANCH])[0], "git fetch")
    commit = run(["git", "-C", repo, "rev-parse", "FETCH_HEAD"])[1].strip()
    if worktree.exists():
        need(run(["git", "-C", worktree, "checkout", "--detach", commit])[0], "git checkout in the worktree")
    else:
        need(run(["git", "-C", repo, "worktree", "add", "--detach", worktree, commit])[0], "git worktree add")
    configure = ["cmake", "--preset", "test"]
    if sys.platform == "win32":
        configure += ["-DCMAKE_C_COMPILER=cl", "-DCMAKE_CXX_COMPILER=cl"]
    need(run(configure, cwd=worktree)[0], "cmake --preset test")
    need(run(["cmake", "--build", BUILD, "--target", TARGET], cwd=worktree)[0], "building " + TARGET)
    say(f"prepared {commit} in {worktree}; next: python {Path(__file__).name} run --dir \"{worktree}\"")


def test_executable(worktree):
    found = sorted((worktree / BUILD).rglob(TARGET + (".exe" if sys.platform == "win32" else "")))
    found = [path for path in found if path.is_file()]
    if not found:
        sys.exit(f"stopped: {TARGET} is not built under {worktree / BUILD}; run prepare first")
    return found[0]


def without_reach(source):
    """source (bytes) with the reach line replaced, keeping its line ending; None unless the line is there once."""
    for ending in (b"\r\n", b"\n"):
        if source.count(REACH_LINE + ending) == 1:
            return source.replace(REACH_LINE + ending, NO_REACH_LINE + ending)
    return None


def read_capture(text):
    """The capture's summary.txt: (its verdict line, {test: its row's fields}, the tests without a #821 of their own)."""
    verdict, rows, uncontrolled = None, {}, ""
    for line in text.splitlines():
        if line.startswith("verdict: "):
            verdict = line[len("verdict: "):]
        elif line.startswith("no #821 of their own"):
            uncontrolled = line.split(": ", 1)[-1]
        elif (row := CAPTURE_ROW.match(line)) is not None:
            rows[row["name"]] = row.groupdict()
    return verdict, rows, uncontrolled


def judge_capture(verdict, rows):
    """Criterion 3: (holds, why). The run judged at all, and F1's tests clean in it."""
    if verdict is None:
        return False, "the capture wrote no verdict"
    if verdict.startswith("NOT JUDGED"):
        return False, "the capture is " + verdict
    for name in F1_TESTS:
        row = rows.get(name)
        if row is None:
            return False, f"the capture has no row of {name}"
        if row["exit"] != "0" or row["none"] or row["errors"] != "0" or row["linkage"] != "0":
            return False, f"{name}: exit {row['exit']}{row['none'] or ''}, D3D12 ERROR {row['errors']}, #660 {row['linkage']}"
    return True, "F1's tests clean, the capture " + verdict


def capture(worktree, out):
    """Runs the capture over every gpu-labelled sdl_gpu test into out; returns (exit code, its summary.txt or '')."""
    code, _ = run([sys.executable, "-I", worktree / CAPTURE, "--build", worktree / BUILD, "--out", out],
                  cwd=worktree, timeout=3600, log=out.with_suffix(".log"))
    summary = out / "summary.txt"
    return code, summary.read_text(encoding="utf-8") if summary.is_file() else ""


def judge_case(code, output):
    # A case name that matches nothing runs nothing and still succeeds: at least one case has to have run.
    ran = re.search(r"test cases:\s*([0-9]+) \|", output)
    passed = code == 0 and "Status: SUCCESS" in output and ran is not None and int(ran.group(1)) > 0
    errors = [line for line in output.splitlines() if D3D12_ERROR.search(line)]
    return passed, errors


def system_info(worktree):
    lines = [f"time: {datetime.datetime.now().isoformat(timespec='seconds')}",
             f"platform: {platform.platform()}", f"python: {sys.version.split()[0]}"]
    lines.append("commit: " + run(["git", "-C", worktree, "rev-parse", "HEAD"])[1].strip())
    lines.append("cmake: " + run(["cmake", "--version"])[1].splitlines()[0])
    if sys.platform == "win32":
        gpu = run(["powershell", "-NoProfile", "-Command",
                   "Get-CimInstance Win32_VideoController | Format-List Name,DriverVersion,AdapterRAM"])[1]
    elif sys.platform == "darwin":
        gpu = run(["system_profiler", "SPDisplaysDataType"])[1]
    else:
        gpu = run(["sh", "-c", "lspci | grep -iE 'vga|3d|display'"])[1]
    return "\n".join(lines) + "\n\ngpu:\n" + gpu.strip() + "\n"


def run_checks(args):
    worktree = Path(args.dir).resolve() if args.dir else Path.cwd().resolve()
    if not (worktree / DEVICE_FILE).is_file():
        sys.exit(f"stopped: {worktree} is not the prepared worktree (pass --dir)")
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    out = worktree.parent / f"render-f1-d3d12-{stamp}"
    out.mkdir()
    env = dict(os.environ)
    driver = DRIVERS.get(sys.platform, "vulkan")
    env["SDL_GPU_DRIVER"] = driver
    env["SDL_LOGGING"] = "gpu=info"  # the validation layer's "enabled" or "not found" line, and its messages
    exe = test_executable(worktree)
    (out / "system.txt").write_text(system_info(worktree), encoding="utf-8")

    results = {}
    for name, case in CASES.items():
        code, output = run([exe, "-tc=" + case], cwd=exe.parent, env=env, timeout=600, log=out / f"{name}.log")
        results[name] = (code, *judge_case(code, output), output)
    windows = sys.platform == "win32"
    if windows:
        capture_code, capture_text = capture(worktree, out / "capture")
        capture_verdict, capture_rows, uncontrolled = read_capture(capture_text)
        layer_holds, layer_why = judge_capture(capture_verdict, capture_rows)

    # The control: the upload reach taken out, rebuilt, the same cases, then the source and the build restored.
    path = worktree / DEVICE_FILE
    original = path.read_bytes()
    control = "not run"
    patched = without_reach(original)
    if patched is None:
        control = "not run: the reach line is not in the source once"
    else:
        try:
            path.write_bytes(patched)
            code, _ = run(["cmake", "--build", BUILD, "--target", TARGET], cwd=worktree, log=out / "control-build.log")
            if code != 0:
                control = f"not run: the build without the reach failed (exit {code})"
            else:
                outputs = []
                for name, case in CASES.items():
                    code, output = run([exe, "-tc=" + case], cwd=exe.parent, env=env, timeout=600,
                                       log=out / f"control-{name}.log")
                    passed, _ = judge_case(code, output)
                    outputs.append(f"{name}: {'passed' if passed else 'failed'} (exit {code})")
                if windows:
                    _, text = capture(worktree, out / "control-capture")
                    verdict, rows, _ = read_capture(text)
                    found = ", ".join(f"{name} D3D12 ERROR {rows[name]['errors']}" for name in F1_TESTS if name in rows)
                    outputs.append(f"capture: {verdict}; {found or 'no rows of F1'}")
                control = "; ".join(outputs)
        finally:
            path.write_bytes(original)
            restored = run(["cmake", "--build", BUILD, "--target", TARGET], cwd=worktree, log=out / "restore-build.log")[0]
            control += "; source restored, rebuild exit " + str(restored)

    if windows:
        gpu_line = f"the capture (exit {capture_code}): {capture_verdict}; tests without a #821 of their own: {uncontrolled}"
    else:
        gpu_code, gpu_output = run(["ctest", "--test-dir", BUILD, "-L", "gpu", "-R", r"^sdl_gpu\.", "--timeout", "300",
                                    "--output-on-failure"],
                                   cwd=worktree, env=env, timeout=3600, log=out / "gpu.log")
        gpu_line = f"ctest (exit {gpu_code}): " + next((line for line in gpu_output.splitlines() if "tests passed" in line),
                                                       "no ctest summary")

    validation = "unknown"
    joined = "\n".join(result[3] for result in results.values())
    if "Validation layers enabled" in joined:
        validation = "enabled"
    elif "partially enabled" in joined:
        validation = "partially enabled"
    elif "Validation layers not found" in joined:
        validation = "not found (only the pixels are judged; install Windows' optional feature Graphics Tools)"
    elif sys.platform != "win32":
        validation = "unknown (SDL prints the line for Direct3D 12 only)"
    verdict = all(passed for _, passed, _, _ in results.values()) and (layer_holds if windows else True)
    summary = [f"verdict: {'PASS' if verdict else 'FAIL'}", f"driver asked: {driver}", f"validation layer: {validation}"]
    for name, (code, passed, _, _) in results.items():
        summary.append(f"{name}: {'passed' if passed else 'failed'} (exit {code})")
    if windows:
        summary.append(f"validation messages (judged): {'clean' if layer_holds else 'not clean'}: {layer_why}")
    else:
        summary.append("validation messages: not run (the capture is Windows only)")
    summary.append("control (recorded, not judged): " + control)
    summary.append("gpu tests (recorded, not judged): " + gpu_line)
    (out / "summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")

    archive = out.with_suffix(".zip")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zipped:
        for file in sorted(out.rglob("*")):
            if file.is_file():
                zipped.write(file, f"{out.name}/{file.relative_to(out).as_posix()}")
    say("\n".join(summary))
    say(f"send back: {archive}")
    return 0 if verdict else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    steps = parser.add_subparsers(dest="step", required=True)
    first = steps.add_parser("prepare", help="fetch, worktree, configure, build (network)")
    first.add_argument("--repo", required=True, help="an existing clone of GYO-Engine")
    first.add_argument("--dir", help="the worktree to make (default: gyo-render-f1-d3d12 next to the repository)")
    second = steps.add_parser("run", help="run the checks and zip the logs (offline)")
    second.add_argument("--dir", help="the prepared worktree (default: the current directory)")
    args = parser.parse_args()
    if args.step == "prepare":
        prepare(args)
        return 0
    return run_checks(args)


if __name__ == "__main__":
    sys.exit(main())
