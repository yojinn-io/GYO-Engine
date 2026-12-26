"""Release policy tests; GitHub is faked and no remote writes are performed."""

import copy
import contextlib
import hashlib
import http.client
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import unittest
from unittest.mock import Mock, patch
import urllib.error
import urllib.request
import uuid

ROOT = Path(__file__).resolve().parents[3]
for folder in ("build", "build/ci/common", "build/acceptance/common"):
    sys.path.insert(0, str(ROOT / folder))

from release_pipeline import (TAG_VISIBILITY_DELAYS, ApiError, GitHubApi, SafeRedirectHandler, TransientApiError,
                              prepare_draft as _prepare_draft, retry_after_seconds, verify_remote_tag)
from release_support import (RELEASE_PLATFORMS, Package,
                             ReleaseError, archive_name as _archive_name, checksum_document,
                             load_packages as _load_packages, validate_archive as _validate_archive)
from release_channels import derive_trains, prepare_event
from package_contract import check_identity, manifest_digest, manifest_path, required_checks, inventory_digest


COMMIT = "a" * 40
OTHER_COMMIT = "b" * 40


APP = "sample_game"
ARCHIVE_ROOT = "gyo-" + APP
METADATA_PATH = ARCHIVE_ROOT + "/build_metadata.json"
EXPECTED_PAIRS = [(APP, platform) for platform in RELEASE_PLATFORMS]
# One archive and one checksum per expected product/platform pair.
ASSET_COUNT = 2 * len(EXPECTED_PAIRS)


def archive_name(platform, product=APP):
    return _archive_name(product, platform)


def validate_archive(name, data, platform, commit, product=APP):
    return _validate_archive(name, data, product, platform, commit)


def load_packages(directory, commit):
    return _load_packages(directory, commit, EXPECTED_PAIRS)


def prepare_draft(*args):
    return _prepare_draft(*args, expected_pairs=EXPECTED_PAIRS)


def manifest(platform="windows-x64", product=APP):
    executable = "bin/sample" + (".exe" if platform == "windows-x64" else "")
    return {
        "schema_version": 4, "configuration": "Release", "product": product, "kind": "toolchain" if product == "toolchain" else "game", "platform": platform,
        "executables": {f"{product}.main": {"owner": product, "role": "main", "path": executable, "runtime_dependencies": []}},
        "required_files": ["bin/data/config.json"], "native_files": [],
        "checks": [
            {"owner": product, "name": "startup", "command": ["@EXECUTABLE:main@", "--startup"],
             "environment": [], "timeout": 30, "profiles": ["quick", "release"],
             "platforms": list(RELEASE_PLATFORMS), "gpu": False},
            {"owner": product, "name": "content", "command": ["@EXECUTABLE:main@", "--validate"],
             "environment": [], "timeout": 30, "profiles": ["release"],
             "platforms": list(RELEASE_PLATFORMS), "gpu": False},
            {"owner": product, "name": "render", "command": ["@EXECUTABLE:main@", "--render"],
             "environment": [], "timeout": 30, "profiles": ["quick", "release"],
             "platforms": ["linux-x64"], "gpu": True},
        ],
    }


def evidence(contract, commit=COMMIT, profile="release"):
    return {"product": contract["product"], "kind": contract["kind"], "platform": contract["platform"], "source_revision": commit,
            "profile": profile, "manifest_sha256": manifest_digest(contract),
            "package_sha256": inventory_digest({name:{"sha256":hashlib.sha256(data).hexdigest()} for name,data in {
                next(iter(contract["executables"].values()))["path"]: b"unit-test executable fixture",
                "bin/data/config.json": b'{"content":"fixture"}',
                manifest_path(contract["product"]): json.dumps(contract).encode(),
            }.items()}),
            "context_sha256": None,
            "checks": [{"name": name, "passed": True, "exit_code": 0}
                       for name in ["package_files", *map(check_identity, required_checks(contract, profile))]]}


def package_contents(platform, product=APP):
    contract = manifest(platform, product)
    return {
        next(iter(contract["executables"].values()))["path"]: b"unit-test executable fixture",
        "bin/data/config.json": b'{"content":"fixture"}',
        manifest_path(product): json.dumps(contract).encode(),
    }


def package(platform="windows-x64", commit=COMMIT, *, product=APP, extra=(), extra_files=(), metadata_changes=None,
            timestamp=0, omit=(), empty=(), executable_mode=0o755):
    contract = manifest(platform, product)
    metadata = {"product": product, "kind": contract["kind"], "source_revision": commit, "platform": platform,
                "ci_smoke": evidence(contract, commit)}
    inventory = {name:{"sha256":hashlib.sha256(b"" if name in empty else data).hexdigest()}
                 for name,data in package_contents(platform, product).items() if name not in omit}
    for path,data in extra_files:
        inventory[path] = {"sha256":hashlib.sha256(data).hexdigest()}
    for member in extra:
        if member.issym():
            root_prefix = "gyo-" + product + "/"
            relative = member.name.removeprefix(root_prefix)
            inventory[relative] = {"link":member.linkname}
    metadata["ci_smoke"]["package_sha256"] = inventory_digest(inventory)
    metadata.update(metadata_changes or {})
    output = io.BytesIO()
    root = "gyo-" + product
    with tarfile.open(fileobj=output, mode="w:gz") as archive:
        data = json.dumps(metadata).encode()
        member = tarfile.TarInfo(root + "/build_metadata.json")
        member.mtime, member.size = timestamp, len(data)
        archive.addfile(member, io.BytesIO(data))
        for path, data in package_contents(platform, product).items():
            if path in omit:
                continue
            member = tarfile.TarInfo(f"{root}/{path}")
            member.mtime = timestamp
            member.mode = executable_mode if path == next(iter(contract["executables"].values()))["path"] else 0o644
            data = b"" if path in empty else data
            member.size = len(data)
            archive.addfile(member, io.BytesIO(data))
        for member in extra:
            archive.addfile(member)
        for path, data in extra_files:
            member = tarfile.TarInfo(f"{root}/{path}")
            member.size = len(data)
            archive.addfile(member, io.BytesIO(data))
    name = archive_name(platform, product)
    data = output.getvalue()
    return Package(product, platform, name, data, checksum_document(name, data))


def packages(**kwargs):
    return [package(platform, **kwargs) for platform in RELEASE_PLATFORMS]


class FakeGit:
    def __init__(self, head=COMMIT, tag=None):
        self.head, self.tag = head, tag
        self.calls = []

    def __call__(self, *args):
        self.calls.append(args)
        if args == ("rev-parse", "HEAD"):
            return self.head
        if args[0] == "check-ref-format":
            if "\n" in args[1] or ".." in args[1] or args[1].endswith("/"):
                raise ReleaseError("Invalid ref")
            return ""
        if args[0] == "rev-parse":
            return self.tag
        if args[0] == "tag":
            return args[2] if self.tag is not None else ""
        raise AssertionError(args)


class FakeApi:
    def __init__(self, *, release=True, commit=COMMIT):
        self.repository = "test/repo"
        self.release = ({"id": 42, "tag_name": "v1.2.3", "draft": True, "target_commitish": COMMIT,
                         "html_url": "https://github.com/test/repo/releases/tag/untagged-example",
                         "prerelease": False, "name": "User title", "body": "User release notes"}
                        if release else None)
        self.commit = commit
        self.assets = {}
        self.content = {}
        self.mutations = []
        self.calls = []
        self.upload_attempts = 0
        self.fail_upload_at = None
        self.race_create = False
        self.race_tag = False
        # The commit a concurrently created tag points to (default: the requested one).
        self.race_tag_commit = None
        # Reads of a just-created tag that still answer 404 (GitHub's read lag).
        self.tag_read_lag = 0
        self.unreadable_tag_reads = 0
        self.race_upload = False
        self.annotated = False
        self.move_after_upload = False
        self.publish_after_upload = False
        self.publish_on_refresh = False
        self.other_releases = []

    def add_asset(self, name, data):
        asset_id = len(self.content) + 1
        self.assets[name] = {"id": asset_id, "name": name, "state": "uploaded"}
        self.content[asset_id] = data

    def request(self, method, path, data=None):
        self.calls.append((method, path, data))
        if method == "GET" and path.startswith("/git/ref/tags/"):
            if self.unreadable_tag_reads:
                self.unreadable_tag_reads -= 1
                raise ApiError(404, "Not found")
            if self.commit is None:
                raise ApiError(404, "Not found")
            return {"object": {"type": "tag" if self.annotated else "commit", "sha": self.commit}}
        if path.startswith("/git/tags/"):
            return {"object": {"type": "commit", "sha": self.commit}}
        if method == "POST" and path == "/git/refs":
            self.mutations.append((method, path, data))
            self.commit = self.race_tag_commit or data["sha"]
            self.unreadable_tag_reads = self.tag_read_lag
            if self.race_tag:
                raise ApiError(422, "Concurrent tag created")
            return {"object": {"type": "commit", "sha": self.commit}}
        if method == "GET" and path.startswith("/releases?"):
            page = int(path.rsplit("page=", 1)[1])
            releases = self.other_releases + ([self.release] if self.release else [])
            return copy.deepcopy(releases[(page - 1) * 100:page * 100])
        if method == "GET" and path == "/releases/42":
            if self.publish_on_refresh:
                self.release["draft"] = False
            return copy.deepcopy(self.release)
        if method == "GET" and path.startswith("/releases/42/assets?"):
            return list(self.assets.values())
        if method == "POST" and path == "/releases":
            self.mutations.append((method, path, data))
            self.release = {"id": 42, "html_url": "https://github.com/test/repo/releases/tag/untagged-example",
                            **data}
            if self.race_create:
                raise ApiError(422, "Already exists")
            return copy.deepcopy(self.release)
        raise AssertionError((method, path, data))

    def download(self, asset_id):
        return self.content[asset_id]

    def upload(self, release_id, name, data):
        self.upload_attempts += 1
        if self.upload_attempts == self.fail_upload_at:
            raise ApiError(503, "Temporarily unavailable")
        if name in self.assets:
            raise ApiError(422, "Already exists")
        self.add_asset(name, data)
        self.mutations.append(("UPLOAD", name, data))
        if self.move_after_upload:
            self.commit = OTHER_COMMIT
        if self.publish_after_upload:
            self.release["draft"] = False
        if self.race_upload:
            raise ApiError(422, "Concurrent upload completed")


class PrepareTests(unittest.TestCase):
    TRAINS = derive_trains(EXPECTED_PAIRS)

    def event(self, version="v1.2.3", prerelease=False, train=APP):
        return {"inputs": {"train": train, "version": version, "prerelease": prerelease}}

    def prepare(self, event=None, git=None, ref="refs/heads/feature/rendering", name="workflow_dispatch"):
        return prepare_event(name, event or self.event(), COMMIT, ref, git or FakeGit(), trains=self.TRAINS,
                             evidence=lambda train: ())

    def test_manual_branch_request_is_bound_to_event_commit(self):
        git = FakeGit()
        self.assertEqual(self.prepare(git=git),
                         {"tag": f"{APP}-v1.2.3", "commit": COMMIT, "prerelease": "false",
                          "train": APP, "product": APP, "l4_items": "", "l4_evidence": ""})
        self.assertIn(("check-ref-format", "refs/heads/feature/rendering"), git.calls)
        self.assertFalse(any(args[0] == "merge-base" for args in git.calls))

    def test_only_explicit_manual_dispatch_is_accepted(self):
        for name in ("push", "pull_request", "release", "schedule"):
            with self.subTest(name=name), self.assertRaises(ReleaseError):
                self.prepare(name=name)

    def test_branch_selection_rejects_tags_and_invalid_refs(self):
        for ref in ("refs/tags/v1.2.3", "main", "refs/heads/../bad", "refs/heads/",
                    "refs/heads/main\ninjected=true"):
            with self.subTest(ref=ref), self.assertRaises(ReleaseError):
                self.prepare(ref=ref)

    def test_new_tag_and_matching_existing_tag_are_allowed(self):
        for tag in (None, COMMIT):
            with self.subTest(tag=tag):
                self.assertEqual(self.prepare(git=FakeGit(tag=tag))["commit"], COMMIT)

    def test_wrong_checkout_and_conflicting_version_fail(self):
        for git in (FakeGit(head=OTHER_COMMIT), FakeGit(tag=OTHER_COMMIT)):
            with self.subTest(git=git), self.assertRaises(ReleaseError):
                self.prepare(git=git)

    def test_semver_and_prerelease_form_validation(self):
        for version in ("v0.0.0", "v1.2.3", "v1.2.3-rc.1", "v1.2.3+build.007",
                        "v1.2.3-alpha.1+sha.abc"):
            for value in (True, False, "true", "false"):
                with self.subTest(version=version, value=value):
                    result = self.prepare(self.event(version, value))
                    self.assertEqual(result["tag"], f"{APP}-{version}")
                    self.assertEqual(result["prerelease"], str(value).lower())
        for version in ("", "1.2.3", "v01.2.3", "v1.2", "v1.2.3-01", "v1.2.3-rc..1",
                        "v1.2.3\ninjected=true", "v1.2.3 ", "v1.2.3/extra", 123):
            with self.subTest(version=version), self.assertRaises(ReleaseError):
                self.prepare(self.event(version))
        for value in ("yes", "False", "1", 1, None):
            with self.subTest(value=value), self.assertRaises(ReleaseError):
                self.prepare(self.event(prerelease=value))


class PackageTests(unittest.TestCase):
    def test_undeclared_files_are_rejected_at_every_package_location(self):
        for path in (f"bin/assets/{APP}/nested/rogue.exe", "share/extra/rogue.exe", "rogue"):
            with self.subTest(path=path):
                item = package(extra_files=[(path, b"unregistered program")])
                with self.assertRaisesRegex(ReleaseError, "Unregistered"):
                    validate_archive(item.name, item.data, item.platform, COMMIT)

    def setUp(self):
        self.root = Path(__file__).resolve().parents[3] / "build" / "release-policy-tests"
        self.root.mkdir(parents=True, exist_ok=True)
        self.work = self.root / str(uuid.uuid4())
        self.work.mkdir()

    def tearDown(self):
        # Guard recursive removal to this test's newly created workspace directory.
        target = self.work.resolve()
        if target.parent != self.root.resolve():
            raise RuntimeError("Refusing cleanup outside the test workspace")
        shutil.rmtree(target)

    def tool_registry_arguments(self):
        """A synthetic tool registry with one packageable release tool on every platform.

        The CLI cases below read it instead of the repository's registry, so they
        exercise the release flow whatever products and tools the checkout holds.
        """
        registry = self.work / "tools.csv"
        registry.write_text("name,description,version,enabled,default,release,windows,linux,macos\n"
                            "sample_tool,,,true,false,true,true,true,true\n", encoding="utf-8")
        descriptor = self.work / "tool-sources/tools/sample_tool/project.json"
        descriptor.parent.mkdir(parents=True)
        descriptor.write_text(json.dumps({"version": 2, "default_variant": "native", "requires_games": {},
                                          "variants": {"native": {"components": [], "packageable": True}}}),
                              encoding="utf-8")
        return ["--tool-registry", str(registry), "--repository-root", str(self.work / "tool-sources")]

    def write_packages(self, inputs=None):
        for item in inputs or packages():
            (self.work / item.name).write_bytes(item.data)
            (self.work / (item.name + ".sha256")).write_bytes(item.checksum_data)

    def test_complete_matrix_loads(self):
        self.write_packages()
        self.assertEqual(len(load_packages(self.work, COMMIT)), len(RELEASE_PLATFORMS))

    def test_metadata_only_archives_fail_for_every_platform(self):
        for platform in RELEASE_PLATFORMS:
            item = package(platform, omit=tuple(package_contents(platform)))
            with self.subTest(platform=platform), self.assertRaisesRegex(ReleaseError, "Missing required"):
                validate_archive(item.name, item.data, platform, COMMIT)

    def test_each_required_file_must_exist_and_be_nonempty(self):
        for platform in RELEASE_PLATFORMS:
            for path in package_contents(platform):
                for option, message in (("omit", "Missing required"), ("empty", "nonempty and regular")):
                    item = package(platform, **{option: (path,)})
                    with self.subTest(platform=platform, path=path, option=option), self.assertRaisesRegex(ReleaseError, message):
                        validate_archive(item.name, item.data, platform, COMMIT)

    def test_required_file_cannot_be_a_directory_or_link(self):
        for platform in RELEASE_PLATFORMS:
            for path in package_contents(platform):
                for kind in (tarfile.DIRTYPE, tarfile.SYMTYPE, tarfile.LNKTYPE):
                    member = tarfile.TarInfo(f"{ARCHIVE_ROOT}/{path}")
                    member.type = kind
                    member.linkname = (METADATA_PATH if kind == tarfile.LNKTYPE else "fixture-target")
                    item = package(platform, omit=(path,), extra=(member,))
                    with self.subTest(platform=platform, path=path, kind=kind), self.assertRaisesRegex(ReleaseError, "nonempty and regular|Only native files"):
                        validate_archive(item.name, item.data, platform, COMMIT)

    def test_unix_executable_requires_owner_execute_mode(self):
        for mode in (0o644, 0o001, 0o010):
            item = package("linux-x64", executable_mode=mode)
            with self.subTest(mode=mode), self.assertRaisesRegex(ReleaseError, "execute permission"):
                validate_archive(item.name, item.data, item.platform, COMMIT)
        item = package("windows-x64", executable_mode=0o644)
        validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_prepare_cli_writes_github_outputs(self):
        # Exercise the real subprocess entry point, including embedded Python's isolated path.
        commit = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
        event_path, output_path = self.work / "event.json", self.work / "outputs.txt"
        registry = self.work / "games.csv"
        registry.write_text("name,description,version,enabled,windows,linux,macos\n"
                            "sample_game,,,true,true,false,false\n", encoding="utf-8")
        event_path.write_text(json.dumps({"inputs": {"train": "sample_game", "version": "v9876.5432.10101",
                                                     "prerelease": "false"}}), encoding="utf-8")
        result = subprocess.run([
            sys.executable, str(ROOT / "build/ci/common/release_pipeline.py"),
            "prepare", "--event-path", str(event_path), "--event-name", "workflow_dispatch", "--ref", "refs/heads/main",
            "--commit", commit, "--output", str(output_path),
            "--registry", str(registry), *self.tool_registry_arguments(),
        ], text=True, capture_output=True, check=False)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(output_path.read_text(encoding="utf-8"),
                         f"tag=sample_game-v9876.5432.10101\ncommit={commit}\nprerelease=false\n"
                         "train=sample_game\nproduct=sample_game\nl4_items=\nl4_evidence=\n")

    def test_cli_refuses_the_tools_train_while_no_tool_is_registered(self):
        # No tool, no toolchain package: Prepare Release stops at its first
        # job, and a draft or snapshot stops before reading any archive, each
        # with the reason. A registered release tool lifts the refusal.
        commit = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
        registry, tools = self.work / "games.csv", self.work / "tools.csv"
        registry.write_text("name,description,version,enabled,windows,linux,macos\n", encoding="utf-8")
        tools.write_text("name,description,version,enabled,default,release,windows,linux,macos\n", encoding="utf-8")
        event = self.work / "event.json"
        event.write_text(json.dumps({"inputs": {"train": "tools", "version": "v2099.12.1"}}), encoding="utf-8")
        output = self.work / "outputs.txt"
        script = [sys.executable, str(ROOT / "build/ci/common/release_pipeline.py")]
        empty = ["--registry", str(registry), "--tool-registry", str(tools), "--repository-root", str(self.work)]
        prepare = ["prepare", "--event-path", str(event), "--event-name", "workflow_dispatch",
                   "--ref", "refs/heads/main", "--commit", commit, "--output", str(output)]
        archives = ["--train", "tools", "--commit", commit, "--package-directory", str(self.work),
                    "--service-directory", str(self.work), "--output", str(output)]
        commands = {"prepare": prepare,
                    "draft": ["draft", "--tag", "tools-v2099.12.1", "--prerelease", "false", *archives],
                    "snapshot": ["snapshot", *archives]}
        environment = {**os.environ, "GH_TOKEN": "", "GH_REPO": ""}
        for name, command in commands.items():
            with self.subTest(command=name):
                result = subprocess.run([*script, *command, *empty], text=True, capture_output=True, check=False,
                                        env=environment)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertIn("Train tools has nothing to release: no enabled release tool is registered", result.stderr)
                self.assertFalse(output.exists())
        result = subprocess.run([*script, *prepare, "--registry", str(registry), *self.tool_registry_arguments()],
                                text=True, capture_output=True, check=False, env=environment)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("tag=tools-v2099.12.1\n", output.read_text(encoding="utf-8"))

    def test_prepare_cli_requires_the_declared_release_evidence(self):
        commit = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
        registry, contracts = self.work / "games.csv", self.work / "contracts"
        registry.write_text("name,description,version,enabled,windows,linux,macos\n"
                            "sample_game,,,true,true,false,false\n", encoding="utf-8")
        tool_registry = self.tool_registry_arguments()
        contract = contracts / "build/acceptance/sample_game/checks.json"
        contract.parent.mkdir(parents=True)
        contract.write_text(json.dumps({"version": 1, "checks": [], "release_evidence": [
            {"name": "visible_latency", "description": "Timed GUI latency run", "platforms": ["windows-x64"]}]}),
            encoding="utf-8")

        def prepare(inputs):
            event_path, output_path = self.work / "event.json", self.work / "outputs.txt"
            output_path.unlink(missing_ok=True)
            event_path.write_text(json.dumps({"inputs": {"train": "sample_game", "version": "v9876.5432.10101",
                                                         "prerelease": "false", **inputs}}), encoding="utf-8")
            result = subprocess.run([
                sys.executable, str(ROOT / "build/ci/common/release_pipeline.py"),
                "prepare", "--event-path", str(event_path), "--event-name", "workflow_dispatch",
                "--ref", "refs/heads/main", "--commit", commit, "--output", str(output_path),
                "--registry", str(registry), *tool_registry, "--acceptance-root", str(contracts),
            ], text=True, capture_output=True, check=False)
            return result, output_path

        for inputs in ({}, {"l4_evidence": ""}):
            with self.subTest(inputs=inputs):
                result, output_path = prepare(inputs)
                self.assertEqual(result.returncode, 1)
                self.assertIn("requires real-device (L4) release evidence for: visible_latency", result.stderr)
                self.assertFalse(output_path.exists())
        result, output_path = prepare({"l4_evidence": "https://github.com/example/repo/discussions/5"})
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(output_path.read_text(encoding="utf-8").endswith(
            "l4_items=visible_latency\nl4_evidence=https://github.com/example/repo/discussions/5\n"))
        # A leading dash fails at prepare, before the release build runs.
        result, output_path = prepare({"l4_evidence": "-issue#12"})
        self.assertEqual(result.returncode, 1)
        self.assertIn("l4_evidence must not start with '-'", result.stderr)
        self.assertFalse(output_path.exists())

    def test_draft_cli_reads_a_dash_value_in_the_workflow_form(self):
        # The workflow passes --l4-evidence=VALUE, which argparse never reads
        # as another option; the mismatched commit stops before any API call.
        registry = self.work / "games.csv"
        registry.write_text("name,description,version,enabled,windows,linux,macos\n"
                            "sample_game,,,true,true,false,false\n", encoding="utf-8")
        result = subprocess.run([
            sys.executable, str(ROOT / "build/ci/common/release_pipeline.py"),
            "draft", "--train", "sample_game", "--tag", "sample_game-v1.0.0", "--commit", "0" * 40,
            "--prerelease", "false", "--package-directory", str(self.work), "--service-directory", str(self.work),
            "--l4-evidence=-issue#12", "--output", str(self.work / "outputs.txt"),
            "--registry", str(registry), *self.tool_registry_arguments(),
        ], text=True, capture_output=True, check=False, env={**os.environ, "GH_TOKEN": "", "GH_REPO": ""})
        self.assertEqual(result.returncode, 1)
        self.assertNotIn("expected one argument", result.stderr)
        self.assertIn("does not match the selected source commit", result.stderr)

    def test_missing_platform_and_unexpected_file_fail(self):
        self.write_packages(packages()[:1])
        with self.assertRaisesRegex(ReleaseError, "missing="):
            load_packages(self.work, COMMIT)
        self.write_packages()
        # A package of a platform that is not published is as unexpected as any other file.
        for name in ("extra.txt", "gyo-sample_game-macos-arm64.tar.gz"):
            (self.work / name).write_text("unexpected")
            with self.subTest(name=name), self.assertRaisesRegex(ReleaseError, f"extra=.*{re.escape(name)}"):
                load_packages(self.work, COMMIT)
            (self.work / name).unlink()

    def test_bad_sha256_fails(self):
        self.write_packages()
        (self.work / (archive_name("linux-x64") + ".sha256")).write_text("0" * 64)
        with self.assertRaisesRegex(ReleaseError, "SHA256"):
            load_packages(self.work, COMMIT)

    def test_wrong_commit_platform_and_missing_smoke_fail(self):
        for metadata in ({"source_revision": OTHER_COMMIT}, {"platform": "linux-x64"},
                         {"ci_smoke": {}}, {"ci_smoke": {"headless": "passed"}}):
            item = package(metadata_changes=metadata)
            with self.subTest(metadata=metadata), self.assertRaises(ReleaseError):
                validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_declared_gpu_check_cannot_be_missing_failed_or_skipped(self):
        contract = manifest("linux-x64")
        for changed in ([], [{"name": f"{APP}.render", "passed": False, "exit_code": 7}],
                        [{"name": f"{APP}.render", "passed": True, "exit_code": 7}]):
            smoke = evidence(contract)
            smoke["checks"] = [row for row in smoke["checks"] if row["name"] != f"{APP}.render"] + changed
            item = package("linux-x64", metadata_changes={"ci_smoke": smoke})
            with self.subTest(changed=changed), self.assertRaises(ReleaseError):
                validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_quick_packages_cannot_be_published(self):
        item = package(metadata_changes={"ci_smoke": evidence(manifest(), profile="quick")})
        with self.assertRaisesRegex(ReleaseError, "identity/profile"):
            validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_dynamic_matrix_supports_multiple_apps_and_asymmetric_platforms(self):
        inputs = [package("linux-x64"), package("windows-x64", product="second_app")]
        self.write_packages(inputs)
        expected = [(item.product, item.platform) for item in inputs]
        self.assertEqual(len(_load_packages(self.work, COMMIT, expected)), 2)
        api = FakeApi(release=False, commit=None)
        _prepare_draft(api, "v1.2.3", COMMIT, False, inputs, expected_pairs=expected)
        self.assertEqual(len(api.assets), 4)
        for wrong in (expected[:-1], expected + [("second_app", "macos-arm64")], []):
            with self.subTest(wrong=wrong), self.assertRaises(ReleaseError):
                _load_packages(self.work, COMMIT, wrong)

    def test_duplicate_app_platform_packages_fail_before_remote_access(self):
        inputs = [*packages(), package()]
        api = FakeApi(release=False, commit=None)
        with self.assertRaises(ReleaseError):
            prepare_draft(api, "v1.2.3", COMMIT, False, inputs)
        self.assertEqual(api.calls, [])

    def test_archive_rejects_another_game_installation_even_with_valid_own_evidence(self):
        other = json.dumps(manifest(product="other_game")).encode()
        item = package(extra_files=[(manifest_path("other_game"), other)])
        with self.assertRaisesRegex(ReleaseError, "another product installation: other_game"):
            validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_path_traversal_absolute_and_duplicate_members_fail(self):
        for name in ("../escape", "/absolute", "gyo-sample_game/../../escape", "other/file",
                     "gyo-sample_game\\escape", "C:/escape", METADATA_PATH):
            item = package(extra=[tarfile.TarInfo(name)])
            with self.subTest(name=name), self.assertRaises(ReleaseError):
                validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_relative_library_symlinks_are_allowed(self):
        link = tarfile.TarInfo(f"{ARCHIVE_ROOT}/lib/libSDL3.dylib")
        link.type, link.linkname = tarfile.SYMTYPE, "libSDL3.0.dylib"
        contract = manifest()
        contract["native_files"] = ["lib/libSDL3.dylib", "lib/libSDL3.0.dylib"]
        with patch("test_release_pipeline.manifest", return_value=contract):
            item = package(extra=[link], extra_files=[("lib/libSDL3.0.dylib", b"native library")])
        validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_declared_native_link_requires_a_confined_regular_target(self):
        contract = manifest()
        contract["native_files"] = ["lib/first.so", "lib/second.so"]
        first = tarfile.TarInfo(f"{ARCHIVE_ROOT}/lib/first.so")
        first.type, first.linkname = tarfile.SYMTYPE, "second.so"
        second = tarfile.TarInfo(f"{ARCHIVE_ROOT}/lib/second.so")
        second.type, second.linkname = tarfile.SYMTYPE, "first.so"
        for members in ([first], [first, second]):
            with patch("test_release_pipeline.manifest", return_value=contract):
                item = package(extra=members)
            with self.subTest(count=len(members)), self.assertRaises(ReleaseError):
                validate_archive(item.name, item.data, item.platform, COMMIT)

    def test_toolchain_archive_requires_exact_selected_tool_owners(self):
        item = package(product="toolchain")
        _validate_archive(item.name, item.data, item.product, item.platform, COMMIT,
                          expected_tool_owners={"toolchain"})
        for expected in ({"first", "second"}, {"toolchain", "missing"}, set()):
            with self.subTest(expected=expected), self.assertRaises(ReleaseError):
                _validate_archive(item.name, item.data, item.product, item.platform, COMMIT,
                                  expected_tool_owners=expected)

    def test_escaping_links_and_special_devices_fail(self):
        for target in ("../../escape", "/tmp/escape", "C:\\escape"):
            link = tarfile.TarInfo(f"{ARCHIVE_ROOT}/lib/link")
            link.type, link.linkname = tarfile.SYMTYPE, target
            item = package(extra=[link])
            with self.subTest(target=target), self.assertRaises(ReleaseError):
                validate_archive(item.name, item.data, item.platform, COMMIT)
        device = tarfile.TarInfo(f"{ARCHIVE_ROOT}/device")
        device.type = tarfile.CHRTYPE
        item = package(extra=[device])
        with self.assertRaises(ReleaseError):
            validate_archive(item.name, item.data, item.platform, COMMIT)


class DraftTests(unittest.TestCase):
    def setUp(self):
        redirect = contextlib.redirect_stdout(io.StringIO())
        redirect.__enter__()
        self.addCleanup(redirect.__exit__, None, None, None)

    def test_new_version_creates_tag_then_draft_then_every_asset(self):
        api = FakeApi(release=False, commit=None)
        result = prepare_draft(api, "v1.2.3", COMMIT, True, packages())
        self.assertEqual(result, {
            "release_id": "42", "release_url": api.release["html_url"], "tag": "v1.2.3", "commit": COMMIT})
        self.assertEqual(len(api.assets), ASSET_COUNT)
        self.assertEqual(api.mutations[0], ("POST", "/git/refs", {"ref": "refs/tags/v1.2.3", "sha": COMMIT}))
        self.assertEqual(api.mutations[1][1], "/releases")
        self.assertTrue(api.release["draft"])
        self.assertTrue(api.release["prerelease"])
        self.assertEqual(api.release["target_commitish"], COMMIT)
        self.assertFalse(any(method in ("PATCH", "DELETE") for method, _, _ in api.calls))

    def test_existing_tag_is_never_recreated_or_moved(self):
        api = FakeApi(release=False)
        prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(api.mutations[0][1], "/releases")
        self.assertFalse(any(path == "/git/refs" for _, path, _ in api.calls))

    def test_unexpected_managed_assets_block_all_remote_mutation(self):
        extra = package(product="other_game", commit=OTHER_COMMIT)
        for names in ((extra.name,), (extra.name + ".sha256",),
                      (extra.name, extra.name + ".sha256")):
            api = FakeApi()
            for name in names:
                api.add_asset(name, extra.data if name == extra.name else b"invalid checksum")
            original_assets = copy.deepcopy(api.assets)
            with self.subTest(names=names), self.assertRaisesRegex(ReleaseError, "unexpected managed"):
                prepare_draft(api, "v1.2.3", COMMIT, False, packages())
            self.assertEqual(api.mutations, [])
            self.assertEqual(api.assets, original_assets)

    def test_unmanaged_attachments_are_preserved(self):
        api = FakeApi()
        attachments = {"release-notes.md": b"manual notes", "user-data.tar.gz": b"user attachment"}
        for name, data in attachments.items():
            api.add_asset(name, data)
        prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(len(api.assets), ASSET_COUNT + len(attachments))
        for name, data in attachments.items():
            self.assertEqual(api.download(api.assets[name]["id"]), data)
        self.assertFalse(any(method in ("PATCH", "DELETE") for method, _, _ in api.calls))

    def test_final_verification_rejects_managed_assets_added_during_upload(self):
        api = FakeApi()
        upload = api.upload
        extra = package(product="other_game", commit=OTHER_COMMIT)

        def upload_with_unexpected_asset(release_id, name, data):
            result = upload(release_id, name, data)
            if api.upload_attempts == ASSET_COUNT:
                api.add_asset(extra.name, extra.data)
            return result

        with patch.object(api, "upload", side_effect=upload_with_unexpected_asset):
            with self.assertRaisesRegex(ReleaseError, "unexpected managed"):
                prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertIn(extra.name, api.assets)
        self.assertFalse(any(method in ("PATCH", "DELETE") for method, _, _ in api.calls))

    def test_repeated_preparation_preserves_notes_prerelease_and_existing_archives(self):
        api = FakeApi()
        original_release = copy.deepcopy(api.release)
        prepare_draft(api, "v1.2.3", COMMIT, True, packages(timestamp=1))
        initial_mutations = len(api.mutations)
        prepare_draft(api, "v1.2.3", COMMIT, True, packages(timestamp=2))
        self.assertEqual(len(api.mutations), initial_mutations)
        self.assertEqual(api.release, original_release)

    def test_branch_target_commitish_is_allowed_with_exact_existing_tag(self):
        api = FakeApi()
        api.release["target_commitish"] = "master"
        prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(len(api.assets), ASSET_COUNT)
        self.assertEqual(api.release["target_commitish"], "master")

    def test_missing_platform_or_invalid_archive_never_creates_a_tag(self):
        for inputs in (packages()[:1], [package(commit=OTHER_COMMIT), *packages()[1:]],
                       [package(omit=("bin/sample.exe",)), *packages()[1:]]):
            api = FakeApi(release=False, commit=None)
            with self.subTest(inputs=inputs), self.assertRaises(ReleaseError):
                prepare_draft(api, "v1.2.3", COMMIT, False, inputs)
            self.assertEqual(api.calls, [])
            self.assertEqual(api.mutations, [])

    def test_invalid_version_fails_before_any_api_call(self):
        api = FakeApi(release=False, commit=None)
        with self.assertRaises(ReleaseError):
            prepare_draft(api, "bad/version", COMMIT, False, packages())
        self.assertEqual(api.calls, [])

    def test_published_or_immutable_release_blocks_tag_creation_and_uploads(self):
        for missing_tag in (False, True):
            for field, value in (("draft", False), ("immutable", True)):
                api = FakeApi(commit=None if missing_tag else COMMIT)
                api.release[field] = value
                with self.subTest(field=field, missing_tag=missing_tag), self.assertRaisesRegex(ReleaseError, "published or immutable"):
                    prepare_draft(api, "v1.2.3", COMMIT, False, packages())
                self.assertEqual(api.mutations, [])

    def test_existing_draft_without_tag_is_not_guessed_from_target_commitish(self):
        api = FakeApi(commit=None)
        with self.assertRaisesRegex(ReleaseError, "no version tag"):
            prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(api.mutations, [])

    def test_moved_tag_prevents_mutation(self):
        api = FakeApi(commit=OTHER_COMMIT)
        with self.assertRaisesRegex(ReleaseError, "different commit"):
            prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(api.mutations, [])

    def test_existing_wrong_commit_or_corrupt_checksum_blocks_all_uploads(self):
        for wrong_commit in (True, False):
            api = FakeApi()
            item = package("linux-x64", OTHER_COMMIT if wrong_commit else COMMIT)
            api.add_asset(item.name, item.data)
            api.add_asset(item.name + ".sha256", item.checksum_data if wrong_commit else b"corrupt")
            with self.subTest(wrong_commit=wrong_commit), self.assertRaises(ReleaseError):
                prepare_draft(api, "v1.2.3", COMMIT, False, packages())
            self.assertEqual(api.mutations, [])

    def test_an_archive_of_an_unpublished_platform_in_the_draft_blocks_every_mutation(self):
        for name in ("gyo-sample_game-macos-arm64.tar.gz", "gyo-sample_game-macos-arm64.tar.gz.sha256"):
            api = FakeApi()
            api.add_asset(name, b"left from when macOS was published")
            with self.subTest(name=name), self.assertRaisesRegex(ReleaseError, "unexpected managed"):
                prepare_draft(api, "v1.2.3", COMMIT, False, packages())
            self.assertEqual(api.mutations, [])

    def test_interrupted_upload_recovers_checksum_without_replacing_archive(self):
        api = FakeApi()
        api.fail_upload_at = 2
        with self.assertRaises(ApiError):
            prepare_draft(api, "v1.2.3", COMMIT, False, packages(timestamp=1))
        self.assertEqual(len(api.assets), 1)
        api.fail_upload_at = None
        prepare_draft(api, "v1.2.3", COMMIT, False, packages(timestamp=2))
        self.assertEqual(len(api.assets), ASSET_COUNT)
        self.assertEqual(len(api.mutations), ASSET_COUNT)

    def test_orphan_checksum_requires_matching_archive(self):
        api = FakeApi()
        item = package(timestamp=1)
        api.add_asset(item.name + ".sha256", item.checksum_data)
        with self.assertRaises(ReleaseError):
            prepare_draft(api, "v1.2.3", COMMIT, False, packages(timestamp=2))
        self.assertEqual(api.mutations, [])
        prepare_draft(api, "v1.2.3", COMMIT, False, [item, *packages()[1:]])
        self.assertEqual(len(api.assets), ASSET_COUNT)

    def test_tag_is_rechecked_between_uploads(self):
        api = FakeApi()
        api.move_after_upload = True
        with self.assertRaisesRegex(ReleaseError, "moved"):
            prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(len(api.mutations), 1)

    def test_premature_human_publish_stops_before_the_next_upload(self):
        for before_first in (True, False):
            api = FakeApi()
            api.publish_on_refresh = before_first
            api.publish_after_upload = not before_first
            with self.subTest(before_first=before_first), self.assertRaisesRegex(ReleaseError, "published or immutable"):
                prepare_draft(api, "v1.2.3", COMMIT, False, packages())
            self.assertEqual(len(api.mutations), 0 if before_first else 1)

    def test_tag_draft_and_asset_creation_races_are_idempotent(self):
        api = FakeApi(release=False, commit=None)
        api.race_tag = api.race_create = api.race_upload = True
        prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(len(api.assets), ASSET_COUNT)
        self.assertTrue(api.release["draft"])

    def test_created_tag_not_yet_readable_is_reread_before_the_draft(self):
        api = FakeApi(release=False, commit=None)
        api.tag_read_lag = 2
        delays = []
        _prepare_draft(api, "v1.2.3", COMMIT, False, packages(), expected_pairs=EXPECTED_PAIRS, sleep=delays.append)
        self.assertEqual(delays, list(TAG_VISIBILITY_DELAYS[:2]))
        self.assertEqual([path for _, path, _ in api.mutations[:2]], ["/git/refs", "/releases"])
        self.assertEqual(len(api.assets), ASSET_COUNT)

    def test_created_tag_that_stays_unreadable_fails_before_the_draft(self):
        api = FakeApi(release=False, commit=None)
        api.tag_read_lag = len(TAG_VISIBILITY_DELAYS) + 1
        delays = []
        with self.assertRaisesRegex(ReleaseError, "missing or moved away"):
            _prepare_draft(api, "v1.2.3", COMMIT, False, packages(), expected_pairs=EXPECTED_PAIRS,
                           sleep=delays.append)
        self.assertEqual(delays, list(TAG_VISIBILITY_DELAYS))
        self.assertEqual([path for _, path, _ in api.mutations], ["/git/refs"])

    def test_concurrent_tag_on_another_commit_fails_without_waiting(self):
        api = FakeApi(release=False, commit=None)
        api.race_tag = True
        api.race_tag_commit = OTHER_COMMIT
        delays = []
        with self.assertRaisesRegex(ReleaseError, "missing or moved away"):
            _prepare_draft(api, "v1.2.3", COMMIT, False, packages(), expected_pairs=EXPECTED_PAIRS,
                           sleep=delays.append)
        self.assertEqual(delays, [])
        self.assertEqual([path for _, path, _ in api.mutations], ["/git/refs"])

    def test_annotated_tag_is_peeled(self):
        api = FakeApi()
        api.annotated = True
        verify_remote_tag(api, "v1.2.3", COMMIT)
        self.assertTrue(any(path.startswith("/git/tags/") for _, path, _ in api.calls))

    def test_draft_discovery_paginates_without_tag_endpoint(self):
        api = FakeApi()
        api.other_releases = [{"id": 100 + index, "tag_name": f"other-{index}"} for index in range(100)]
        prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertTrue(any("page=2" in path for _, path, _ in api.calls))
        self.assertFalse(any(path.startswith("/releases/tags/") for _, path, _ in api.calls))

    def test_duplicate_drafts_fail_without_mutations(self):
        api = FakeApi()
        api.other_releases = [copy.deepcopy(api.release)]
        with self.assertRaisesRegex(ReleaseError, "Multiple releases"):
            prepare_draft(api, "v1.2.3", COMMIT, False, packages())
        self.assertEqual(api.mutations, [])


class TransportTests(unittest.TestCase):
    def test_transient_http_preserves_status_delay_and_safe_operation(self):
        api = GitHubApi("test/repo", "not-a-real-token")
        api.opener = Mock()
        api.opener.open.side_effect = urllib.error.HTTPError(
            "https://uploads.github.com/private?signature=secret", 504,
            "Gateway timeout; request body=private", {"Retry-After": "12"}, None)
        with self.assertRaises(ApiError) as failure:
            api.upload(42, "private-name.tar.gz", b"private file payload")
        self.assertEqual(failure.exception.status, 504)
        self.assertEqual(failure.exception.retry_after, 12)
        self.assertIn("POST uploads.github.com/repos/test/repo/releases/42/assets", str(failure.exception))
        for secret in ("not-a-real-token", "signature", "request body", "private-name", "file payload"):
            self.assertNotIn(secret, str(failure.exception))
        # Transport must not blindly replay an ambiguous POST.
        self.assertEqual(api.opener.open.call_count, 1)

    def test_timeout_reset_and_incomplete_body_are_normalized(self):
        for error in (TimeoutError("secret URL"), ConnectionResetError("secret URL"),
                      http.client.IncompleteRead(b"secret partial bytes", 100),
                      urllib.error.URLError(TimeoutError("secret URL"))):
            for phase in ("open", "read"):
                with self.subTest(error=type(error).__name__, phase=phase):
                    api = GitHubApi("test/repo", "token")
                    api.opener = Mock()
                    if phase == "open":
                        api.opener.open.side_effect = error
                    else:
                        response = Mock()
                        response.read.side_effect = error
                        manager = Mock()
                        manager.__enter__ = Mock(return_value=response)
                        manager.__exit__ = Mock(return_value=False)
                        api.opener.open.return_value = manager
                    with self.assertRaises(TransientApiError) as failure:
                        api.download(123)
                    self.assertIn("GET api.github.com/repos/test/repo/releases/assets/123", str(failure.exception))
                    self.assertNotIn("secret", str(failure.exception))

    def test_permanent_connection_failure_is_not_classified_as_transient(self):
        api = GitHubApi("test/repo", "token")
        api.opener = Mock()
        api.opener.open.side_effect = urllib.error.URLError("certificate verification failed; secret URL")
        with self.assertRaises(ReleaseError) as failure:
            api.request("GET", "/releases")
        self.assertNotIsInstance(failure.exception, TransientApiError)
        self.assertNotIn("secret", str(failure.exception))

    def test_retry_after_supports_seconds_and_http_dates(self):
        self.assertEqual(retry_after_seconds("17"), 17)
        with patch("release_pipeline.time.time", return_value=0):
            self.assertEqual(retry_after_seconds("Thu, 01 Jan 1970 00:00:25 GMT"), 25)
        with patch("release_pipeline.time.time", return_value=100):
            self.assertEqual(retry_after_seconds("Thu, 01 Jan 1970 00:00:25 GMT"), 0)
        for value in (None, "", "unknown", "-1"):
            self.assertIsNone(retry_after_seconds(value))

    def test_redirect_removes_authorization(self):
        request = urllib.request.Request("https://api.github.com/repos/test/repo/releases/assets/1",
                                         headers={"Authorization": "Bearer not-a-real-secret"})
        redirected = SafeRedirectHandler().redirect_request(
            request, None, 302, "Found", {}, "https://release-assets.githubusercontent.com/file")
        self.assertIsNone(redirected.get_header("Authorization"))
        with self.assertRaises(ReleaseError):
            SafeRedirectHandler().redirect_request(request, None, 302, "Found", {}, "http://example.com/file")

    def test_repository_and_endpoint_allowlist(self):
        with self.assertRaises(ReleaseError):
            GitHubApi("owner/repo/../../anything", "token")
        api = GitHubApi("owner/repo", "token")
        with self.assertRaises(ReleaseError):
            api._request("untrusted.example", "/repos/owner/repo/releases")
        with self.assertRaises(ReleaseError):
            api._request("api.github.com", "/repos/other/repo/releases")


if __name__ == "__main__":
    unittest.main()
