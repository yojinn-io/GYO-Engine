#!/usr/bin/env python3
"""Assemble prepared runtime content for local builds and CI, using only the standard library.

Manual equivalent: copy content.json, its catalogs and the files they list below
bin/assets/<product>. A catalog entry's path names its source: an entry whose
(type, format) has a registered processor (--processors) is deployed as what
that processor made of the source, at the same path, with the deployed catalog
naming the processor's output format and settings (asset_processing.py).
Nothing else is converted, and there is no source-tree fallback.
"""

import argparse
import copy
import json
import os
from pathlib import Path
import re
import shutil
import sys
import uuid

sys.path.insert(0, str(Path(__file__).resolve().parent))
from content_contract import decode_json, relative_path, validate_content, read_catalogs, effective_format
from asset_processing import ProcessorTable, process, read_processor_table
from workspace import TemporaryDirectory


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


def _settings(entry):
    return entry.get("settings", {})


def processing_jobs(product, catalogs, table):
    """{source path: (processor, entry)} for the entries to process, after the assembly rules."""
    jobs, ids = {}, {}
    for catalog in catalogs.values():
        for entry in catalog["assets"]:
            pair = (entry["type"], effective_format(entry))
            if pair in table.processors:
                path = entry["path"]
                if path in jobs and (jobs[path][1]["type"], effective_format(jobs[path][1]), _settings(jobs[path][1])) \
                        != (entry["type"], pair[1], _settings(entry)):
                    raise ValueError(f"Ids {ids[path][0]} and {entry['id']} process {path} with different "
                                     "type, format or settings; one source has one processed result")
                jobs.setdefault(path, (table.processors[pair], entry))
                ids.setdefault(path, []).append(entry["id"])
            elif pair in table.required:
                raise ValueError(f"Product {product}: id {entry['id']} is {pair[0]}/{pair[1]}, which must be processed, "
                                 f"and the units this product carries registered no {pair[0]}/{pair[1]} processor")
    for catalog in catalogs.values():
        for entry in catalog["assets"]:
            if entry["path"] in jobs and entry["id"] not in ids[entry["path"]]:
                raise ValueError(f"Id {entry['id']} deploys {entry['path']} as it is, which id "
                                 f"{ids[entry['path']][0]} processes; one source has one deployed file")
    for path in jobs:
        if path in catalogs:
            raise ValueError(f"Processed asset path {path} is also a catalog file")
    return jobs, ids


def deployed_catalog(catalog, results, outputs):
    """The catalog as deployed: each processed entry names its output format and settings."""
    deployed = copy.deepcopy(catalog)
    for entry in deployed["assets"]:
        if entry["path"] in results:
            entry["format"] = outputs[entry["path"]]
            if results[entry["path"]].settings is None:
                entry.pop("settings", None)
            else:
                entry["settings"] = results[entry["path"]].settings
    return (json.dumps(deployed, indent=2, ensure_ascii=False) + "\n").encode("utf-8")


def content_files(product, assets, table, cache):
    """{deployed relative path: Path or bytes}; every source is validated and processed first."""
    content = validate_content(document(regular(assets, "content.json")))
    catalogs = read_catalogs(content, lambda name: document(regular(assets, name)))
    sources = {entry["path"]: regular(assets, entry["path"])
               for catalog in catalogs.values() for entry in catalog["assets"]}
    jobs, ids = processing_jobs(product, catalogs, table)
    results, outputs = {}, {}
    for path, (processor, entry) in jobs.items():
        results[path] = process(processor, sources[path], path, entry["type"], effective_format(entry),
                                _settings(entry), ids[path], cache)
        outputs[path] = processor["to"]
    files = {path: results[path].output if path in results else source for path, source in sources.items()}
    for name, catalog in catalogs.items():
        touched = any(entry["path"] in results for entry in catalog["assets"])
        files[name] = deployed_catalog(catalog, results, outputs) if touched else regular(assets, name)
    files["content.json"] = (json.dumps(content, indent=2) + "\n").encode("utf-8")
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


def assemble(product, stage, assets=None, executable=None, processors=None, cache=None):
    if not re.fullmatch(r"[a-z][a-z0-9_]*", product):
        raise ValueError("Invalid product identity")
    if assets is None and processors is not None:
        raise ValueError("A processor table requires a content descriptor")
    stage = stage.resolve()
    destination = stage / "bin" / "assets" / product
    if destination.is_symlink() or not destination.resolve().is_relative_to(stage):
        raise ValueError("Runtime content destination escapes the selected stage")
    table = ProcessorTable() if processors is None else read_processor_table(processors)
    # Validate and process the complete source set before touching an earlier successful stage.
    files = None
    if assets is not None:
        if cache is None:
            with TemporaryDirectory(prefix="gyo-content-cache-") as temporary:
                files = {name: (value.read_bytes() if isinstance(value, Path) else value)
                         for name, value in content_files(product, assets.resolve(strict=True), table,
                                                          Path(temporary)).items()}
        else:
            files = content_files(product, assets.resolve(strict=True), table, cache.resolve())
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
    destination.mkdir(parents=True, exist_ok=True)
    for path in destination.rglob("*"):
        if path.is_symlink():
            raise ValueError(f"Refusing to follow staged symbolic link: {path}")
    for path in sorted(destination.rglob("*"), key=lambda p: len(p.parts), reverse=True):
        if path.is_file() and path.relative_to(destination).as_posix() not in files:
            path.unlink()
        elif path.is_dir() and not any(path.iterdir()):
            path.rmdir()
    # content.json last: a reader that sees it sees the catalogs and files it lists.
    for name in sorted(files, key=lambda name: name == "content.json"):
        data = files[name] if isinstance(files[name], bytes) else files[name].read_bytes()
        target = destination / name
        if not target.is_file() or target.read_bytes() != data:
            replace_file(target, data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--product", required=True)
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--assets", type=Path)
    parser.add_argument("--processors", type=Path)
    parser.add_argument("--cache", type=Path)
    parser.add_argument("--executable", type=Path)
    args = parser.parse_args()
    try:
        assemble(args.product, args.stage, args.assets, args.executable, args.processors, args.cache)
    except (ValueError, OSError) as error:
        parser.exit(1, f"Runtime assembly failed: {error}\n")


if __name__ == "__main__":
    main()
