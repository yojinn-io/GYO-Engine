#!/usr/bin/env python3
"""The local check before L1, and the push gate that asks for its record.

``run`` checks the committed HEAD and records the result under its tree hash:
  - documents: size limits and markers of the process documents (reported, not failing yet);
  - Mac: an incremental build with -Wshadow in the worktree, its log checked by warning_gate.py (reported, not
    failing, while ``mac.blocking`` is false);
  - Linux: an incremental GCC build in a container on the Linux host (docker context), checked by
    warning_gate.py, then every ``cpu`` test. The host gives way: fixed caps, one check at a time, and
    when it is unreachable, busy past the queue limit or short of disk the check is degraded, not failed.
A tree that differs from a passed tree only in documentation reuses its build result; a tree whose
change from the base touches only documentation needs no build (build/ci/common/ci_scope.py decides both).

``gate`` is the PreToolUse hook of the Bash tool: a ``git push`` passes when the HEAD tree has a passed
record, and is refused otherwise; while ``gate.blocking`` is false it passes anyway, tells Claude what it would have
refused, and logs it. It never runs the check itself.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import datetime
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "common"))

import ci_scope  # noqa: E402

SETTINGS = json.loads((HERE / "local_check.json").read_text(encoding="utf-8"))


class CheckError(RuntimeError):
    """The check cannot reach a verdict (not a failed verdict)."""


# ---------------------------------------------------------------- processes

@dataclass
class Shell:
    """Runs processes; tests replace it."""
    cwd: Path

    def run(self, args, *, input=None, timeout=None, cwd=None, log=None) -> subprocess.CompletedProcess:
        out = open(log, "wb") if log else subprocess.PIPE
        try:
            return subprocess.run(args, cwd=cwd or self.cwd, input=input, stdout=out,
                                  stderr=subprocess.STDOUT if log else subprocess.PIPE, timeout=timeout, check=False)
        finally:
            if log:
                out.close()

    def text(self, args, **options) -> str:
        result = self.run(args, **options)
        if result.returncode:
            raise CheckError(f"{' '.join(map(str, args))} failed: {(result.stderr or b'').decode(errors='replace').strip()}")
        return result.stdout.decode(errors="replace").strip()


def now() -> str:
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


# ---------------------------------------------------------------- the repository

@dataclass
class Repository:
    shell: Shell

    def git(self, *args) -> str:
        return self.shell.text(["git", *args])

    def tree(self, revision="HEAD") -> str:
        return self.git("rev-parse", f"{revision}^{{tree}}")

    def head(self) -> str:
        return self.git("rev-parse", "HEAD")

    def branch(self) -> str:
        return self.git("rev-parse", "--abbrev-ref", "HEAD")

    def base(self) -> str:
        return self.git("merge-base", SETTINGS["base_ref"], "HEAD")

    def clean(self) -> bool:
        return self.git("status", "--porcelain", "--untracked-files=no") == ""

    def changed(self, old, new) -> list[str]:
        return ci_scope.diff_paths(self.shell.cwd, old, new)

    def added(self, old, new) -> list[str]:
        listing = self.git("diff", "--no-renames", "--diff-filter=A", "--name-only", old, new)
        return [path for path in listing.splitlines() if path]

    def show(self, revision, path) -> str | None:
        result = self.shell.run(["git", "show", f"{revision}:{path}"])
        return result.stdout.decode(errors="replace") if result.returncode == 0 else None

    def evidence(self) -> Path:
        """build/evidence/local-check of the main checkout, shared by every worktree."""
        common = Path(self.git("rev-parse", "--path-format=absolute", "--git-common-dir"))
        return common.parent / "build" / "evidence" / "local-check"


def only_documentation(paths) -> bool:
    """ci_scope's rule for a change L1 skips: non-empty and all under docs/."""
    paths = list(paths)
    return bool(paths) and all(ci_scope.is_documentation(path) for path in paths)


# ---------------------------------------------------------------- records

@dataclass
class Records:
    folder: Path

    def path(self, name) -> Path:
        return self.folder / f"{name}.jsonl"

    def append(self, name, entry) -> None:
        self.folder.mkdir(parents=True, exist_ok=True)
        with open(self.path(name), "a", encoding="utf-8") as stream:
            stream.write(json.dumps(entry, ensure_ascii=False, sort_keys=True) + "\n")

    def read(self, name) -> list[dict]:
        if not self.path(name).exists():
            return []
        return [json.loads(line) for line in self.path(name).read_text(encoding="utf-8").splitlines() if line.strip()]

    def passed(self) -> list[dict]:
        return [entry for entry in self.read("records") if entry.get("passed")]


def build_reusable(repository: Repository, tree: str, records: Records) -> dict | None:
    """A passed record whose tree differs from `tree` only in documentation (or is `tree`)."""
    for entry in reversed(records.passed()):
        if entry.get("build") not in ("passed", "degraded"):
            continue
        if entry["tree"] == tree:
            return entry
        try:
            paths = repository.changed(entry["tree"], tree)
        except ci_scope.ScopeError:
            continue
        if only_documentation(paths):
            return entry
    return None


# ---------------------------------------------------------------- documents

def section_lines(text: str, heading: str) -> int:
    """Non-blank lines of a level-2 section."""
    lines, inside = 0, False
    for line in text.splitlines():
        if line.startswith("## "):
            inside = line.strip() == heading
            continue
        if inside and line.strip():
            lines += 1
    return lines


def resident_lines(repository: Repository, revision: str) -> int:
    """AGENTS.md with the files it imports by a line of `@path`."""
    text = repository.show(revision, "AGENTS.md") or ""
    total = len(text.splitlines())
    for line in text.splitlines():
        if line.startswith("@"):
            imported = repository.show(revision, line[1:].strip())
            total += len(imported.splitlines()) if imported else 0
    return total


def followup_rows_without_trigger(text: str) -> list[str]:
    """Rows of the follow-up table whose last column (when to do it) is empty."""
    rows, inside = [], False
    for line in text.splitlines():
        if line.startswith("## "):
            inside = line.strip() == SETTINGS["followups"]["heading"]
            continue
        if not inside or not line.startswith("|") or set(line.replace("|", "").strip()) <= set("-: "):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells and cells[0] != "事項" and not cells[-1]:
            rows.append(cells[0][:60])
    return rows


def document_findings(repository: Repository, base: str, revision: str) -> list[str]:
    limits = SETTINGS["documents"]
    findings = []
    handoff = repository.show(revision, limits["handoff"])
    if handoff is not None:
        status = section_lines(handoff, limits["handoff_status_heading"])
        if status > limits["handoff_status_lines"]:
            findings.append(f"{limits['handoff']}: 現況 {status} lines > {limits['handoff_status_lines']}")
    resident = resident_lines(repository, revision)
    if resident > limits["resident_lines"]:
        findings.append(f"AGENTS.md with its imports: {resident} lines > {limits['resident_lines']}")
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

def mac_segment(repository: Repository, logs: Path) -> dict:
    mac = SETTINGS["mac"]
    cmake = shutil.which("cmake")
    if cmake is None:
        raise CheckError("cmake is not on PATH")
    build = repository.shell.cwd / mac["build_dir"]
    started = time.monotonic()
    configure = repository.shell.run([cmake, "--preset", mac["preset"], "-B", str(build), *mac["cache"]],
                                     log=logs / "mac-configure.log")
    if configure.returncode:
        return {"result": "failed", "step": "configure", "seconds": round(time.monotonic() - started)}
    built = repository.shell.run([cmake, "--build", str(build), "--", f"-j{mac['jobs']}"], log=logs / "mac-build.log")
    gate = repository.shell.run([sys.executable, "-B", str(HERE.parent / "common" / "warning_gate.py"), "check",
                                 "--baseline", str(HERE.parent / "common" / "warning_baseline.json"),
                                 "--platform", mac["platform"], "--root", str(repository.shell.cwd),
                                 "--log", str(logs / "mac-build.log")], log=logs / "mac-gate.log")
    seconds = round(time.monotonic() - started)
    if built.returncode:
        return {"result": "failed", "step": "build", "seconds": seconds}
    return {"result": "failed" if gate.returncode else "passed", "step": "warnings", "seconds": seconds}


# ---------------------------------------------------------------- Linux host

@dataclass
class Host:
    """The Linux host through its docker context."""
    shell: Shell
    sleep: object = time.sleep
    clock: object = time.monotonic
    linux: dict = field(default_factory=lambda: SETTINGS["linux"])

    def docker(self, *args, **options) -> subprocess.CompletedProcess:
        return self.shell.run(["docker", "--context", self.linux["context"], *args], **options)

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

    def wait_turn(self) -> str | None:
        """Wait until no other check runs and the caps leave room; the reason to degrade, or None."""
        deadline = self.clock() + self.linux["queue_seconds"]
        while True:
            if not self.check_running() and self.busy_cpus() + self.linux["cpus"] <= self.linux["host_cpus"]:
                return None
            if self.clock() >= deadline:
                return "queue"
            self.sleep(self.linux["poll_seconds"])

    def disk(self, image) -> tuple[int, int]:
        """(available, total) bytes of the file system holding the volumes."""
        self.ensure_volume(self.linux["ccache_volume"])
        line = self.text("run", "--rm", "--network", "none", "--label", f"{self.linux['label']}=probe",
                         "-v", f"{self.linux['ccache_volume']}:/probe", image,
                         "df", "-B1", "--output=avail,size", "/probe").splitlines()[-1].split()
        return int(line[0]), int(line[1])

    def volumes(self) -> list[str]:
        return self.text("volume", "ls", "--filter", f"label={self.linux['label']}", "--format", "{{.Name}}").split()

    def ensure_volume(self, name, branch=None) -> None:
        if name not in self.text("volume", "ls", "--format", "{{.Name}}").split():
            self.text("volume", "create", "--label", f"{self.linux['label']}={branch or 'shared'}", name)

    def make_room(self, volume, image, last_used) -> str | None:
        """Room for a new check volume, deleting the least recently used check volumes; the reason to degrade, or None."""
        if volume in self.volumes():
            return None
        gib = 1 << 30
        reserve = (self.linux["tree_gib"] + self.linux["ccache_gib"]) * gib
        candidates = sorted((name for name in self.volumes()
                             if name not in (volume, self.linux["ccache_volume"])),
                            key=lambda name: last_used.get(name, ""))
        while True:
            available, total = self.disk(image)
            if available - reserve >= self.linux["free_fraction"] * total:
                return None
            if not candidates:
                return "disk"
            self.text("volume", "rm", candidates.pop(0))


def volume_name(branch: str) -> str:
    return SETTINGS["linux"]["volume_prefix"] + re.sub(r"[^A-Za-z0-9_.-]", "-", branch)


def image_tag(dockerfile: str) -> str:
    """The tag tests/common/mutation/container_run.py gives the same Dockerfile."""
    import hashlib
    return "gyo-linux-toolchain:df-" + hashlib.sha256(dockerfile.encode()).hexdigest()[:12]


def container_script(commit: str) -> str:
    linux = SETTINGS["linux"]
    return f"""set -e
mkdir -p /work/logs /work/home
cat > /work/in.bundle
[ -d /work/src/.git ] || git clone --quiet {linux['repository']} /work/src
cd /work/src
git fetch --quiet origin
git fetch --quiet /work/in.bundle 'HEAD:refs/localcheck/head'
git -c advice.detachedHead=false checkout --quiet --detach --force {commit}
git clean -fdq -e build/
set +e
s=$(date +%s)
cmake --preset test {' '.join(linux['cache'])} > /work/logs/configure.log 2>&1; c=$?
b=1; g=1; t=1
if [ $c -eq 0 ]; then cmake --build --preset test > /work/logs/build.log 2>&1; b=$?; fi
if [ $b -eq 0 ]; then
  python3 -B build/ci/common/warning_gate.py check --baseline build/ci/common/warning_baseline.json --platform {linux['platform']} --root /work/src --log /work/logs/build.log > /work/logs/gate.log 2>&1; g=$?
  ctest --test-dir build/target/_build/test -L cpu -j {linux['cpus']} --output-on-failure > /work/logs/ctest.log 2>&1; t=$?
fi
echo "{{\\"configure\\": $c, \\"build\\": $b, \\"warnings\\": $g, \\"tests\\": $t, \\"seconds\\": $(( $(date +%s)-s ))}}" > /work/logs/result.json
"""


def linux_segment(repository: Repository, host: Host, logs: Path, records: Records) -> dict:
    linux = host.linux
    started = time.monotonic()

    def degraded(reason):
        entry = {"time": now(), "tree": repository.tree(), "branch": repository.branch(), "reason": reason}
        records.append("degrades", entry)
        return {"result": "degraded", "reason": reason, "seconds": round(time.monotonic() - started)}

    if not host.reachable():
        return degraded("unreachable")
    reason = host.wait_turn()
    if reason:
        return degraded(reason)
    image = image_tag((repository.shell.cwd / linux["dockerfile"]).read_text(encoding="utf-8"))
    if host.docker("image", "inspect", image).returncode:
        built = host.docker("build", "-t", image, "-",
                            input=(repository.shell.cwd / linux["dockerfile"]).read_bytes())
        if built.returncode:
            raise CheckError("the toolchain image could not be built on the host")
    branch = repository.branch()
    volume = volume_name(branch)
    last_used = {volume_name(entry.get("branch", "")): entry.get("time", "") for entry in records.read("records")}
    reason = host.make_room(volume, image, last_used)
    if reason:
        return degraded(reason)
    host.ensure_volume(volume, branch)
    bundle = repository.shell.run(["git", "bundle", "create", "-", "HEAD", f"^{repository.base()}"])
    if bundle.returncode:
        raise CheckError("git bundle failed: " + bundle.stderr.decode(errors="replace"))
    commit = repository.head()
    run = host.docker("run", "--rm", "-i", "--name", linux["container"], "--label", f"{linux['label']}={branch}",
                      "--cpus", str(linux["cpus"]), "--memory", f"{linux['memory_gib']}g",
                      "-e", f"CMAKE_BUILD_PARALLEL_LEVEL={linux['cpus']}", "-e", "GOTOOLCHAIN=local",
                      "-e", "HOME=/work/home", "-v", f"{volume}:/work", "-w", "/work", image,
                      "sh", "-c", container_script(commit), input=bundle.stdout, timeout=linux["run_seconds"])
    stream = host.docker("run", "--rm", "--network", "none", "--label", f"{linux['label']}=probe",
                         "-v", f"{volume}:/work", image, "tar", "-C", "/work", "-cf", "-", "logs")
    if stream.returncode == 0:
        repository.shell.run(["tar", "-x", "-C", str(logs)], input=stream.stdout)
    result_file = logs / "logs" / "result.json"
    if run.returncode or not result_file.exists():
        raise CheckError(f"the Linux check did not finish (exit {run.returncode}); logs in {logs}")
    result = json.loads(result_file.read_text())
    passed = all(result[step] == 0 for step in ("configure", "build", "warnings", "tests"))
    failed = next((step for step in ("configure", "build", "warnings", "tests") if result[step]), None)
    return {"result": "passed" if passed else "failed", "step": failed, "seconds": result["seconds"]}


# ---------------------------------------------------------------- run

def check(repository: Repository, host: Host, records: Records) -> dict:
    if not repository.clean():
        raise CheckError("commit first: the check records the committed tree")
    tree, base = repository.tree(), repository.base()
    logs = records.folder / "logs" / tree
    logs.mkdir(parents=True, exist_ok=True)
    entry = {"time": now(), "tree": tree, "commit": repository.head(), "branch": repository.branch(),
             "documents": document_findings(repository, base, "HEAD")}
    if not only_documentation(repository.changed(base, "HEAD")) or not repository.changed(base, "HEAD"):
        reused = build_reusable(repository, tree, records)
        if reused:
            entry["build"], entry["reused"] = reused["build"], reused["tree"]
        else:
            entry["mac"] = mac_segment(repository, logs)
            mac_blocks = SETTINGS["mac"]["blocking"] and entry["mac"]["result"] != "passed"
            entry["linux"] = ({"result": "skipped"} if mac_blocks
                              else linux_segment(repository, host, logs, records))
            if mac_blocks or entry["linux"]["result"] == "failed":
                entry["build"] = "failed"
            else:
                entry["build"] = "degraded" if entry["linux"]["result"] == "degraded" else "passed"
    else:
        entry["build"] = "exempt"
    entry["passed"] = entry["build"] != "failed"
    records.append("records", entry)
    return entry


# ---------------------------------------------------------------- gate

def pushes(command: str) -> list[str | None]:
    """The directories (None: the current one) of the plain `git push` commands in a Bash command line."""
    found, directory = [], None
    for segment in re.split(r"&&|\|\||;|\||\n", command):
        try:
            words = shlex.split(segment)
        except ValueError:
            words = segment.split()
        if words[:1] == ["cd"] and len(words) > 1:
            directory = words[1]
            continue
        if words[:1] != ["git"]:
            continue
        index, target = 1, directory
        while index < len(words) and words[index].startswith("-"):
            if words[index] in ("-C", "-c") and index + 1 < len(words):
                if words[index] == "-C":
                    target = os.path.join(target, words[index + 1]) if target else words[index + 1]
                index += 2
            else:
                index += 1
        if index < len(words) and words[index] == "push":
            found.append(target)
    return found


def decide(command: str, cwd: Path, records_for) -> tuple[bool, str]:
    """(allowed, reason) of one Bash command."""
    for directory in pushes(command):
        place = (cwd / directory) if directory else cwd
        repository = Repository(Shell(place.resolve()))
        try:
            tree = repository.tree()
            records = records_for(repository)
        except (CheckError, OSError) as error:
            return False, f"the local check cannot tell which tree is pushed: {error}"
        if not any(entry["tree"] == tree for entry in records.passed()):
            return False, (f"no passed local check for the tree {tree[:12]} of {repository.head()[:12]}: "
                           f"run `python3 build/ci/local/local_check.py run` first "
                           f"(see docs/architecture/target/v2/harness-hooks-declaration.zh-Hant.md)")
    return True, ""


def gate(stdin, cwd: Path, records_for) -> int:
    event = json.load(stdin)
    command = (event.get("tool_input") or {}).get("command", "")
    allowed, reason = decide(command, Path(event.get("cwd") or cwd), records_for)
    if allowed:
        return 0
    blocking = SETTINGS["gate"]["blocking"]
    records = records_for(Repository(Shell(Path(event.get("cwd") or cwd))))
    records.append("blocks", {"time": now(), "command": command[:200], "reason": reason,
                              "session": event.get("session_id"), "would_block": not blocking})
    if blocking:
        print(reason, file=sys.stderr)
        return 2
    # Not blocking yet: the call goes on through the normal permission flow (no permissionDecision), and Claude
    # is told what the gate would have said.
    print(json.dumps({"hookSpecificOutput": {"hookEventName": "PreToolUse", "additionalContext":
                      "The push gate is not blocking yet; it would have blocked this push: " + reason}}))
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("run", help="check the committed HEAD and record the result")
    commands.add_parser("gate", help="the PreToolUse hook: read the event on stdin")
    arguments = parser.parse_args(argv)
    cwd = Path.cwd()

    def records_for(repository):
        return Records(repository.evidence())

    if arguments.command == "gate":
        return gate(sys.stdin, cwd, records_for)
    repository = Repository(Shell(Path(Repository(Shell(cwd)).git("rev-parse", "--show-toplevel"))))
    try:
        entry = check(repository, Host(Shell(repository.shell.cwd)), records_for(repository))
    except CheckError as error:
        print(f"local check: no verdict: {error}", file=sys.stderr)
        return 1
    for finding in entry["documents"]:
        print(f"document (reported only): {finding}")
    if entry.get("mac", {}).get("result") == "failed" and not SETTINGS["mac"]["blocking"]:
        print(f"Mac -Wshadow (reported only): failed at {entry['mac']['step']}; see {records_for(repository).folder}/logs/{entry['tree']}")
    print(json.dumps(entry, ensure_ascii=False, indent=1))
    return 0 if entry["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
