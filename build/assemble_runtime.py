#!/usr/bin/env python3
"""Assemble prepared runtime content for local builds and CI, using only the standard library.

Manual equivalent: copy content.json, its catalogs and the files they list below
bin/assets/<product>. A catalog entry's path names its source: an entry whose
(type, format) has a registered processor (--processors) is deployed as what
that processor made of the source, at the same path, with the deployed catalog
naming the processor's output format and settings, unless the processor kept
the source (asset_processing.py).
Nothing else is converted, and there is no source-tree fallback.

With --private, animations that may not be in this repository join it from a
content root of their own (private_content): their catalog entries go behind the
public ones of the catalog of the same name, and PRIVATE_JSON says which are in.

With --report, the assembly removes that file first and, whether it succeeds or
fails, writes what became of each deployed file there (REPORT_VERSION): processed,
cached (a processed result read from the cache), kept or copied, or what failed.
"""

import argparse
import contextlib
import copy
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import sys
import uuid

sys.path.insert(0, str(Path(__file__).resolve().parent))
from content_contract import CONTENT_JSON, decode_json, relative_path, validate_content, read_catalogs, effective_format
from asset_processing import Digests, Job, ProcessingError, ProcessorTable, canonical, process, read_processor_table
from workspace import TemporaryDirectory


REPORT_VERSION = 1
# Deployed only with private animations: { "version": 1, "code": ... }. The game asks it whether it has them.
PRIVATE_JSON = "private_assets.json"


def document(path):
    value = decode_json(path.read_text(encoding="utf-8-sig"), str(path))
    if not isinstance(value, dict):
        raise ValueError(f"Expected a JSON object: {path}")
    return value


def regular(root, path):
    result = root / relative_path(path)
    if not result.is_file() or result.is_symlink() or not result.resolve().is_relative_to(root.resolve()):
        raise ValueError(f"Required runtime source is absent or outside its root: {result}")
    return result


def names_taken(path):
    """What a deployed file takes: [(its path, False), then (each folder it is in, True)]."""
    return [(path, False)] + [(parent.as_posix(), True) for parent in PurePosixPath(path).parents if parent.name]


def check_private_paths(public, private):
    """Refuses a private file some file system would not keep beside the others: Windows and macOS take two names that
    differ in case for one, and a file cannot be where a folder is."""
    taken = {name.casefold(): (name, folder) for path in public for name, folder in names_taken(path)}
    for path in private:
        for name, folder in names_taken(path):
            other = taken.get(name.casefold())
            # Only a folder may be there already, written as it is.
            if other is not None and not (folder and other == (name, True)):
                raise ValueError(f"Private asset path {path} is in the way of {other[0]}")
            taken[name.casefold()] = (name, folder)


def private_content(root, catalogs):
    """{catalog name: entries} of a content root that carries only animations, each catalog one the public content has.

    Only models read for their clips, so that a build without them has every mesh and texture, and what is edited in
    this repository is what is seen.
    """
    content = document(regular(root, CONTENT_JSON))
    validate_content(content)
    own = read_catalogs(content, lambda name: document(regular(root, name)))
    for name, catalog in own.items():
        if name not in catalogs:
            raise ValueError(f"Private catalog {root / name}: the public content has no catalog {name}")
        for entry in catalog["assets"]:
            settings = entry.get("settings", {})
            if entry["type"] != "model" or settings.get("meshes") is not False or settings.get("textures") is not False:
                raise ValueError(f"Private catalog {root / name}: {entry['id']} ({entry['path']}) is not a model whose "
                                 'settings are "meshes": false and "textures": false; only animations are private')
    return {name: catalog["assets"] for name, catalog in own.items()}


def private_code(entries, sources, digests):
    """Tells one set of private animations from another: the same entries and files give the same code, on any machine
    and in any order."""
    rows = sorted(canonical([entry, digests.of(sources[entry["path"]])]) for entry in entries)
    return hashlib.sha256("\n".join(rows).encode("utf-8")).hexdigest()[:8]


def processing_jobs(product, catalogs, table, sources):
    """{source path: Job} for the entries to process, after the assembly rules."""
    asked, ids = {}, {}
    for catalog in catalogs.values():
        for entry in catalog["assets"]:
            pair = (entry["type"], effective_format(entry))
            path = entry["path"]
            if pair in table.processors:
                request = (pair, canonical(entry.get("settings", {})))
                if path in asked and asked[path] != request:
                    raise ValueError(f"Ids {ids[path][0]} and {entry['id']} process {path} with different "
                                     "type, format or settings; one source has one processed result")
                asked[path] = request
                ids.setdefault(path, []).append(entry["id"])
            elif pair in table.required:
                raise ValueError(f"Product {product}: id {entry['id']} is {pair[0]}/{pair[1]}, which must be processed, "
                                 f"and the units this product carries registered no {pair[0]}/{pair[1]} processor")
    for catalog in catalogs.values():
        for entry in catalog["assets"]:
            if entry["path"] in asked and entry["id"] not in ids[entry["path"]]:
                raise ValueError(f"Id {entry['id']} deploys {entry['path']} as it is, which id "
                                 f"{ids[entry['path']][0]} processes; one source has one deployed file")
    for path in asked:
        if path in catalogs:
            raise ValueError(f"Processed asset path {path} is also a catalog file")
    return {path: Job(table.processors[pair], sources[path], path, json.loads(settings), tuple(ids[path]))
            for path, (pair, settings) in asked.items()}


def deployed_catalog(catalog, jobs, results):
    """The catalog as deployed: each processed entry names its output format and settings."""
    deployed = copy.deepcopy(catalog)
    for entry in deployed["assets"]:
        if entry["path"] in results and not results[entry["path"]].kept:
            entry["format"] = jobs[entry["path"]].processor.output_format
            if results[entry["path"]].settings is None:
                entry.pop("settings", None)
            else:
                entry["settings"] = results[entry["path"]].settings
    return (json.dumps(deployed, indent=2, ensure_ascii=False) + "\n").encode("utf-8")


def report_entries(catalogs, jobs, results):
    """What became of each deployed file other than a catalog, in deployment order."""
    ids = {}
    for catalog in catalogs.values():
        for entry in catalog["assets"]:
            ids.setdefault(entry["path"], []).append(entry["id"])
    entries = []
    for path, listed in ids.items():
        if path in catalogs:
            continue
        result = results.get(path)
        if result is None:
            entries.append({"path": path, "ids": listed, "result": "copied", "processor": None})
            continue
        kind = "kept" if result.kept else "cached" if result.cached else "processed"
        entries.append({"path": path, "ids": listed, "result": kind, "processor": jobs[path].processor.name,
                        "cached": result.cached})
    return entries


def content_files(product, assets, table, cache, entries=None, private=None):
    """[(deployed relative path, Path or bytes)] in writing order: PRIVATE_JSON, files, catalogs, then content.json.

    entries, when given, receives report_entries. private: the content root of the private animations.

    Every source is validated and processed first; a processed result is read
    from the cache, which must outlive the deployment.
    """
    descriptor = regular(assets, CONTENT_JSON)
    content = document(descriptor)
    validate_content(content)
    catalogs = read_catalogs(content, lambda name: document(regular(assets, name)))
    sources = {entry["path"]: regular(assets, entry["path"])
               for catalog in catalogs.values() for entry in catalog["assets"]}
    if any(name.casefold() == PRIVATE_JSON for path in (*catalogs, *sources) for name, _ in names_taken(path)):
        raise ValueError(f"Product {product}: {PRIVATE_JSON} is the assembly's to write")
    digests = Digests()
    own, code = {}, None
    if private is not None:
        own = private_content(private, catalogs)
        added = [entry for listed in own.values() for entry in listed]
        if not added:
            raise ValueError(f"Private content {private} lists no animation")
        check_private_paths([CONTENT_JSON, PRIVATE_JSON, *catalogs, *sources], [entry["path"] for entry in added])
        catalogs = {name: {**catalog, "assets": catalog["assets"] + own.get(name, [])} for name, catalog in catalogs.items()}
        # Again, together: an id is one asset's in both.
        read_catalogs(content, catalogs.get)
        sources.update({entry["path"]: regular(private, entry["path"]) for entry in added})
        code = private_code(added, sources, digests)
    jobs = processing_jobs(product, catalogs, table, sources)
    results = {path: process(job, cache, digests) for path, job in jobs.items()}
    for result in results.values():
        if result.log:
            print(result.log, end="" if result.log.endswith("\n") else "\n")
    converted = {path: result.output for path, result in results.items() if not result.kept}
    files = [(path, converted.get(path, source)) for path, source in sources.items() if path not in catalogs]
    for name, catalog in catalogs.items():
        touched = bool(own.get(name)) or any(entry["path"] in converted for entry in catalog["assets"])
        files.append((name, deployed_catalog(catalog, jobs, results) if touched else regular(assets, name)))
    if code is not None:
        # First: a deployment that is cut short has no private animation without the mark that packaging refuses.
        files.insert(0, (PRIVATE_JSON, (json.dumps({"version": 1, "code": code}) + "\n").encode("utf-8")))
    files.append((CONTENT_JSON, descriptor))
    if entries is not None:
        entries.extend(report_entries(catalogs, jobs, results))
    return files


def replace_file(target, data):
    """Writes beside the target and renames: a reader sees the old file or the new one, never a part."""
    target.parent.mkdir(parents=True, exist_ok=True)
    temporary = target.with_name(f".{target.name}.gyo-{uuid.uuid4().hex}")
    try:
        temporary.write_bytes(data)
        os.replace(temporary, target)
    finally:
        temporary.unlink(missing_ok=True)


def remove_unlisted(destination, wanted):
    for path in sorted(destination.rglob("*"), key=lambda p: len(p.parts), reverse=True):
        if path.is_file() and path.relative_to(destination).as_posix() not in wanted:
            path.unlink()
        elif path.is_dir() and not any(path.iterdir()):
            path.rmdir()


def deploy(destination, files):
    """Each file whose bytes differ is replaced whole, in order; files no longer listed are removed last. First, when a
    name that is there differs from a listed one only in case: where the two are one file, what is written under the
    listed name keeps the old one, and would be removed as unlisted."""
    destination.mkdir(parents=True, exist_ok=True)
    for path in destination.rglob("*"):
        if path.is_symlink():
            raise ValueError(f"Refusing to follow staged symbolic link: {path}")
    wanted = {name for name, _ in files}
    spelled = {name.casefold(): name for path in wanted for name, _ in names_taken(path)}
    there = [path.relative_to(destination).as_posix() for path in destination.rglob("*")]
    if any(spelled.get(name.casefold(), name) != name for name in there):
        remove_unlisted(destination, wanted)
    for name, value in files:
        data = value if isinstance(value, bytes) else value.read_bytes()
        target = destination / name
        if not target.is_file() or target.read_bytes() != data:
            replace_file(target, data)
    remove_unlisted(destination, wanted)


def assemble(product, stage, assets=None, executable=None, processors=None, cache=None, entries=None,
             private=None):
    if not re.fullmatch(r"[a-z][a-z0-9_]*", product):
        raise ValueError("Invalid product identity")
    if assets is None and any(given is not None for given in (processors, cache, private)):
        raise ValueError("A processor table, a cache or private assets require a content descriptor")
    stage = stage.resolve()
    destination = stage / "bin" / "assets" / product
    if destination.is_symlink() or not destination.resolve().is_relative_to(stage):
        raise ValueError("Runtime content destination escapes the selected stage")
    table = ProcessorTable() if processors is None else read_processor_table(processors)
    with contextlib.ExitStack() as scope:
        files = None
        if assets is not None:
            if cache is None:
                cache = Path(scope.enter_context(TemporaryDirectory(prefix="gyo-content-cache-")))
            # Validate and process the complete source set before touching an earlier successful stage.
            files = content_files(product, assets.resolve(strict=True), table, cache.resolve(), entries,
                                  None if private is None else private.resolve(strict=True))
        if executable is not None:
            executable = executable.resolve(strict=True)
            (stage / "bin").mkdir(parents=True, exist_ok=True)
            target = stage / "bin" / executable.name
            if executable != target.resolve():
                shutil.copy2(executable, target)
        if files is None:
            if destination.exists():
                shutil.rmtree(destination)
            return
        deploy(destination, files)


def failure_of(error):
    """The report's failure: the processed file that failed, or what failed before any (path, ids, processor None)."""
    if isinstance(error, ProcessingError):
        return {"path": error.job.relative, "ids": list(error.job.ids), "processor": error.job.processor.name,
                "problem": error.problem, "log": error.log}
    return {"path": None, "ids": None, "processor": None, "problem": str(error), "log": ""}


def write_report(path, product, entries, error):
    report = {"version": REPORT_VERSION, "product": product, "succeeded": error is None,
              "entries": entries if error is None else [], "failure": None if error is None else failure_of(error)}
    replace_file(path, (json.dumps(report, indent=2, ensure_ascii=False) + "\n").encode("utf-8"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--product", required=True)
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--assets", type=Path)
    parser.add_argument("--private", type=Path, help="content root of the private animations")
    parser.add_argument("--processors", type=Path)
    parser.add_argument("--cache", type=Path)
    parser.add_argument("--executable", type=Path)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    # The old report goes first: one left from an earlier run never stands for this one.
    if args.report is not None:
        try:
            args.report.unlink(missing_ok=True)
        except OSError as error:
            parser.exit(1, f"Runtime assembly could not remove the earlier report {args.report}: {error}\n")
    entries, failed = [], None
    try:
        assemble(args.product, args.stage, args.assets, args.executable, args.processors, args.cache, entries,
                 args.private)
    except (ValueError, OSError) as error:
        failed = error
    if args.report is not None:
        try:
            write_report(args.report, args.product, entries, failed)
        except OSError as error:
            parser.exit(1, f"Runtime assembly could not write its report {args.report}: {error}\n")
    if failed is not None:
        parser.exit(1, f"Runtime assembly failed: {failed}\n")


if __name__ == "__main__":
    main()
