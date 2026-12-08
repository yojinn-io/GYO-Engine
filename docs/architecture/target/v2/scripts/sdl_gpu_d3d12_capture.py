#!/usr/bin/env python3
"""sdl_gpu's gpu tests on Direct3D 12 under a debugger that captures the validation layer's messages.

On Direct3D 12 the validation layer (the debug layer, Windows' "Graphics Tools") reports to the debugger through
OutputDebugString, and SDL prints none of it: without a debugger a run looks clean however many errors it makes. This
script is that debugger (Win32 debug API through ctypes, nothing to install): it runs each gpu-labelled sdl_gpu test as
CTest lists it, with SDL's Direct3D 12 driver, writes every debug string to the test's log, and counts the messages
(v8-arch-gyo2-d3d12-pipeline, T2; d3d12-pipeline-declaration.zh-Hant.md section 8, the user's choice C1).

Windows only. Python 3.10+, CMake (ctest) on PATH, the test preset built (gyo_sdl_gpu_tests):

  python -I sdl_gpu_d3d12_capture.py --build build/target/_build/test --out build/evidence/<batch>/t2

Judged (summary.txt; exit 0 only when all hold):
  1. Every test listed exits 0 (no timeout) and ran at least one test case (CTest's "test cases: +0" check, applied
     here to the test case summary doctest sends to the debugger).
  2. No "D3D12 ERROR", "DXGI ERROR" or "CORRUPTION" message; in particular no #660 (SHADER_LINKAGE_*).
  3. At least one "D3D12 WARNING" #821 (CLEARDEPTHSTENCILVIEW_MISMATCHINGCLEARVALUE): the positive control that the
     layer is on and its messages reach this debugger. Without it, 2 proves nothing and the run is "not judged". The
     tests whose own log has no #821 are listed: for them alone 2 is not shown.
  4. No debug string was lost: a string whose memory could not be read whole is counted as dropped, and any drop makes
     the run "not judged".
The first line of summary.txt reconciles the counts: debug strings announced, read whole and written (counted again
from the logs), dropped.
"""
import argparse
import ctypes
import ctypes.wintypes as w
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ERROR = re.compile(r"D3D12 ERROR|DXGI ERROR|CORRUPTION")
LAYER = re.compile(r"^(D3D12|DXGI) (ERROR|WARNING|INFO|MESSAGE|CORRUPTION)")
RAN_CASES = re.compile(r"test cases: +[1-9][0-9]* [|]")
MARK = "[capture] "
LINKAGE = re.compile(r"#660\b|SHADER_LINKAGE")
CONTROL = re.compile(r"D3D12 WARNING.*#821\b")

DEBUG_ONLY_THIS_PROCESS = 0x2
EXCEPTION_DEBUG_EVENT, CREATE_PROCESS_DEBUG_EVENT, EXIT_PROCESS_DEBUG_EVENT = 1, 3, 5
LOAD_DLL_DEBUG_EVENT, OUTPUT_DEBUG_STRING_EVENT = 6, 8
DBG_CONTINUE, DBG_EXCEPTION_NOT_HANDLED = 0x00010002, 0x80010001
BREAKPOINT = 0x80000003
PRINT_EXCEPTIONS = (0x40010006, 0x4001000A)  # DBG_PRINTEXCEPTION_C, DBG_PRINTEXCEPTION_WIDE_C


class OUTPUT_DEBUG_STRING_INFO(ctypes.Structure):
    _fields_ = [("lpDebugStringData", ctypes.c_void_p), ("fUnicode", w.WORD), ("nDebugStringLength", w.WORD)]


class EXCEPTION_RECORD(ctypes.Structure):
    _fields_ = [("ExceptionCode", w.DWORD), ("ExceptionFlags", w.DWORD), ("ExceptionRecord", ctypes.c_void_p),
                ("ExceptionAddress", ctypes.c_void_p), ("NumberParameters", w.DWORD),
                ("ExceptionInformation", ctypes.c_size_t * 15)]


class EXCEPTION_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("ExceptionRecord", EXCEPTION_RECORD), ("dwFirstChance", w.DWORD)]


class CREATE_PROCESS_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hFile", w.HANDLE), ("hProcess", w.HANDLE), ("hThread", w.HANDLE), ("rest", ctypes.c_byte * 64)]


class LOAD_DLL_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hFile", w.HANDLE), ("rest", ctypes.c_byte * 64)]


class EXIT_PROCESS_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("dwExitCode", w.DWORD)]


class EVENT_INFO(ctypes.Union):
    _fields_ = [("ods", OUTPUT_DEBUG_STRING_INFO), ("exc", EXCEPTION_DEBUG_INFO), ("cp", CREATE_PROCESS_DEBUG_INFO),
                ("dll", LOAD_DLL_DEBUG_INFO), ("exit", EXIT_PROCESS_DEBUG_INFO), ("pad", ctypes.c_byte * 256)]


class DEBUG_EVENT(ctypes.Structure):
    _fields_ = [("code", w.DWORD), ("pid", w.DWORD), ("tid", w.DWORD), ("u", EVENT_INFO)]


class STARTUPINFOW(ctypes.Structure):
    _fields_ = [("cb", w.DWORD), ("rest", ctypes.c_byte * 100)]


class PROCESS_INFORMATION(ctypes.Structure):
    _fields_ = [("hProcess", w.HANDLE), ("hThread", w.HANDLE), ("pid", w.DWORD), ("tid", w.DWORD)]


def debug_run(command, cwd, env, timeout, log):
    """Runs command under the debugger; writes each debug string it reads whole to log, one per line, and a marked
    line for anything else. Returns (exit code or "timeout", strings announced, strings dropped)."""
    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    k32.ReadProcessMemory.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
    k32.ReadProcessMemory.restype = w.BOOL
    k32.CreateProcessW.restype = w.BOOL
    k32.WaitForDebugEvent.argtypes = [ctypes.c_void_p, w.DWORD]
    k32.WaitForDebugEvent.restype = w.BOOL
    k32.ContinueDebugEvent.argtypes = [w.DWORD, w.DWORD, w.DWORD]
    k32.CloseHandle.argtypes = [w.HANDLE]
    k32.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
    block = "".join(f"{k}={v}\0" for k, v in env.items()) + "\0"
    startup = STARTUPINFOW()
    startup.cb = ctypes.sizeof(STARTUPINFOW)
    process = PROCESS_INFORMATION()
    CREATE_UNICODE_ENVIRONMENT = 0x400
    if not k32.CreateProcessW(None, ctypes.create_unicode_buffer(subprocess.list2cmdline(command)), None, None, False,
                              DEBUG_ONLY_THIS_PROCESS | CREATE_UNICODE_ENVIRONMENT, ctypes.create_unicode_buffer(block),
                              str(cwd), ctypes.byref(startup), ctypes.byref(process)):
        raise ctypes.WinError(ctypes.get_last_error())
    deadline = time.monotonic() + timeout
    event = DEBUG_EVENT()
    announced = dropped = 0
    result = None
    loader_breakpoint = False
    with open(log, "w", encoding="utf-8", newline="\n") as out:
        while True:
            if result is None and time.monotonic() > deadline:
                k32.TerminateProcess(process.hProcess, 99)
                result = "timeout"
                out.write(f"{MARK}timed out after {timeout} s\n")
            if not k32.WaitForDebugEvent(ctypes.byref(event), 1000):
                continue
            status = DBG_CONTINUE
            if event.code == OUTPUT_DEBUG_STRING_EVENT:
                info = event.u.ods
                size = info.nDebugStringLength * (2 if info.fUnicode else 1)
                buffer = ctypes.create_string_buffer(size)
                read = ctypes.c_size_t(0)
                announced += 1
                if not k32.ReadProcessMemory(process.hProcess, info.lpDebugStringData, buffer, size, ctypes.byref(read)) or read.value != size:
                    dropped += 1
                    out.write(f"{MARK}dropped a debug string of {size} bytes (read {read.value})\n")
                else:
                    text = buffer.raw.decode("utf-16-le" if info.fUnicode else "mbcs", "replace").rstrip("\0").rstrip("\n")
                    # One line per string: a string's own line breaks (any that splitlines() knows) would count
                    # it twice, and a string that starts like a mark would not be counted.
                    text = " ".join(text.splitlines())
                    out.write((" " + text if text.startswith(MARK) else text) + "\n")
            elif event.code == EXCEPTION_DEBUG_EVENT:
                code = event.u.exc.ExceptionRecord.ExceptionCode
                if code == BREAKPOINT and not loader_breakpoint:
                    loader_breakpoint = True
                elif code not in PRINT_EXCEPTIONS:
                    if event.u.exc.dwFirstChance == 0:
                        out.write(f"{MARK}second-chance exception 0x{code:08x}\n")
                    status = DBG_EXCEPTION_NOT_HANDLED
            elif event.code == CREATE_PROCESS_DEBUG_EVENT and event.u.cp.hFile:
                k32.CloseHandle(event.u.cp.hFile)
            elif event.code == LOAD_DLL_DEBUG_EVENT and event.u.dll.hFile:
                k32.CloseHandle(event.u.dll.hFile)
            elif event.code == EXIT_PROCESS_DEBUG_EVENT:
                if result is None:
                    result = event.u.exit.dwExitCode
                k32.ContinueDebugEvent(event.pid, event.tid, DBG_CONTINUE)
                break
            k32.ContinueDebugEvent(event.pid, event.tid, status)
    k32.CloseHandle(process.hThread)
    k32.CloseHandle(process.hProcess)
    return result, announced, dropped


def gpu_tests(build):
    listed = subprocess.run(["ctest", "--test-dir", str(build), "-L", "gpu", "-R", r"^sdl_gpu\.", "--show-only=json-v1"],
                            capture_output=True, text=True, timeout=120, check=True)
    tests = []
    for test in json.loads(listed.stdout)["tests"]:
        properties = {p["name"]: p["value"] for p in test.get("properties", [])}
        # doctest stops at a failed assertion with a breakpoint when a debugger is attached; --no-breaks lets it go on
        # and report, as it does under CTest.
        tests.append((test["name"], test["command"] + ["--no-breaks"], Path(properties.get("WORKING_DIRECTORY", build)),
                      float(properties.get("TIMEOUT", 300))))
    return tests


def main():
    if sys.platform != "win32":
        sys.exit("Direct3D 12 and this debugger are Windows only")
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, SDL_GPU_DRIVER="direct3d12")
    tests = gpu_tests(args.build)
    if not tests:
        sys.exit("ctest lists no gpu-labelled sdl_gpu test")
    rows = []
    totals = {"announced": 0, "written": 0, "dropped": 0, "layer": 0, "errors": 0, "linkage": 0, "control": 0}
    failed = []
    uncontrolled = []
    for name, command, cwd, timeout in tests:
        log = args.out / f"{name}.log"
        code, announced, dropped = debug_run(command, cwd, env, timeout, log)
        lines = log.read_text(encoding="utf-8").splitlines()
        strings = [line for line in lines if not line.startswith(MARK)]
        errors = sum(1 for line in strings if ERROR.search(line))
        linkage = sum(1 for line in strings if LINKAGE.search(line))
        control = sum(1 for line in strings if CONTROL.search(line))
        no_cases = not any(RAN_CASES.search(line) for line in strings)
        for key, value in (("announced", announced), ("written", len(strings)), ("dropped", dropped),
                           ("layer", sum(1 for line in strings if LAYER.search(line))), ("errors", errors),
                           ("linkage", linkage), ("control", control)):
            totals[key] += value
        if code != 0 or no_cases:
            failed.append(name)
        if control == 0:
            uncontrolled.append(name)
        rows.append(f"{name}: exit {code}{', no test case ran' if no_cases else ''}, D3D12 ERROR {errors}, #660 {linkage}, #821 {control}")
        print(rows[-1], flush=True)
    reconciled = totals["announced"] == totals["written"] + totals["dropped"] and totals["dropped"] == 0
    if totals["control"] == 0:
        verdict = "NOT JUDGED: no #821, so the validation layer's messages did not reach this debugger"
    elif totals["dropped"] != 0:
        verdict = f"NOT JUDGED: {totals['dropped']} debug strings could not be read"
    elif not reconciled:
        verdict = "NOT JUDGED: the counts do not reconcile (see the first line)"
    elif not failed and totals["errors"] == 0 and totals["linkage"] == 0:
        verdict = "PASS"
    else:
        verdict = "FAIL"
    lines = [f"件数の突き合わせ：{'一致' if reconciled else '不一致'}（通知された debug string {totals['announced']}・"
             f"読めて書いた行 {totals['written']}（log から数え直し）・捨てた数 {totals['dropped']}）",
             f"tests {len(rows)}, passed {len(rows) - len(failed)}" + (f", failed: {', '.join(failed)}" if failed else ""),
             f"validation layer messages {totals['layer']} (the rest are the tests' own output): D3D12 ERROR {totals['errors']}, "
             f"#660 {totals['linkage']}, #821 (control) {totals['control']}",
             f"verdict: {verdict}",
             "no #821 of their own (ERROR 0 not shown for these alone): " + (", ".join(uncontrolled) or "none"),
             ""] + rows
    (args.out / "summary.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines[:5]))
    sys.exit(0 if verdict == "PASS" else 1)


if __name__ == "__main__":
    main()
