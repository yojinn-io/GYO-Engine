#!/usr/bin/env python3
"""The local check before L1, and the push gate that asks for its record.

``run`` checks the committed HEAD and records the result under its tree hash:
  - documents: size limits and markers of the process documents;
  - Mac: an incremental build with -Wshadow in the worktree, its log checked by the tree's warning_gate.py;
  - Linux: an incremental GCC build in a container on the Linux host (docker context), checked by the tree's
    warning_gate.py, then every test of the check's label. The host gives way: fixed caps, one check at a time;
    when it is unreachable, busy past the queue limit, short of disk or cannot fetch the sources, the check is
    degraded, not failed.
  The Mac and Linux segments run at the same time. Each part blocks only while its ``blocking`` setting is true;
  otherwise its findings are reported. A tree that differs from a passed tree of its branch only in documentation
  reuses that build result; a tree whose change from the base is documentation only, or nothing, needs no build
  (build/ci/common/ci_scope.py decides what documentation is; the ``data`` files of the settings, which no build and
  no test reads (the root README among them), count as documentation here, and L1 still runs for them).
  ``run --only linux`` is for a Mac that cannot run new programs: the Mac segment is left out, so the record is not a
  passed one and the exit status is 3, not 0, when the rest passed. A change that needs no build, or whose build a
  full check of the branch passed, passes as with ``run``; a degraded one is not taken for it.

``gate`` is the PreToolUse hook of the Bash tool: each revision a ``git push`` sends needs a passed record of its
tree. While ``gate.blocking`` is false the push goes on, Claude is told what the gate would have refused, and it is
logged. It never runs the check itself.
"""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
import datetime
import hashlib
import json
import os
from pathlib import Path
from typing import NamedTuple
import posixpath
import re
import shlex
import shutil
import signal
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "common"))
sys.path.insert(0, str(HERE))

import ci_scope  # noqa: E402
from product_registry import TOOLCHAINS  # noqa: E402
from support import evidence_folder, markdown_section, now  # noqa: E402

SETTINGS = json.loads((HERE / "local_check.json").read_text(encoding="utf-8"))
LINUX_ONLY = "linux-only"  # the build of a check that left the Mac segment out: no passed one
BUILT = ("passed", "degraded")  # the builds a later check of the branch may stand on
STEPS = ("network", "configure", "build", "warnings", "tests")


class CheckError(RuntimeError):
    """The check cannot reach a verdict (not a failed verdict)."""


# ---------------------------------------------------------------- processes

@dataclass
class Runner:
    """Runs processes without a shell; tests replace it."""
    cwd: Path

    def run(self, args, *, stdin=None, timeout=None, cwd=None, log=None, env=None) -> subprocess.CompletedProcess:
        out = open(log, "wb") if log else subprocess.PIPE
        try:
            return subprocess.run(args, cwd=cwd or self.cwd, input=stdin, stdout=out, env=env,
                                  stderr=subprocess.STDOUT if log else subprocess.PIPE, timeout=timeout, check=False)
        finally:
            if log:
                out.close()

    def text(self, args, **options) -> str:
        result = self.run(args, **options)
        if result.returncode:
            raise CheckError(f"{' '.join(map(str, args))} failed: {(result.stderr or b'').decode(errors='replace').strip()}")
        return result.stdout.decode(errors="replace").strip()


# ---------------------------------------------------------------- the repository

@dataclass
class Repository:
    runner: Runner

    @property
    def root(self) -> Path:
        return self.runner.cwd

    def git(self, *args) -> str:
        return self.runner.text(["git", *args])

    def tree(self, revision="HEAD") -> str:
        return self.git("rev-parse", "--verify", f"{revision}^{{tree}}")

    def head(self) -> str:
        return self.git("rev-parse", "HEAD")

    def branch(self) -> str:
        name = self.git("rev-parse", "--abbrev-ref", "HEAD")
        return name if name != "HEAD" else "detached-" + self.head()[:12]

    def branches(self) -> list[str]:
        return self.git("for-each-ref", "--format=%(objectname)", "refs/heads").split()

    def base(self) -> str:
        return self.git("merge-base", SETTINGS["base_ref"], "HEAD")

    def clean(self) -> bool:
        return self.git("status", "--porcelain", "--untracked-files=no") == ""

    def changed(self, old, new) -> list[str]:
        return ci_scope.diff_paths(self.root, old, new)

    def added(self, old, new) -> list[str]:
        listing = self.git("diff", "--no-renames", "--diff-filter=A", "--name-only", old, new)
        return [path for path in listing.splitlines() if path]

    def blob(self, revision, path) -> bytes | None:
        result = self.runner.run(["git", "show", f"{revision}:{path}"])
        return result.stdout if result.returncode == 0 else None

    def show(self, revision, path) -> str | None:
        data = self.blob(revision, path)
        return data.decode(errors="replace") if data is not None else None

    def evidence(self) -> Path:
        return evidence_folder(self.root)


def binary_dir(presets: dict, name: str) -> str:
    """The build directory of a configure preset, relative to the source directory (its own or inherited binaryDir)."""
    table = {preset["name"]: preset for preset in presets["configurePresets"]}
    preset = table[name]
    while "binaryDir" not in preset:
        parent = preset.get("inherits")
        preset = table[parent[0] if isinstance(parent, list) else parent]
    return preset["binaryDir"].replace("${sourceDir}/", "").replace("${presetName}", name)


# ---------------------------------------------------------------- records

@dataclass
class Records:
    folder: Path

    def path(self, name) -> Path:
        return self.folder / f"{name}.jsonl"

    def append(self, name, entry) -> None:
        self.folder.mkdir(parents=True, exist_ok=True)
        with open(self.path(name), "a", encoding="utf-8") as stream:
            stream.write(json.dumps(dict(entry, schema=SETTINGS["schema"]), ensure_ascii=False, sort_keys=True) + "\n")

    def read(self, name) -> list[dict]:
        if not self.path(name).exists():
            return []
        entries = []
        for line in self.path(name).read_text(encoding="utf-8").splitlines():
            try:
                entries.append(json.loads(line))
            except json.JSONDecodeError:
                continue  # A line cut by a crash says nothing; the others still count.
        return entries

    def current(self) -> list[dict]:
        # A record written by another schema of this tool says nothing about this one's checks.
        return [entry for entry in self.read("records") if entry.get("schema") == SETTINGS["schema"]]

    def passed(self) -> list[dict]:
        """The passed records, without those of a tree whose Linux segment failed later: a degraded check passes, and
        `run --only linux` then runs the segment the host missed."""
        passed = []
        for entry in self.current():
            if linux_failed(entry):
                passed = [earlier for earlier in passed if earlier["tree"] != entry["tree"]]
            elif entry.get("passed"):
                passed.append(entry)
        return passed

    def built(self, builds=BUILT) -> list[dict]:
        """Records whose build is one of `builds`, whatever the documents said (fixing a document changes no build),
        and those whose Linux segment failed, which take an earlier one back."""
        return [entry for entry in self.current() if entry.get("build") in builds or linux_failed(entry)]


def linux_failed(entry: dict) -> bool:
    # Not `build`: that of a --only linux check whose host was not reachable is failed too, and it checked nothing.
    return (entry.get("linux") or {}).get("result") == "failed"


def builds_nothing(paths) -> bool:
    """Whether a change of `paths` needs no build: nothing but documentation and the settings' data files."""
    rest = [path for path in paths if path not in SETTINGS["data"]]
    return not rest or ci_scope.docs_only(rest)


def latest_build(repository: Repository, tree: str, branch: str, records: Records, builds=BUILT) -> dict | None:
    """The newest record at a tree that needs no other build than `tree`: a build of the branch, or a failure of the
    Linux segment on any branch."""
    candidates = [entry for entry in records.built(builds) if entry.get("branch") == branch or linux_failed(entry)]
    for entry in reversed(candidates[-SETTINGS["reuse_window"]:]):
        try:
            if entry["tree"] == tree or builds_nothing(repository.changed(entry["tree"], tree)):
                return entry
        except ci_scope.ScopeError:
            continue
    return None


def build_reusable(repository: Repository, tree: str, branch: str, records: Records, builds=BUILT) -> dict | None:
    """The build `tree` may stand on: the latest, unless that is a failure."""
    entry = latest_build(repository, tree, branch, records, builds)
    return None if entry is None or linux_failed(entry) else entry


# ---------------------------------------------------------------- documents

IMPORT = re.compile(r"(?:^|(?<=\s))@([^\s`]+)")
CODE = re.compile(r"^```.*?^```|`[^`\n]*`", re.MULTILINE | re.DOTALL)


def imports(text: str, importer: str) -> list[str]:
    """Paths a rules file imports the way Claude Code reads them: `@path` at the start of a word, outside code,
    relative to the importing file. Paths outside the repository (absolute, home) are not the repository's to count."""
    found = []
    for target in IMPORT.findall(CODE.sub("", text)):
        if not target.startswith(("/", "~")):
            found.append(posixpath.normpath(posixpath.join(posixpath.dirname(importer), target)))
    return found


def resident_size(repository: Repository, revision: str) -> tuple[int, int, list[str]]:
    """(lines of the resident rules alone, bytes of the rules with every file they import, imports not found).
    Imports nest up to the depth Claude Code follows; each file counts once."""
    limits = SETTINGS["documents"]
    root = limits["resident"]
    data = repository.blob(revision, root) or b""
    lines = len(data.decode(errors="replace").splitlines())
    size, missing, seen = 0, [], set()
    pending = [(root, 0)]
    while pending:
        path, depth = pending.pop()
        if path in seen:
            continue
        seen.add(path)
        blob = repository.blob(revision, path)
        if blob is None:
            missing.append(path)
            continue
        size += len(blob)
        if depth < limits["import_depth"]:
            pending.extend((target, depth + 1) for target in imports(blob.decode(errors="replace"), path))
    return lines, size, missing


def followup_rows_without_trigger(text: str) -> list[str]:
    """Rows of the follow-up table whose last column (when to do it) is empty."""
    rows = []
    for line in markdown_section(text, SETTINGS["followups"]["heading"]):
        if not line.startswith("|") or set(line.replace("|", "").strip()) <= set("-: "):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells[0] != SETTINGS["followups"]["header_first_cell"] and not cells[-1]:
            rows.append(cells[0][:60])
    return rows


def document_findings(repository: Repository, base: str, revision: str) -> list[str]:
    limits = SETTINGS["documents"]
    findings = []
    handoff = repository.show(revision, limits["handoff"])
    if handoff is not None:
        status = sum(1 for line in markdown_section(handoff, limits["handoff_status_heading"]) if line.strip())
        if status > limits["handoff_status_lines"]:
            findings.append(f"{limits['handoff']}: {limits['handoff_status_heading']} {status} lines > {limits['handoff_status_lines']}")
    lines, size, missing = resident_size(repository, revision)
    for path in missing:
        # Missing rules are a finding of their own: the limits below would otherwise measure nothing.
        what = "resident rules" if path == limits["resident"] else "imported file"
        findings.append(f"{limits['resident']}: {what} {path} not found")
    if lines > limits["resident_lines"]:
        findings.append(f"{limits['resident']}: {lines} lines > {limits['resident_lines']}")
    if size > limits["resident_bytes"]:
        findings.append(f"{limits['resident']} with its imports: {size} bytes > {limits['resident_bytes']}")
    for path in repository.added(base, revision):
        if path.endswith(".md") and path.startswith(tuple(limits["marked_roots"])):
            first = (repository.show(revision, path) or "").split("\n", 1)[0]
            if not re.match(limits["marker_pattern"], first):
                findings.append(f"{path}: the first line has no batch marker")
    plan = repository.show(revision, SETTINGS["followups"]["file"])
    for row in followup_rows_without_trigger(plan or ""):
        findings.append(f"{SETTINGS['followups']['file']}: a follow-up row has no trigger: {row}")
    return findings


# ---------------------------------------------------------------- Mac

def warning_gate(repository: Repository, platform: str, log: Path) -> list[str]:
    """The checked tree's own warning gate and baseline, as L1 runs them."""
    common = repository.root / "build" / "ci" / "common"
    return [sys.executable, "-B", str(common / "warning_gate.py"), "check", "--baseline",
            str(common / "warning_baseline.json"), "--platform", platform, "--root", str(repository.root),
            "--log", str(log)]


def compiler_cache(repository: Repository) -> tuple[list[str], dict | None]:
    """The configure arguments and build environment that route the compilers through the Mac's compiler cache; none
    when it is not installed where the settings say. CCACHE_BASEDIR makes the paths under the worktree relative, and
    a build directory left out of the hash, so another card's worktree hits the same entries."""
    cache = SETTINGS["mac"]["compiler_cache"]
    program = Path(cache["program"]).expanduser()
    if not program.is_file():
        return [], None
    arguments = [f"-DCMAKE_{language}_COMPILER_LAUNCHER={program}" for language in cache["languages"]]
    return arguments, dict(os.environ, CCACHE_BASEDIR=str(repository.root), **cache["environment"])


def build_jobs(parallel: int) -> str:
    """The jobs of the Mac's build: the settings', or the caller's CMAKE_BUILD_PARALLEL_LEVEL when that is fewer."""
    asked = os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL", "")
    return str(min(parallel, int(asked)) if asked.isdecimal() and int(asked) else parallel)


def mac_segment(repository: Repository, logs: Path) -> dict:
    mac = SETTINGS["mac"]
    cmake = shutil.which("cmake")
    if cmake is None:
        raise CheckError("cmake is not on PATH")
    build = repository.root / mac["build_dir"]
    launchers, environment = compiler_cache(repository)
    # --parallel stops at the outer build: a sub-build (the shader tools' DXC) is a `cmake --build` of its own, which
    # takes every core unless the variable says otherwise.
    jobs = build_jobs(mac["parallel"])
    environment = dict(environment or os.environ, CMAKE_BUILD_PARALLEL_LEVEL=jobs)
    started = time.monotonic()

    def result(outcome, step):
        return {"result": outcome, "step": step, "seconds": round(time.monotonic() - started)}

    if repository.runner.run([cmake, "--preset", mac["preset"], "-B", str(build), *mac["cache"], *launchers],
                             log=logs / "mac-configure.log", env=environment).returncode:
        return result("failed", "configure")
    if repository.runner.run([cmake, "--build", str(build), "--parallel", jobs],
                             log=logs / "mac-build.log", env=environment).returncode:
        return result("failed", "build")
    if repository.runner.run(warning_gate(repository, mac["platform"], logs / "mac-build.log"),
                             log=logs / "mac-gate.log").returncode:
        return result("failed", "warnings")
    return result("passed", None)


# ---------------------------------------------------------------- Linux host

@dataclass
class Host:
    """The Linux host through its docker context."""
    runner: Runner
    sleep: object = time.sleep
    clock: object = time.monotonic
    wall: object = time.time
    linux: dict = field(default_factory=lambda: SETTINGS["linux"])

    def docker(self, *args, **options) -> subprocess.CompletedProcess:
        return self.runner.run(["docker", "--context", self.linux["context"], *args], **options)

    def text(self, *args, **options) -> str:
        result = self.docker(*args, **options)
        if result.returncode:
            raise CheckError(f"docker {' '.join(args[:3])} failed: {(result.stderr or b'').decode(errors='replace').strip()}")
        return result.stdout.decode(errors="replace").strip()

    def reachable(self) -> bool:
        try:
            return self.docker("version", "--format", "{{.Server.Version}}",
                               timeout=self.linux["connect_seconds"]).returncode == 0
        except subprocess.TimeoutExpired:
            return False

    def busy_cpus(self) -> float:
        """The CPU caps of the running mutation containers (seed and segments)."""
        names = self.text("ps", "--filter", f"label={self.linux['mutation_label']}", "--format", "{{.Names}}").split()
        total = 0.0
        for name in names:
            nano = self.text("inspect", "--format", "{{.HostConfig.NanoCpus}}", name)
            # A container without a cap could take every CPU of the host.
            total += int(nano) / 1e9 if nano.isdigit() and int(nano) else float(self.linux["host_cpus"])
        return total

    def check_running(self) -> bool:
        return bool(self.text("ps", "--filter", f"name=^{self.linux['container']}$", "--format", "{{.Names}}"))

    def lock_age(self) -> float | None:
        """Seconds since the lock container was created, or None when there is none."""
        result = self.docker("inspect", "--format", "{{.Created}}", self.linux["lock"])
        if result.returncode:
            return None
        stamp = result.stdout.decode().strip()
        whole, _, fraction = stamp.rstrip("Z").partition(".")
        created = datetime.datetime.fromisoformat(whole).replace(tzinfo=datetime.timezone.utc)
        return self.wall() - created.timestamp()

    def take_lock(self, image) -> bool:
        """Take the host's one check slot: creating a container of a fixed name succeeds for one caller only, so two
        checks that saw the host free at the same time cannot both go on."""
        age = self.lock_age()
        if age is not None and age > self.linux["run_seconds"] + self.linux["queue_seconds"]:
            self.docker("rm", "-f", self.linux["lock"])  # left by a check that was killed before it could clean up
        return self.docker("create", "--name", self.linux["lock"], "--label", f"{self.linux['label']}=lock",
                           "--network", "none", image, "true").returncode == 0

    def release_lock(self) -> None:
        self.docker("rm", "-f", self.linux["lock"])

    def wait_turn(self, image) -> str | None:
        """Wait until the caps leave room and the check slot is taken; the reason to degrade, or None (holding it)."""
        deadline = self.clock() + self.linux["queue_seconds"]
        while True:
            if (not self.check_running() and self.busy_cpus() + self.linux["cpus"] <= self.linux["host_cpus"]
                    and self.take_lock(image)):
                return None
            if self.clock() >= deadline:
                return "queue"
            self.sleep(self.linux["poll_seconds"])

    def disk(self, volume, image) -> tuple[int, int]:
        """(available, total) bytes of the file system holding the volumes."""
        line = self.text("run", "--rm", "--network", "none", "--label", f"{self.linux['label']}=probe",
                         "-v", f"{volume}:/probe", image, "df", "-B1", "--output=avail,size", "/probe").splitlines()[-1]
        available, total = line.split()
        return int(available), int(total)

    def volumes(self) -> list[str]:
        return self.text("volume", "ls", "--filter", f"label={self.linux['label']}", "--format", "{{.Name}}").split()

    def make_room(self, volume, branch, image, last_used) -> str | None:
        """The check volume of the branch, made when missing if the disk keeps its margin, deleting the least
        recently used check volumes for it; the reason to degrade, or None."""
        if volume in self.volumes():
            return None
        candidates = sorted((name for name in self.volumes()), key=lambda name: last_used.get(name, ""))
        self.text("volume", "create", "--label", f"{self.linux['label']}={branch}", volume)
        while True:
            available, total = self.disk(volume, image)
            # The shared compiler cache may still grow to its cap on the same disk.
            needed = self.linux["tree_gib"] + self.linux["compiler_cache"]["max_gib"]
            if available - needed * (1 << 30) >= self.linux["free_fraction"] * total:
                return None
            if not candidates:
                self.text("volume", "rm", volume)
                return "disk"
            self.text("volume", "rm", candidates.pop(0))


class CompilerCache(NamedTuple):
    """The host's one compiler cache as a Linux container uses it."""
    docker_options: list[str]
    configure_arguments: list[str]
    volume: str
    label: str
    max_gib: int


def linux_compiler_cache(linux: dict) -> CompilerCache:
    """The docker run options and configure arguments that route a Linux container's compilers through the host's one
    compiler cache: a volume no check or mutation run owns, so none of them removes it, shared by every container as
    ccache's manual allows ("Sharing a local cache": one directory, no hard links, umask 002). The sources are always
    cloned at the same path (/work/src) and built in the same directory, so every card's build hits it with absolute
    paths. No CCACHE_BASEDIR: it makes the compiler's paths relative, so __FILE__ and std::source_location name
    ../../.. paths, and a test that checks a source lies under the repository root fails (tests/common/authority's
    sources; v8-arch-gyo2-harness-mutation-cost revision 2).
    Precompiled headers are off (the settings' "configure"): ccache cannot cache a compile that uses one without
    loosening its checks (sloppiness), and only dependencies turn them on, as the ci-windows preset does for its cache
    (v8-arch-gyo2-harness-mutation-cost revision 3). tests/common/mutation/container_run.py uses the same."""
    cache = linux["compiler_cache"]
    options = ["-v", f"{cache['volume']}:{cache['mount']}", "-e", f"CCACHE_DIR={cache['mount']}",
               "-e", f"CCACHE_MAXSIZE={cache['max_gib']}Gi", "-e", "CCACHE_UMASK=002"]
    return CompilerCache(options, ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache",
                                   *cache["configure"]],
                         cache["volume"], cache["label"], cache["max_gib"])


def volume_name(branch: str) -> str:
    return SETTINGS["linux"]["volume_prefix"] + re.sub(r"[^A-Za-z0-9_.-]", "-", branch)


def image_tag(dockerfile: bytes) -> str:
    """The tag tests/common/mutation/container_run.py gives the same Dockerfile, so both share one image."""
    return "gyo-linux-toolchain:df-" + hashlib.sha256(dockerfile).hexdigest()[:12]


def container_script(commit: str, build_dir: str) -> str:
    linux = SETTINGS["linux"]
    toolchain = TOOLCHAINS[linux["platform"]]
    configure = shlex.join(["cmake", "--preset", linux["preset"], f"-DCMAKE_C_COMPILER={toolchain['cc']}",
                            f"-DCMAKE_CXX_COMPILER={toolchain['cxx']}", *linux_compiler_cache(linux).configure_arguments])
    return f"""mkdir -p /work/logs /work/home
cat > /work/in.bundle
s=$(date +%s)
n=0; c=1; b=1; g=1; t=1
{{ [ -d /work/src/.git ] || git clone --quiet {shlex.quote(linux['repository'])} /work/src; }} > /work/logs/fetch.log 2>&1 \\
  && cd /work/src && git fetch --quiet origin >> /work/logs/fetch.log 2>&1 || n=1
if [ $n -eq 0 ]; then
  git fetch --quiet /work/in.bundle 'HEAD:refs/localcheck/head' && git -c advice.detachedHead=false checkout --quiet --detach --force {commit} && git clean -fdq -e build/ || exit 3
  {configure} > /work/logs/configure.log 2>&1; c=$?
  if [ $c -eq 0 ]; then cmake --build --preset {shlex.quote(linux['preset'])} > /work/logs/build.log 2>&1; b=$?; fi
  if [ $b -eq 0 ]; then
    python3 -B build/ci/common/warning_gate.py check --baseline build/ci/common/warning_baseline.json --platform {linux['platform']} --root /work/src --log /work/logs/build.log > /work/logs/gate.log 2>&1; g=$?
    ctest --test-dir {shlex.quote(build_dir)} -L {shlex.quote(linux['test_label'])} -j {linux['cpus']} --output-on-failure > /work/logs/ctest.log 2>&1; t=$?
  fi
fi
printf '%s %s %s %s %s %s\\n' $n $c $b $g $t $(( $(date +%s)-s )) > /work/logs/result.txt
"""


def linux_segment(repository: Repository, host: Host, logs: Path, records: Records) -> dict:
    linux = host.linux
    started = time.monotonic()

    def degraded(reason):
        records.append("degrades", {"time": now(), "tree": repository.tree(), "branch": repository.branch(),
                                    "reason": reason})
        return {"result": "degraded", "reason": reason, "seconds": round(time.monotonic() - started)}

    if not host.reachable():
        return degraded("unreachable")
    dockerfile = (repository.root / linux["dockerfile"]).read_bytes()
    image = image_tag(dockerfile)
    if host.docker("image", "inspect", image).returncode and host.docker("build", "-t", image, "-", stdin=dockerfile).returncode:
        raise CheckError("the toolchain image could not be built on the host")
    reason = host.wait_turn(image)
    if reason:
        return degraded(reason)
    try:
        return run_on_host(repository, host, image, logs, records, degraded)
    finally:
        # Also when this process is stopped (SIGTERM, a cut Bash call): nothing of the check stays on the host.
        host.docker("kill", linux["container"])
        host.release_lock()


def run_on_host(repository: Repository, host: Host, image: str, logs: Path, records: Records, degraded) -> dict:
    linux = host.linux
    branch = repository.branch()
    volume = volume_name(branch)
    last_used = {volume_name(entry.get("branch", "")): entry.get("time", "") for entry in records.read("records")}
    reason = host.make_room(volume, branch, image, last_used)
    if reason:
        return degraded(reason)
    bundle = repository.runner.run(["git", "bundle", "create", "-", "HEAD", f"^{repository.base()}"])
    if bundle.returncode:
        raise CheckError("git bundle failed: " + bundle.stderr.decode(errors="replace"))
    presets = json.loads((repository.root / "CMakePresets.json").read_text(encoding="utf-8"))
    script = container_script(repository.head(), binary_dir(presets, linux["preset"]))
    cache = linux_compiler_cache(linux)
    host.text("volume", "create", "--label", cache.label, cache.volume)
    try:
        run = host.docker("run", "--rm", "-i", "--name", linux["container"], "--label", f"{linux['label']}={branch}",
                          "--cpus", str(linux["cpus"]), "--memory", f"{linux['memory_gib']}g",
                          *cache.docker_options,
                          "-e", f"CMAKE_BUILD_PARALLEL_LEVEL={linux['cpus']}", "-e", "GOTOOLCHAIN=local",
                          "-e", "HOME=/work/home", "-v", f"{volume}:/work", "-w", "/work", image,
                          "sh", "-c", script, stdin=bundle.stdout, timeout=linux["run_seconds"])
    except subprocess.TimeoutExpired:
        raise CheckError(f"the Linux check ran past {linux['run_seconds']} s; its container was stopped") from None
    stream = host.docker("run", "--rm", "--network", "none", "--label", f"{linux['label']}=probe",
                         "-v", f"{volume}:/work", image, "tar", "-C", "/work", "-cf", "-", "logs")
    if stream.returncode == 0:
        repository.runner.run(["tar", "-x", "-C", str(logs)], stdin=stream.stdout)
    result_file = logs / "logs" / "result.txt"
    if run.returncode or not result_file.exists():
        raise CheckError(f"the Linux check did not finish (exit {run.returncode}); logs in {logs}")
    *codes, seconds = (int(value) for value in result_file.read_text().split())
    outcome = dict(zip(STEPS, codes))
    if outcome["network"]:
        return degraded("network")
    failed = next((step for step in STEPS if outcome[step]), None)
    return {"result": "failed" if failed else "passed", "step": failed, "seconds": seconds}


# ---------------------------------------------------------------- run

def mac_or_setup_failure(repository: Repository, logs: Path) -> dict:
    """The Mac segment; a setup it cannot do (no cmake) is its own failure, not the whole check's."""
    try:
        return mac_segment(repository, logs)
    except (CheckError, OSError) as error:
        return {"result": "failed", "step": "setup", "error": str(error), "seconds": 0}


def build_segments(repository: Repository, host: Host, logs: Path, records: Records) -> dict:
    """The Mac and Linux segments, at the same time (different machines)."""
    pool = ThreadPoolExecutor(max_workers=1)
    try:
        # Linux in this thread: a SIGTERM reaches it, and its cleanup runs.
        mac = pool.submit(mac_or_setup_failure, repository, logs)
        linux = linux_segment(repository, host, logs, records)
        entry = {"mac": mac.result(), "linux": linux}
    finally:
        pool.shutdown(wait=False, cancel_futures=True)
    mac_blocks = SETTINGS["mac"]["blocking"] and entry["mac"]["result"] != "passed"
    if mac_blocks or entry["linux"]["result"] == "failed":
        entry["build"] = "failed"
    else:
        entry["build"] = "degraded" if entry["linux"]["result"] == "degraded" else "passed"
    return entry


def linux_alone(repository: Repository, host: Host, logs: Path, records: Records) -> dict:
    """The Linux segment without the Mac's. A degraded one checked nothing, so nothing is left to stand on."""
    linux = linux_segment(repository, host, logs, records)
    return {"mac": {"result": "not run"}, "linux": linux,
            "build": LINUX_ONLY if linux["result"] == "passed" else "failed"}


def documents_block(entry: dict) -> bool:
    return SETTINGS["documents"]["blocking"] and bool(entry["documents"])


def check(repository: Repository, host: Host, records: Records, only_linux=False) -> dict:
    if not repository.clean():
        raise CheckError("commit first: the check records the committed tree")
    tree, base, branch = repository.tree(), repository.base(), repository.branch()
    logs = records.folder / "logs" / tree
    logs.mkdir(parents=True, exist_ok=True)
    entry = {"time": now(), "tree": tree, "commit": repository.head(), "branch": branch,
             "documents": document_findings(repository, base, "HEAD")}
    if builds_nothing(repository.changed(base, "HEAD")):
        entry["build"] = "exempt"
    # The Linux segment asked for alone is not left out for a build the host never saw (a degraded one).
    elif reused := build_reusable(repository, tree, branch, records, ("passed",) if only_linux else BUILT):
        entry["build"], entry["reused"] = reused["build"], reused["tree"]
    else:
        entry.update((linux_alone if only_linux else build_segments)(repository, host, logs, records))
        if entry["build"] == "degraded":  # a host out of reach does not take back its last word
            latest = latest_build(repository, tree, branch, records)
            if latest and linux_failed(latest):
                entry["build"] = "failed"
    entry["passed"] = entry["build"] in (*BUILT, "exempt") and not documents_block(entry)
    records.append("records", entry)
    return entry


# ---------------------------------------------------------------- gate

HEREDOC = re.compile(r"<<-?\s*(['\"]?)([A-Za-z_][A-Za-z0-9_]*)\1")
SHELL_KEYWORDS = {"if", "then", "else", "elif", "do", "while", "until", "time", "command", "exec", "!", "{"}


def without_heredocs(command: str) -> str:
    """The command line without the bodies of its here-documents (text, not commands)."""
    lines, kept, ending = command.split("\n"), [], None
    for line in lines:
        if ending is not None:
            if line.strip() == ending:
                ending = None
            continue
        kept.append(line)
        match = HEREDOC.search(line)
        if match:
            ending = match.group(2)
    return "\n".join(kept)


def is_redirection(token: str) -> bool:
    """>, >>, <, >&, &>, <& and the like: they take a target, and they do not end the command."""
    return bool(set(token) & set("<>")) and set(token) <= set("<>&|")


DESCRIPTOR = re.compile(r"(\d+|\{[A-Za-z_][A-Za-z0-9_]*\})(?=[<>])")


def without_descriptors(command: str) -> str:
    """The command line without the file descriptors written onto a redirection (the 2 of 2>&1, {fd} of {fd}>log),
    outside quotes. Only a descriptor touching its operator is one: `git push origin 2 >log` pushes 2."""
    kept, quote, index = [], None, 0
    while index < len(command):
        character = command[index]
        if quote:
            if character == "\\" and quote == '"':
                kept.append(command[index:index + 2])
                index += 2
                continue
            quote = None if character == quote else quote
        elif character in "'\"":
            quote = character
        elif character == "\\":
            kept.append(command[index:index + 2])
            index += 2
            continue
        elif index == 0 or command[index - 1] in " \t\n();|&<>":
            match = DESCRIPTOR.match(command, index)
            if match:
                index = match.end()
                continue
        kept.append(character)
        index += 1
    return "".join(kept)


def command_segments(command: str) -> list[tuple[str, list[str]]]:
    """The simple commands of a Bash command line, split at its operators and line ends outside quotes, each with
    the operator that ended it. Redirections are left out of the words: their descriptor, operator and target."""
    text = without_descriptors(without_heredocs(command))
    lexer = shlex.shlex(text, posix=True, punctuation_chars="();<>|&\n")
    lexer.whitespace = " \t\r"
    lexer.whitespace_split = True
    try:
        tokens = list(lexer)
    except ValueError:
        tokens = text.split()
    segments, words, target = [], [], False
    for token in tokens + [";"]:
        if token and set(token) <= set("();<>|&\n") and is_redirection(token):
            target = True
        elif token and set(token) <= set("();<>|&\n"):
            segments.append((token, words))
            words, target = [], False
        elif target:
            target = False
        else:
            words.append(token)
    return segments


PUSH_VALUE_OPTIONS = ("-o", "--push-option", "--repo", "--receive-pack", "--exec")
PUSH_EVERY_BRANCH = ("--all", "--branches", "--mirror")
PUSH_NO_REVISION = ("--delete", "-d", "--tags")


def pushes(command: str) -> list[tuple[str | None, list[str]]]:
    """(directory, revisions) of each plain `git push` in a Bash command line: the directory (None: the current one)
    from a preceding `cd` (undone when its subshell closes) or `-C`, the revisions from the refspecs' sources (HEAD
    without a refspec, every local branch for --all, none for a deletion or --tags)."""
    found, directory, saved = [], None, []
    for operator, words in command_segments(command):
        while words and (words[0] in SHELL_KEYWORDS or re.match(r"^[A-Za-z_][A-Za-z0-9_]*=", words[0])):
            words = words[1:]
        if words[:1] == ["cd"] and len(words) > 1:
            directory = words[1]
        elif words[:1] == ["git"]:
            push = git_push(words, directory)
            if push:
                found.append(push)
        if "(" in operator:
            saved.append(directory)
        if ")" in operator and saved:
            directory = saved.pop()
    return found


def git_push(words: list[str], directory: str | None) -> tuple[str | None, list[str]] | None:
    index, target = 1, directory
    while index < len(words) and words[index].startswith("-"):
        if words[index] in ("-C", "-c") and index + 1 < len(words):
            if words[index] == "-C":
                target = os.path.join(target, words[index + 1]) if target else words[index + 1]
            index += 2
        else:
            index += 1
    if index >= len(words) or words[index] != "push":
        return None
    positional, every, none, rest = [], False, False, words[index + 1:]
    while rest:
        word = rest.pop(0)
        if word in PUSH_VALUE_OPTIONS:
            rest = rest[1:]
        elif word in PUSH_EVERY_BRANCH:
            every = True
        elif word in PUSH_NO_REVISION:
            none = True
        elif not word.startswith("-"):
            positional.append(word)
    if none:
        return target, []
    sources = [spec.lstrip("+").split(":", 1)[0] for spec in positional[1:]]
    revisions = ["--all"] if every else [source for source in sources if source] or (["HEAD"] if not sources else [])
    return target, revisions


def unchecked(command: str, cwd: Path, records_for) -> tuple[list[str], list[str], Repository | None]:
    """(revisions pushed without a passed record, revisions whose tree is unknown, the pushed repository)."""
    missing, unknown, pushed = [], [], None
    for directory, revisions in pushes(command):
        place = (cwd / directory) if directory else cwd
        repository = Repository(Runner(place.resolve()))
        try:
            records = records_for(repository)
            passed = {entry["tree"] for entry in records.passed()}
            pushed = pushed or repository
            if revisions == ["--all"]:
                revisions = repository.branches()
        except (CheckError, OSError, subprocess.CalledProcessError) as error:
            unknown.append(f"{place}: {error}")
            continue
        for revision in revisions:
            try:
                if repository.tree(revision) not in passed:
                    missing.append(revision)
            except CheckError as error:
                unknown.append(f"{revision}: {error}")
    return missing, unknown, pushed


def gate(stdin, cwd: Path, records_for) -> int:
    event = json.load(stdin)
    command = (event.get("tool_input") or {}).get("command", "")
    cwd = Path(event.get("cwd") or cwd)
    missing, unknown, pushed = unchecked(command, cwd, records_for)
    if not missing and not unknown:
        return 0
    blocking = SETTINGS["gate"]["blocking"] and bool(missing)
    reason = (f"no passed local check for {', '.join(missing)}: run `python3 {HERE / 'local_check.py'} run` first, "
              f"in the background (run_in_background; a first build takes over 30 min) "
              f"(see {SETTINGS['gate']['declaration']})") if missing else ""
    try:
        (records_for(pushed) if pushed else Records(evidence_folder(cwd))).append(
            "blocks", {"time": now(), "command": command[:200], "missing": missing, "unknown": unknown,
                       "session": event.get("session_id"), "would_block": bool(missing) and not blocking})
    except (CheckError, OSError, subprocess.CalledProcessError):
        pass  # The log is for the milestone count; a push is never refused because it could not be written.
    if blocking:
        # A decision in the output, not exit code 2: Python itself exits 2 on its own errors, and those must not block.
        print(json.dumps({"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": "deny",
                                                 "permissionDecisionReason": reason}}))
        return 0
    if missing:
        # Not blocking yet: the call goes on through the normal permission flow (no permissionDecision), and Claude
        # is told what the gate would have said.
        print(json.dumps({"hookSpecificOutput": {"hookEventName": "PreToolUse", "additionalContext":
                          "The push gate is not blocking yet; it would have blocked this push: " + reason}}))
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("run", help="check the committed HEAD and record the result").add_argument(
        "--only", choices=("linux",), help="leave the Mac segment out: not a passed check (exit 3 when the rest passed)")
    commands.add_parser("gate", help="the PreToolUse hook: read the event on stdin")
    arguments = parser.parse_args(argv)

    def records_for(repository):
        return Records(repository.evidence())

    if arguments.command == "gate":
        return gate(sys.stdin, Path.cwd(), records_for)
    signal.signal(signal.SIGTERM, lambda number, frame: sys.exit(128 + number))
    repository = Repository(Runner(Path(Runner(Path.cwd()).text(["git", "rev-parse", "--show-toplevel"]))))
    records = records_for(repository)
    try:
        entry = check(repository, Host(Runner(repository.root)), records,
                      only_linux=arguments.only == "linux")
    except CheckError as error:
        print(f"local check: no verdict: {error}", file=sys.stderr)
        return 1
    reported = []
    if not SETTINGS["documents"]["blocking"]:
        reported += [f"document: {finding}" for finding in entry["documents"]]
    if entry.get("mac", {}).get("result") == "failed" and not SETTINGS["mac"]["blocking"]:
        reported.append(f"Mac -Wshadow: failed at {entry['mac']['step']}; logs in {records.folder / 'logs' / entry['tree']}")
    for line in reported:
        print(f"(reported only) {line}")
    print(json.dumps(entry, ensure_ascii=False, indent=1))
    if entry["build"] == LINUX_ONLY and not documents_block(entry):
        return 3
    return 0 if entry["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
