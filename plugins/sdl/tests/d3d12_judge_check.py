"""The judge of the Windows GPU tests (build/ci/windows/d3d12_messages.py) reads SDL's lines written through Base::Log
as it reads SDL's own: a clean run passes; an error, or a device made without the debug layer, still fails."""
import subprocess
import sys
import tempfile
from pathlib import Path
from xml.sax.saxutils import escape

tests, judge = sys.argv[1:]
printed = subprocess.run([tests, "--no-skip", "--test-case=log_d3d12:*"], capture_output=True, text=True, check=True).stderr
lines = printed.splitlines()
clean = [line for line in lines if "D3D12 ERROR" not in line]
without_layer = list(clean)
without_layer.remove("[sdl.gpu] info: Validation layers enabled, expect debug level performance!")

for name, output, code, expected in (("clean", clean, 0, "#821 x3"),
                                     ("an error", lines, 1, "FAIL: 1 D3D12 ERROR lines"),
                                     ("a device without the layer", without_layer, 1, "the layer (1 of 12)")):
    with tempfile.TemporaryDirectory() as directory:
        junit = Path(directory) / "gpu-tests.xml"
        junit.write_text(f'<testsuite><testcase name="{name}"><system-out>{escape(chr(10).join(output))}</system-out></testcase>'
                         "</testsuite>", encoding="utf-8")
        run = subprocess.run([sys.executable, "-B", judge, "--junit", str(junit), "--adapter", "Microsoft Basic Render Driver"],
                             capture_output=True, text=True)
    if run.returncode != code or expected not in run.stdout:
        sys.exit(f"[sdl-log-judge] {name}: exit {run.returncode}, expected {code} and '{expected}'\n{printed}\n{run.stdout}{run.stderr}")
print("[sdl-log-judge] 3 of 3 runs judged as expected")
