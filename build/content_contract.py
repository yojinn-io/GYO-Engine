"""Runtime content data rules shared by assembly and package validation.

The C++ asset module enforces the same version-1 contract at runtime. Shared
fixtures under tests/common/fixtures/asset_contract keep the two boundaries in
agreement; this build-only module has no runtime or game-specific dependencies.
A catalog entry's path names its source; assembly deploys either that file or
what a registered processor made of it (asset_processing.py).
"""

import json
import math
from pathlib import PurePosixPath
import re

CONTENT_JSON = "content.json"
# A written "format" (C++ IsValidFormat, rule 7).
FORMAT = re.compile(r"[a-z0-9]+")
_ASCII_LOWER = str.maketrans("ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz")


def decode_json(text, source="content JSON"):
    """Reject non-JSON constants and numeric overflow, including in metadata."""
    def reject_constant(value):
        raise ValueError(f"Non-finite JSON constant: {value}")

    def finite_float(value):
        result = float(value)
        if not math.isfinite(result):
            raise ValueError("JSON number exceeds the native finite numeric range")
        return result

    def finite_integer(value):
        # nlohmann uses a finite double for integers outside its 64-bit range.
        # Keep Python integer identity while rejecting values native parsing
        # cannot represent, rather than silently accepting arbitrary precision.
        finite_float(value)
        return int(value)

    try:
        result = json.loads(text, parse_constant=reject_constant,
                            parse_float=finite_float, parse_int=finite_integer)
        # Python also permits unpaired surrogate escapes that native UTF-8
        # JSON parsing rejects. Unknown metadata keys/values obey JSON too.
        pending = [result]
        while pending:
            value = pending.pop()
            if isinstance(value, str):
                value.encode("utf-8")
            elif isinstance(value, dict):
                pending.extend(value.keys())
                pending.extend(value.values())
            elif isinstance(value, list):
                pending.extend(value)
        return result
    except ValueError as error:
        raise ValueError(f"{source}: {error}") from error


def relative_path(value):
    if (not isinstance(value, str) or not value or "\\" in value or ":" in value
            or any(ord(character) < 32 for character in value)):
        raise ValueError(f"Expected a normalized content-relative path: {value!r}")
    path = PurePosixPath(value)
    if path.is_absolute() or ".." in path.parts or str(path) != value or value == ".":
        raise ValueError(f"Expected a normalized content-relative path: {value!r}")
    return value


def validate_content(content):
    """Validate content.json: integer version 1 and a catalogs array of distinct content paths.

    Members other than version and catalogs are kept as written and not read,
    as the C++ asset module does (docs/architecture/target/v2/asset.zh-Hant.md,
    section 3).
    """
    if (not isinstance(content, dict) or type(content.get("version")) is not int
            or content["version"] != 1 or not isinstance(content.get("catalogs"), list)):
        raise ValueError(f"{CONTENT_JSON} requires integer version 1 and a catalogs array")
    seen = set()
    for value in content["catalogs"]:
        name = relative_path(value)
        if name == CONTENT_JSON or name in seen:
            raise ValueError(f"Duplicate or reserved catalog path: {name}")
        seen.add(name)


def path_extension(path):
    """The extension of the path's last segment (after its last dot), ASCII lowercased, as the C++ PathExtension."""
    name = path.rsplit("/", 1)[-1]
    return name.rsplit(".", 1)[1].translate(_ASCII_LOWER) if "." in name else ""


def _validate_entry(entry, catalog_name):
    if not isinstance(entry, dict) or any(
            not isinstance(entry.get(field), str) or not entry[field] for field in ("id", "type", "path")):
        raise ValueError(f"{catalog_name}: asset entries require nonempty string id/type/path")
    if relative_path(entry["path"]) == CONTENT_JSON:
        raise ValueError(f"Asset paths cannot replace {CONTENT_JSON}")
    # Rules 6 and 7 of the C++ catalog: what a loader or a processor is chosen by.
    if "format" in entry:
        if not isinstance(entry["format"], str) or not FORMAT.fullmatch(entry["format"]):
            raise ValueError(f"{catalog_name}: {entry['id']}: format is not [a-z0-9]+: {entry['format']!r}")
    elif not path_extension(entry["path"]):
        raise ValueError(f"{catalog_name}: {entry['id']}: path {entry['path']} has no extension and no format is written")
    if "settings" in entry and not isinstance(entry["settings"], dict):
        raise ValueError(f"{catalog_name}: {entry['id']}: settings is not a JSON object")


def read_catalogs(content, read_catalog):
    """Validate the complete catalog set and return {catalog name: catalog}.

    Content must first pass validate_content. File existence belongs to
    callers; the reader may access a filesystem or an archive.
    """
    catalogs, identities = {}, set()
    for name in content["catalogs"]:
        catalog = read_catalog(name)
        if (not isinstance(catalog, dict) or type(catalog.get("version")) is not int
                or catalog["version"] != 1 or not isinstance(catalog.get("assets"), list)):
            raise ValueError(f"{name}: expected integer version 1 and assets array")
        for entry in catalog["assets"]:
            _validate_entry(entry, name)
            if entry["id"] in identities:
                raise ValueError(f"{name}: duplicate asset id across content catalogs: {entry['id']}")
            identities.add(entry["id"])
        catalogs[name] = catalog
    return catalogs


def catalog_files(content, read_catalog):
    """The relative files a content root needs: its catalogs and every entry's path."""
    catalogs = read_catalogs(content, read_catalog)
    return set(catalogs) | {entry["path"] for catalog in catalogs.values() for entry in catalog["assets"]}


def effective_format(entry):
    """The format a loader or processor is chosen by (C++ EffectiveFormat): the written one, else the extension.

    The entry must have passed read_catalogs.
    """
    return entry.get("format") or path_extension(entry["path"])
