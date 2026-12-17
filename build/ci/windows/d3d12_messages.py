#!/usr/bin/env python3
"""Judges the Direct3D 12 debug layer's messages in the GPU tests' CTest JUnit file.

SDL forwards the debug layer's messages to its log (SDL_gpu_d3d12.c, D3D12_INTERNAL_OnD3D12DebugInfoMsg) as
"D3D12 ERROR: <description> [CATEGORY SEVERITY #id]" for corruption and errors and "D3D12 WARNING: ..." for the rest.
With SDL_LOGGING=gpu=info it also names the adapter of each device it makes ("D3D12 Adapter: <name>") and says when
the layer is on for it ("Validation layers enabled"). CTest keeps each test's output in the JUnit file.

Fails (exit 1) when any of these holds:
  1. a forwarded message of severity CORRUPTION or ERROR, or a line with SDL's "D3D12 ERROR:" prefix;
  2. no forwarded warning #821 in any output: #821 (a depth clear value unlike the texture's optimized one, which SDL
     makes) is the control that the layer and SDL's forwarding are on; without it, 0 errors proves nothing;
  3. no "D3D12 Adapter:" line, or one that names another adapter than --adapter;
  4. CTest cut a test's output short, so the messages after the cut were not read;
  5. a device made without the layer: a test with more "D3D12 Adapter:" lines than "Validation layers enabled" ones.
     Its errors are not forwarded, so its ERROR 0 proves nothing (a product turns the layer on with
     GYO_GPU_VALIDATION, which the step sets).
Whether each test passed is CTest's own result and is not judged here. Exit 2: no readable JUnit file.
"""
import argparse
import re
import sys
import xml.etree.ElementTree as ElementTree
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path

CONTROL_ID = 821
ERROR_SEVERITIES = frozenset({"CORRUPTION", "ERROR"})
FORWARDED = re.compile(r"D3D12 (?:ERROR|WARNING): .*\[(\w+) (\w+) #(-?\d+)\]")
ERROR_PREFIX = re.compile(r"D3D12 ERROR:")
ADAPTER = re.compile(r"D3D12 Adapter: (.*?)\s*$")
LAYER_ON = re.compile(r"Validation layers enabled")
TRUNCATED = re.compile(r"output was removed since it exceeds the threshold")


@dataclass
class Findings:
    test: str
    errors: list = field(default_factory=list)  # the lines
    warnings: Counter = field(default_factory=Counter)  # by message id
    adapters: list = field(default_factory=list)  # one per device SDL set out to make
    layer_on: int = 0  # devices made with the layer on
    truncated: bool = False


def scan(test, output):
    found = Findings(test)
    for line in output.splitlines():
        forwarded = FORWARDED.search(line)
        if (forwarded and forwarded.group(2) in ERROR_SEVERITIES) or ERROR_PREFIX.search(line):
            found.errors.append(line.strip())
        elif forwarded:
            found.warnings[int(forwarded.group(3))] += 1
        adapter = ADAPTER.search(line)
        if adapter:
            found.adapters.append(adapter.group(1))
        found.layer_on += bool(LAYER_ON.search(line))
        found.truncated |= bool(TRUNCATED.search(line))
    return found


def failures(all_found, adapter):
    reasons = []
    errors = sum(len(found.errors) for found in all_found)
    if errors:
        reasons.append(f"{errors} D3D12 ERROR lines")
    if not any(found.warnings[CONTROL_ID] for found in all_found):
        reasons.append(f"no #{CONTROL_ID} warning: the debug layer or SDL's forwarding of its messages is off")
    adapters = [name for found in all_found for name in found.adapters]
    others = sorted(set(adapters) - {adapter})
    if not adapters:
        reasons.append("no D3D12 Adapter line: SDL set out to make no Direct3D 12 device, or SDL_LOGGING hides it")
    elif others:
        reasons.append(f"devices on other adapters than {adapter}: {', '.join(others)}")
    cut = [found.test for found in all_found if found.truncated]
    if cut:
        reasons.append(f"CTest cut the output of {', '.join(cut)}: messages after the cut were not read")
    without = without_layer(all_found)
    if without:
        reasons.append(f"devices made without the debug layer: {listed(without)}")
    return reasons


def without_layer(all_found):
    return [f"{found.test} ({len(found.adapters) - found.layer_on} of {len(found.adapters)})"
            for found in all_found if found.layer_on < len(found.adapters)]


def listed(names):
    return ", ".join(names) or "none"


def by_id(warnings):
    return listed(f"#{message} x{count}" for message, count in sorted(warnings.items()))


def render(all_found, reasons):
    warnings = sum((found.warnings for found in all_found), Counter())
    adapters = [name for found in all_found for name in found.adapters]
    layer_on = sum(found.layer_on for found in all_found)
    lines = [
        f"tests {len(all_found)}, D3D12 ERROR {sum(len(found.errors) for found in all_found)}, "
        f"D3D12 WARNING by id: {by_id(warnings)}",
        f"device creations {len(adapters)} on {listed(sorted(set(adapters)))}, with the debug layer on {layer_on}",
        "verdict: " + ("PASS" if not reasons else "FAIL: " + "; ".join(reasons)),
        "tests making a device without the debug layer (their errors are not forwarded): " + listed(without_layer(all_found)),
        f"tests with no #{CONTROL_ID} in their own output (their ERROR 0 rests on the other tests' control): "
        + listed(found.test for found in all_found if not found.warnings[CONTROL_ID]),
        "",
    ]
    for found in all_found:
        lines.append(f"{found.test}: D3D12 ERROR {len(found.errors)}, D3D12 WARNING by id: {by_id(found.warnings)}, "
                     f"device creations {len(found.adapters)} (debug layer on {found.layer_on})"
                     + (", output cut by CTest" if found.truncated else ""))
        lines += [f"  {line}" for line in found.errors]
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--junit", type=Path, required=True)
    parser.add_argument("--adapter", required=True, help="the adapter every device must be made on")
    args = parser.parse_args()
    try:
        cases = ElementTree.parse(args.junit).iter("testcase")
        all_found = [scan(case.get("name"), case.findtext("system-out") or "") for case in cases]
    except (OSError, ElementTree.ParseError) as error:
        print(f"cannot read the JUnit file {args.junit}: {error}")
        return 2
    if not all_found:
        print(f"{args.junit} lists no test")
        return 2
    reasons = failures(all_found, args.adapter)
    print("\n".join(render(all_found, reasons)))
    return 1 if reasons else 0


if __name__ == "__main__":
    sys.exit(main())
