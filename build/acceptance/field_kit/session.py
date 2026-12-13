"""After a field session, on the machine that reads the data: the zips every machine handed back, unpacked side by
side, and one page of what they say. Reading only; nothing is judged here (judgments follow the session's declaration).

    python3 session.py collect SESSION ZIP... [--spec FIELD_KIT_JSON]   copy each zip to SESSION/received/, unpack it into
                                                                     SESSION/runs/<machine>/<run>/, then summary
    python3 session.py summary SESSION [--spec FIELD_KIT_JSON]       SESSION/summary.txt and summary.json

A run is one folder a runner (kit.ps1 or kit.py) zipped: run.json, the outputs it lists under "streams", each with a
clock (<stream>.clock.csv: every second, the time and the bytes so far), memory.csv, and for the server marks.txt.
A line's time is the first clock row whose bytes reach past the end of the line. A client's times are also given on
the server's clock, from the HTTP Date the server answered with (to about a second). The product's field_kit.json
gives the lines of interest ("summary": {"interesting": regex}) and may name a module of its own sections
("summary": {"module": file beside it, with sections(run) -> [(title, [line, ...])]}).
"""
from __future__ import annotations

import argparse
import bisect
import csv
import datetime
import email.utils
import importlib.util
import json
import re
import shutil
import sys
import tempfile
import zipfile
from pathlib import Path

DEFAULT_INTERESTING = r"warning|error|disconnect|timed? ?out|refused|exit"
LIMIT = 400


def parse_time(text: str) -> datetime.datetime | None:
    """ISO 8601 with an offset, as both runners write it (PowerShell's 'o' has seven digits of a second)."""
    match = re.fullmatch(r"(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d)(?:\.(\d+))?([+-]\d\d:?\d\d|Z)?", text.strip())
    if not match:
        return None
    fraction = (match.group(2) or "0")[:6].ljust(6, "0")
    zone = match.group(3) or ""
    value = datetime.datetime.fromisoformat(f"{match.group(1)}.{fraction}{'+00:00' if zone == 'Z' else zone}")
    return value if value.tzinfo else value.astimezone()


def clock_offset(samples: list[dict]) -> float | None:
    """Seconds to add to this machine's clock to get the server's: the server's Date against the middle of the request.
    The Date has whole seconds, so the error is about a second; the first answered sample is used."""
    for sample in samples or []:
        before, after = parse_time(sample.get("local_before", "")), parse_time(sample.get("local_after", ""))
        if not sample.get("server_date") or before is None or after is None:
            continue
        try:
            server = email.utils.parsedate_to_datetime(sample["server_date"])
        except (TypeError, ValueError):
            continue
        middle = before + (after - before) / 2
        return (server - middle).total_seconds()
    return None


def read_json(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8-sig"))


def timed_lines(run: Path, stream: str) -> list[dict]:
    """Every line of one output, with the clock's time for it (None past the last clock row)."""
    path = run / stream
    if not path.exists():
        return []
    rows = []
    clock = run / f"{stream}.clock.csv"
    if clock.exists():
        with clock.open(newline="", encoding="utf-8-sig") as handle:
            for row in csv.DictReader(handle):
                try:
                    rows.append((int(row["bytes"]), row["time"]))
                except (KeyError, ValueError):
                    continue
    sizes = [size for size, _ in rows]
    lines, offset = [], 0
    with path.open("rb") as handle:
        for number, raw in enumerate(handle, 1):
            offset += len(raw)
            at = bisect.bisect_left(sizes, offset)
            lines.append({"stream": stream, "line": number, "time": rows[at][1] if at < len(rows) else None,
                          "text": raw.decode("utf-8", "replace").rstrip("\r\n")})
    return lines


def unpack(archive: Path, target: Path) -> None:
    """Windows PowerShell may write '\\' in entry names; a zip that passed through a cloud drive may wrap the files
    in one more folder."""
    with zipfile.ZipFile(archive) as handle:
        for info in handle.infolist():
            name = info.filename.replace("\\", "/")
            if name.endswith("/"):
                continue
            path = (target / name).resolve()
            if target.resolve() not in path.parents:
                raise ValueError(f"{archive}: {info.filename} points outside the folder")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(handle.read(info))
    inner = [child for child in target.iterdir()]
    if not (target / "run.json").exists() and len(inner) == 1 and inner[0].is_dir():
        for child in list(inner[0].iterdir()):
            child.rename(target / child.name)
        inner[0].rmdir()


def collect(session: Path, archives: list[Path]) -> None:
    (session / "received").mkdir(parents=True, exist_ok=True)
    for archive in archives:
        if archive.resolve().parent != (session / "received").resolve():
            shutil.copy2(archive, session / "received" / archive.name)
        with tempfile.TemporaryDirectory(dir=session) as temporary:
            staging = Path(temporary) / archive.stem
            staging.mkdir()
            unpack(archive, staging)
            if not (staging / "run.json").exists():
                print(f"{archive.name}: no run.json, left in received/ only", file=sys.stderr)
                continue
            machine = read_json(staging / "run.json").get("revisions", {}).get("machine") or "unknown"
            target = session / "runs" / machine / archive.stem
            if target.exists():
                shutil.rmtree(target)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.move(str(staging), target)
        print(f"{archive.name} -> runs/{machine}/{archive.stem}")


def load_module(spec_path: Path | None, spec: dict):
    name = spec.get("summary", {}).get("module")
    if not spec_path or not name:
        return None
    module_spec = importlib.util.spec_from_file_location("field_kit_product_summary", spec_path.parent / name)
    module = importlib.util.module_from_spec(module_spec)
    module_spec.loader.exec_module(module)
    return module


def shifted(time: str | None, offset: float | None) -> str:
    value = parse_time(time) if time else None
    if value is None or offset is None:
        return "?"
    return (value + datetime.timedelta(seconds=offset)).strftime("%H:%M:%S")


def summarize(session: Path, spec_path: Path | None) -> dict:
    spec = read_json(spec_path) if spec_path else {}
    interesting = re.compile(spec.get("summary", {}).get("interesting") or DEFAULT_INTERESTING, re.IGNORECASE)
    module = load_module(spec_path, spec)
    report = {"session": str(session), "runs": {}, "timeline": []}
    for run_json in sorted((session / "runs").glob("*/*/run.json")):
        run = run_json.parent
        record = read_json(run_json)
        key = f"{run.parent.name}/{run.name}"
        offset = 0.0 if record.get("role") == "server" else clock_offset(record.get("clock", []))
        lines = [line for stream in record.get("streams", []) for line in timed_lines(run, stream)]
        chosen = [dict(line, server_time=shifted(line["time"], offset)) for line in lines if interesting.search(line["text"])]
        peaks = {}
        if (run / "memory.csv").exists():
            with (run / "memory.csv").open(newline="", encoding="utf-8-sig") as handle:
                for row in csv.DictReader(handle):
                    value = int(row.get("working_set_bytes") or row.get("resident_bytes") or 0)
                    peaks[row["process"]] = max(peaks.get(row["process"], 0), value)
        marks = (run / "marks.txt").read_text(encoding="utf-8-sig").splitlines() if (run / "marks.txt").exists() else []
        sections = module.sections(run, lines) if module else []
        report["runs"][key] = {"role": record.get("role"), "profile": record.get("profile"), "start": record.get("start"),
                               "end": record.get("end"), "exit_code": record.get("exit_code"),
                               "revisions": record.get("revisions"), "machine": record.get("machine"),
                               "clock_offset_seconds": offset, "memory_peak_bytes": peaks, "marks": marks,
                               "lines": chosen, "sections": sections}
        report["timeline"] += [{"server_time": line["server_time"], "run": key, "text": line["text"]} for line in chosen
                               if line["server_time"] != "?"]
    report["timeline"].sort(key=lambda entry: entry["server_time"])
    return report


def write_report(session: Path, report: dict) -> None:
    (session / "summary.json").write_text(json.dumps(report, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    out = [f"summary of {session}", ""]
    for key, run in report["runs"].items():
        revisions = run.get("revisions") or {}
        offset = run["clock_offset_seconds"]
        out += [f"== {key}: {run['role']}{' ' + run['profile'] if run.get('profile') else ''}",
                f"   revision {revisions.get('source_revision')} template {revisions.get('template_revision')}",
                f"   start {run['start']}  end {run['end']}  exit {run['exit_code']}",
                f"   clock: server = this machine {'+' if (offset or 0) >= 0 else ''}{offset if offset is not None else '?'} s",
                "   memory peak: " + ", ".join(f"{name} {value // (1024 * 1024)} MiB" for name, value in run["memory_peak_bytes"].items())]
        out += [f"   {mark}" for mark in run["marks"] if mark.startswith("mark=") or mark.startswith("# end")]
        out += [f"   {line['time'] or 'after the clock'} (server {line['server_time']})  {line['stream']}:{line['line']}: {line['text']}"
                for line in run["lines"][:LIMIT]]
        if len(run["lines"]) > LIMIT:
            out.append(f"   ... {len(run['lines']) - LIMIT} more lines in summary.json")
        for title, section in run["sections"]:
            out += ["", f"   -- {title}"] + [f"   {entry}" for entry in section]
        out.append("")
    out += ["== timeline (the server's clock)"] + [f"{e['server_time']}  {e['run']}: {e['text']}" for e in report["timeline"][:LIMIT * 2]]
    (session / "summary.txt").write_text("\n".join(out) + "\n", encoding="utf-8")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("collect", "summary"):
        command = commands.add_parser(name)
        command.add_argument("session", type=Path)
        command.add_argument("--spec", type=Path)
        if name == "collect":
            command.add_argument("archives", type=Path, nargs="+")
    arguments = parser.parse_args(argv)
    if arguments.command == "collect":
        collect(arguments.session, arguments.archives)
    report = summarize(arguments.session, arguments.spec)
    write_report(arguments.session, report)
    print(f"wrote {arguments.session / 'summary.txt'} and summary.json ({len(report['runs'])} runs)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
