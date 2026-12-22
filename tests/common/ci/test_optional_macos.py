"""macOS is an optional CI platform: no required check, package or release train waits for it."""

import json
from pathlib import Path
import subprocess
import sys
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
for folder in ("build", "build/ci/common", "build/acceptance/common"):
    sys.path.insert(0, str(ROOT / folder))
from workspace import TemporaryDirectory  # noqa: E402
import ci_scope  # noqa: E402
import product_registry  # noqa: E402
from release_channels import derive_trains  # noqa: E402
from test_workflow_gates import WORKFLOWS, job_block, step_using, step_with, top_level_block  # noqa: E402

# Written out, never derived from the constant under test: a platform that
# leaves or joins the required ones must change this file too.
REQUIRED = ["windows-x64", "linux-x64"]
OPTIONAL = ["macos-arm64"]
L1_WORKFLOW = "uses: ./.github/workflows/l1.yml"


def entries(block: str) -> list[str]:
    """The lines of a YAML block without blanks and comments."""
    return [line.strip() for line in block.splitlines() if line.strip() and not line.strip().startswith("#")]


class PlatformSelectionTests(unittest.TestCase):
    def test_the_merge_gate_and_the_packages_have_exactly_the_required_platforms(self):
        self.assertEqual([row["platform"] for row in ci_scope.platform_matrix()["include"]], REQUIRED)
        self.assertEqual(sorted({platform for _, platform in product_registry.release_products()}), sorted(REQUIRED))
        for train in derive_trains(product_registry.export_registry()).values():
            with self.subTest(train=train.id):
                self.assertLessEqual(set(train.platforms), set(REQUIRED))
        self.assertEqual(sorted(derive_trains([])["tools"].platforms), sorted(REQUIRED))

    def test_an_optional_row_never_decides_whether_l1_is_reused(self):
        def run(platform, conclusion):
            return {"name": f"L1 / {platform}", "status": "completed", "conclusion": conclusion,
                    "app": {"slug": "github-actions"}}
        platforms = [row["platform"] for row in ci_scope.platform_matrix()["include"]]
        required = [run(platform, "success") for platform in REQUIRED]
        for conclusion in ("failure", "cancelled", "success"):
            runs = required + [run(OPTIONAL[0], conclusion)]
            self.assertTrue(ci_scope.l1_rows_passed({"total_count": len(runs), "check_runs": runs}, platforms))
        for missing in range(len(REQUIRED)):
            runs = required[:missing] + required[missing + 1:] + [run(OPTIONAL[0], "success")]
            self.assertFalse(ci_scope.l1_rows_passed({"total_count": len(runs), "check_runs": runs}, platforms))

    def test_the_optional_rows_are_the_toolchains_no_required_check_runs(self):
        with TemporaryDirectory() as temporary:
            output = Path(temporary) / "outputs.txt"
            result = subprocess.run([sys.executable, str(ROOT / "build/ci/common/product_registry.py"), "--optional",
                                     "--output", str(output)], capture_output=True, text=True, timeout=30, check=False)
            self.assertEqual(result.returncode, 0, result.stderr)
            name, value = output.read_text(encoding="utf-8").strip().split("=", 1)
        self.assertEqual(name, "platforms")
        rows = json.loads(value)["include"]
        self.assertEqual([row["platform"] for row in rows], OPTIONAL)
        self.assertEqual(rows, [dict(platform=platform, **product_registry.TOOLCHAINS[platform]) for platform in OPTIONAL])

    def test_no_optional_platform_left_is_an_error_that_names_the_workflow_to_delete(self):
        # Every platform required again and the optional workflow forgotten:
        # an empty matrix would only fail without a reason.
        with mock.patch.object(product_registry, "RELEASE_PLATFORMS", tuple(product_registry.TOOLCHAINS)), \
                self.assertRaisesRegex(ValueError, r"macos\.yml"):
            product_registry.optional_matrix()


class OptionalWorkflowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.macos = (WORKFLOWS / "macos.yml").read_text(encoding="utf-8")
        cls.required = (WORKFLOWS / "cross-platform.yml").read_text(encoding="utf-8")

    def test_only_master_code_pushes_and_manual_runs_start_it(self):
        self.assertEqual(entries(top_level_block(self.macos, "on")),
                         ["push:", "branches: [master]",
                          "paths-ignore: [" + ", ".join(f"'{root}**'" for root in ci_scope.DOCUMENTATION_ROOTS) + "]",
                          "workflow_dispatch:"])

    def test_one_run_at_a_time_and_a_newer_one_replaces_it(self):
        # A fixed group: a ref or run id in it would let runs pile up again.
        self.assertEqual(entries(top_level_block(self.macos, "concurrency")),
                         ["group: gyo-macos-optional", "cancel-in-progress: true"])

    def test_it_runs_the_l1_steps_of_the_optional_rows_and_writes_nothing(self):
        self.assertEqual(entries(top_level_block(self.macos, "permissions")), ["contents: read"])
        self.assertEqual(self.macos.count("permissions:"), 1)
        select = job_block(self.macos, "select")
        self.assertIn("ref: ${{ github.sha }}", step_using(select, "actions/checkout"))
        step = step_with(select, "id: rows")
        self.assertIn('run: python build/ci/common/product_registry.py --optional --output "$GITHUB_OUTPUT"', step)
        self.assertIn("platforms: ${{ steps.rows.outputs.platforms }}", select)
        self.assertEqual(entries(job_block(self.macos, "macos")),
                         ["name: macOS", "needs: select", L1_WORKFLOW, "with:",
                          "platforms: ${{ needs.select.outputs.platforms }}"])
        # A failure shows red: nothing softens it.
        self.assertNotIn("continue-on-error", self.macos)

    def test_no_required_or_publishing_workflow_knows_the_optional_rows(self):
        names = sorted(path.name for path in WORKFLOWS.glob("*.yml") if path.name != "macos.yml")
        self.assertIn("cross-platform.yml", names)
        for name in names:
            with self.subTest(workflow=name):
                text = "\n".join(entries((WORKFLOWS / name).read_text(encoding="utf-8")))
                self.assertNotRegex(text, r"macos\.yml|--optional|workflow_run")

    def test_the_merge_gate_calls_the_same_steps_under_the_l1_check_names(self):
        # GitHub names a called job "<caller name> / <called name>": the reuse
        # check and the dispatch report look for "L1 / <platform>".
        self.assertEqual(entries(job_block(self.required, "l1")),
                         ["name: L1", "needs: scope", "if: needs.scope.outputs.run_l1 == 'true'", L1_WORKFLOW, "with:",
                          "platforms: ${{ needs.scope.outputs.platforms }}"])
        called = (WORKFLOWS / "l1.yml").read_text(encoding="utf-8")
        self.assertEqual(entries(top_level_block(called, "on"))[:3], ["workflow_call:", "inputs:", "platforms:"])
        rows = job_block(called, "rows")
        self.assertRegex(rows, r"(?m)^    name: \$\{\{ matrix\.platform \}\}$")
        self.assertIn("matrix: ${{ fromJSON(inputs.platforms) }}", rows)
        self.assertNotRegex(rows, r"(?m)^    (if|needs|continue-on-error):")


if __name__ == "__main__":
    unittest.main()
