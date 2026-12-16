"""Exercise the Windows GPU step's judge of the Direct3D 12 debug layer's messages on SDL's own log lines."""

import io
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
import sys
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "build/ci/windows"))
import d3d12_messages  # noqa: E402

WARP = "Microsoft Basic Render Driver"
# SDL 3.4's lines, as SDL_LOGGING=gpu=info prints them on Windows (the priority prefix, then the message).
ADAPTER = f"INFO: D3D12 Adapter: {WARP}"
LAYER_ON = "INFO: Validation layers enabled, expect debug level performance!"
CONTROL = ("WARNING: D3D12 WARNING: ID3D12CommandList::ClearDepthStencilView: The clear values do not match those "
           "passed to resource creation. [ RESOURCE_MANIPULATION WARNING #821: "
           "CLEARDEPTHSTENCILVIEW_MISMATCHINGCLEARVALUE] [RESOURCE_MANIPULATION WARNING #821]")
LINKAGE = ("ERROR: D3D12 ERROR: ID3D12Device::CreateGraphicsPipelineState: Vertex Shader - Pixel Shader linkage "
           "error: Signatures between stages are incompatible. [STATE_CREATION ERROR #660]")
CORRUPTION = "ERROR: D3D12 ERROR: something broke [EXECUTION CORRUPTION #5]"
OTHER_WARNING = "WARNING: D3D12 WARNING: unused [STATE_SETTING WARNING #1328]"
CUT = "[This part of the test output was removed since it exceeds the threshold of 1024 bytes]"


def junit(cases):
    body = "".join(f'<testcase name="{name}" status="run"><system-out>{escape(chr(10).join(lines))}</system-out>'
                   f"</testcase>" for name, lines in cases)
    return f'<?xml version="1.0" encoding="UTF-8"?>\n<testsuite name="gpu">{body}</testsuite>\n'


class JudgeTests(unittest.TestCase):
    def run_judge(self, text):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "gpu-tests.xml"
            path.write_text(text, encoding="utf-8")
            sys.argv = ["d3d12_messages.py", "--junit", str(path), "--adapter", WARP]
            out = io.StringIO()
            with redirect_stdout(out):
                code = d3d12_messages.main()
        return code, out.getvalue()

    def test_a_clean_run_with_the_control_on_warp_passes(self):
        code, report = self.run_judge(junit([("sdl_gpu.hdr", [ADAPTER, LAYER_ON, CONTROL]),
                                             ("object_connect.main", [ADAPTER, LAYER_ON, OTHER_WARNING])]))
        self.assertEqual(code, 0, report)
        self.assertIn("verdict: PASS", report)
        self.assertIn("#821 x1, #1328 x1", report)
        self.assertIn("in their own output (their ERROR 0 rests on the other tests' control): object_connect.main", report)

    def test_errors_and_corruption_fail_and_are_listed(self):
        for line in (LINKAGE, CORRUPTION):
            with self.subTest(line=line):
                code, report = self.run_judge(junit([("sdl_gpu.hdr", [ADAPTER, LAYER_ON, CONTROL, line])]))
                self.assertEqual(code, 1, report)
                self.assertIn("1 D3D12 ERROR lines", report)
                self.assertIn(f"  {line}", report)

    def test_an_error_prefix_without_the_tail_still_fails(self):
        code, report = self.run_judge(junit([("sdl_gpu.hdr", [ADAPTER, CONTROL, "ERROR: D3D12 ERROR: no tail"])]))
        self.assertEqual(code, 1, report)

    def test_without_the_control_the_run_is_not_judged_clean(self):
        code, report = self.run_judge(junit([("sdl_gpu.hdr", [ADAPTER, LAYER_ON, OTHER_WARNING])]))
        self.assertEqual(code, 1, report)
        self.assertIn("no #821 warning", report)

    def test_another_adapter_or_no_device_fails(self):
        code, report = self.run_judge(junit([("sdl_gpu.hdr", ["INFO: D3D12 Adapter: NVIDIA GeForce GTX 1060", CONTROL])]))
        self.assertEqual(code, 1, report)
        self.assertIn("other adapters than Microsoft Basic Render Driver: NVIDIA GeForce GTX 1060", report)
        code, report = self.run_judge(junit([("sdl_gpu.hdr", [CONTROL])]))
        self.assertEqual(code, 1, report)
        self.assertIn("no D3D12 Adapter line", report)

    def test_output_cut_by_ctest_fails(self):
        code, report = self.run_judge(junit([("sdl_gpu.hdr", [ADAPTER, LAYER_ON, CONTROL, CUT])]))
        self.assertEqual(code, 1, report)
        self.assertIn("CTest cut the output of sdl_gpu.hdr", report)

    def test_a_device_without_the_layer_fails_and_is_named(self):
        code, report = self.run_judge(junit([("sdl_gpu.hdr", [ADAPTER, LAYER_ON, CONTROL]),
                                             ("object_connect.main", [ADAPTER, LAYER_ON, ADAPTER])]))
        self.assertEqual(code, 1, report)
        self.assertIn("devices made without the debug layer: object_connect.main (1 of 2)", report)
        self.assertIn("without the debug layer (their errors are not forwarded): object_connect.main (1 of 2)", report)

    def test_every_device_with_the_layer_passes(self):
        code, report = self.run_judge(junit([("sdl_gpu.hdr", [ADAPTER, LAYER_ON, CONTROL]),
                                             ("object_connect.main", [ADAPTER, LAYER_ON, ADAPTER, LAYER_ON])]))
        self.assertEqual(code, 0, report)
        self.assertIn("without the debug layer (their errors are not forwarded): none", report)

    def test_a_missing_or_empty_file_is_no_result(self):
        sys.argv = ["d3d12_messages.py", "--junit", str(ROOT / "no-such-gpu-tests.xml"), "--adapter", WARP]
        with redirect_stdout(io.StringIO()):
            self.assertEqual(d3d12_messages.main(), 2)
        code, _ = self.run_judge(junit([]))
        self.assertEqual(code, 2)


if __name__ == "__main__":
    unittest.main()
