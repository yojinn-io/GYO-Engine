"""CI's product register entry: the release platform table, the game and tool exports.

CMake owns the registers (ExportGameRegistry.cmake, ExportToolRegistry.cmake); Python never
interprets CSV rows."""

import argparse
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "acceptance/common"))

import subprocess
import re

sys.path.insert(0, str(Path(__file__).resolve().parent))

from workspace import TemporaryDirectory

from package_contract import PLATFORMS, RELEASE_PLATFORMS, validate_product


ROOT = Path(__file__).resolve().parents[3]
# One row per platform CI can run: the release platforms, which the merge gate
# requires, and the optional ones. host is the package platform of the runner
# itself: host tools such as the shader compiler run there and share its
# caches. cpu_execution states how the row runs its target binaries; every
# row runs them natively on its own host.
TOOLCHAINS = {
    "windows-x64": dict(runner="windows-2025", host="windows-x64", preset="ci-windows",
                        toolchain="msvc-vs2026", cc="cl", cxx="cl", parallel=4, cpu_execution="native"),
    "linux-x64": dict(runner="ubuntu-24.04", host="linux-x64", preset="ci-linux",
                      toolchain="gcc-14", cc="gcc-14", cxx="g++-14", parallel=4, cpu_execution="native"),
    "macos-arm64": dict(runner="macos-15", host="macos-arm64", preset="ci-macos",
                        toolchain="appleclang-xcode16.4", cc="/usr/bin/clang", cxx="/usr/bin/clang++",
                        parallel=2, cpu_execution="native"),
}
CPU_EXECUTION = ("native",)
# A row executes its target natively exactly when it is built on that platform.
assert set(RELEASE_PLATFORMS) <= set(TOOLCHAINS)
assert all(row["host"] in TOOLCHAINS and row["cpu_execution"] in CPU_EXECUTION
           and (row["cpu_execution"] == "native") == (row["host"] == platform)
           for platform, row in TOOLCHAINS.items())


def toolchain_matrix(platforms) -> dict:
    """The L1 workflow's rows for these platforms, straight from the toolchain table."""
    return {"include": [dict(platform=platform, **TOOLCHAINS[platform]) for platform in platforms]}


def optional_matrix() -> dict:
    """The rows no required check runs: every toolchain that is not a release platform's."""
    platforms = [platform for platform in TOOLCHAINS if platform not in RELEASE_PLATFORMS]
    if not platforms:
        raise ValueError("Every CI platform is a release platform, so the merge gate already runs them all; "
                         "delete the optional workflow .github/workflows/macos.yml")
    return toolchain_matrix(platforms)


def export_registry(registry: Path | None = None, *, cmake="cmake") -> list[tuple[str, str]]:
    """Registry product/platform pairs on release platforms; local-only platforms are dropped."""
    with TemporaryDirectory(prefix="gyo-registry-") as work:
        output = Path(work) / "matrix.json"
        command = [cmake, f"-DGYO_OUTPUT={output}"]
        if registry is not None:
            command.append(f"-DGYO_GAME_REGISTRY_FILE={registry.resolve()}")
        command.extend(["-P", str(ROOT / "build/cmake/ExportGameRegistry.cmake")])
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", timeout=30)
        if result.returncode:
            raise ValueError(f"CMake project registry export failed:\n{result.stdout}\n{result.stderr}")
        document = json.loads(output.read_text(encoding="utf-8-sig"))
    if not isinstance(document, dict) or not isinstance(document.get("include"), list):
        raise ValueError("CMake registry exporter returned an invalid matrix")
    tuples = []
    for row in document["include"]:
        if not isinstance(row, dict) or row.get("platform") not in PLATFORMS:
            raise ValueError("CMake registry exporter returned an invalid product/platform tuple")
        pair = (validate_product(row.get("game")), row["platform"])
        if pair in tuples:
            raise ValueError(f"Duplicate product/platform tuple from registry: {pair}")
        tuples.append(pair)
    return [pair for pair in tuples if pair[1] in RELEASE_PLATFORMS]


def export_tools(registry: Path | None = None, *, cmake="cmake", repository_root: Path | None = None) -> dict[str, list[str]]:
    """Consume CMake's release selection, including each tool's default variant.

    Every release platform selects at least one tool, except when no enabled
    release tool is registered: then CMake selects none on every platform and
    says why on stderr, and this repeats CMake's notice as it is (the rule is
    decided in GyoToolRegistry.cmake alone; this only names the platforms it
    applies to). A selection that is empty on some release platforms only is
    invalid.
    """
    with TemporaryDirectory(prefix="gyo-tools-registry-") as work:
        output = Path(work) / "tools.json"
        command = [cmake, f"-DGYO_OUTPUT={output}", f"-DGYO_REQUIRED_PLATFORMS={';'.join(RELEASE_PLATFORMS)}"]
        if registry is not None:
            command.append(f"-DGYO_TOOL_REGISTRY_FILE={registry.resolve()}")
        if repository_root is not None:
            command.append(f"-DGYO_REPOSITORY_ROOT={repository_root.resolve()}")
        command.extend(["-P", str(ROOT / "build/cmake/ExportToolRegistry.cmake")])
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", timeout=30)
        if result.returncode:
            raise ValueError(f"CMake tool registry export failed:\n{result.stdout}\n{result.stderr}")
        document = json.loads(output.read_text(encoding="utf-8-sig"))
    if not isinstance(document, dict) or not isinstance(document.get("include"), list):
        raise ValueError("CMake tool registry exporter returned an invalid matrix")
    selected = {}
    for row in document["include"]:
        if not isinstance(row, dict) or row.get("platform") not in PLATFORMS:
            raise ValueError("CMake tool registry exporter returned an invalid platform")
        platform, tools = row["platform"], row.get("tools")
        if (platform in selected or not isinstance(tools, list)
                or any(not isinstance(tool, str) or not re.fullmatch(r"[a-z][a-z0-9_]*:[a-z][a-z0-9_]*", tool)
                       for tool in tools)
                or len({tool.split(":", 1)[0] for tool in tools}) != len(tools)):
            raise ValueError("CMake tool registry exporter returned an invalid tool selection")
        selected[platform] = tools
    if not set(RELEASE_PLATFORMS) <= set(selected):
        raise ValueError("CMake tool registry exporter must select tools for every release platform")
    released = {platform: selected[platform] for platform in RELEASE_PLATFORMS}
    if any(released.values()) and not all(released.values()):
        raise ValueError("CMake tool registry exporter returned an invalid tool selection")
    if not any(released.values()):
        notices = [line.strip() for line in result.stderr.splitlines() if "is registered:" in line]
        print(notices[0] if notices else "No tool is selected on any release platform", file=sys.stderr)
    return released


def release_products(registry=None):
    """Fixed toolchain products plus explicitly enabled games; never discover games."""
    return [("toolchain", platform) for platform in RELEASE_PLATFORMS] + export_registry(registry)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--registry", type=Path)
    parser.add_argument("--tool-registry", type=Path)
    parser.add_argument("--repository-root", type=Path, help="Tool source root override for isolated validation")
    parser.add_argument("--output", type=Path, help="Append GitHub Actions outputs")
    parser.add_argument("--product", default="",
                        help="Build only this release train product beside the toolchain baseline "
                             "(toolchain alone selects no game); empty builds every product")
    parser.add_argument("--optional", action="store_true",
                        help="Output only the rows of the platforms no required check runs, as platforms")
    args = parser.parse_args()
    if args.optional:
        platforms = json.dumps(optional_matrix(), separators=(",", ":"))
        if args.output:
            with args.output.open("a", encoding="utf-8") as stream:
                stream.write(f"platforms={platforms}\n")
        print(platforms)
        return
    pairs = export_registry(args.registry)
    if args.product:
        validate_product(args.product)
        if args.product != "toolchain" and all(product != args.product for product, _ in pairs):
            raise SystemExit(f"Product {args.product!r} is neither the toolchain nor a registry-enabled game")
        pairs = [pair for pair in pairs if pair[0] == args.product]
    tools = export_tools(args.tool_registry, repository_root=args.repository_root)
    matrix = {"include": [dict(product=product, kind="game", platform=platform, tools=[], **TOOLCHAINS[platform]) for product, platform in pairs]}
    baseline = {"include": [dict(product="toolchain", kind="toolchain", platform=platform, tools=tools[platform], **TOOLCHAINS[platform]) for platform in RELEASE_PLATFORMS]}
    if args.output:
        with args.output.open("a", encoding="utf-8") as stream:
            stream.write(f"matrix={json.dumps(matrix, separators=(',', ':'))}\n")
            stream.write(f"baseline={json.dumps(baseline, separators=(',', ':'))}\n")
            builds = {"include": baseline["include"] + matrix["include"]}
            stream.write(f"build_matrix={json.dumps(builds, separators=(',', ':'))}\n")
    print(json.dumps(matrix))


if __name__ == "__main__":
    main()
