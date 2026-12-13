# Field kit: the template every field session is packed with

A field session runs a product on real machines with real players, offline, and brings the logs back
([field-session.md](../../../docs/architecture/field-session.md), C1–C8). This folder makes the kits for it and reads
what comes back. It knows no product: a product describes what to run in its own `field_kit/field_kit.json`.

| File | Where it runs | What it does |
|---|---|---|
| `make_kit.py` | the machine that packs | one folder and one zip per machine, from the product's description and its packages |
| `kit.ps1` | Windows (PowerShell 5.1) | the runner: the server role, the client role, the firewall rules |
| `kit.py` | macOS, Linux (Python 3) | the same runner for the other platforms |
| `session.py` | the machine that reads the data | unpacks the zips side by side and writes one page (`summary.txt`, `summary.json`) |
| `templates/` | — | the start scripts and the README every machine gets |

The machines' runners need nothing beyond what the platform has: Windows PowerShell on Windows (a player's Windows
has no Python), Python 3 on macOS and Linux. Packing and reading need Python 3.

## Roles

A machine has one or both roles; any machine can be the server.

- **server**: the product's server program, started with the machine's LAN address (`{advertise}`), in its own
  console (Windows) or process group (elsewhere), so that Ctrl+C in the runner's window reaches neither it nor the
  programs it starts. Keys: `m` mark (a line with the time into `marks.txt`), `c` check that it answers, `k` the
  product's smoke check, `q` stop (asks first). On Windows the programs are ended, not asked to end: Windows cannot send
  Ctrl+C to another console. On Windows `firewall-allow.cmd` adds inbound rules for the programs the product lists
  (administrator; it also removes block rules Windows left for the same programs) and `firewall-remove.cmd` removes them.
- **client**: one player. It checks that the server answers, runs the client program until it exits, then copies the
  files the product names (settings, the profile) into the run.

## What every run records

Each run is a new folder beside the runner, zipped when the run ends; the zips are what the players hand back.

| File | Contents | C |
|---|---|---|
| `run.json` | role, kit, machine, revisions (source and template), program and arguments, machine facts (OS, CPU, GPU, RAM, adapters, addresses), start, end, exit code | C1, C7 |
| `run.json` `clock` (client) | at the start and at the end: this machine's time before and after one request, and the server's HTTP `Date`: the offset to the server's clock, to about a second | C2 |
| `<stream>`, `<stream>.clock.csv` | the program's stdout and stderr; every second the time and the bytes written so far, which gives each line a time (the products' log lines carry none) | C2, C7 |
| `memory.csv` | every 10 s the memory of the program and of the children the product names | C6 |
| `marks.txt` (server) | revisions, the program's SHA-256, the product's facts (maps, configuration), the address, the marks, start and end | C1 |
| `data/` | the server's data folder; for a client the files the product names | — |

C3 to C5 (server tick, wire per peer, client frame) are whatever the product's own lines say; a product that does not
log them lists them as gaps in the session's declaration.

## A product's description

`games/<product>/field_kit/field_kit.json`, version 1. A value that differs by platform family is
`{"windows": ..., "posix": ...}`. Placeholders filled when packing: `{exe}` (`.exe` on Windows), `{package}`,
`{server_package}`; filled by the runner: `{kit}` (the machine's kit folder), `{advertise}` (the server's address),
`{data}` (the server run's data folder), `{server}` (the address a player typed), `{profile}`.

```json
{
 "version": 1, "product": "<id>",
 "package": {"folder": "<the package's folder in the kit>", "marker": "<an empty file to put in it, optional>"},
 "server": {
  "package_folder": "<the server package's folder in the kit>",
  "program": "{kit}/...", "arguments": ["..."], "children": ["<process names it starts>"],
  "ready": {"port": 0, "path": "/...", "status": 200},
  "firewall": [{"name": "...", "program": "{kit}/...", "protocol": "TCP|UDP", "ports": "7700 or 7800-7899"}],
  "smoke": {"windows": {"program": "{kit}/x.ps1", "arguments": []}, "posix": {"program": "{kit}/x.py", "arguments": []}},
  "facts": ["lines for marks.txt"],
  "files": {"windows": ["files beside the description to put in the kit"], "posix": []}
 },
 "client": {
  "program": "{kit}/...", "arguments": ["..."], "ready": {"port": 0, "path": "/...", "status": 200},
  "profiles": {"<start script name>": "<profile>"}, "data": "{kit}/...", "collect": ["<files or folders under data>"]
 },
 "summary": {"interesting": "<regex of the lines to list>", "module": "<a .py beside it with sections(run, lines)>"}
}
```

## Packing a session

```bash
python3 build/acceptance/field_kit/make_kit.py --spec games/<product>/field_kit/field_kit.json \
  --out build/evidence/<kit> --name <kit> \
  --package windows-x64=<the unpacked package> --server-package windows-x64=<the unpacked server package> \
  --machine win1=windows-x64:server,client --machine win2=windows-x64:client --machine win3=windows-x64:client
```

All packages must come from one source revision (`build_metadata.json`; a local build without one needs
`--local-revision`). Every machine's `kit-manifest.txt` lists the revisions and every file's SHA-256.

The session's documents sit next to the kits and are written for each session: `DECLARATION.md` (what is measured and
how it is judged, decided before the session), `MANUAL.md` (the steps), `RECORD.md` (the table filled at the venue),
`PREPARED.md` (what was run before delivery, and what was not). Every command the players run is run once before
delivery; what could not be run (for example the Windows runner when packing on a Mac) is said so in `PREPARED.md`.

## After the session

```bash
python3 build/acceptance/field_kit/session.py collect build/evidence/<session> <every zip> --spec games/<product>/field_kit/field_kit.json
```

`runs/<machine>/<run>/` holds each zip unpacked; `summary.txt` lists per run the facts, the clock offset, peak memory,
the marks and the lines of interest with their times (the machine's and the server's), the product's own sections, and
one timeline of all lines on the server's clock.

Tests: `tests/common/field_kit` (CTest `build.field_kit`) runs `kit.ps1` on Windows and `kit.py` elsewhere with
stand-in programs.
