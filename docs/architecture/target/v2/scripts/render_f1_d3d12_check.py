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
  1. main:    sdl_gpu texture compress:*  (BC7, BC7 sRGB, BC5, every level, trilinear) passes.
  2. bc5:     the lighting case of a BC5 normal map passes.
  3. Neither prints "D3D12 ERROR" (SDL logs the validation layer's errors with that prefix).
Recorded, not judged:
  4. control: the same cases built without the upload reach (only the bytes the levels take are reserved), to see
              whether the validation layer reports the over-read on this machine. The source is restored afterwards.
  5. gpu:     every gpu-labelled sdl_gpu test on this driver (the other render features have not run on D3D12 either).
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
                    passed, errors = judge_case(code, output)
                    outputs.append(f"{name}: {'passed' if passed else 'failed'} (exit {code}), D3D12 errors {len(errors)}")
                control = "; ".join(outputs)
        finally:
            path.write_bytes(original)
            restored = run(["cmake", "--build", BUILD, "--target", TARGET], cwd=worktree, log=out / "restore-build.log")[0]
            control += "; source restored, rebuild exit " + str(restored)

    gpu_code, gpu_output = run(["ctest", "--test-dir", BUILD, "-L", "gpu", "-R", r"^sdl_gpu\.", "--timeout", "300",
                                "--output-on-failure"],
                               cwd=worktree, env=env, timeout=3600, log=out / "gpu.log")
    gpu_line = next((line for line in gpu_output.splitlines() if "tests passed" in line), "no ctest summary")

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
    verdict = all(passed and not errors for _, passed, errors, _ in results.values())
    summary = [f"verdict: {'PASS' if verdict else 'FAIL'}", f"driver asked: {driver}", f"validation layer: {validation}"]
    for name, (code, passed, errors, _) in results.items():
        summary.append(f"{name}: {'passed' if passed else 'failed'} (exit {code}), D3D12 errors {len(errors)}")
        summary += ["  " + line for line in errors[:20]]
    summary.append("control (recorded, not judged): " + control)
    summary.append(f"gpu label (recorded, not judged): exit {gpu_code}, {gpu_line}")
    (out / "summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")

    archive = out.with_suffix(".zip")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zipped:
        for file in sorted(out.iterdir()):
            zipped.write(file, f"{out.name}/{file.name}")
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
