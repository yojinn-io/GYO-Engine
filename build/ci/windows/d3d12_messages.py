#!/usr/bin/env python3
"""Judges the Direct3D 12 debug layer's messages in the GPU tests' CTest JUnit file.

SDL forwards the debug layer's messages to its log (SDL_gpu_d3d12.c, D3D12_INTERNAL_OnD3D12DebugInfoMsg): corruption
and errors as "D3D12 ERROR: ... [CATEGORY SEVERITY #id]", the rest as "D3D12 WARNING: ...". With SDL_LOGGING=gpu=info
it also names each device's adapter ("D3D12 Adapter: <name>"). CTest keeps each test's output in the JUnit file.

Fails (exit 1) when any of these holds:
  1. a "D3D12 ERROR" line in any test's output;
  2. no "D3D12 WARNING ... #821" in any output: #821 (a clear value unlike the texture's optimized one, which SDL
     makes) is the control that the layer and SDL's forwarding are on; without it a count of 0 errors proves nothing;
  3. no "D3D12 Adapter:" line, or one that names another adapter than --adapter.
Whether each test passed is CTest's own result and is not judged here.
"""
import argparse
import re
import sys
import xml.etree.ElementTree as ElementTree
from pathlib import Path

ERROR = re.compile(r"D3D12 ERROR:")
WARNING = re.compile(r"D3D12 WARNING:")
CONTROL = re.compile(r"D3D12 WARNING:.*#821\]")
ADAPTER = re.compile(r"D3D12 Adapter: (.*?)\s*$")


def count(output):
    lines = output.splitlines()
    return {
        "errors": [line for line in lines if ERROR.search(line)],
        "warnings": sum(1 for line in lines if WARNING.search(line)),
        "control": sum(1 for line in lines if CONTROL.search(line)),
        "adapters": [match.group(1) for match in map(ADAPTER.search, lines) if match],
    }


def judge(cases, adapter):
    """cases: (test name, its output) pairs. Returns (passed, report lines)."""
    rows, failures = [], []
    errors = warnings = control = 0
    adapters = []
    uncontrolled = []
    for name, output in cases:
        found = count(output)
        errors += len(found["errors"])
        warnings += found["warnings"]
        control += found["control"]
        adapters += found["adapters"]
        if found["control"] == 0:
            uncontrolled.append(name)
        rows.append(f"{name}: D3D12 ERROR {len(found['errors'])}, D3D12 WARNING {found['warnings']} (#821 {found['control']}), "
                    f"adapters {', '.join(sorted(set(found['adapters']))) or 'none'}")
        rows += [f"  {line.strip()}" for line in found["errors"]]
    if errors:
        failures.append(f"{errors} D3D12 ERROR lines")
    if control == 0:
        failures.append("no #821 warning: the debug layer or SDL's forwarding of its messages is off")
    others = sorted({name for name in adapters if name != adapter})
    if not adapters:
        failures.append("no D3D12 Adapter line: no Direct3D 12 device was made, or SDL_LOGGING does not show it")
    elif others:
        failures.append(f"devices on other adapters than {adapter}: {', '.join(others)}")
    head = [f"tests {len(cases)}, D3D12 ERROR {errors}, D3D12 WARNING {warnings} (#821, the control: {control}), "
            f"devices {len(adapters)} ({', '.join(sorted(set(adapters))) or 'none'})",
            "verdict: " + ("PASS" if not failures else "FAIL: " + "; ".join(failures)),
            "no #821 of their own (their ERROR 0 is not shown alone): " + (", ".join(uncontrolled) or "none")]
    return not failures, head + [""] + rows


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--junit", type=Path, required=True)
    parser.add_argument("--adapter", required=True, help="the adapter every device must be made on")
    parser.add_argument("--summary", type=Path, help="a Markdown file to append the result to")
    args = parser.parse_args()
    if not args.junit.is_file():
        print(f"no JUnit file at {args.junit}: CTest wrote no result")
        return 1
    cases = [(case.get("name"), case.findtext("system-out") or "") for case in ElementTree.parse(args.junit).iter("testcase")]
    if not cases:
        print(f"{args.junit} lists no test")
        return 1
    passed, report = judge(cases, args.adapter)
    print("\n".join(report))
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as out:
            out.write("## Direct3D 12 debug layer messages (WARP)\n\n```text\n" + "\n".join(report) + "\n```\n")
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
