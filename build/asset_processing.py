"""Asset processing: turning a catalog entry's source into what is deployed.

The build layer writes a processor table (version 1) for each product from the
processors its units registered (build/cmake/GyoContent.cmake). Assembly runs
the processor of an entry's (type, format) over its source through the command
line contract below, keeps the result in a cache, and deploys the result in
place of the source. Formats and their meaning belong to the processors; this
module only runs them.

    <command...> --input <source> --settings <json file> --output <file>
                 --output-settings <json file> --inputs <json file>

Exit 0 means --output was written; --output-settings (a JSON object, the
deployed entry's settings) and --inputs ({"version": 1, "files": [absolute
paths]}, the files read besides the source) may be written. Any other exit is a
failure whose output is reported as it was. Standard library only.
"""

from dataclasses import dataclass, field
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import uuid

from content_contract import decode_json

PROCESSOR_TABLE_VERSION = 1
INPUTS_VERSION = 1
RECORD_VERSION = 1
_FORMAT = re.compile(r"[a-z0-9]+")
_NAME = re.compile(r"[a-z][a-z0-9_.]*")


@dataclass(frozen=True)
class ProcessorTable:
    # (type, source format) -> processor row
    processors: dict = field(default_factory=dict)
    # (type, source format) pairs that have no use unprocessed
    required: frozenset = frozenset()


@dataclass(frozen=True)
class Processed:
    output: Path
    # The deployed entry's settings; None when the processor wrote none.
    settings: dict | None


def _pair(row, where):
    if not isinstance(row, dict):
        raise ValueError(f"{where}: expected an object")
    pair = (row.get("type"), row.get("from"))
    if not isinstance(pair[0], str) or not pair[0] or not isinstance(pair[1], str) or not _FORMAT.fullmatch(pair[1]):
        raise ValueError(f"{where}: requires a nonempty type and a [a-z0-9]+ from format")
    return pair


def load_processor_table(document):
    """Validate a processor table (version 1) and index it by (type, from)."""
    if (not isinstance(document, dict) or type(document.get("version")) is not int
            or document["version"] != PROCESSOR_TABLE_VERSION
            or not isinstance(document.get("processors"), list) or not isinstance(document.get("required", []), list)):
        raise ValueError("processor table requires integer version 1, a processors array and a required array")
    processors = {}
    for index, row in enumerate(document["processors"]):
        where = f"processors[{index}]"
        pair = _pair(row, where)
        command = row.get("command")
        if (not isinstance(row.get("name"), str) or not _NAME.fullmatch(row["name"])
                or type(row.get("version")) is not int or not isinstance(row.get("to"), str)
                or not _FORMAT.fullmatch(row["to"]) or not isinstance(command, list) or not command
                or any(not isinstance(part, str) or not part for part in command)):
            raise ValueError(f"{where}: requires name, integer version, a [a-z0-9]+ to format and a command array")
        if pair in processors:
            raise ValueError(f"{where}: {pair[0]}/{pair[1]} already has processor {processors[pair]['name']}")
        processors[pair] = row
    required = frozenset(_pair(row, f"required[{index}]") for index, row in enumerate(document.get("required", [])))
    return ProcessorTable(processors, required)


def read_processor_table(path):
    return load_processor_table(decode_json(Path(path).read_text(encoding="utf-8-sig"), str(path)))


def _sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def _canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=False)


def _executable(command):
    found = command[0] if Path(command[0]).is_absolute() else shutil.which(command[0])
    if found is None or not Path(found).is_file():
        raise ValueError(f"Processor executable not found: {command[0]}")
    return Path(found)


def _command_files(command):
    """The digests of the program and of every other command part naming a file (a script, a table)."""
    files = [_executable(command)] + [Path(part) for part in command[1:]
                                      if Path(part).is_absolute() and Path(part).is_file()]
    return [_sha256_file(path) for path in files]


def fingerprint(processor, entry_type, source_format, settings, source):
    """What a processing result depends on, besides the files it reports reading."""
    identity = {
        "processor": {"name": processor["name"], "version": processor["version"], "command": processor["command"],
                      "files": _command_files(processor["command"])},
        "type": entry_type, "format": source_format, "settings": settings, "source": _sha256_file(source),
    }
    return hashlib.sha256(_canonical(identity).encode("utf-8")).hexdigest()


def _cached(directory, expected):
    """The cached result when its fingerprint and every input it read are unchanged, otherwise None."""
    try:
        record = decode_json((directory / "record.json").read_text(encoding="utf-8"))
        if (record.get("version") != RECORD_VERSION or record.get("fingerprint") != expected
                or not (directory / "output").is_file()):
            return None
        for item in record["inputs"]:
            path = Path(item["path"])
            if not path.is_file() or _sha256_file(path) != item["sha256"]:
                return None
        return Processed(directory / "output", record["settings"])
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return None


def _read_inputs(path, label):
    if not path.exists():
        return []
    document = decode_json(path.read_text(encoding="utf-8"), f"{label}: --inputs")
    if (not isinstance(document, dict) or type(document.get("version")) is not int
            or document["version"] != INPUTS_VERSION or not isinstance(document.get("files"), list)):
        raise ValueError(f"{label}: --inputs requires version {INPUTS_VERSION} and a files array")
    files = document["files"]
    inputs = []
    for value in files:
        if not isinstance(value, str) or not Path(value).is_absolute() or not Path(value).is_file():
            raise ValueError(f"{label}: --inputs names a file that is absent or not absolute: {value!r}")
        inputs.append({"path": value, "sha256": _sha256_file(value)})
    return inputs


def _read_output_settings(path, label):
    if not path.exists():
        return None
    settings = decode_json(path.read_text(encoding="utf-8"), f"{label}: --output-settings")
    if not isinstance(settings, dict):
        raise ValueError(f"{label}: --output-settings is not a JSON object")
    return settings


def process(processor, source, relative, entry_type, source_format, settings, ids, cache):
    """The result of processing one source: from the cache, or by running the processor once."""
    label = f"{relative} (ids {', '.join(ids)}; processor {processor['name']})"
    expected = fingerprint(processor, entry_type, source_format, settings, source)
    directory = cache / hashlib.sha256(relative.encode("utf-8")).hexdigest()
    hit = _cached(directory, expected)
    if hit is not None:
        return hit
    cache.mkdir(parents=True, exist_ok=True)
    work = cache / (".work-" + uuid.uuid4().hex)
    work.mkdir()
    try:
        (work / "settings.json").write_text(_canonical(settings), encoding="utf-8")
        result = work / "result"
        result.mkdir()
        output, output_settings, inputs = result / "output", work / "output-settings.json", work / "inputs.json"
        command = [*processor["command"], "--input", str(source), "--settings", str(work / "settings.json"),
                   "--output", str(output), "--output-settings", str(output_settings), "--inputs", str(inputs)]
        done = subprocess.run(command, cwd=work, capture_output=True)
        if done.returncode != 0:
            text = (done.stdout + done.stderr).decode("utf-8", errors="replace")
            raise ValueError(f"Processing {label} failed with exit status {done.returncode}:\n{text}")
        if not output.is_file():
            raise ValueError(f"Processing {label} exited 0 without writing --output")
        record = {"version": RECORD_VERSION, "fingerprint": expected,
                  "settings": _read_output_settings(output_settings, label), "inputs": _read_inputs(inputs, label)}
        # The record is written last: a result without one is never a hit.
        (result / "record.json").write_text(_canonical(record), encoding="utf-8")
        if directory.exists():
            os.replace(directory, work / "previous")
        os.replace(result, directory)
        return Processed(directory / "output", record["settings"])
    finally:
        shutil.rmtree(work, ignore_errors=True)
