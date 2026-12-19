"""sdl_gpu.shader_content (label shader): a game shader goes through the content pipeline with the processor sdl_gpu
registers (render-pipeline declaration 18.3 point 1; asset.zh-Hant.md section 10). The processor tables are the ones the
build layer makes for a product carrying sdl_gpu, and for one carrying no shader processor (tests/CMakeLists.txt).

  shader_content_check.py --assembler <assemble_runtime.py> --assets <root> --processors <table> --required-only <table> --work <dir>

Prints "[gc-...]" tags for what failed and exits 1, or exits 0.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

parser = argparse.ArgumentParser()
for option in ("--assembler", "--assets", "--processors", "--required-only", "--work"):
    parser.add_argument(option, required=True)
args = parser.parse_args()
work = Path(args.work)
shutil.rmtree(work, ignore_errors=True)
failures = []


def check(condition, tag, detail=""):
    if not condition:
        failures.append(f"{tag} {detail}")


def assemble(table, name):
    return subprocess.run([sys.executable, "-B", args.assembler, "--product", "shadertest", "--stage", str(work / name),
                           "--assets", args.assets, "--processors", table, "--cache", str(work / (name + "-cache"))],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=600)


table = json.loads(Path(args.processors).read_text(encoding="utf-8"))
rows = [row for row in table["processors"] if row["name"] == "sdl_gpu.shader"]
check(len(rows) == 1 and rows[0]["type"] == "shader" and rows[0]["from"] == "hlsl" and rows[0]["to"] == "shader",
      "[gc-registered]", "sdl_gpu registers shader/hlsl -> shader")
check({"type": "shader", "from": "hlsl"} in table["required"], "[gc-required]", "render requires shader/hlsl to be processed")

done = assemble(args.processors, "stage")
check(done.returncode == 0, "[gc-assembled]", done.stdout)
if done.returncode == 0:
    root = work / "stage" / "bin" / "assets" / "shadertest"
    catalog = json.loads((root / "catalog.json").read_text(encoding="utf-8"))
    entries = {entry["id"]: entry for entry in catalog["assets"]}
    shader = entries.get("test.shader.tint", {})
    check(shader.get("format") == "shader" and "settings" not in shader, "[gc-deployed-entry]",
          f"the deployed entry has format shader and no settings: {shader}")
    deployed = root / shader.get("path", "missing")
    check(deployed.is_file() and deployed.read_bytes()[:8] == b"GYOSHADR", "[gc-deployed-file]", "the deployed file is render's shader file")
    check(entries.get("test.text", {}).get("path") == "readme.txt" and (root / "readme.txt").is_file(), "[gc-copied]",
          "an entry of no processor is deployed as it is")
    records = list((work / "stage-cache").rglob("record.json"))
    dependencies = [str(entry) for record in records for entry in json.loads(record.read_text(encoding="utf-8")).get("dependencies", [])]
    check(any("Mesh3D.hlsli" in entry for entry in dependencies), "[gc-dependencies]",
          f"the include the shader read is a dependency of its processing: {dependencies}")

refused = assemble(args.required_only, "refused")
check(refused.returncode != 0 and "test.shader.tint" in refused.stdout, "[gc-no-processor]",
      f"a product carrying no shader processor does not deploy the HLSL: {refused.stdout}")

for failure in failures:
    print(failure)
sys.exit(1 if failures else 0)
