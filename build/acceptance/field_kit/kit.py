#!/usr/bin/env python3
"""GYO field kit, the macOS and Linux runner (Python 3 standard library). It reads kit.json beside it, which
make_kit.py wrote for this machine: what the product runs in each role. Nothing here knows a product. The Windows
runner is kit.ps1; both write the same files.

    kit.py server [--ip ADDRESS]                 the server role: this machine's LAN address, then the server program,
                                                 then keys: m = mark, c = check, k = smoke, q = stop (at the very end)
    kit.py client --server ADDRESS [--profile P] the client role: one player, until the game closes

Every run writes a new folder beside this script and zips it when it ends: run.json (machine, revisions, times, exit
code, the clock against the server), the programs' output, a clock per output (every second: time, bytes so far,
because the products' log lines carry no time), memory every 10 s. The zips are what goes back.
"""
from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import os
import platform
import re
import select
import shutil
import signal
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

KIT = Path(__file__).resolve().parent
DESCRIPTION = json.loads((KIT / "kit.json").read_text(encoding="utf-8"))


def now() -> str:
    return datetime.datetime.now().astimezone().isoformat(timespec="milliseconds")


def expand(value: str, names: dict[str, str]) -> str:
    for key, replacement in names.items():
        value = value.replace("{" + key + "}", str(replacement))
    return value


def write_json(value, path: Path) -> None:
    path.write_text(json.dumps(value, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def command_output(arguments: list[str]) -> str:
    try:
        return subprocess.run(arguments, capture_output=True, text=True, timeout=20).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return ""


def machine_facts() -> dict:
    facts = {"computer": platform.node(), "os": platform.platform(), "logical_processors": os.cpu_count()}
    if sys.platform == "darwin":
        facts["cpu"] = command_output(["sysctl", "-n", "machdep.cpu.brand_string"])
        facts["ram_bytes"] = command_output(["sysctl", "-n", "hw.memsize"])
        facts["gpu"] = re.findall(r"Chipset Model: (.*)", command_output(["system_profiler", "SPDisplaysDataType"]))
    else:
        cpuinfo = Path("/proc/cpuinfo").read_text(errors="replace") if Path("/proc/cpuinfo").exists() else ""
        facts["cpu"] = next(iter(re.findall(r"model name\s*: (.*)", cpuinfo)), "")
        meminfo = Path("/proc/meminfo").read_text(errors="replace") if Path("/proc/meminfo").exists() else ""
        facts["ram_bytes"] = next((int(k) * 1024 for k in re.findall(r"MemTotal:\s*(\d+) kB", meminfo)), "")
        facts["gpu"] = [line for line in command_output(["lspci"]).splitlines() if re.search(r"VGA|3D|Display", line)]
    facts["addresses"] = [f"{name}: {address}" for name, address in address_candidates()]
    return facts


def revisions() -> dict:
    return {key: DESCRIPTION.get(key) for key in ("source_revision", "template_revision", "kit", "machine", "platform", "product")}


def address_candidates() -> list[tuple[str, str]]:
    """This machine's IPv4 addresses, not loopback; link-local (169.254) last."""
    found = []
    if sys.platform == "darwin":
        for interface in command_output(["ifconfig", "-l"]).split():
            address = command_output(["ipconfig", "getifaddr", interface])
            if address:
                found.append((interface, address))
    else:
        for line in command_output(["ip", "-4", "-o", "addr", "show"]).splitlines():
            match = re.search(r"^\d+:\s+(\S+)\s+inet\s+([\d.]+)/", line)
            if match:
                found.append((match.group(1), match.group(2)))
    found = [(name, address) for name, address in found if not address.startswith("127.")]
    return sorted(found, key=lambda item: item[1].startswith("169.254."))


def select_address(given: str | None) -> str:
    if given:
        return given
    candidates = address_candidates()
    if not candidates:
        raise SystemExit("No IPv4 address: connect to the LAN first, or pass --ip.")
    print("This machine's IPv4 addresses:")
    for index, (name, address) in enumerate(candidates, 1):
        print(f"  [{index}] {address:<15}  {name}")
    answer = read_line("Press Enter for [1], or type a number or an address: ", "").strip()
    if not answer:
        return candidates[0][1]
    if answer.isdigit() and 1 <= int(answer) <= len(candidates):
        return candidates[int(answer) - 1][1]
    return answer


def test_ready(address: str, ready: dict) -> dict:
    """One HTTP request to the server's ready address: its status, and its Date header against this machine's clock
    before and after (the clocks of the machines are aligned to the server's this way, to about a second)."""
    url = f"http://{address}:{ready['port']}{ready['path']}"
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    result = {"url": url, "local_before": now(), "status": 0, "server_date": "", "failure": ""}
    try:
        with opener.open(url, timeout=3) as answer:
            result["status"], result["server_date"] = answer.status, answer.headers.get("Date", "")
    except urllib.error.HTTPError as error:
        result["status"], result["server_date"] = error.code, error.headers.get("Date", "")
    except OSError as error:
        result["failure"] = str(error)
    result["local_after"] = now()
    result["answered"] = result["status"] == ready["status"]
    return result


def new_run_folder(role: str, extra: str = "") -> Path:
    run = KIT / f"{DESCRIPTION['kit']}-{DESCRIPTION['machine']}-{role}{extra}-{time.strftime('%Y%m%d-%H%M%S')}"
    run.mkdir()
    return run


def processes_named(name: str) -> list[int]:
    return [int(pid) for pid in command_output(["pgrep", "-x", name]).split()]


def resident_kb(pid: int) -> str:
    return command_output(["ps", "-o", "rss=", "-p", str(pid)])


class Sampler(threading.Thread):
    """Every second the size of each output; every 10 s the memory of the process and of its children."""

    def __init__(self, run: Path, process: subprocess.Popen, streams: list[str], children: list[str]):
        super().__init__(daemon=True)
        self.run_folder, self.process, self.streams, self.children = run, process, streams, children

    def run(self) -> None:
        for stream in self.streams:
            (self.run_folder / f"{stream}.clock.csv").write_text("time,bytes\n", encoding="ascii")
        memory = self.run_folder / "memory.csv"
        memory.write_text("time,process,pid,resident_bytes\n", encoding="ascii")
        tick = 0
        while True:
            alive = self.process.poll() is None
            stamp = now()
            for stream in self.streams:
                path = self.run_folder / stream
                size = path.stat().st_size if path.exists() else 0
                with (self.run_folder / f"{stream}.clock.csv").open("a", encoding="ascii") as handle:
                    handle.write(f"{stamp},{size}\n")
            if tick % 10 == 0:
                rows = [(Path(self.process.args[0]).name, self.process.pid)] if alive else []
                rows += [(name, pid) for name in self.children for pid in processes_named(name)]
                with memory.open("a", encoding="ascii") as handle:
                    for name, pid in rows:
                        kb = resident_kb(pid)
                        if kb.isdigit():
                            handle.write(f"{stamp},{name},{pid},{int(kb) * 1024}\n")
            if not alive:
                return
            tick += 1
            time.sleep(1)


def start_logged(program: str, arguments: list[str], run: Path, stem: str) -> subprocess.Popen:
    with (run / f"{stem}-stdout.txt").open("wb") as stdout, (run / f"{stem}-stderr.txt").open("wb") as stderr:
        # Its own process group: Ctrl+C in this terminal stays here.
        return subprocess.Popen([program, *arguments], stdout=stdout, stderr=stderr, stdin=subprocess.DEVNULL,
                                start_new_session=True)


def compress(run: Path) -> Path:
    archive = run.with_name(run.name + ".zip")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as handle:
        for path in sorted(run.rglob("*")):
            if path.is_file():
                handle.write(path, path.relative_to(run).as_posix())
    return archive


def add_mark(marks: Path, text: str) -> None:
    line = f"mark={now()} {text}"
    with marks.open("a", encoding="utf-8") as handle:
        handle.write(line + "\n")
    print(line)


def smoke(run: Path, address: str) -> None:
    settings = DESCRIPTION["server"].get("smoke")
    if not settings:
        print("This kit has no smoke check.")
        return
    names = {"kit": KIT, "advertise": address, "data": run / "data"}
    program = expand(settings["program"], names)
    command = [sys.executable, "-I", program] if program.endswith(".py") else [program]
    command += [expand(argument, names) for argument in settings.get("arguments", [])]
    log = run / f"smoke-{time.strftime('%H%M%S')}.log"
    result = subprocess.run(command, capture_output=True, text=True, timeout=180)
    text = result.stderr + result.stdout + f"smoke exit {result.returncode}\n"
    log.write_text(text, encoding="utf-8")
    print(text, end="")


def read_key() -> str:
    """One key within a second, or ''. From a terminal one keypress; from a pipe (a rehearsal) one character, and 'q'
    at its end. Read from the descriptor, not the buffered sys.stdin, so that nothing waits in a buffer."""
    descriptor = sys.stdin.fileno()
    if sys.stdin.isatty():
        import termios
        import tty
        saved = termios.tcgetattr(descriptor)
        try:
            tty.setcbreak(descriptor)
            ready, _, _ = select.select([descriptor], [], [], 1.0)
            return os.read(descriptor, 1).decode(errors="replace") if ready else ""
        finally:
            termios.tcsetattr(descriptor, termios.TCSADRAIN, saved)
    ready, _, _ = select.select([descriptor], [], [], 1.0)
    if not ready:
        return ""
    character = os.read(descriptor, 1)
    return character.decode(errors="replace") if character else "q"


def read_line(prompt: str, at_end: str = "y") -> str:
    """A line of answer; the end of a pipe answers at_end, so that a rehearsal ends."""
    print(prompt, end="", flush=True)
    data = b""
    while True:
        character = os.read(sys.stdin.fileno(), 1)
        if not character:
            return data.decode(errors="replace") if data else at_end
        if character == b"\n":
            return data.decode(errors="replace").rstrip("\r")
        data += character


def server(arguments: argparse.Namespace) -> int:
    settings = DESCRIPTION["server"]
    ready = settings["ready"]
    probe = test_ready("127.0.0.1", ready)
    if probe["status"]:
        print(f"Something already answers on TCP {ready['port']} (an earlier run?). Nothing was started.", file=sys.stderr)
        return 2
    address = select_address(arguments.ip)
    run = new_run_folder("server")
    data = run / "data"
    data.mkdir()
    names = {"kit": KIT, "advertise": address, "data": data}
    program = expand(settings["program"], names)
    program_arguments = [expand(argument, names) for argument in settings["arguments"]]
    marks = run / "marks.txt"
    header = [f"# kit={DESCRIPTION['kit']} machine={DESCRIPTION['machine']} role=server",
              f"# source_revision={DESCRIPTION['source_revision']}", f"# template_revision={DESCRIPTION['template_revision']}",
              f"# server={address}", f"# program_sha256={sha256(Path(program))}"]
    header += [f"# {fact}" for fact in settings.get("facts", [])] + [f"# start={now()}"]
    marks.write_text("\n".join(header) + "\n", encoding="utf-8")
    print("\n".join(header))
    streams = ["server-stdout.txt", "server-stderr.txt"]
    record = {"role": "server", "revisions": revisions(), "server": address, "start": now(), "program": program,
              "arguments": program_arguments, "machine": machine_facts(), "streams": streams, "end": "", "exit_code": None}
    write_json(record, run / "run.json")
    process = start_logged(program, program_arguments, run, "server")
    if sys.platform == "darwin":
        # An idle Mac must not sleep while the server runs.
        subprocess.Popen(["caffeinate", "-i", "-w", str(process.pid)], stdin=subprocess.DEVNULL)
    sampler = Sampler(run, process, streams, settings.get("children", []))
    sampler.start()
    answer = {}
    for _ in range(20):
        answer = test_ready(address, ready)
        if answer["answered"] or process.poll() is not None:
            break
        time.sleep(0.5)
    if answer.get("answered"):
        print(f"The server answers on {address}:{ready['port']} (HTTP {answer['status']}: fine).")
    else:
        print(f"The server does not answer on {address}:{ready['port']} (HTTP {answer.get('status')} {answer.get('failure')}); "
              f"see {run}. Press q, y to stop.")
    print(f"\n{'=' * 70}\n  On each player's machine: start the client and type  {address}\n{'=' * 70}")
    print(f"Output: {run}")
    print("Keys: m = mark (type what happened), c = check, k = smoke, q = stop (only at the very end).")
    exit_noted = False
    while True:
        if process.poll() is not None and not exit_noted:
            add_mark(marks, f"the server program exited by itself with {process.returncode}")
            exit_noted = True
        key = read_key()
        if key == "m":
            add_mark(marks, read_line("mark: ", ""))
        elif key == "c":
            check = test_ready(address, ready)
            print(f"check: HTTP {check['status']} {check['failure']} server Date {check['server_date']}")
        elif key == "k":
            smoke(run, address)
        elif key == "q":
            children = [(name, pid) for name in settings.get("children", []) for pid in processes_named(name)]
            if children:
                print("Still running: " + ", ".join(f"{name} {pid}" for name, pid in children))
            if read_line("Stop the server and everything it started now? (y/N) ").strip() != "y":
                continue
            # SIGINT, as Ctrl+C would: the programs end their own way.
            for _, pid in children:
                try:
                    os.kill(pid, signal.SIGINT)
                except ProcessLookupError:
                    pass
            if process.poll() is None:
                process.send_signal(signal.SIGINT)
            try:
                process.wait(timeout=20)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
            sampler.join(timeout=15)
            with marks.open("a", encoding="utf-8") as handle:
                handle.write(f"# end={now()}\n")
            record.update(end=now(), exit_code=process.returncode, stopped_children=[f"{n} {p}" for n, p in children])
            write_json(record, run / "run.json")
            print(f"Stopped. Collected: {compress(run)}")
            return 0


def client(arguments: argparse.Namespace) -> int:
    settings = DESCRIPTION["client"]
    profile = arguments.profile or "default"
    print(f"source_revision={DESCRIPTION['source_revision']}")
    first = test_ready(arguments.server, settings["ready"])
    if not first["answered"]:
        print(f"The server at {arguments.server}:{settings['ready']['port']} does not answer as expected "
              f"(HTTP {first['status']} {first['failure']}); nothing was started.")
        return 2
    print(f"Server answers: HTTP {first['status']} (fine). Server clock: {first['server_date']}")
    names = {"kit": KIT, "server": arguments.server, "profile": profile}
    data = Path(expand(settings["data"], names))
    package = DESCRIPTION.get("package", {})
    marker_present = None
    if package.get("marker"):
        marker_present = (KIT / package["folder"] / package["marker"]).exists()
        print(f"marker {package['marker']}: {'present' if marker_present else 'MISSING (it was in the kit; do not delete it)'}")
    run = new_run_folder("client", f"-{profile}")
    program = expand(settings["program"], names)
    program_arguments = [expand(argument, names) for argument in settings["arguments"]]
    streams = ["client-stdout.txt", "client-stderr.txt"]
    record = {"role": "client", "profile": profile, "revisions": revisions(), "server": arguments.server, "start": now(),
              "program": program, "program_sha256": sha256(Path(program)), "arguments": program_arguments,
              "machine": machine_facts(), "data": str(data), "marker_present": marker_present, "clock": [first],
              "streams": streams, "end": "", "exit_code": None}
    write_json(record, run / "run.json")
    print(f"Output: {run}")
    process = start_logged(program, program_arguments, run, "client")
    sampler = Sampler(run, process, streams, [])
    sampler.start()
    print("Running. Close the game with its Quit at the end.")
    try:
        process.wait()
    except KeyboardInterrupt:
        process.send_signal(signal.SIGINT)
        process.wait()
    sampler.join(timeout=15)
    print(f"The game exited with {process.returncode}")
    record.update(end=now(), exit_code=process.returncode)
    record["clock"].append(test_ready(arguments.server, settings["ready"]))
    copied = []
    for entry in settings.get("collect", []):
        relative = expand(entry, names)
        source, target = data / relative, run / "data" / relative
        if source.is_dir():
            shutil.copytree(source, target)
        elif source.is_file():
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
        else:
            continue
        copied.append(relative)
    record["collected"] = copied
    write_json(record, run / "run.json")
    print(f"Collected: {compress(run)}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    roles = parser.add_subparsers(dest="role", required=True)
    server_parser = roles.add_parser("server")
    server_parser.add_argument("--ip")
    client_parser = roles.add_parser("client")
    client_parser.add_argument("--server", required=True)
    client_parser.add_argument("--profile")
    arguments = parser.parse_args()
    if arguments.role not in DESCRIPTION["roles"]:
        print(f"This machine's kit has the roles {DESCRIPTION['roles']}, not {arguments.role}.", file=sys.stderr)
        return 2
    return server(arguments) if arguments.role == "server" else client(arguments)


if __name__ == "__main__":
    sys.exit(main())
