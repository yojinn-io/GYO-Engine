"""Exercise the CI and release workflows' actual gates without GitHub API calls."""

import csv
import fnmatch
import itertools
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import textwrap
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[3]
WORKFLOWS = ROOT / ".github" / "workflows"
sys.path.insert(0, str(ROOT / "build/ci/common"))
from go_checks import SERVICE_RECORD_NAME  # noqa: E402
from plugin_removal import PRODUCT_KINDS  # noqa: E402
from release_channels import TRIAL_LABEL  # noqa: E402

SNAPSHOT_CONDITION = ("github.event_name == 'push' && github.ref == format('refs/heads/{0}', "
                      "github.event.repository.default_branch) && !github.event.repository.fork")
NATIVE_SETUP = ROOT / ".github" / "actions" / "native-setup" / "action.yml"
HOST_TOOLS_DEFINE = r'''"-DGYO_SHADER_HOST_BUILD_DIR=$($env:GITHUB_WORKSPACE.Replace('\', '/'))/$env:GYO_HOST_TOOLS"'''


def job_block(workflow: str, name: str) -> str:
    """Read one top-level job, not a general-purpose YAML parser."""
    match = re.search(rf"(?m)^  {re.escape(name)}:\s*$", workflow)
    if match is None:
        raise AssertionError(f"Required workflow job is missing: {name}")
    tail = workflow[match.end():]
    next_job = re.search(r"(?m)^  [A-Za-z_][A-Za-z0-9_-]*:\s*$", tail)
    return tail[:next_job.start()] if next_job else tail


def top_level_block(document: str, key: str) -> str:
    """Read one top-level mapping, not a general-purpose YAML parser."""
    match = re.search(rf"(?m)^{re.escape(key)}:\s*$", document)
    if match is None:
        raise AssertionError(f"Required top-level key is missing: {key}")
    tail = document[match.end():]
    following = re.search(r"(?m)^[A-Za-z_][A-Za-z0-9_-]*:", tail)
    return tail[:following.start()] if following else tail


def permission_blocks(workflow: str) -> dict[str, dict[str, str] | str]:
    """Every permissions key of a workflow, keyed "workflow" or by job name.

    A scalar value (write-all, read-all, {}) is returned as a string; a
    mapping as {scope: access}. Any permissions key that is neither top-level
    nor job-level fails, so no block escapes the policy check.
    """
    lines = workflow.splitlines()
    blocks = {}
    job = None
    for index, line in enumerate(lines):
        if heading := re.fullmatch(r"  ([A-Za-z_][A-Za-z0-9_-]*):\s*", line):
            job = heading.group(1)
        entry = re.fullmatch(r"( *)permissions:\s*(.*?)\s*", line)
        if entry is None:
            continue
        indent, value = len(entry.group(1)), entry.group(2)
        if indent == 0:
            location = "workflow"
        elif indent == 4 and job is not None:
            location = job
        else:
            raise AssertionError(f"Unexpected permissions key at line {index + 1}: {line!r}")
        if location in blocks:
            raise AssertionError(f"Duplicate permissions for {location}")
        if value and not value.startswith("#"):
            blocks[location] = value
            continue
        scopes = {}
        for scope_line in lines[index + 1:]:
            if not scope_line.strip() or scope_line.strip().startswith("#"):
                continue
            scope = re.fullmatch(rf"{' ' * (indent + 2)}([a-z-]+):\s*([a-z]+)\s*(?:#.*)?", scope_line)
            if scope is None:
                if len(scope_line) - len(scope_line.lstrip()) > indent:
                    raise AssertionError(f"Unparsed permissions entry: {scope_line!r}")
                break
            scopes[scope.group(1)] = scope.group(2)
        blocks[location] = scopes
    return blocks


def steps_of(job: str, indent: int = 6) -> list[str]:
    """Split workflow job steps (6 spaces) or composite action steps (4)."""
    return re.split(rf"(?m)^{' ' * indent}- ", job)


def step_with(job: str, marker: str, indent: int = 6) -> str:
    matches = [step for step in steps_of(job, indent) if marker in step]
    if len(matches) != 1:
        raise AssertionError(f"Expected exactly one workflow step containing {marker!r}, found {len(matches)}")
    return matches[0]


def run_script(step: str) -> str:
    match = re.search(r"(?m)^        run: \|\s*$", step)
    if match is None:
        raise AssertionError("Workflow step has no executable block")
    # The block ends at the first non-blank line indented like a step key or
    # less, such as a comment introducing the next step.
    lines = []
    for line in step[match.end():].splitlines()[1:]:
        if line.strip() and not line.startswith(" " * 10):
            break
        lines.append(line)
    return textwrap.dedent("\n".join(lines)).strip()


def env_block(block: str, indent: int) -> dict[str, str]:
    """Read one env mapping at the given indent, not a general-purpose YAML parser."""
    match = re.search(rf"(?m)^{' ' * indent}env:\s*$", block)
    if match is None:
        raise AssertionError("Required env block is missing")
    values = {}
    for line in block[match.end():].splitlines()[1:]:
        entry = re.fullmatch(rf"{' ' * (indent + 2)}([A-Z_][A-Z0-9_]*): (.+)", line)
        if entry is None:
            break
        values[entry.group(1)] = entry.group(2)
    return values


PROPAGATE = "if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }"
# Configure commands run through the retry of failed dependency downloads.
DOWNLOAD_RETRY = "python build/ci/common/download_retry.py "


def assert_native_commands_propagate(case: unittest.TestCase, script: str):
    """Every cmake/ctest line in a pwsh step must be followed by exit propagation."""
    lines = script.splitlines()
    commands = [index for index, line in enumerate(lines)
                if re.match(rf"(?:{re.escape(DOWNLOAD_RETRY)})?(cmake|ctest) ", line)]
    case.assertTrue(commands, script)
    for index in commands:
        case.assertLess(index + 1, len(lines), script)
        case.assertEqual(lines[index + 1], PROPAGATE, script)
    case.assertNotRegex(script, r"exit 0|\|\| true|continue-on-error")


def step_using(job: str, action: str) -> str:
    for step in re.split(r"(?m)^      - ", job):
        if re.search(rf"uses: {re.escape(action)}@", step):
            return step
    raise AssertionError(f"Required workflow action is missing: {action}")


def cmake_sources() -> dict[str, str]:
    """Every CMake file of the checkout outside vendored code, as {repository path: text}.

    The files are found, not listed, so a check over them covers a CMake project that is added or comes back.
    Git names them (tracked files and new files it does not ignore), so build output and local evidence stay out.
    """
    listing = subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z", "--",
                              "CMakeLists.txt", "*/CMakeLists.txt", "*.cmake"],
                             cwd=ROOT, capture_output=True, text=True, encoding="utf-8", timeout=60, check=True)
    names = sorted({name for name in listing.stdout.split("\0") if name and not name.startswith("third_party/")})
    return {name: (ROOT / name).read_text(encoding="utf-8", errors="replace")
            for name in names if (ROOT / name).is_file()}


def find_bash() -> str | None:
    candidates = []
    if os.name == "nt":
        # Windows' system32/bash.exe is a WSL launcher, not a native Bash.
        git = shutil.which("git")
        if git:
            git_dir = Path(git).resolve().parent
            candidates.extend((git_dir / "bash.exe", git_dir.parent / "bin" / "bash.exe"))
        candidates.append(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/bin/bash.exe")
    elif bash := shutil.which("bash"):
        candidates.append(Path(bash))
    for candidate in candidates:
        if not candidate.is_file():
            continue
        try:
            result = subprocess.run([str(candidate), "--version"], capture_output=True,
                                    text=True, timeout=10, check=False)
        except (OSError, subprocess.TimeoutExpired):
            continue
        if result.returncode == 0 and "GNU bash" in result.stdout:
            return str(candidate)
    return None


class WorkflowGateTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.quick = (WORKFLOWS / "cross-platform.yml").read_text(encoding="utf-8")
        # The L1 steps, called by cross-platform.yml and by the optional macOS workflow.
        cls.l1_workflow = (WORKFLOWS / "l1.yml").read_text(encoding="utf-8")
        cls.l1 = job_block(cls.l1_workflow, "rows")
        cls.release = (WORKFLOWS / "prepare-release.yml").read_text(encoding="utf-8")
        cls.shared = (WORKFLOWS / "build-and-validate.yml").read_text(encoding="utf-8")
        cls.trial = (WORKFLOWS / "package-trial.yml").read_text(encoding="utf-8")
        cls.setup = NATIVE_SETUP.read_text(encoding="utf-8")

    def test_actual_final_gate_rejects_failed_skipped_and_cancelled_jobs(self):
        bash = find_bash()
        if bash is None:
            if os.name == "nt":
                self.skipTest("Native Git Bash cannot execute in this Windows environment")
            self.fail("Bash is required by the Ubuntu CI acceptance gate")
        gate = job_block(self.shared, "validation")
        self.assertRegex(gate, r"(?m)^    needs: \[prepare, native\]$")
        self.assertRegex(gate, r"(?m)^    if: always\(\)$")
        runs = list(re.finditer(r"(?m)^        run: \|\s*$", gate))
        self.assertEqual(len(runs), 1, "The final validation job must have one executable policy block")
        script = textwrap.dedent(gate[runs[0].end():]).strip()
        self.assertTrue(script, "The final gate must execute a real policy")
        for prepare, native in itertools.product(("success", "failure", "skipped", "cancelled"), repeat=2):
            with self.subTest(prepare=prepare, native=native):
                environment = dict(os.environ, PREPARE_RESULT=prepare, NATIVE_RESULT=native,
                                   GITHUB_STEP_SUMMARY="/dev/null")
                result = subprocess.run([bash, "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", script],
                                        env=environment, text=True, capture_output=True, timeout=10, check=False)
                self.assertEqual(result.returncode == 0, prepare == native == "success",
                                 result.stdout + result.stderr)

    def test_only_release_draft_and_snapshot_jobs_can_write_repository_contents(self):
        # Every permissions key of every workflow, exactly: contents is the only
        # repository scope ever written; pull-requests: read and, for the CI
        # scope, checks: read are the only extra read scopes. The manual-run
        # report alone writes statuses and pull request comments.
        read, pull_requests = {"contents": "read"}, {"contents": "read", "pull-requests": "read"}
        report = {"actions": "read", "statuses": "write", "pull-requests": "write"}
        expected = {
            "cross-platform.yml": {"workflow": read, "scope": {**pull_requests, "checks": "read"},
                                   "dispatch_report": report, "snapshot": {"contents": "write"}},
            "prepare-release.yml": {"workflow": read, "draft": {"contents": "write"}},
            "build-and-validate.yml": {"workflow": read},
            "l1.yml": {"workflow": read},
            "macos.yml": {"workflow": read},
            "package-trial.yml": {"workflow": read, "select": pull_requests},
        }
        self.assertEqual(sorted(path.name for path in WORKFLOWS.glob("*.yml")), sorted(expected))
        for name, blocks in expected.items():
            workflow = (WORKFLOWS / name).read_text(encoding="utf-8")
            with self.subTest(workflow=name):
                self.assertEqual(permission_blocks(workflow), blocks)
                self.assertNotRegex(workflow, r"write-all|read-all")
        dispatch_report = job_block(self.quick, "dispatch_report")
        for workflow in (self.quick.replace(dispatch_report, ""), self.trial):
            self.assertNotRegex(workflow, r"pull-requests:\s*write|statuses:\s*write|actions:\s*write")
        self.assertNotRegex(dispatch_report, r"contents:|actions:\s*write")
        self.assertNotRegex(self.shared + self.trial, r"contents:\s*write")
        snapshot = job_block(self.quick, "snapshot")
        self.assertRegex(snapshot, r"(?m)^    permissions:\n      contents: write\n    strategy:$")
        self.assertNotRegex(self.quick.replace(snapshot, ""), r"contents:\s*write")
        self.assertNotRegex(snapshot, r"continue-on-error:\s*true|always\(\)|failure\(\)|cancelled\(\)")
        draft = job_block(self.release, "draft")
        self.assertRegex(draft, r"(?m)^    needs: \[prepare, build\]$")
        # No always()/failure()/cancelled() override may bypass GitHub's
        # implicit success() gate on the complete reusable build job.
        condition = re.search(r"(?m)^    if:\s*(.+)$", draft)
        if condition:
            self.assertIn(condition.group(1).strip(), ("success()", "${{ success() }}"))
        self.assertRegex(draft, r"permissions:\s*\n      contents: write")
        self.assertNotRegex(self.release.replace(draft, ""), r"contents:\s*write")
        self.assertNotRegex(draft, r"continue-on-error:\s*true")
        native = job_block(self.shared, "native")
        self.assertRegex(native, r"fail-fast:\s*false")
        self.assertNotRegex(native, r"continue-on-error:\s*true")

    def test_release_build_and_upload_share_captured_commit_and_current_run(self):
        prepare = job_block(self.release, "prepare")
        build = job_block(self.release, "build")
        draft = job_block(self.release, "draft")
        self.assertIn("ref: ${{ github.sha }}", step_using(prepare, "actions/checkout"))
        self.assertIn("source_commit: ${{ needs.prepare.outputs.commit }}", build)
        self.assertIn("profile: release", build)
        # A train builds the toolchain baseline plus only its own product.
        self.assertIn("product: ${{ needs.prepare.outputs.product }}", build)
        for output in ("tag", "commit", "prerelease", "train", "product"):
            self.assertIn(f"{output}: ${{{{ steps.source.outputs.{output} }}}}", prepare)
        self.assertIn("ref: ${{ needs.prepare.outputs.commit }}", step_using(draft, "actions/checkout"))
        self.assertIn("SOURCE_COMMIT: ${{ needs.prepare.outputs.commit }}", draft)
        native = job_block(self.shared, "native")
        self.assertIn("ref: ${{ inputs.source_commit }}", step_using(native, "actions/checkout"))
        self.assertIn("SOURCE_COMMIT: ${{ inputs.source_commit }}", native)
        upload = step_using(native, "actions/upload-artifact")
        self.assertIn("name: gyo-package-${{ matrix.product }}-${{ matrix.platform }}", upload)
        downloads = [step for step in steps_of(draft) if "uses: actions/download-artifact@" in step]
        self.assertEqual([re.search(r"(?m)^          pattern: (.+)$", step).group(1) for step in downloads],
                         ["gyo-package-${{ needs.prepare.outputs.product }}-*",
                          "gyo-service-${{ needs.prepare.outputs.product }}"])
        for download in downloads:
            self.assertNotRegex(download, r"(?m)^\s*(run-id|repository|github-token):")
            self.assertIn("merge-multiple: true", download)
        command = run_script(step_with(draft, "id: draft"))
        self.assertIn('--train "$RELEASE_TRAIN"', command)
        self.assertIn("--service-directory release-services", command)
        self.assertIn("RELEASE_TRAIN: ${{ needs.prepare.outputs.train }}", draft)

    def test_release_form_selects_one_train_and_serializes_each_train_version(self):
        dispatch = top_level_block(self.release, "on")
        for name in ("train", "version", "prerelease"):
            self.assertRegex(dispatch, rf"(?m)^      {name}:$")
        self.assertRegex(dispatch, r"(?m)^      train:\n        description: .+\n        required: true\n        type: string$")
        group = re.search(r"(?m)^  group:\s*(.+)$", top_level_block(self.release, "concurrency")).group(1)
        self.assertEqual(group, "gyo-prepare-release-${{ inputs.train }}-${{ inputs.version }}")
        self.assertRegex(top_level_block(self.release, "concurrency"), r"(?m)^  cancel-in-progress: false$")
        # The shared workflow keeps building every product unless a train narrows it.
        shared_inputs = top_level_block(self.shared, "on")
        self.assertRegex(shared_inputs, r"(?m)^      product:\n        description: .+\n        required: false\n        default: ''\n        type: string$")
        registry = step_with(job_block(self.shared, "prepare"), "id: registry")
        self.assertIn('--product "$TRAIN_PRODUCT"', registry)
        self.assertIn("TRAIN_PRODUCT: ${{ inputs.product }}", registry)

    def test_release_form_carries_the_real_device_evidence_reference_to_the_draft(self):
        # Optional in the form: the helper decides from the train's declared
        # items whether a reference is required, so tools never need one.
        dispatch = top_level_block(self.release, "on")
        self.assertRegex(dispatch, r"(?m)^      l4_evidence:\n        description: .+\n        required: false\n"
                                   r"        default: ''\n        type: string$")
        prepare = job_block(self.release, "prepare")
        draft = job_block(self.release, "draft")
        # prepare reads the input from the event file and fails before any build.
        self.assertIn('--event-path "$GITHUB_EVENT_PATH"', run_script(step_with(prepare, "id: source")))
        self.assertIn("l4_evidence: ${{ steps.source.outputs.l4_evidence }}", prepare)
        record = step_with(prepare, "name: Record the release candidate")
        self.assertEqual({key: value for key, value in env_block(record, 8).items() if key.startswith("L4_")},
                         {"L4_ITEMS": "${{ steps.source.outputs.l4_items }}",
                          "L4_EVIDENCE": "${{ steps.source.outputs.l4_evidence }}"})
        step = step_with(draft, "id: draft")
        self.assertEqual(env_block(step, 8)["L4_EVIDENCE"], "${{ needs.prepare.outputs.l4_evidence }}")
        # The = form keeps a value starting with '-' from being read as an option.
        self.assertIn('--l4-evidence="$L4_EVIDENCE"', run_script(step))
        self.assertIn("real-device (L4)", run_script(step_with(draft, "name: Show the draft")))
        # Free text reaches scripts only through the environment, never as an expression.
        self.assertNotIn("${{ inputs.l4_evidence }}", self.release)
        for job in (prepare, draft):
            for item in steps_of(job):
                if re.search(r"(?m)^        run: \|", item):
                    self.assertNotIn("l4_evidence }}", run_script(item))
        # Snapshots never carry real-device evidence.
        self.assertNotIn("l4", job_block(self.quick, "snapshot").lower())

    def test_workflow_commands_match_the_release_helper_cli(self):
        # Ask the real CLI parser, without entering any network/mutation path.
        for command, required_options in (
            ("prepare", ("--event-path", "--event-name", "--commit", "--ref", "--output")),
            ("draft", ("--train", "--tag", "--commit", "--prerelease", "--package-directory",
                       "--service-directory", "--l4-evidence", "--output")),
            ("snapshot", ("--train", "--commit", "--package-directory", "--service-directory", "--output")),
        ):
            with self.subTest(command=command):
                result = subprocess.run([sys.executable, str(ROOT / "build/ci/common/release_pipeline.py"),
                                         command, "--help"], text=True, capture_output=True,
                                        timeout=10, check=False)
                self.assertEqual(result.returncode, 0, result.stderr)
                for option in required_options:
                    self.assertIn(option, result.stdout)

    def test_shader_work_is_gated_by_current_build_graph(self):
        native = job_block(self.shared, "native")
        self.assertIn('gyo-build.json" -Raw | ConvertFrom-Json', native)
        steps = re.split(r"(?m)^      - ", native)
        for marker, field in (("xcrun -sdk macosx metal -v", "has_shader_tools"),
                              ("uses: actions/cache@", "has_shader_tools"),
                              ('ctest --test-dir "$env:GYO_HOST_TOOLS"', "has_shader_tools")):
            step = next(step for step in steps if marker in step)
            self.assertIn(f"steps.configure.outputs.{field} == 'true'", step)
            self.assertNotIn("exit 0", step)

    def test_shader_tool_cache_key_hashes_the_tool_sources_once_they_exist(self):
        # The host shader tools are cached between runs. While no CMake file
        # defines their target the cache step never runs (has_shader_tools is
        # false) and its key carries no source hash. Once a CMake file defines
        # the target, the key must hash the tool's sources, or a tool built
        # from older sources would be restored.
        definition = re.compile(
            r"\b(?:ExternalProject_Add|add_custom_target|add_executable)\(\s*gyo_shader_host_tools\b")
        defined = sorted(path for path, text in cmake_sources().items() if definition.search(text))
        if not defined:
            # Not a pass: there is no tool source to hash. The check resumes as soon as the target is defined.
            self.skipTest("no CMake file defines the gyo_shader_host_tools target: no shader tool source to hash")
        for name, job in (("native", job_block(self.shared, "native")), ("l1", self.l1)):
            with self.subTest(job=name):
                cache = step_with(job, "path: ${{ env.GYO_HOST_TOOLS }}")
                key = next(line for line in cache.splitlines() if line.strip().startswith("key: shader-tools-"))
                self.assertIn("hashFiles(", key, f"{defined} define the shader tool target")

    def test_every_platform_packages_toolchain_without_games(self):
        native = job_block(self.shared, "native")
        self.assertIn("GYO_SELECTED_TOOLS: ${{ join(matrix.tools, ';') }}", native)
        self.assertIn('"-DGYO_TOOLS=$env:GYO_SELECTED_TOOLS"', native)
        self.assertIn('"-DGYO_GAMES=$games"', native)
        self.assertIn("if: inputs.profile == 'release' || matrix.kind == 'toolchain'", native)
        for step in re.split(r"(?m)^      - ", native):
            if "cmake --install" in step or "python build/ci/common/archive_package.py" in step:
                self.assertNotIn("if: matrix.kind", step)

    def test_only_a_toolchain_row_without_tools_skips_its_package_and_says_so(self):
        native = job_block(self.shared, "native")
        plan = step_with(native, "id: package_plan")
        self.assertIn("shell: bash", plan)
        self.assertLess(native.index("id: package_plan"), native.index("id: package\n"))
        for marker in ("id: package\n", "id: package_validation", "id: smoke", "id: archive"):
            with self.subTest(step=marker):
                self.assertIn("        if: steps.package_plan.outputs.assemble == 'true'\n", step_with(native, marker))
        upload = step_with(native, "name: gyo-package-${{ matrix.product }}-${{ matrix.platform }}")
        self.assertIn("steps.archive.outcome == 'success'", upload)
        bash = find_bash()
        if bash is None:
            self.skipTest("Native Bash is unavailable")
        # The game rows learn from the configure step whether the game registered a product executable.
        self.assertIn("GYO_PRODUCT_EXECUTABLE: ${{ steps.configure.outputs.product_executable }}", plan)
        configure = step_with(native, "id: configure")
        self.assertIn('"product_executable=$((@($build.products) -contains $env:GYO_PRODUCT)', configure)
        script = run_script(plan)
        no_tool = "::notice::No release tool is selected for linux-x64"
        no_executable = "::notice::Game sample registers no product executable yet"
        for product, tools, executable, assemble, notice in (
                ("toolchain", "", "false", "false", no_tool), ("toolchain", "alpha:gui", "true", "true", None),
                ("toolchain", "alpha:gui;beta:cli", "true", "true", None),
                ("sample", "", "true", "true", None), ("sample", "", "false", "false", no_executable),
                ("sample", "", "", "false", no_executable)):
            with self.subTest(product=product, tools=tools, executable=executable), \
                    tempfile.TemporaryDirectory() as temporary:
                # A relative output path: Git Bash on Windows need not parse a drive path.
                output = Path(temporary) / "output"
                environment = dict(os.environ, GYO_PRODUCT=product, GYO_SELECTED_TOOLS=tools,
                                   GYO_PRODUCT_EXECUTABLE=executable, GYO_PACKAGE_PLATFORM="linux-x64",
                                   GITHUB_OUTPUT="output")
                result = subprocess.run([bash, "--noprofile", "--norc", "-e", "-c", script], cwd=temporary,
                                        env=environment, capture_output=True, text=True, timeout=10)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(output.read_text(), f"assemble={assemble}\n")
                # A skip is announced with its reason; an assembled row announces nothing.
                for message in (no_tool, no_executable):
                    self.assertEqual(message in result.stdout, message == notice)

    def test_registered_tools_have_no_build_switch_of_their_own_unless_none_is_registered(self):
        # Tools are selected only through GYO_TOOLS: no registered tool may come
        # back as its own GYO_BUILD_<TOOL> or GYO_<TOOL>_BUILD_GUI switch. The
        # names come from the registration data, so no tool is named here.
        native = job_block(self.shared, "native")
        with (ROOT / "config/tools.csv").open(encoding="utf-8", newline="") as rows:
            tools = [row["name"].upper() for row in csv.DictReader(rows)]
        if not tools:
            # Not a pass: there is nothing to verify. The check resumes as soon as a tool is registered.
            self.skipTest("no tool is registered in config/tools.csv: no tool build switch to look for")
        for tool in tools:
            self.assertNotRegex(native, rf"GYO_BUILD_{tool}\b|GYO_{tool}_BUILD_GUI\b")

    def test_real_game_copy_is_a_fatal_windows_release_baseline_check(self):
        native = job_block(self.shared, "native")
        step = next(step for step in re.split(r"(?m)^      - ", native)
                    if "python tests/common/ci/game_copy_integration.py" in step)
        self.assertIn("if: runner.os == 'Windows' && matrix.kind == 'toolchain' && inputs.profile == 'release'", step)
        self.assertIn('if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }', step)
        self.assertIn('--logs "build/target/_build/$env:PRESET/logs/game-copy"', step)
        self.assertNotIn("continue-on-error", step)
        upload = step_using(native, "actions/upload-artifact")
        self.assertNotIn("product-copy", upload)

    def test_toolchain_and_declared_product_gpu_checks_are_independent(self):
        native = job_block(self.shared, "native")
        step = next(step for step in re.split(r"(?m)^      - ", native)
                    if "id: gpu_smoke" in step)
        self.assertIn("HAS_PRODUCT_GPU: ${{ steps.package.outputs.has_gpu }}", step)
        self.assertIn('if [ "$HAS_PRODUCT_GPU" = true ]; then', step)
        # The step pipes its checks into tee: without pipefail a failed check would pass.
        self.assertIn("shell: bash", step)
        self.assertTrue(run_script(step).startswith("set -euo pipefail\n"), step)
        self.assertNotIn("continue-on-error", step)
        self.assertNotRegex(step, r"(?m)^\s*else\s*$")
        self.assertIn("--context", step)
        self.assertNotIn("--probe-directory", native)
        self.assertNotIn("GPU_SMOKE_SUITE", native)

    def test_actual_product_gpu_branch_runs_and_propagates_failure(self):
        bash = find_bash()
        if bash is None:
            self.skipTest("Native Bash is unavailable")
        native = job_block(self.shared, "native")
        step = next(step for step in re.split(r"(?m)^      - ", native) if "id: gpu_smoke" in step)
        start = step.index('          if [ "$HAS_PRODUCT_GPU" = true ]; then')
        script = textwrap.dedent(step[start:]).strip()
        # Run the workflow's actual branch with the external GPU process
        # substituted; the script and failure propagation are not duplicated.
        prefix = '''set -euo pipefail
xvfb-run() {
  case " $* " in
    *" python "*) printf 'product\\n' >> calls; return "$PRODUCT_STATUS" ;;
    *) return 99 ;;
  esac
}
'''
        for product in (0, 1):
            with self.subTest(product=product), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                (root / "build/target/_build/test/logs").mkdir(parents=True)
                environment = dict(os.environ, GYO_PRODUCT="sample", HAS_PRODUCT_GPU="true",
                    PRESET="test", GITHUB_WORKSPACE=".", GYO_PACKAGE_PLATFORM="linux-x64", GYO_BUILD_CONFIG="Release",
                    SOURCE_COMMIT="0" * 40, ACCEPTANCE_PROFILE="release", PRODUCT_STATUS=str(product))
                result = subprocess.run([bash, "--noprofile", "--norc", "-c", prefix + script],
                    cwd=root, env=environment, capture_output=True, text=True, timeout=10)
                self.assertEqual(result.returncode == 0, product == 0, result.stderr)
                self.assertEqual((root / "calls").read_text().splitlines(), ["product"])

    def test_git_does_not_take_the_private_animations_in(self):
        with tempfile.TemporaryDirectory() as folder:
            def git(*arguments, at=folder):
                return subprocess.run(["git", "-c", "core.excludesFile=", *arguments], cwd=at, capture_output=True, text=True,
                                      encoding="utf-8", timeout=60, check=True).stdout.splitlines()
            git("init", "--quiet")
            shutil.copy2(ROOT / ".gitignore", folder)
            for name in ("assets/private/sample/walk.fbx", "assets/sample/walk.fbx", "assets/sample/private/walk.fbx",
                         "build/target-private/sample/bin/assets/sample/walk.fbx"):
                path = Path(folder, name)
                path.parent.mkdir(parents=True)
                path.write_text("walk", encoding="utf-8")
            self.assertEqual(git("status", "--porcelain", "--untracked-files=all", "build"), [])
            public = ["assets/sample/private/walk.fbx", "assets/sample/walk.fbx"]
            for kind in ("a folder", "a clone", "a link"):
                with self.subTest(kind):
                    self.assertEqual(git("status", "--porcelain", "--untracked-files=all", "assets"), [f"?? {name}" for name in public])
                    git("add", "assets")
                    self.assertEqual(git("ls-files", "assets"), public)
                    git("rm", "--quiet", "--cached", "-r", "assets")
                    private = Path(folder, "assets/private")
                    if kind == "a folder":
                        git("init", "--quiet", at=private)
                    elif kind == "a clone" and os.name != "nt":  # there a link needs a right of its own
                        private.rename(Path(folder, ".git/elsewhere"))
                        private.symlink_to(Path(folder, ".git/elsewhere"), target_is_directory=True)

    def test_presets_separate_products_quality_and_engineering(self):
        document = json.loads((ROOT / "CMakePresets.json").read_text(encoding="utf-8"))
        presets = {preset["name"]: preset for preset in document["configurePresets"]}
        def cache(name):
            preset = presets[name]
            parents = preset.get("inherits", [])
            if isinstance(parents, str):
                parents = [parents]
            values = {}
            for parent in reversed(parents):
                values.update(cache(parent))
            values.update(preset.get("cacheVariables", {}))
            return values
        for name, expected in (("dev", ("OFF", "OFF")), ("private", ("OFF", "OFF")), ("test", ("ON", "OFF")),
                               ("core", ("ON", "OFF")), ("ci-windows", ("ON", "ON")),
                               ("ci-linux", ("ON", "ON")), ("ci-macos", ("ON", "ON")),
                               ("ci-macos-x64", ("ON", "ON"))):
            with self.subTest(preset=name):
                values = cache(name)
                self.assertEqual((values["BUILD_TESTING"], values["GYO_ENABLE_PACKAGING"]), expected)
        # Only what is played on the author's machine has the private animations, in an output no other build writes to.
        self.assertEqual([name for name in presets if "GYO_PRIVATE_ASSETS" in cache(name)], ["private"])
        self.assertEqual([name for name in presets if "GYO_OUTPUT_ROOT" in cache(name)], ["private"])
        # The folders that .gitignore has.
        self.assertEqual(cache("private")["GYO_PRIVATE_ASSETS"], "${sourceDir}/assets/private")
        self.assertEqual(cache("private")["GYO_OUTPUT_ROOT"], "${sourceDir}/build/target-private")
        for folder in (".github", "build/ci", "tests/common/mutation"):
            for path in (ROOT / folder).rglob("*"):
                if path.suffix in (".yml", ".yaml", ".py", ".sh", ".ps1", ".cmake", ".json"):
                    text = path.read_text(encoding="utf-8")
                    for name in ("GYO_PRIVATE_ASSETS", "target-private"):
                        self.assertNotIn(name, text, path)
                    self.assertNotRegex(text, r"""(?i)preset['"]?[\s:=,]+['"]?private\b""", path)
        # File watching (render-pipeline declaration 20, Q-B3-2): built for development (dev and what inherits it),
        # not in the core preset, which L1's OFF build uses.
        for name, expected in (("dev", "ON"), ("test", "ON"), ("ci-windows", "ON"), ("ci-linux", "ON"),
                               ("ci-macos", "ON"), ("ci-macos-x64", "ON"), ("core", "OFF")):
            with self.subTest(preset=name, variable="GYO_FILE_WATCH"):
                self.assertEqual(cache(name)["GYO_FILE_WATCH"], expected)
        tests = {preset["name"]: preset for preset in document["testPresets"]}
        self.assertNotIn("dev", tests)
        self.assertEqual(tests["test"]["configurePreset"], "test")
        for platform in ("windows", "linux", "macos", "macos-x64"):
            self.assertEqual(tests["ci-" + platform]["inherits"], "test")
        # Both macOS rows share one deployment target and differ only in the
        # target architecture; the host architecture never comes from a preset.
        self.assertEqual({name: (cache(name)["CMAKE_OSX_ARCHITECTURES"], cache(name)["CMAKE_OSX_DEPLOYMENT_TARGET"])
                          for name in ("ci-macos", "ci-macos-x64")},
                         {"ci-macos": ("arm64", "13.3"), "ci-macos-x64": ("x86_64", "13.3")})
        build_presets = {preset["name"]: preset["configurePreset"] for preset in document["buildPresets"]}
        self.assertEqual(build_presets["ci-macos-x64"], "ci-macos-x64")
        self.assertEqual(tests["ci-macos-x64"]["configurePreset"], "ci-macos-x64")
        # MSVC objects must embed /Z7 debug information to be compiler-cacheable.
        self.assertEqual(cache("ci-windows")["CMAKE_MSVC_DEBUG_INFORMATION_FORMAT"],
                         "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
        for name in ("dev", "test", "core", "ci-linux", "ci-macos", "ci-macos-x64"):
            self.assertNotIn("CMAKE_MSVC_DEBUG_INFORMATION_FORMAT", cache(name))
        # MSVC precompiled headers (/Yc, /Fp) are never cacheable; dependencies
        # that enable them must compile without them in CI.
        self.assertEqual(cache("ci-windows")["CMAKE_DISABLE_PRECOMPILE_HEADERS"], "ON")

    def test_only_master_pushes_integrate_and_pull_requests_are_classified_in_a_job(self):
        trigger = [line.strip() for line in top_level_block(self.quick, "on").splitlines()
                   if line.strip() and not line.strip().startswith("#")]
        # No paths/draft/branch filters: a filtered pull request event would
        # leave the required gate check unreported.
        self.assertEqual(trigger, ["push:", "branches: [master]", "pull_request:",
                                   "types: [opened, synchronize, reopened, ready_for_review]",
                                   "workflow_dispatch:"])
        self.assertNotRegex(self.quick, r"paths(-ignore)?:|branches-ignore:|tags(-ignore)?:")
        # The L1 steps live in the called workflow: a draft condition there would skip them just as silently.
        for workflow in (self.quick, self.l1_workflow):
            self.assertNotIn("pull_request.draft", workflow)

    def test_pull_request_and_manual_runs_supersede_each_other_but_pushes_never_do(self):
        concurrency = top_level_block(self.quick, "concurrency")
        group = re.search(r"(?m)^  group:\s*(.+)$", concurrency).group(1)
        # One group per pull request, one per manually run ref, and one per push run.
        self.assertTrue(group.endswith(
            "${{ github.event_name == 'pull_request' && format('pr-{0}', github.event.pull_request.number) || "
            "github.event_name == 'workflow_dispatch' && format('dispatch-{0}', github.ref) || github.run_id }}"), group)
        self.assertRegex(concurrency, r"(?m)^  cancel-in-progress: \$\{\{ github\.event_name != 'push' \}\}$")
        # Every pull request event runs the scope job, so the gate always has a verdict.
        self.assertNotRegex(job_block(self.quick, "scope"), r"(?m)^    if:")

    def test_scope_job_alone_selects_tiers_through_the_tested_helper(self):
        scope = job_block(self.quick, "scope")
        self.assertIn("ref: ${{ github.sha }}", step_using(scope, "actions/checkout"))
        self.assertIn("fetch-depth: 0", step_using(scope, "actions/checkout"))
        classifier = step_with(scope, "ci_scope.py")
        self.assertRegex(classifier, r"(?m)^        id: scope$")
        command = run_script(classifier)
        invocations = [line for line in command.splitlines() if "ci_scope.py" in line]
        self.assertEqual(len(invocations), 1, command)
        self.assertTrue(invocations[0].startswith('python build/ci/common/ci_scope.py "${arguments[@]}" '), command)
        help_text = subprocess.run([sys.executable, str(ROOT / "build/ci/common/ci_scope.py"), "--help"],
                                   text=True, capture_output=True, timeout=30, check=False)
        self.assertEqual(help_text.returncode, 0, help_text.stderr)
        python_options = re.findall(r"(--[a-z][a-z-]*)", invocations[0] + re.search(
            r"(?m)^arguments=\((.+)\)$", command).group(1) + re.search(r"arguments\+=\((.+)\)", command).group(1))
        self.assertIn("--live-draft", python_options)
        self.assertIn("--open-pull-requests", command)
        for option in re.findall(r"(--[a-z][a-z-]*)", "".join(re.findall(r"arguments\+=\((.+)\)", command))):
            self.assertIn(option, help_text.stdout)
        for option in python_options:
            self.assertIn(option, help_text.stdout)
        self.assertEqual(env_block(classifier, 8), {
            "EVENT_NAME": "${{ github.event_name }}",
            "PR_NUMBER": "${{ github.event.pull_request.number }}",
            "REF_TYPE": "${{ github.ref_type }}",
            "BRANCH": "${{ github.ref_name }}",
            "GH_TOKEN": "${{ github.token }}",
        })
        # Reading the live draft state and earlier check runs are the only extra permissions.
        self.assertRegex(scope, r"(?m)^    permissions:\n      contents: read\n      pull-requests: read\n"
                                r"      checks: read\n    outputs:$")
        self.assertIn("--github-repository", python_options)
        # The classifier's own policy tests run first, exactly as in Quick.
        steps = steps_of(scope)
        tests = step_with(scope, "unittest discover")
        self.assertLess(steps.index(tests), steps.index(classifier))
        self.assertIn("run: python -m unittest discover -s tests/common/ci -v", tests)
        self.assertIn("run: python -m unittest discover -s tests/common/ci -v", job_block(self.shared, "prepare"))
        for output in ("run_l1", "run_quick", "reason", "platforms"):
            self.assertIn(f"{output}: ${{{{ steps.scope.outputs.{output} }}}}", scope)
        l1 = job_block(self.quick, "l1")
        self.assertRegex(l1, r"(?m)^    needs: scope$")
        self.assertRegex(l1, r"(?m)^    if: needs\.scope\.outputs\.run_l1 == 'true'$")
        quick = job_block(self.quick, "quick")
        self.assertRegex(quick, r"(?m)^    needs: scope$")
        self.assertRegex(quick, r"(?m)^    if: needs\.scope\.outputs\.run_quick == 'true'$")
        self.assertIn("uses: ./.github/workflows/build-and-validate.yml", quick)
        self.assertIn("source_commit: ${{ github.sha }}", quick)
        self.assertIn("profile: quick", quick)

    def test_actual_classifier_reads_the_live_draft_state_and_open_pull_requests_by_event(self):
        bash = find_bash()
        if bash is None:
            if os.name == "nt":
                self.skipTest("Native Git Bash cannot execute in this Windows environment")
            self.fail("Bash is required by the Ubuntu CI scope job")
        script = run_script(step_with(job_block(self.quick, "scope"), "ci_scope.py"))
        prefix = '''gh() { printf '%s\\n' "$*" >> gh-calls; [ "$GH_STATUS" = 0 ] || return "$GH_STATUS"; printf '%s\\n' "$ANSWER"; }
python() { printf '%s\\n' "$@" > python-arguments; }
'''
        lookup = ["api repos/owner/repository/pulls/7 --jq .draft"]
        pulls = ["api -X GET repos/owner/repository/pulls -f state=open -f head=owner:feature/x --jq length"]
        # (event, ref type, gh exit status, gh answer, expected gh calls, expected option and value)
        for event_name, ref_type, gh_status, answer, expected_gh, expected_option in (
            ("pull_request", "branch", 0, "true", lookup, ("--live-draft", "true")),
            ("pull_request", "branch", 0, "false", lookup, ("--live-draft", "false")),
            ("push", "branch", 0, "true", [], None),
            ("workflow_dispatch", "branch", 0, "2", pulls, ("--open-pull-requests", "2")),
            ("workflow_dispatch", "branch", 0, "0", pulls, ("--open-pull-requests", "0")),
            # A manual run on a tag has no branch and so no pull request.
            ("workflow_dispatch", "tag", 0, "2", [], None),
            ("pull_request", "branch", 1, "false", lookup, None),
            ("workflow_dispatch", "branch", 1, "1", pulls, None),
        ):
            with self.subTest(event=event_name, ref_type=ref_type, gh_status=gh_status, answer=answer), \
                    tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                environment = dict(os.environ, EVENT_NAME=event_name, PR_NUMBER="7" if event_name == "pull_request" else "",
                                   REF_TYPE=ref_type, BRANCH="feature/x",
                                   GITHUB_REPOSITORY="owner/repository", GITHUB_REPOSITORY_OWNER="owner",
                                   GITHUB_EVENT_PATH="event.json",
                                   GITHUB_OUTPUT="outputs", GITHUB_STEP_SUMMARY="summary",
                                   GH_STATUS=str(gh_status), ANSWER=answer)
                result = subprocess.run([bash, "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", prefix + script],
                                        cwd=root, env=environment, capture_output=True, text=True, timeout=10)
                calls = (root / "gh-calls").read_text().splitlines() if (root / "gh-calls").exists() else []
                self.assertEqual(calls, expected_gh)
                if gh_status:
                    # A failed lookup must fail the scope job, never classify.
                    self.assertNotEqual(result.returncode, 0)
                    self.assertFalse((root / "python-arguments").exists())
                    continue
                self.assertEqual(result.returncode, 0, result.stderr)
                arguments = (root / "python-arguments").read_text().splitlines()
                self.assertEqual(arguments[:5], ["build/ci/common/ci_scope.py", "--event-name", event_name,
                                                 "--event-path", "event.json"])
                options = [argument for argument in arguments if argument.startswith("--")]
                self.assertEqual(options[-2:], ["--output", "--summary"])
                if expected_option is None:
                    self.assertEqual(options, ["--event-name", "--event-path", "--output", "--summary"])
                    continue
                option, value = expected_option
                self.assertEqual(arguments[arguments.index(option) + 1], value)
                if option == "--live-draft":
                    # Earlier L1 results are reused only inside a pull request.
                    self.assertEqual(options[2:4], ["--live-draft", "--github-repository"])
                    self.assertEqual(arguments[arguments.index("--github-repository") + 1], "owner/repository")
                else:
                    self.assertEqual(options[2:-2], ["--open-pull-requests"])

    def test_actual_ci_gate_accepts_only_selected_successes_and_unselected_skips(self):
        bash = find_bash()
        if bash is None:
            if os.name == "nt":
                self.skipTest("Native Git Bash cannot execute in this Windows environment")
            self.fail("Bash is required by the Ubuntu CI gate")
        gate = job_block(self.quick, "gate")
        self.assertRegex(gate, r"(?m)^    name: CI gate$")
        self.assertRegex(gate, r"(?m)^    needs: \[scope, catalogs, l1, quick\]$")
        # The policy below is only as good as its wiring to the real jobs.
        self.assertEqual(env_block(gate, 8), {
            "SCOPE_RESULT": "${{ needs.scope.result }}",
            "SCOPE_REASON": "${{ needs.scope.outputs.reason }}",
            "CATALOGS_RESULT": "${{ needs.catalogs.result }}",
            "RUN_L1": "${{ needs.scope.outputs.run_l1 }}",
            "RUN_QUICK": "${{ needs.scope.outputs.run_quick }}",
            "L1_RESULT": "${{ needs.l1.result }}",
            "QUICK_RESULT": "${{ needs.quick.result }}",
        })
        # A skipped job counts as passing a required check, so the gate must
        # never be skippable by a failed or cancelled dependency.
        self.assertRegex(gate, r"(?m)^    if: always\(\)$")
        self.assertNotRegex(gate, r"continue-on-error:\s*true")
        runs = list(re.finditer(r"(?m)^        run: \|\s*$", gate))
        self.assertEqual(len(runs), 1, "The gate job must have one executable policy block")
        script = textwrap.dedent(gate[runs[0].end():]).strip()
        # GitHub documents four results; it also reports "abandoned" for a matrix whose row never got a runner.
        outcomes = ("success", "failure", "cancelled", "skipped", "abandoned")
        selections = ("true", "false", "")
        accepted = {("true", "success"), ("false", "skipped")}
        cases = [(scope, "success", ("true", "success"), ("true", "success")) for scope in outcomes]
        cases.append(("failure", "success", ("false", "skipped"), ("false", "skipped")))
        tiers = list(itertools.product(selections, outcomes))
        cases += [("success", "success", tier, ("false", "skipped")) for tier in tiers]
        cases += [("success", "success", ("true", "success"), tier) for tier in tiers]
        # The catalog check is never deselected: only its success passes, both
        # when every tier runs and when a documentation-only change skips them.
        for tier in (("true", "success"), ("false", "skipped")):
            cases += [("success", catalogs, tier, tier) for catalogs in outcomes]
        for scope, catalogs, (run_l1, l1), (run_quick, quick) in cases:
            with self.subTest(scope=scope, catalogs=catalogs, l1=(run_l1, l1), quick=(run_quick, quick)):
                environment = dict(os.environ, SCOPE_RESULT=scope, SCOPE_REASON="fixture", CATALOGS_RESULT=catalogs,
                                   RUN_L1=run_l1, L1_RESULT=l1, RUN_QUICK=run_quick, QUICK_RESULT=quick,
                                   GITHUB_STEP_SUMMARY="/dev/null")
                result = subprocess.run([bash, "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", script],
                                        env=environment, text=True, capture_output=True, timeout=10, check=False)
                expected = (scope == "success" and catalogs == "success"
                            and (run_l1, l1) in accepted and (run_quick, quick) in accepted)
                self.assertEqual(result.returncode == 0, expected, result.stdout + result.stderr)

    def test_catalog_find_check_runs_on_every_event_at_the_tested_commit(self):
        catalogs = job_block(self.quick, "catalogs")
        # Documentation-only events skip L1, so this job alone sees a change to a
        # file a catalog entry names there; nothing may deselect or soften it,
        # neither the job nor one of its steps.
        self.assertNotRegex(catalogs, r"(?m)^    (needs|permissions):")
        # A key may open a step ("- if:"), and a shell can turn a command into a no-op.
        self.assertNotRegex(catalogs, r"(?m)^\s+(?:-\s+)?(?:if|shell):")
        self.assertNotRegex(catalogs, r"continue-on-error")
        self.assertRegex(catalogs, r"(?m)^    runs-on: ubuntu-24\.04$")
        checkout = step_using(catalogs, "actions/checkout")
        self.assertIn("ref: ${{ github.sha }}", checkout)
        self.assertIn("persist-credentials: false", checkout)
        # Exactly the checkout, the check's own tests and the check: no step may
        # move HEAD away from the tested commit or run in between.
        steps = steps_of(catalogs)[1:]
        tests = step_with(catalogs, "test_catalog_finds.py")
        check = step_with(catalogs, "catalog_finds.py\n")
        self.assertEqual(steps, [checkout, tests, check])
        self.assertIn("run: python -B -m unittest discover -s tests/common/mutation -p test_catalog_finds.py -v", tests)
        self.assertIn("run: python -B tests/common/mutation/catalog_finds.py\n", check)
        help_text = subprocess.run([sys.executable, "-B", str(ROOT / "tests/common/mutation/catalog_finds.py"), "--help"],
                                   text=True, capture_output=True, timeout=30, check=False)
        self.assertEqual(help_text.returncode, 0, help_text.stderr)

    def test_l1_builds_every_registered_product_once_per_platform_without_packaging(self):
        l1 = self.l1
        self.assertRegex(l1, r"fail-fast:\s*false")
        self.assertNotRegex(l1, r"continue-on-error:\s*true")
        self.assertIn("ref: ${{ github.sha }}", step_using(l1, "actions/checkout"))
        configure = run_script(step_with(l1, "id: configure"))
        # The ci-<os> preset owns registry AUTO selection; no product or tool
        # list may be injected by the merge gate. Only the host-keyed shader
        # tool directory, shared with packaging, is placed by the workflow.
        configure = configure.replace(HOST_TOOLS_DEFINE + " ", "", 1)
        self.assertTrue(configure.startswith(DOWNLOAD_RETRY + "cmake --preset $env:PRESET 2>&1 | Tee-Object"), configure)
        self.assertNotRegex(configure, r"-D")
        for forbidden in ("cmake --install", "run_package_checks", "validate_package", "archive_package",
                          "game_copy_integration", "gyo-package-", "matrix.product", "matrix.kind"):
            self.assertNotIn(forbidden, l1)
        tests = step_with(l1, "id: tests")
        self.assertNotRegex(tests, r"(?m)^        if:")
        ctest = run_script(tests).splitlines()[0]
        # The ci-<os> test preset owns label selection; L1 adds no filter.
        # Tests run in parallel at the row's own level, the only option besides the report.
        self.assertTrue(ctest.startswith("ctest --preset $env:PRESET --parallel $env:CMAKE_BUILD_PARALLEL_LEVEL "
                                         "--output-junit "), ctest)
        self.assertEqual(re.findall(r"(?<!\S)(-{1,2}[A-Za-z][A-Za-z-]*)", ctest.split(" 2>&1 ")[0]),
                         ["--preset", "--parallel", "--output-junit"])
        for marker in ("id: configure", "id: build", "id: tests", "id: shaders", "id: core"):
            with self.subTest(step=marker):
                assert_native_commands_propagate(self, run_script(step_with(l1, marker)))
        for marker in ("id: shaders", "id: core"):
            with self.subTest(step=marker):
                self.assertIn("runner.os == 'Linux'", step_with(l1, marker))
        self.assertIn("steps.configure.outputs.has_shader_tools == 'true'", step_with(l1, "id: shaders"))
        self.assertIn("steps.configure.outputs.has_shader_tools == 'true'", step_using(l1, "actions/cache"))

    def test_l1_compares_the_warnings_of_its_builds_with_the_baseline(self):
        l1 = self.l1
        step = step_with(l1, "id: warnings")
        self.assertIn("if: ${{ !cancelled() && steps.build.outcome == 'success' }}", step)
        script = run_script(step)
        self.assertIn("python build/ci/common/warning_gate.py check --baseline build/ci/common/warning_baseline.json "
                      '--platform "${{ matrix.platform }}" @logs', script)
        for log in ("logs/build.log", "logs/core-build.log"):
            self.assertIn(log, script)
        self.assertTrue(script.endswith(PROPAGATE), script)
        # After both builds, before the cache statistics stop the compiler cache.
        self.assertLess(l1.index("id: core"), l1.index("id: warnings"))
        self.assertLess(l1.index("id: warnings"), l1.index("sccache --stop-server"))
        # Every row that runs these steps, the optional ones included, has a
        # baseline; a row without one would stop instead of comparing.
        from product_registry import TOOLCHAINS
        from warning_gate import load_baseline
        baseline = load_baseline(ROOT / "build/ci/common/warning_baseline.json")
        self.assertEqual(sorted(baseline["platforms"]), sorted(TOOLCHAINS))

    def test_l1_and_toolchain_core_baselines_share_one_cacheable_command(self):
        native = run_script(step_with(job_block(self.shared, "native"), "id: core"))
        l1 = run_script(step_with(self.l1, "id: core"))
        self.assertEqual(native, l1)
        commands = [line for line in native.splitlines() if not line.startswith("if ($LASTEXITCODE")]
        # Design Invariant SDL-2: the core baseline removes the SDL Plugins from the checkout, builds the rest with
        # every remaining Plugin selected, checks SDL was neither added nor fetched and restores the checkout. It
        # builds from the checkout's own paths, so compiler-cache hits never cross two source trees.
        self.assertTrue(commands[0].startswith("python build/ci/common/plugin_removal.py remove --repository . "
                                               "--family sdl "), commands[0])
        configure = next(line for line in commands if " cmake " in line)
        self.assertTrue(configure.startswith(DOWNLOAD_RETRY + "cmake --preset core "), configure)
        self.assertIn(" -DGYO_PLUGINS=ALL ", configure)
        self.assertTrue(commands[-2].startswith("python build/ci/common/plugin_removal.py check "
                                                "--build \"build/target/_build/$env:PRESET-core\" --family sdl "),
                        commands[-2])
        self.assertTrue(commands[-1].startswith("python build/ci/common/plugin_removal.py restore --repository . "),
                        commands[-1])
        # The core preset keeps MSVC /Zi, whose shared per-target PDB is unsafe
        # behind sccache; only embedded debug information may be cached.
        self.assertIn("'-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>'", configure)
        self.assertIn(" -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON ", configure)

    def test_a_jobs_second_build_starts_with_the_archives_of_the_first(self):
        # A second build directory fetched every dependency again, and one 503 from the server failed the row.
        source = 'Get-ChildItem "build/target/_build/$env:PRESET/_deps/*-tmp" -ErrorAction Ignore'
        for name, build, chosen in (("core", "core", " | Where-Object Name -notlike 'sdl*'"), ("os_off", "os-off", "")):
            with self.subTest(step=name):
                lines = run_script(step_with(self.l1, f"id: {name}")).splitlines()
                directory = f"build/target/_build/$env:PRESET-{build}"
                copy = [lines.index(line) for line in (
                    f'$deps = "{directory}/_deps"',
                    "New-Item -ItemType Directory -Force $deps | Out-Null",
                    # SDL-2: the core build's check must only ever see an SDL entry that build fetched itself.
                    f"$archives = @({source}{chosen})",
                    "$archives | Copy-Item -Destination $deps -Recurse")]
                configure = next(index for index, line in enumerate(lines) if f'cmake --preset core -B "{directory}" ' in line)
                self.assertEqual(copy, sorted(copy))
                self.assertLess(copy[-1], configure)

    def test_cxx_compiles_are_not_module_scanned(self):
        # CMP0155 scanning adds GCC -fmodules-ts flags that sccache refuses to
        # cache; every CMake file that sets C++20 must disable it. The files
        # are found, not listed: a separately configured project (such as a
        # host tool) is covered as soon as it exists.
        projects = {path: text for path, text in cmake_sources().items()
                    if re.search(r"(?m)^\s*set\(CMAKE_CXX_STANDARD 20\)", text)}
        self.assertIn("build/cmake/GyoBuild.cmake", projects)
        for path, text in sorted(projects.items()):
            with self.subTest(project=path):
                self.assertRegex(text, r"(?m)^set\(CMAKE_CXX_SCAN_FOR_MODULES OFF\)$")
                self.assertLess(text.index("set(CMAKE_CXX_STANDARD 20)"), text.index("set(CMAKE_CXX_SCAN_FOR_MODULES OFF)"))
        build = (ROOT / "build/cmake/GyoBuild.cmake").read_text(encoding="utf-8")
        self.assertLess(build.index("set(CMAKE_CXX_SCAN_FOR_MODULES OFF)"), build.index("add_subdirectory("))

    def test_shared_toolchain_setup_and_compiler_cache_ownership(self):
        native = job_block(self.shared, "native")
        l1 = self.l1
        for name, job in (("native", native), ("l1", l1)):
            with self.subTest(job=name):
                setup = step_with(job, "uses: ./.github/actions/native-setup")
                self.assertIn("id: setup", setup)
                for field in ("platform", "toolchain", "preset", "host"):
                    self.assertIn(f"{field}: ${{{{ matrix.{field} }}}}", setup)
                stats = step_with(job, "sccache --stop-server")
                self.assertIn("if: always() && steps.setup.outcome == 'success'", stats)
        # One owner for hosted toolchain facts: none remain inline in jobs.
        for inline in ("setup-msvc-dev", "apt-get install", "xcode-select", "CMAKE_CXX_COMPILER_LAUNCHER"):
            self.assertNotIn(inline, self.quick + self.l1_workflow + self.shared)
        self.assertIn("steps.setup.outcome == 'success'", step_with(native, "id: core"))
        # The host-targeted core preset runs once per host, never on a cross-built row.
        self.assertIn("matrix.host == matrix.platform", step_with(native, "id: core"))
        self.assertNotIn("steps.tools.", native)
        # Only default-branch L1 integration runs may write the compiler cache.
        self.assertNotIn("actions/cache/save@", self.quick + self.shared + self.release + self.setup)
        save = step_with(l1, "key: ${{ steps.setup.outputs.cache-key }}")
        self.assertIn("uses: actions/cache/save@", save)
        self.assertEqual(self.l1_workflow.count("actions/cache/save@"), 2)
        self.assertIn("github.event_name != 'pull_request'", save)
        self.assertIn("github.ref == format('refs/heads/{0}', github.event.repository.default_branch)", save)
        self.assertIn("path: ${{ steps.setup.outputs.cache-path }}", save)
        self.assertIn("key: ${{ steps.setup.outputs.cache-key }}", save)
        self.assertLess(l1.index("sccache --stop-server"), l1.index(save))
        # L1 also writes the pinned downloads entry native-setup restores, once
        # its configure has fetched them and only when the entry was missing.
        downloads = step_with(l1, "key: ${{ steps.setup.outputs.downloads-key }}")
        self.assertIn("uses: actions/cache/save@", downloads)
        self.assertIn("if: steps.setup.outputs.downloads-hit != 'true'", downloads)
        self.assertIn("path: ${{ steps.setup.outputs.downloads-path }}", downloads)
        l1_steps = steps_of(l1)
        self.assertEqual(l1_steps.index(downloads), l1_steps.index(step_with(l1, "id: configure")) + 1)
        shader_keys = {re.search(r"(?m)^          key: (shader-tools-.+)$", step_using(job, "actions/cache")).group(1)
                       for job in (native, l1)}
        self.assertEqual(len(shader_keys), 1, "L1 and packaging must share one host-tools cache identity")
        shader_key = shader_keys.pop()
        self.assertIn("-sccache-", shader_key)
        # Host tools run on the runner: rows sharing a host share the cache,
        # and the target platform must not split (or leak into) it.
        self.assertIn("-${{ matrix.host }}-", shader_key)
        self.assertNotIn("matrix.platform", shader_key)
        for name, job in (("native", native), ("l1", l1)):
            with self.subTest(job=name):
                self.assertIn("GYO_HOST_TOOLS: build/target/_build/host-tools-${{ matrix.host }}", job)
                self.assertIn("path: ${{ env.GYO_HOST_TOOLS }}", step_using(job, "actions/cache"))
                self.assertIn(HOST_TOOLS_DEFINE, run_script(step_with(job, "id: configure")))
                self.assertNotIn("/host-tools", job.replace("_build/host-tools-${{ matrix.host }}", ""))

    def test_rows_verify_their_host_and_run_their_target_natively(self):
        xcode = step_with(self.setup, "name: Select the macOS compiler toolchain", 4)
        self.assertIn("HOST_PLATFORM: ${{ inputs.host }}", xcode)
        self.assertIn('if [ "$(uname -m)" != "$host_architecture" ]; then', xcode)
        self.assertNotIn("ci-macos requires", xcode)
        # macos-x64 has no CI row, so no row is cross-built or runs translated.
        self.assertNotIn("macos-x64) host_architecture", xcode)
        self.assertNotRegex(self.setup, r"(?i)rosetta|cpu-execution|arch -x86_64")
        for workflow in (self.quick, self.l1_workflow, self.shared):
            self.assertNotIn("cpu-execution:", workflow)
        native = job_block(self.shared, "native")
        self.assertIn("GYO_CPU_EXECUTION: ${{ matrix.cpu_execution }}", native)
        self.assertIn("--cpu-execution $env:GYO_CPU_EXECUTION", run_script(step_with(native, "id: archive")))
        for job in (native, self.l1):
            self.assertIn("Target CPU execution", step_with(job, "GITHUB_STEP_SUMMARY"))

    def test_native_setup_routes_every_compile_through_a_restored_cache(self):
        steps = steps_of(self.setup, 4)
        toolchain = step_with(self.setup, "id: toolchain", 4)
        for language in ("C", "CXX", "OBJC", "OBJCXX"):
            self.assertIn(f'"CMAKE_{language}_COMPILER_LAUNCHER=sccache" >> $env:GITHUB_ENV', toolchain)
        self.assertIn('"SCCACHE_DIR=$cachePath" >> $env:GITHUB_ENV', toolchain)
        self.assertIn("CACHE_FAMILY: sccache-v1-${{ inputs.platform }}-${{ inputs.toolchain }}", toolchain)
        self.assertIn('$prefix = "$env:CACHE_FAMILY-$compiler-$env:PRESET-"', toolchain)
        self.assertIn("PRESET: ${{ inputs.preset }}", toolchain)
        restore = step_with(self.setup, "path: ${{ steps.toolchain.outputs.cache-path }}", 4)
        self.assertIn("uses: actions/cache/restore@", restore)
        # A seed of the same runner image comes first; the family prefix, which
        # also matches seeds saved before the image joined the key, is the fallback.
        self.assertIn("restore-keys: |\n"
                      "          ${{ steps.toolchain.outputs.restore-image-prefix }}\n"
                      "          ${{ steps.toolchain.outputs.restore-prefix }}", restore)
        self.assertIn('$imagePrefix = "${prefix}image-$image-"', toolchain)
        self.assertIn('"restore-image-prefix=$imagePrefix" >> $env:GITHUB_OUTPUT', toolchain)
        self.assertIn('"cache-key=$imagePrefix$env:GITHUB_RUN_ID-$env:GITHUB_RUN_ATTEMPT" >> $env:GITHUB_OUTPUT', toolchain)
        self.assertGreater(steps.index(restore), steps.index(toolchain))
        self.assertNotRegex(self.setup, r"SCCACHE_GHA_ENABLED|actions/cache@")
        outputs = top_level_block(self.setup, "outputs")
        for name in ("compiler", "cache-path", "cache-key"):
            with self.subTest(output=name):
                self.assertRegex(outputs, rf"(?m)^  {name}:\n    description: .+\n"
                                          rf"    value: \$\{{\{{ steps\.toolchain\.outputs\.{name} \}}\}}$")
        self.assertEqual(re.findall(r"(?m)^  ([a-z-]+):$", outputs),
                         ["compiler", "cache-path", "cache-key", "downloads-key", "downloads-path", "downloads-hit"])

    def test_native_setup_installs_a_checksum_pinned_compiler_cache_without_runtime_tokens(self):
        steps = steps_of(self.setup, 4)
        install = step_with(self.setup, "name: Install the pinned compiler cache", 4)
        names = step_with(self.setup, "id: downloads", 4)
        restore = step_with(self.setup, "id: restore-downloads", 4)
        self.assertLess(steps.index(names), steps.index(restore))
        self.assertLess(steps.index(restore), steps.index(install))
        self.assertLess(steps.index(install), steps.index(step_with(self.setup, "id: toolchain", 4)))
        # A setup action exported ACTIONS_RUNTIME_TOKEN to every later build step.
        self.assertNotIn("uses:", install)
        self.assertNotRegex(self.setup, r"mozilla-actions/|ACTIONS_RUNTIME_TOKEN|ACTIONS_RESULTS_URL")
        self.assertIn("shell: pwsh", install)
        self.assertRegex(names, r"SCCACHE_VERSION: v\d+\.\d+\.\d+\n")
        pinned = dict(re.findall(r"'((?:Linux|Windows|macOS)-(?:X64|ARM64))' = '[a-z0-9_-]+', '([0-9a-f]{64})'", names))
        self.assertEqual(set(pinned), {"Linux-X64", "Windows-X64", "macOS-ARM64"})
        # The pinned version and checksum name the downloads entry, so a new pin starts a new one.
        self.assertIn('"key=downloads-v1-$env:TARGET_PLATFORM-$env:PRESET-$name-$($sha256.Substring(0, 16))-', names)
        # A restored archive is checked like a downloaded one.
        self.assertIn("(Get-FileHash ", install)
        self.assertIn("if ($actual -ne $env:SCCACHE_SHA256) { throw ", install)
        self.assertLess(install.index("--retry-all-errors"), install.index("if ($actual -ne $env:SCCACHE_SHA256)"))
        self.assertIn('tar -xzf "$env:SCCACHE_NAME.tar.gz"', install)
        self.assertIn("if ($status -ne 0) { exit $status }", install)
        self.assertIn(">> $env:GITHUB_PATH", install)
        self.assertNotIn(">> $env:GITHUB_ENV", install)

    def test_go_work_runs_on_linux_only_from_the_configured_build_record(self):
        native = job_block(self.shared, "native")
        l1 = self.l1
        record = '--build-info "build/target/_build/$env:PRESET/gyo-build.json"'
        go_help = {command: subprocess.run([sys.executable, str(ROOT / "build/ci/common/go_checks.py"), command, "--help"],
                                           text=True, capture_output=True, timeout=30, check=False)
                   for command in ("plan", "check", "build")}
        for name, job, last_native_step in (("l1", l1, "id: core"), ("native", native, "name: Upload this product and platform package")):
            with self.subTest(job=name):
                steps = steps_of(job)
                plan = step_with(job, "id: go_plan")
                setup = step_using(job, "actions/setup-go")
                check = step_with(job, "id: go\n")
                services = step_with(job, "id: go_services")
                self.assertEqual(job.count("uses: actions/setup-go@"), 1)
                # Go follows every native step so a Go failure cannot skip
                # C++ tests, product acceptance or the compiler cache seed.
                self.assertLess(steps.index(step_with(job, last_native_step)), steps.index(plan))
                self.assertLess(steps.index(plan), steps.index(setup))
                self.assertLess(steps.index(setup), steps.index(check))
                self.assertLess(steps.index(check), steps.index(services))
                self.assertIn("if: ${{ !cancelled() && runner.os == 'Linux' && steps.configure.outcome == 'success' }}", plan)
                self.assertIn("steps.go_plan.outputs.has_go_modules == 'true'", setup)
                self.assertIn("go-version-file: ${{ steps.go_plan.outputs.go_version_file }}", setup)
                self.assertIn("cache-dependency-path: ${{ steps.go_plan.outputs.go_dependency_files }}", setup)
                self.assertRegex(setup, r"(?m)^          cache: true$")
                self.assertIn("steps.go_setup.outcome == 'success'", check)
                self.assertIn("steps.go_setup.outcome == 'success'", services)
                self.assertIn("steps.go_plan.outputs.has_go_services == 'true'", services)
                self.assertNotIn("continue-on-error", plan + setup + check + services)
                for command, step in (("plan", plan), ("check", check), ("build", services)):
                    script = run_script(step).splitlines()
                    self.assertEqual(len(script), 2, script)
                    self.assertTrue(script[0].startswith(f"python build/ci/common/go_checks.py {command} {record} "), script[0])
                    self.assertEqual(script[1], PROPAGATE)
                    self.assertEqual(go_help[command].returncode, 0, go_help[command].stderr)
                    for option in re.findall(r"(?<!\S)(--[a-z][a-z-]*)", script[0]):
                        self.assertIn(option, go_help[command].stdout)
                    # A packaging row selects its own records; L1 checks them all.
                    self.assertEqual("--product $env:GYO_PRODUCT" in script[0], name == "native", script[0])
                # The race detector runs on Linux, the only row that has Go.
                self.assertIn(" --race ", run_script(check))
        # A product row checks its module where its C++ tests run (release);
        # L1 already checks every module for the same commit.
        self.assertIn("(inputs.profile == 'release' || matrix.kind == 'toolchain')", step_with(native, "id: go\n"))
        self.assertNotRegex(step_with(l1, "id: go\n"), r"inputs\.profile|matrix\.kind")
        # Hosted toolchain facts stay in native-setup; Go is provisioned only where recorded.
        self.assertNotIn("setup-go", self.setup + self.release)

    def test_service_records_and_archives_enter_only_their_product_train(self):
        native = job_block(self.shared, "native")
        services = step_with(native, "id: go_services")
        self.assertIn("--revision $env:SOURCE_COMMIT", run_script(services))
        # Every Linux packaging row records its services, even none, bound to the commit.
        plan = run_script(step_with(native, "id: go_plan")).splitlines()[0]
        self.assertIn(f'--record "build/target/_build/$env:PRESET/go-services/{SERVICE_RECORD_NAME}"', plan)
        self.assertIn("--revision $env:SOURCE_COMMIT", plan)
        uploads = [step for step in steps_of(native) if "uses: actions/upload-artifact@" in step]
        upload = next(step for step in uploads if "go-services" in step)
        self.assertIn("if: ${{ !cancelled() && steps.go_plan.outcome == 'success' && "
                      "(steps.go_plan.outputs.has_go_services != 'true' || steps.go_services.outcome == 'success') }}",
                      upload)
        name = re.search(r"(?m)^          name: (.+)$", upload).group(1)
        self.assertEqual(name, "gyo-service-${{ matrix.product }}")
        self.assertIn("if-no-files-found: error", upload)
        self.assertIn(f"go-services/{SERVICE_RECORD_NAME}\n", upload)
        self.assertIn("go-services/gyo-*.tar.gz.sha256", upload)
        package_name = re.search(r"(?m)^          name: (.+)$", step_using(native, "actions/upload-artifact")).group(1)
        for job, product in ((job_block(self.release, "draft"), "${{ needs.prepare.outputs.product }}"),
                             (job_block(self.quick, "snapshot"), "${{ matrix.product }}")):
            patterns = [re.search(r"(?m)^          pattern: (.+)$", step).group(1)
                        for step in steps_of(job) if "uses: actions/download-artifact@" in step]
            self.assertEqual(len(patterns), 2)
            with self.subTest(job=product):
                package_pattern, service_pattern = (pattern.replace(product, "sample") for pattern in patterns)
                artifacts = {artifact.replace("${{ matrix.product }}", owner).replace("${{ matrix.platform }}", platform)
                             for owner in ("sample", "sample_two", "toolchain")
                             for platform in ("linux-x64", "macos-x64")
                             for artifact in (name, package_name)}
                # A train downloads exactly its product's artifacts, never a
                # prefix-sharing product's or the other artifact family.
                self.assertEqual({artifact for artifact in artifacts if fnmatch.fnmatchcase(artifact, package_pattern)},
                                 {"gyo-package-sample-linux-x64", "gyo-package-sample-macos-x64"})
                self.assertEqual({artifact for artifact in artifacts if fnmatch.fnmatchcase(artifact, service_pattern)},
                                 {"gyo-service-sample"})
        # L1 cross-builds services for the merge gate but never publishes them.
        self.assertNotIn("gyo-service-", self.l1)
        self.assertNotIn("--revision", run_script(step_with(self.l1, "id: go_services")))
        self.assertNotIn("--record", self.l1)

    def test_actual_dispatch_report_writes_only_for_manual_runs(self):
        bash = find_bash()
        if bash is None:
            if os.name == "nt":
                self.skipTest("Native Git Bash cannot execute in this Windows environment")
            self.fail("Bash is required by the Ubuntu dispatch report job")
        report = job_block(self.quick, "dispatch_report")
        self.assertRegex(report, r"(?m)^    name: Report dispatched L1$")
        self.assertRegex(report, r"(?m)^    needs: \[scope, l1\]$")
        # Push and pull request runs never reach the writes; manual runs report
        # even when L1 failed, but a cancelled run (superseded on its ref)
        # reports nothing.
        self.assertRegex(report, r"(?m)^    if: \$\{\{ !cancelled\(\) && github\.event_name == 'workflow_dispatch' \}\}$")
        self.assertNotIn("dispatch_report", job_block(self.quick, "gate"))
        step = step_with(report, "statuses/")
        self.assertEqual(env_block(step, 8), {
            "GH_TOKEN": "${{ github.token }}",
            "SCOPE_RESULT": "${{ needs.scope.result }}",
            "L1_RESULT": "${{ needs.l1.result }}",
            "HEAD_SHA": "${{ github.sha }}",
            "REF_TYPE": "${{ github.ref_type }}",
            "BRANCH": "${{ github.ref_name }}",
            "RUN_URL": "${{ github.server_url }}/${{ github.repository }}/actions/runs/${{ github.run_id }}",
        })
        script = run_script(step)
        # The fake answers each lookup with its fixture and keeps every comment body it is sent.
        prefix = '''gh() {
  printf '%s\\n' "$*" >> gh-calls
  case "$*" in
    *statuses/*) [ "$STATUS_EXIT" = 0 ] || return "$STATUS_EXIT" ;;
    *" repos/owner/repository/pulls "*) printf '%s' "$PULLS" ;;
    */jobs\\?*) printf '%s' "$ROWS" ;;
    */issues/*/comments\\?*) printf '%s' "$COMMENTS" ;;
  esac
  for argument in "$@"; do
    case "$argument" in body=@*) cat "${argument#body=@}" >> sent-bodies ;; esac
  done
}
'''
        sha = "0123456789abcdef0123456789abcdef01234567"
        run = "https://github.com/owner/repository/actions/runs/9"
        status = (f"api repos/owner/repository/statuses/{sha} -f state={{state}} -f context=L1 (dispatch) "
                  f"-f target_url={run} -f description=L1 {{l1}} (scope {{scope}})")
        pulls = "api -X GET repos/owner/repository/pulls -f state=open -f head=owner:feature/x --jq .[].number"
        jobs = ("api --paginate repos/owner/repository/actions/runs/9/jobs?filter=latest&per_page=100 --jq "
                '.jobs[] | select(.name | startswith("L1 / ")) | "| \\(.name | ltrimstr("L1 / ")) | '
                '\\(.conclusion // .status) |"')
        comments = ("api --paginate repos/owner/repository/issues/{pull}/comments?per_page=100 --jq "
                    '.[] | select(.user.login == "github-actions[bot]" and (.body | startswith("<!-- gyo-l1-dispatch -->"))) | .id')
        rows = "| linux-x64 | success |\n| windows-x64 | failure |"
        for case in (
            # (scope, l1, ref type, open pulls, existing comment ids, expected state, expected writes)
            ("success", "success", "branch", "7", "", "success", ["create 7"]),
            ("success", "failure", "branch", "7", "55\n66", "failure", ["update 55"]),
            ("success", "cancelled", "branch", "7\n8", "", "failure", ["create 7", "create 8"]),
            ("failure", "skipped", "branch", "", "", "failure", []),
            ("success", "success", "tag", "7", "", "success", None),
        ):
            scope, l1, ref_type, open_pulls, existing, state, writes = case
            with self.subTest(case=case), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                environment = dict(os.environ, GITHUB_REPOSITORY="owner/repository", GITHUB_REPOSITORY_OWNER="owner",
                                   GITHUB_RUN_ID="9", GITHUB_STEP_SUMMARY="summary", RUNNER_TEMP=temporary,
                                   SCOPE_RESULT=scope, L1_RESULT=l1, HEAD_SHA=sha, REF_TYPE=ref_type,
                                   BRANCH="feature/x", RUN_URL=run, STATUS_EXIT="0",
                                   PULLS=open_pulls, ROWS=rows,
                                   COMMENTS=existing)
                result = subprocess.run([bash, "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", prefix + script],
                                        cwd=root, env=environment, capture_output=True, text=True, timeout=10)
                self.assertEqual(result.returncode, 0, result.stderr)
                calls = (root / "gh-calls").read_text().splitlines()
                expected = [status.format(state=state, l1=l1, scope=scope)]
                if writes is not None:
                    expected.append(pulls)
                if writes:
                    expected.append(jobs)
                # The script joins RUNNER_TEMP with "/" on every host, Windows included.
                body = f"{temporary}/l1-dispatch-comment.md"
                for pull in open_pulls.split("\n") if writes else ():
                    expected.append(comments.format(pull=pull))
                    if existing:
                        expected.append(f"api -X PATCH repos/owner/repository/issues/comments/55 -F body=@{body}")
                    else:
                        expected.append(f"api repos/owner/repository/issues/{pull}/comments -F body=@{body}")
                self.assertEqual(calls, expected)
                if writes:
                    sent = (root / "sent-bodies").read_text()
                    self.assertTrue(sent.startswith("<!-- gyo-l1-dispatch -->\n"), sent)
                    for text in (f"### L1 (dispatch): {state}", f"- Commit: `{sha}`", f"- Run: {run}",
                                 "| linux-x64 | success |", "| windows-x64 | failure |"):
                        self.assertIn(text, sent)
                else:
                    self.assertFalse((root / "sent-bodies").exists())
        # A failed status write fails the report instead of passing silently.
        with tempfile.TemporaryDirectory() as temporary:
            environment = dict(os.environ, GITHUB_REPOSITORY="owner/repository", GITHUB_REPOSITORY_OWNER="owner",
                               GITHUB_RUN_ID="9", GITHUB_STEP_SUMMARY="summary", RUNNER_TEMP=temporary,
                               SCOPE_RESULT="success", L1_RESULT="success", HEAD_SHA=sha, REF_TYPE="branch",
                               BRANCH="feature/x", RUN_URL=run, STATUS_EXIT="1", PULLS="7", ROWS=rows, COMMENTS="")
            result = subprocess.run([bash, "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", prefix + script],
                                    cwd=temporary, env=environment, capture_output=True, text=True, timeout=10)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(len((Path(temporary) / "gh-calls").read_text().splitlines()), 1)

    def test_snapshot_channel_publishes_only_after_a_passed_default_branch_push(self):
        plan = job_block(self.quick, "snapshot_plan")
        snapshot = job_block(self.quick, "snapshot")
        # The gate covers L1 and Quick; GitHub's implicit success() applies
        # because no status function overrides it.
        self.assertRegex(plan, r"(?m)^    needs: gate$")
        self.assertRegex(snapshot, r"(?m)^    needs: \[quick, snapshot_plan\]$")
        for job in (plan, snapshot):
            self.assertEqual(re.search(r"(?m)^    if: (.+)$", job).group(1), SNAPSHOT_CONDITION)
            self.assertIn("ref: ${{ github.sha }}", step_using(job, "actions/checkout"))
            self.assertIn("persist-credentials: false", step_using(job, "actions/checkout"))
        self.assertNotRegex(self.quick, r"(?m)^  push:\n    branches: \[(?!master\])")
        self.assertIn('        run: python build/ci/common/release_channels.py trains --output "$GITHUB_OUTPUT"\n',
                      step_with(plan, "id: trains"))
        self.assertIn("trains: ${{ steps.trains.outputs.trains }}", plan)
        self.assertIn("matrix: ${{ fromJSON(needs.snapshot_plan.outputs.trains) }}", snapshot)
        self.assertRegex(snapshot, r"fail-fast:\s*false")
        # One group per train: publication and retention never race.
        self.assertRegex(snapshot, r"(?m)^    concurrency:\n      group: gyo-snapshot-\$\{\{ matrix\.train \}\}\n"
                                   r"      cancel-in-progress: false$")
        command = run_script(step_with(snapshot, "id: snapshot"))
        self.assertTrue(command.startswith('python build/ci/common/release_pipeline.py snapshot --train "$SNAPSHOT_TRAIN" '
                                           '--commit "$SOURCE_COMMIT"'), command)
        self.assertEqual(env_block(step_with(snapshot, "id: snapshot"), 8), {
            "GH_TOKEN": "${{ github.token }}", "GH_REPO": "${{ github.repository }}",
            "SNAPSHOT_TRAIN": "${{ matrix.train }}", "SOURCE_COMMIT": "${{ github.sha }}"})
        help_text = subprocess.run([sys.executable, str(ROOT / "build/ci/common/release_channels.py"), "trains", "--help"],
                                   text=True, capture_output=True, timeout=30, check=False)
        self.assertEqual(help_text.returncode, 0, help_text.stderr)
        self.assertIn("--output", help_text.stdout)
        # The gate stays the only required check and never waits for publication.
        self.assertRegex(job_block(self.quick, "gate"), r"(?m)^    needs: \[scope, catalogs, l1, quick\]$")

    def test_trial_channel_packages_labelled_pull_requests_and_manual_runs_only(self):
        trigger = [line.strip() for line in top_level_block(self.trial, "on").splitlines()
                   if line.strip() and not line.strip().startswith("#")]
        self.assertEqual(trigger, ["pull_request:", "types: [opened, synchronize, reopened, labeled]",
                                   "workflow_dispatch:"])
        self.assertNotRegex(self.trial, r"paths(-ignore)?:|branches(-ignore)?:|tags(-ignore)?:|push:")
        group = re.search(r"(?m)^  group:\s*(.+)$", top_level_block(self.trial, "concurrency")).group(1)
        # Only an event that can select packaging may supersede a running trial.
        self.assertIn(f"(github.event.action != 'labeled' || github.event.label.name == '{TRIAL_LABEL}')", group)
        self.assertIn("|| github.run_id }}", group)
        select = job_block(self.trial, "select")
        self.assertRegex(select, r"(?m)^    permissions:\n      contents: read\n      pull-requests: read\n    outputs:$")
        package = job_block(self.trial, "package")
        self.assertRegex(package, r"(?m)^    needs: select$")
        self.assertRegex(package, r"(?m)^    if: needs\.select\.outputs\.run_package == 'true'$")
        self.assertIn("uses: ./.github/workflows/build-and-validate.yml", package)
        self.assertIn("source_commit: ${{ github.sha }}", package)
        self.assertIn("profile: quick", package)
        self.assertNotIn("product:", package)
        self.assertNotRegex(self.trial, r"release_pipeline|gh release|/releases")

    def test_actual_trial_selector_reads_the_live_pull_request_only_for_pull_requests(self):
        bash = find_bash()
        if bash is None:
            if os.name == "nt":
                self.skipTest("Native Git Bash cannot execute in this Windows environment")
            self.fail("Bash is required by the Ubuntu trial selector")
        script = run_script(step_with(job_block(self.trial, "select"), "release_channels.py trial"))
        prefix = '''gh() { printf '%s\\n' "$*" >> gh-calls; [ "$GH_STATUS" = 0 ] || return "$GH_STATUS"; printf '%s\\n' "$LIVE_PULL_REQUEST"; }
python() { printf '%s\\n' "$@" > python-arguments; }
'''
        lookup = ["api repos/owner/repository/pulls/7 --jq {state: .state, labels: [.labels[].name]}"]
        live = json.dumps({"state": "open", "labels": [TRIAL_LABEL]})
        for event_name, gh_status, expected_gh in (("pull_request", 0, lookup), ("workflow_dispatch", 0, []),
                                                   ("pull_request", 1, lookup)):
            with self.subTest(event=event_name, gh_status=gh_status), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                environment = dict(os.environ, EVENT_NAME=event_name, PR_NUMBER="7" if event_name == "pull_request" else "",
                                   GITHUB_REPOSITORY="owner/repository", GITHUB_EVENT_PATH="event.json",
                                   GITHUB_OUTPUT="outputs", GITHUB_STEP_SUMMARY="summary",
                                   GH_STATUS=str(gh_status), LIVE_PULL_REQUEST=live)
                result = subprocess.run([bash, "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", prefix + script],
                                        cwd=root, env=environment, capture_output=True, text=True, timeout=10)
                calls = (root / "gh-calls").read_text().splitlines() if (root / "gh-calls").exists() else []
                self.assertEqual(calls, expected_gh)
                if gh_status:
                    self.assertNotEqual(result.returncode, 0)
                    self.assertFalse((root / "python-arguments").exists())
                    continue
                self.assertEqual(result.returncode, 0, result.stderr)
                arguments = (root / "python-arguments").read_text().splitlines()
                self.assertEqual(arguments[:6], ["build/ci/common/release_channels.py", "trial", "--event-name",
                                                 event_name, "--event-path", "event.json"])
                if event_name == "pull_request":
                    self.assertEqual(arguments[arguments.index("--live-pull-request") + 1], live)
                else:
                    self.assertNotIn("--live-pull-request", arguments)
        help_text = subprocess.run([sys.executable, str(ROOT / "build/ci/common/release_channels.py"), "trial", "--help"],
                                   text=True, capture_output=True, timeout=30, check=False)
        for option in ("--event-name", "--event-path", "--live-pull-request", "--output", "--summary"):
            self.assertIn(option, help_text.stdout)

    def test_build_record_lists_every_field_ci_reads(self):
        build = (ROOT / "build/cmake/GyoBuild.cmake").read_text(encoding="utf-8")
        write = next(line for line in build.splitlines() if "gyo-build.json" in line and line.startswith("file(WRITE"))
        for field in ("shader_host_tools", "go_modules", "go_services", "products"):
            self.assertIn(f'\\"{field}\\":', write)

    def test_every_external_action_is_pinned_to_a_full_commit(self):
        documents = sorted(WORKFLOWS.glob("*.yml")) + sorted((ROOT / ".github" / "actions").glob("*/action.yml"))
        self.assertIn(NATIVE_SETUP, documents)
        for document in documents:
            for reference in re.findall(r"(?m)^\s*(?:- )?uses:\s*([^\s#]+)", document.read_text(encoding="utf-8")):
                with self.subTest(document=document.name, uses=reference):
                    if reference.startswith("./"):
                        self.assertTrue((ROOT / reference).exists(), reference)
                    else:
                        self.assertRegex(reference, r"^[A-Za-z0-9_.-]+/[A-Za-z0-9_./-]+@[0-9a-f]{40}$")

    def test_common_ci_definitions_name_no_product_owner_unless_none_is_registered(self):
        # Product selection belongs to registry data; naming an owner in common
        # CI definitions or helpers would make removing that owner edit CI.
        # Registered games and tools require their directories, so directories
        # also cover disabled owners that the registry export leaves out. The
        # owner directories are the product kinds' (plugin_removal.PRODUCT_KINDS).
        folders = tuple(folder for folder, _ in PRODUCT_KINDS)
        owners = {entry.name for folder in folders if (ROOT / folder).is_dir()
                  for entry in (ROOT / folder).iterdir() if entry.is_dir() and not entry.name.startswith((".", "_"))}
        if not owners:
            # Not a pass: with no owner the list of names to look for is empty. The check resumes as soon as an
            # owner directory exists under one of the folders.
            self.skipTest(f"no product or tool owner directory under {', '.join(folders)}: no owner name to look for")
        sources = [*sorted(WORKFLOWS.glob("*.yml")), NATIVE_SETUP, *sorted((ROOT / "build/ci/common").glob("*.py"))]
        common = {path.relative_to(ROOT).as_posix(): path.read_text(encoding="utf-8") for path in sources}
        for owner in sorted(owners):
            name = re.escape(owner)
            # Only identifier-like uses count, so an owner named like ordinary
            # CI prose (quick, core, engine) does not collide: an owner path, a
            # quoted literal, an assignment or comparison value, or a product,
            # app, tool or game key.
            usage = re.compile(rf"(?:{'|'.join(map(re.escape, folders))})/{name}(?![A-Za-z0-9_])"
                               rf"|(['\"]){name}\1"
                               rf"|(?<![=!<>])=\s?{name}(?![A-Za-z0-9_./-])"
                               rf"|\b(?:products?|apps?|tools?|games?)\s*:\s*\[?\s*{name}(?![A-Za-z0-9_])")
            for path, text in common.items():
                with self.subTest(owner=owner, path=path):
                    match = usage.search(text)
                    self.assertIsNone(match, match and match.group(0))


if __name__ == "__main__":
    unittest.main()
