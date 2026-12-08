"""A content processor for the assembly tests (asset_processing.py's command line contract, version 2).

Its output is the source in upper case followed by the bytes of the include file
it names in its settings ("include", relative to the source), which it reports
through --dependencies. It writes {"from": <settings>} as the output settings unless
the settings say "no_output_settings". Each run appends a line to the file the
GYO_TEST_PROCESSOR_RUNS environment variable names. "fail" in the settings
makes it print to both streams and exit 3; "no_output" makes it exit 0 without
writing --output; "bad_output_settings" writes a JSON array as the output
settings; "missing_input" reports a file that does not exist. "keep" makes it
create --keep instead of writing --output (the source deployed as it is);
"keep_and_output" does both; "keep_and_output_settings" creates --keep and
writes output settings.
"""
import argparse
import json
import os
from pathlib import Path
import sys

parser = argparse.ArgumentParser()
for option in ("--input", "--settings", "--output", "--output-settings", "--dependencies", "--keep"):
    parser.add_argument(option, required=True)
args = parser.parse_args()
settings = json.loads(Path(args.settings).read_text(encoding="utf-8"))
runs = os.environ.get("GYO_TEST_PROCESSOR_RUNS")
if runs:
    with open(runs, "a", encoding="utf-8") as stream:
        stream.write(Path(args.input).name + "\n")
if settings.get("fail"):
    print("processor stdout: line 1 is wrong", flush=True)
    print("processor stderr: details", file=sys.stderr, flush=True)
    sys.exit(3)
if settings.get("no_output"):
    sys.exit(0)
if settings.get("keep") or settings.get("keep_and_output_settings"):
    Path(args.keep).write_bytes(b"")
    if settings.get("keep_and_output_settings"):
        Path(args.output_settings).write_text("{}", encoding="utf-8")
    sys.exit(0)
if settings.get("keep_and_output"):
    Path(args.keep).write_bytes(b"")
if settings.get("warn"):
    print("processor warning: kept going", flush=True)
data = Path(args.input).read_bytes().upper()
read = []
if "include" in settings:
    include = (Path(args.input).parent / settings["include"]).resolve()
    data += include.read_bytes()
    read.append(str(include))
Path(args.output).write_bytes(data)
if settings.get("missing_input"):
    read.append(str(Path(args.input).parent / "absent.inc"))
if settings.get("bad_output_settings"):
    Path(args.output_settings).write_text("[]", encoding="utf-8")
elif not settings.get("no_output_settings"):
    Path(args.output_settings).write_text(json.dumps({"from": settings}), encoding="utf-8")
Path(args.dependencies).write_text(json.dumps({"version": 1, "files": read}), encoding="utf-8")
