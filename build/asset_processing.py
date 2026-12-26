"""Asset processing: turning a catalog entry's source into what is deployed.

The build layer writes a processor table (version 2) for each product from the
processors its units registered (build/cmake/GyoContent.cmake). Assembly runs
the processor of an entry's (type, format) over its source through the command
line contract below, keeps the result in a cache, and deploys the result in
place of the source. Formats and their meaning belong to the processors; this
module only runs them.

    <command...> --input <source> --settings <json file> --output <file>
                 --output-settings <json file> --dependencies <json file>
                 --keep <file>

(version 2.) Exit 0 means exactly one of: --output was written, and
--output-settings (a JSON object, the deployed entry's settings) may be; or
--keep was created, and the source is deployed as it is, its entry's format and
settings unchanged (Godot's importer "keep", Bevy's AssetAction::Load), so
--output-settings is not written. Either way --dependencies ({"version": 1,
"files": [absolute paths]}, the files read besides the source) may be written.
Any other exit is a failure whose output is reported as it was.

A cache directory belongs to one product's assembly and has one writer at a
time: the build layer gives each product its own and orders the assemblies
that share it. Standard library only.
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

from content_contract import FORMAT, decode_json

PROCESSOR_TABLE_VERSION = 2
DEPENDENCIES_VERSION = 1
RECORD_VERSION = 1
_NAME = re.compile(r"[a-z][a-z0-9_.]*")
_RECORD, _OUTPUT, _KEEP = "record.json", "output", "keep"


@dataclass(frozen=True)
class Processor:
    name: str
    version: int
    type: str
    source_format: str
    output_format: str
    command: tuple


@dataclass(frozen=True)
class ProcessorTable:
    # (type, source format) -> Processor
    processors: dict = field(default_factory=dict)
    # (type, source format) pairs that have no use unprocessed
    required: frozenset = frozenset()


@dataclass(frozen=True)
class Job:
    """One source to process; every id listing it asks for the same type, format and settings."""
    processor: Processor
    source: Path
    relative: str
    settings: dict
    ids: tuple


@dataclass(frozen=True)
class Processed:
    # What is deployed; None when the processor kept the source.
    output: Path | None
    # The deployed entry's settings; None when the processor wrote none.
    settings: dict | None
    # What the processor printed, kept for the caller to show.
    log: str
    # The processor answered --keep: the source is deployed as it is, its entry unchanged.
    kept: bool = False
    # Read from the cache: the processor did not run.
    cached: bool = False


class ProcessingError(ValueError):
    def __init__(self, job, problem, log=""):
        self.job, self.problem, self.log = job, problem, log
        super().__init__(f"Processing {job.relative} (ids {', '.join(job.ids)}; processor {job.processor.name}) "
                         f"{problem}" + (f":\n{log}" if log else ""))


def canonical(value):
    """The one written form of a JSON value: what settings are compared and hashed by."""
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=False)


def _format(row, key, where):
    value = row.get(key)
    if not isinstance(value, str) or not FORMAT.fullmatch(value):
        raise ValueError(f"{where}.{key} is not a [a-z0-9]+ format: {value!r}")
    return value


def _type(row, where):
    if not isinstance(row.get("type"), str) or not row["type"]:
        raise ValueError(f"{where}.type is not a nonempty string")
    return row["type"]


def _processor(row, where):
    if not isinstance(row, dict):
        raise ValueError(f"{where} is not an object")
    if not isinstance(row.get("name"), str) or not _NAME.fullmatch(row["name"]):
        raise ValueError(f"{where}.name is not [a-z][a-z0-9_.]*: {row.get('name')!r}")
    if type(row.get("version")) is not int:
        raise ValueError(f"{where}.version is not an integer")
    command = row.get("command")
    if not isinstance(command, list) or not command or any(not isinstance(part, str) or not part for part in command):
        raise ValueError(f"{where}.command is not a nonempty array of nonempty strings")
    return Processor(row["name"], row["version"], _type(row, where), _format(row, "from", where),
                     _format(row, "to", where), tuple(command))


def load_processor_table(document):
    """Validate a processor table (version 2) and index it by (type, from)."""
    if not isinstance(document, dict) or type(document.get("version")) is not int \
            or document["version"] != PROCESSOR_TABLE_VERSION:
        raise ValueError(f"processor table: version is not {PROCESSOR_TABLE_VERSION}")
    rows, required_rows = document.get("processors"), document.get("required", [])
    if not isinstance(rows, list):
        raise ValueError("processor table: processors is not an array")
    if not isinstance(required_rows, list):
        raise ValueError("processor table: required, when written, is not an array")
    processors = {}
    for index, row in enumerate(rows):
        processor = _processor(row, f"processors[{index}]")
        pair = (processor.type, processor.source_format)
        if pair in processors:
            raise ValueError(f"processors[{index}]: {pair[0]}/{pair[1]} already has processor {processors[pair].name}")
        processors[pair] = processor
    required = set()
    for index, row in enumerate(required_rows):
        where = f"required[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where} is not an object")
        required.add((_type(row, where), _format(row, "from", where)))
    return ProcessorTable(processors, frozenset(required))


def read_processor_table(path):
    return load_processor_table(decode_json(Path(path).read_text(encoding="utf-8-sig"), str(path)))


class Digests:
    """SHA-256 of files, each read once per assembly."""

    def __init__(self):
        self._known = {}

    def of(self, path):
        key = Path(path)
        if key not in self._known:
            digest = hashlib.sha256()
            with open(key, "rb") as stream:
                for block in iter(lambda: stream.read(1 << 20), b""):
                    digest.update(block)
            self._known[key] = digest.hexdigest()
        return self._known[key]


def _command_files(command):
    """The program and every other command part naming a file (a script, a table)."""
    program = command[0] if Path(command[0]).is_absolute() else shutil.which(command[0])
    if program is None or not Path(program).is_file():
        raise ValueError(f"Processor executable not found: {command[0]}")
    return [Path(program)] + [Path(part) for part in command[1:] if Path(part).is_absolute() and Path(part).is_file()]


def fingerprint(job, digests):
    """What a processing result depends on, besides the files the processor reports reading."""
    processor = job.processor
    identity = {
        "processor": {"name": processor.name, "version": processor.version, "command": list(processor.command),
                      "files": [digests.of(path) for path in _command_files(processor.command)]},
        "type": processor.type, "format": processor.source_format, "settings": job.settings,
        "source": digests.of(job.source),
    }
    return hashlib.sha256(canonical(identity).encode("utf-8")).hexdigest()


def _cached(directory, expected, digests):
    """The cached result when its fingerprint and every dependency it read are unchanged, otherwise None."""
    try:
        record = decode_json((directory / _RECORD).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    if not isinstance(record, dict) or record.get("version") != RECORD_VERSION \
            or record.get("fingerprint") != expected:
        return None
    kept = record.get("kept", False)
    if not isinstance(kept, bool) or (not kept and not (directory / _OUTPUT).is_file()):
        return None
    settings, dependencies = record.get("settings"), record.get("dependencies")
    if not (settings is None or isinstance(settings, dict)) or not isinstance(dependencies, list):
        return None
    for item in dependencies:
        if not isinstance(item, dict) or not isinstance(item.get("path"), str):
            return None
        path = Path(item["path"])
        if not path.is_file() or digests.of(path) != item.get("sha256"):
            return None
    return Processed(None if kept else directory / _OUTPUT, settings, "", kept, cached=True)


def _read_dependencies(path, job, digests):
    if not path.exists():
        return []
    document = decode_json(path.read_text(encoding="utf-8"), "--dependencies")
    if (not isinstance(document, dict) or type(document.get("version")) is not int
            or document["version"] != DEPENDENCIES_VERSION or not isinstance(document.get("files"), list)):
        raise ProcessingError(job, f"wrote --dependencies without version {DEPENDENCIES_VERSION} and a files array")
    dependencies = []
    for value in document["files"]:
        if not isinstance(value, str) or not Path(value).is_absolute() or not Path(value).is_file():
            raise ProcessingError(job, f"named a --dependencies file that is absent or not absolute: {value!r}")
        dependencies.append({"path": value, "sha256": digests.of(value)})
    return dependencies


def _read_output_settings(path, job):
    if not path.exists():
        return None
    settings = decode_json(path.read_text(encoding="utf-8"), "--output-settings")
    if not isinstance(settings, dict):
        raise ProcessingError(job, "wrote --output-settings that is not a JSON object")
    return settings


def process(job, cache, digests):
    """The result of one job: from the cache, or by running its processor once."""
    expected = fingerprint(job, digests)
    directory = cache / hashlib.sha256(job.relative.encode("utf-8")).hexdigest()
    hit = _cached(directory, expected, digests)
    if hit is not None:
        return hit
    cache.mkdir(parents=True, exist_ok=True)
    work = cache / (".work-" + uuid.uuid4().hex)
    work.mkdir()
    try:
        (work / "settings.json").write_text(canonical(job.settings), encoding="utf-8")
        result = work / "result"
        result.mkdir()
        output, output_settings, dependencies = result / _OUTPUT, work / "output-settings.json", work / "dependencies.json"
        keep = work / _KEEP
        command = [*job.processor.command, "--input", str(job.source), "--settings", str(work / "settings.json"),
                   "--output", str(output), "--output-settings", str(output_settings),
                   "--dependencies", str(dependencies), "--keep", str(keep)]
        # One stream, so the processor's lines keep their order.
        done = subprocess.run(command, cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        log = done.stdout.decode("utf-8", errors="replace")
        if done.returncode != 0:
            raise ProcessingError(job, f"failed with exit status {done.returncode}", log)
        wrote, kept = output.is_file(), keep.exists()
        if wrote and kept:
            raise ProcessingError(job, "exited 0 both writing --output and creating --keep", log)
        if not wrote and not kept:
            raise ProcessingError(job, "exited 0 without writing --output or creating --keep", log)
        if kept and output_settings.exists():
            raise ProcessingError(job, "created --keep and wrote --output-settings (a kept entry keeps its settings)",
                                  log)
        record = {"version": RECORD_VERSION, "fingerprint": expected, "kept": kept,
                  "settings": None if kept else _read_output_settings(output_settings, job),
                  "dependencies": _read_dependencies(dependencies, job, digests)}
        # The record is written last: a result without one is never a hit.
        (result / _RECORD).write_text(canonical(record), encoding="utf-8")
        if directory.exists():
            os.replace(directory, work / "previous")
        os.replace(result, directory)
        return Processed(None if kept else directory / _OUTPUT, record["settings"], log, kept)
    finally:
        shutil.rmtree(work, ignore_errors=True)
