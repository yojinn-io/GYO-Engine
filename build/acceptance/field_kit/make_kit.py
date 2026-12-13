"""Field session kits: one folder and one zip per machine, from a product's kit description and its packages.

    python3 make_kit.py --spec games/<product>/field_kit/field_kit.json --out OUT --name NAME
        --package windows-x64=DIR [--package macos-x64=DIR ...]          the product package (bin/, build_metadata.json)
        [--server-package windows-x64=DIR ...]                          the server package, for machines with the server role
        --machine win1=windows-x64:server,client --machine win2=windows-x64:client ...
        [--local-revision REV]                                          a package without build_metadata.json is a local build of REV

Every machine gets the product package, its runner (kit.ps1 on Windows, kit.py elsewhere), its own kit.json (the
description resolved for its platform and roles), one start script per role, a README and kit-manifest.txt (revisions,
then SHA-256, bytes and path of every file). OUT/kit-index.json lists the machines. All packages must come from one
source revision. Nothing here knows a product: the product's field_kit.json says what to run.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import subprocess
import sys
import time
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TEMPLATES = HERE / "templates"
SPEC_VERSION = 1
ROLES = ("server", "client")
EXECUTABLE_SUFFIX = {"windows-x64": ".exe"}
NAME = re.compile(r"[a-z0-9][a-z0-9_]*")


class KitError(ValueError):
    """The request cannot make a kit; nothing is half written for the machine that failed."""


def platform_family(platform: str) -> str:
    return "windows" if platform.startswith("windows") else "posix"


def substitute(value, names: dict[str, str]):
    """{name} placeholders the kit knows at build time; the others ({advertise}, {server}, ...) stay for the runner."""
    if isinstance(value, str):
        return re.sub(r"\{([a-z_]+)\}", lambda m: names.get(m.group(1), m.group(0)), value)
    if isinstance(value, list):
        return [substitute(item, names) for item in value]
    if isinstance(value, dict):
        return {key: substitute(item, names) for key, item in value.items()}
    return value


def by_family(value, family: str):
    """A value that differs by platform family is {"windows": ..., "posix": ...}."""
    if isinstance(value, dict) and set(value) <= {"windows", "posix"} and value:
        return value.get(family)
    return value


def read_revision(package: Path, local_revision: str | None) -> tuple[str, dict]:
    metadata_path = package / "build_metadata.json"
    if metadata_path.is_file():
        metadata = json.loads(metadata_path.read_text(encoding="utf-8"))
        revision = metadata.get("source_revision", "")
        if not re.fullmatch(r"[0-9a-f]{40}", revision):
            raise KitError(f"{metadata_path}: no full source_revision")
        return revision, metadata
    if local_revision is None:
        raise KitError(f"{package} has no build_metadata.json (a local build needs --local-revision)")
    return local_revision, {"source_revision": local_revision, "build": "local", "made": time.strftime("%Y-%m-%dT%H:%M:%S")}


def template_revision() -> str:
    try:
        head = subprocess.run(["git", "-C", str(HERE), "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()
        dirty = subprocess.run(["git", "-C", str(HERE), "status", "--porcelain", "--", "."], capture_output=True, text=True, check=True).stdout.strip()
        return head + ("+changes" if dirty else "")
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


def pairs(values: list[str], what: str) -> dict[str, str]:
    result = {}
    for value in values:
        key, separator, rest = value.partition("=")
        if not separator or not key or not rest:
            raise KitError(f"{what} takes KEY=VALUE, not {value!r}")
        result[key] = rest
    return result


def parse_machines(values: list[str]) -> list[dict]:
    machines = []
    for name, value in pairs(values, "--machine").items():
        platform, separator, roles = value.partition(":")
        role_list = [role for role in roles.split(",") if role]
        if not NAME.fullmatch(name):
            raise KitError(f"machine name {name!r}: lowercase letters, digits and _")
        if not separator or not role_list or any(role not in ROLES for role in role_list):
            raise KitError(f"--machine {name}={value}: PLATFORM:ROLE[,ROLE] with roles from {ROLES}")
        machines.append({"name": name, "platform": platform, "roles": role_list})
    if not machines:
        raise KitError("no --machine")
    return machines


def write_text(path: Path, text: str, family: str) -> None:
    """Windows scripts and texts with CRLF; PowerShell 5.1 reads a script without a BOM in the ANSI code page, so the
    Windows files must be ASCII."""
    if family == "windows":
        if not text.isascii():
            raise KitError(f"{path.name} is for Windows and must be ASCII")
        text = text.replace("\r\n", "\n").replace("\n", "\r\n")
    path.write_bytes(text.encode("utf-8"))


def render(template: str, names: dict[str, str]) -> str:
    return re.sub(r"@([A-Z_]+)@", lambda m: names[m.group(1)], (TEMPLATES / template).read_text(encoding="utf-8"))


def manifest(kit: Path, header: list[str]) -> None:
    lines = [f"# {line}" for line in header] + ["# sha256  bytes  path"]
    for path in sorted(p for p in kit.rglob("*") if p.is_file() and p.name not in ("kit-manifest.txt", ".DS_Store")):
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        lines.append(f"{digest}  {path.stat().st_size}  ./{path.relative_to(kit).as_posix()}")
    (kit / "kit-manifest.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")


def zip_kit(kit: Path, output: Path) -> None:
    """The machine's folder as the zip's one top folder; file modes kept (executables on macOS and Linux)."""
    output.unlink(missing_ok=True)
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(kit.rglob("*")):
            if path.name == ".DS_Store" or not path.is_file():
                continue
            info = zipfile.ZipInfo.from_file(path, f"{kit.name}/{path.relative_to(kit).as_posix()}")
            info.compress_type = zipfile.ZIP_DEFLATED
            with path.open("rb") as stream:
                archive.writestr(info, stream.read())


def copy_package(source: Path, target: Path, metadata: dict) -> None:
    shutil.copytree(source, target, symlinks=False, ignore=shutil.ignore_patterns(".DS_Store"))
    if not (target / "build_metadata.json").exists():
        (target / "build_metadata.json").write_text(json.dumps(metadata) + "\n", encoding="utf-8")


def make_machine(spec: dict, spec_dir: Path, machine: dict, out: Path, kit_name: str, packages: dict, server_packages: dict,
                 revision: str, template: str) -> Path:
    name, platform, roles = machine["name"], machine["platform"], machine["roles"]
    family = platform_family(platform)
    kit = out / name
    if kit.exists():
        raise KitError(f"{kit} exists")
    if platform not in packages:
        raise KitError(f"no --package for {platform} (machine {name})")
    if "server" in roles and platform not in server_packages:
        raise KitError(f"no --server-package for {platform} (machine {name} is a server)")
    names = {"exe": EXECUTABLE_SUFFIX.get(platform, ""), "package": spec["package"]["folder"],
             "server_package": spec["server"]["package_folder"]}
    kit.mkdir(parents=True)
    try:
        package_path, package_metadata = packages[platform]
        copy_package(package_path, kit / names["package"], package_metadata)
        marker = spec["package"].get("marker")
        if marker:
            (kit / names["package"] / marker).parent.mkdir(parents=True, exist_ok=True)
            (kit / names["package"] / marker).write_bytes(b"")
        if "server" in roles:
            server_path, server_metadata = server_packages[platform]
            copy_package(server_path, kit / names["server_package"], server_metadata)
        description = {
            "version": SPEC_VERSION, "kit": kit_name, "machine": name, "platform": platform, "family": family,
            "roles": roles, "product": spec["product"], "source_revision": revision, "template_revision": template,
            "package": spec["package"],
        }
        for role in roles:
            part = {key: by_family(value, family) for key, value in spec[role].items() if key != "files"}
            description[role] = substitute(part, names)
            for file in by_family(spec[role].get("files", []), family) or []:
                shutil.copy2(spec_dir / file, kit / file)
        (kit / "kit.json").write_text(json.dumps(description, indent=1) + "\n", encoding="utf-8")
        runner = "kit.ps1" if family == "windows" else "kit.py"
        write_text(kit / runner, (HERE / runner).read_text(encoding="utf-8"), family)
        if family == "posix":
            (kit / runner).chmod(0o755)
        texts = {"KIT": kit_name, "MACHINE": name, "PRODUCT": spec["product"], "REVISION": revision,
                 "ROLES": ", ".join(roles), "PLATFORM": platform}
        readme = [render(f"README-{family}.txt.in", texts)]
        if family == "windows":
            if "server" in roles:
                write_text(kit / "start-server.cmd", render("start-server.cmd.in", texts), family)
                write_text(kit / "firewall-allow.cmd", render("firewall.cmd.in", {**texts, "ACTION": "firewall-allow"}), family)
                write_text(kit / "firewall-remove.cmd", render("firewall.cmd.in", {**texts, "ACTION": "firewall-remove"}), family)
                readme.append(render("README-windows-server.txt.in", texts))
            if "client" in roles:
                for script, profile in description["client"]["profiles"].items():
                    write_text(kit / f"{script}.cmd", render("start-client.cmd.in", {**texts, "PROFILE": profile}), family)
                readme.append(render("README-windows-client.txt.in", texts))
        else:
            readme.append(render("README-posix-roles.txt.in", texts))
        write_text(kit / "README.txt", "\n".join(readme), family)
        manifest(kit, [f"source_revision={revision}", f"template_revision={template}", f"kit={kit_name} machine={name}",
                       f"platform={platform} roles={','.join(roles)}", f"built={time.strftime('%Y-%m-%dT%H:%M:%S')}"])
    except BaseException:
        shutil.rmtree(kit, ignore_errors=True)
        raise
    zip_kit(kit, out / f"{kit_name}-{name}.zip")
    return kit


def load_spec(path: Path) -> dict:
    spec = json.loads(path.read_text(encoding="utf-8"))
    if spec.get("version") != SPEC_VERSION:
        raise KitError(f"{path}: version {spec.get('version')!r}, this kit maker reads {SPEC_VERSION}")
    for key in ("product", "package", "server", "client"):
        if key not in spec:
            raise KitError(f"{path}: no {key!r}")
    return spec


def make(arguments: argparse.Namespace) -> int:
    spec_path = Path(arguments.spec).resolve()
    spec = load_spec(spec_path)
    if not NAME.fullmatch(arguments.name.replace("-", "_")):
        raise KitError("--name: lowercase letters, digits, - and _")
    machines = parse_machines(arguments.machine)
    packages, server_packages, revisions = {}, {}, {}
    for platform, folder in pairs(arguments.package, "--package").items():
        packages[platform] = (Path(folder).resolve(), None)
    for platform, folder in pairs(arguments.server_package, "--server-package").items():
        server_packages[platform] = (Path(folder).resolve(), None)
    for table, what in ((packages, "package"), (server_packages, "server package")):
        for platform, (folder, _) in table.items():
            if not folder.is_dir():
                raise KitError(f"{what} {platform}: {folder} is not a folder")
            revision, metadata = read_revision(folder, arguments.local_revision)
            table[platform] = (folder, metadata)
            revisions[f"{what} {platform}"] = revision
    if len(set(revisions.values())) != 1:
        raise KitError("the packages come from different revisions: " + ", ".join(f"{k}={v}" for k, v in revisions.items()))
    revision = next(iter(revisions.values()))
    out = Path(arguments.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    template = template_revision()
    made = []
    for machine in machines:
        kit = make_machine(spec, spec_path.parent, machine, out, arguments.name, packages, server_packages, revision, template)
        made.append({**machine, "folder": kit.name, "zip": f"{arguments.name}-{machine['name']}.zip"})
        print(f"made {kit} and {arguments.name}-{machine['name']}.zip")
    index = {"version": SPEC_VERSION, "kit": arguments.name, "product": spec["product"], "source_revision": revision,
             "template_revision": template, "spec": str(spec_path), "machines": made}
    (out / "kit-index.json").write_text(json.dumps(index, indent=1) + "\n", encoding="utf-8")
    return 0


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--spec", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--name", required=True, help="the kit's name, the first part of every zip's name")
    parser.add_argument("--package", action="append", default=[], metavar="PLATFORM=DIR")
    parser.add_argument("--server-package", action="append", default=[], metavar="PLATFORM=DIR")
    parser.add_argument("--machine", action="append", default=[], metavar="NAME=PLATFORM:ROLES")
    parser.add_argument("--local-revision")
    arguments = parser.parse_args(argv)
    try:
        return make(arguments)
    except KitError as error:
        print(f"make_kit: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
