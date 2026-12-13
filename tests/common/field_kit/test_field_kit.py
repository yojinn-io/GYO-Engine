"""The field kit template (build/acceptance/field_kit): the kit maker, the after-session summary, and each runner run
for real on its own platform family (kit.ps1 where Windows PowerShell is, kit.py on macOS and Linux) with stand-in
server and client programs."""
import hashlib
import json
import os
import shutil
import socket
import stat
import subprocess
import sys
import time
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "build"))
sys.path.insert(0, str(ROOT / "build" / "acceptance" / "field_kit"))
from workspace import TemporaryDirectory  # noqa: E402
import make_kit  # noqa: E402
import session  # noqa: E402

REVISION = "0123456789abcdef0123456789abcdef01234567"
WINDOWS_POWERSHELL = shutil.which("powershell.exe") if os.name == "nt" else None


def free_port() -> int:
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def write_spec(folder: Path, port: int) -> Path:
    python = sys.executable
    spec = {
        "version": 1, "product": "sample",
        "package": {"folder": "sample-package", "marker": "bin/portable"},
        "server": {
            "package_folder": "sample-server",
            "program": python, "arguments": [str(HERE / "fake_server.py"), str(port), "401", "{data}"],
            "children": [], "ready": {"port": port, "path": "/v1/rooms", "status": 401},
            "firewall": [{"name": "server", "program": "{kit}/sample-server/bin/server{exe}", "protocol": "TCP", "ports": str(port)}],
            "smoke": {"windows": {"program": "{kit}/smoke.ps1", "arguments": ["{advertise}"]},
                      "posix": {"program": "{kit}/smoke.py", "arguments": ["{advertise}"]}},
            "facts": ["fixture=yes"],
            "files": {"windows": ["smoke.ps1"], "posix": ["smoke.py"]},
        },
        "client": {
            "program": python, "arguments": [str(HERE / "fake_client.py"), "{kit}/sample-package/bin", "{profile}"],
            "ready": {"port": port, "path": "/v1/rooms", "status": 401},
            "profiles": {"start": "default", "start-extra": "extra"},
            "data": "{kit}/sample-package/bin", "collect": ["settings.json", "{profile}"],
        },
        "summary": {"interesting": "warning|error|scene", "module": "sections.py"},
    }
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "smoke.py").write_text('import sys\nprint("SMOKE OK", sys.argv[1])\n', encoding="utf-8")
    (folder / "smoke.ps1").write_text('Write-Output "SMOKE OK $($args[0])"\n', encoding="utf-8")
    (folder / "sections.py").write_text(
        "def sections(run, lines):\n    return [('scenes', [l['text'] for l in lines if 'scene' in l['text']])]\n", encoding="utf-8")
    path = folder / "field_kit.json"
    path.write_text(json.dumps(spec), encoding="utf-8")
    return path


def write_package(folder: Path, revision: str | None = REVISION, executable: str = "game") -> Path:
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "bin").mkdir(parents=True)
    (folder / "bin" / executable).write_bytes(b"program")
    if revision:
        (folder / "build_metadata.json").write_text(json.dumps({"source_revision": revision}), encoding="utf-8")
    return folder


class KitMakerTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.spec = write_spec(self.root / "spec", free_port())
        self.out = self.root / "out"

    def make(self, *extra, windows_revision=REVISION):
        arguments = ["--spec", str(self.spec), "--out", str(self.out), "--name", "sample-lan",
                     "--package", f"windows-x64={write_package(self.root / 'win', windows_revision, 'game.exe')}",
                     "--package", f"macos-x64={write_package(self.root / 'mac')}",
                     "--server-package", f"windows-x64={write_package(self.root / 'winserver', windows_revision, 'server.exe')}",
                     *extra]
        return make_kit.main(arguments)

    def test_roles_compose_per_machine(self):
        self.assertEqual(self.make("--machine", "win1=windows-x64:server,client", "--machine", "win2=windows-x64:client",
                                   "--machine", "mac1=macos-x64:client"), 0)
        win1, win2, mac1 = self.out / "win1", self.out / "win2", self.out / "mac1"
        for name in ("start-server.cmd", "firewall-allow.cmd", "firewall-remove.cmd", "start.cmd", "start-extra.cmd",
                     "kit.ps1", "smoke.ps1", "sample-server/bin/server.exe", "sample-package/bin/portable"):
            self.assertTrue((win1 / name).is_file(), name)
        for name in ("start-server.cmd", "firewall-allow.cmd", "sample-server", "smoke.ps1"):
            self.assertFalse((win2 / name).exists(), name)
        self.assertTrue((win2 / "start.cmd").is_file())
        self.assertTrue(os.access(mac1 / "kit.py", os.X_OK) or os.name == "nt")
        self.assertFalse((mac1 / "kit.ps1").exists())
        description = json.loads((win1 / "kit.json").read_text(encoding="utf-8"))
        self.assertEqual(description["roles"], ["server", "client"])
        self.assertEqual(description["server"]["firewall"][0]["program"], "{kit}/sample-server/bin/server.exe")
        self.assertEqual(description["server"]["smoke"]["program"], "{kit}/smoke.ps1")
        self.assertNotIn("files", description["server"])
        self.assertEqual(json.loads((mac1 / "kit.json").read_text(encoding="utf-8"))["family"], "posix")
        index = json.loads((self.out / "kit-index.json").read_text(encoding="utf-8"))
        self.assertEqual([m["name"] for m in index["machines"]], ["win1", "win2", "mac1"])

    def test_windows_files_are_ascii_with_crlf(self):
        self.make("--machine", "win1=windows-x64:server,client")
        for name in ("kit.ps1", "start.cmd", "start-server.cmd", "firewall-allow.cmd", "README.txt"):
            data = (self.out / "win1" / name).read_bytes()
            self.assertTrue(data.isascii(), name)
            self.assertEqual(data.count(b"\n"), data.count(b"\r\n"), name)
        self.assertIn(b"-PlayerProfile extra", (self.out / "win1" / "start-extra.cmd").read_bytes())

    def test_manifest_and_zip_cover_every_file(self):
        self.make("--machine", "mac1=macos-x64:client")
        kit = self.out / "mac1"
        lines = (kit / "kit-manifest.txt").read_text(encoding="utf-8").splitlines()
        self.assertIn(f"# source_revision={REVISION}", lines)
        listed = {line.split("  ")[2]: line.split("  ")[0] for line in lines if not line.startswith("#")}
        files = {"./" + p.relative_to(kit).as_posix() for p in kit.rglob("*") if p.is_file() and p.name != "kit-manifest.txt"}
        self.assertEqual(set(listed), files)
        for path, digest in listed.items():
            self.assertEqual(hashlib.sha256((kit / path).read_bytes()).hexdigest(), digest, path)
        with zipfile.ZipFile(self.out / "sample-lan-mac1.zip") as archive:
            names = archive.namelist()
            self.assertTrue(all(name.startswith("mac1/") for name in names))
            self.assertEqual(len(names), len(files) + 1)
            mode = archive.getinfo("mac1/kit.py").external_attr >> 16
            self.assertTrue(mode & stat.S_IXUSR or os.name == "nt")

    def test_packages_of_different_revisions_are_refused(self):
        self.assertEqual(self.make("--machine", "win1=windows-x64:client", windows_revision="f" * 40), 2)
        self.assertFalse((self.out / "win1").exists())

    def test_a_server_needs_a_server_package_for_its_platform(self):
        self.assertEqual(self.make("--machine", "mac1=macos-x64:server"), 2)
        self.assertFalse((self.out / "mac1").exists())

    def test_a_local_build_takes_the_given_revision(self):
        arguments = ["--spec", str(self.spec), "--out", str(self.out), "--name", "sample-lan", "--local-revision", REVISION,
                     "--package", f"macos-x64={write_package(self.root / 'local', None)}", "--machine", "mac1=macos-x64:client"]
        self.assertEqual(make_kit.main(arguments), 0)
        metadata = json.loads((self.out / "mac1" / "sample-package" / "build_metadata.json").read_text(encoding="utf-8"))
        self.assertEqual((metadata["source_revision"], metadata["build"]), (REVISION, "local"))
        self.assertFalse((self.root / "local" / "build_metadata.json").exists())

    def test_an_existing_kit_is_not_overwritten(self):
        self.make("--machine", "mac1=macos-x64:client")
        self.assertEqual(self.make("--machine", "mac1=macos-x64:client"), 2)


class SummaryTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def test_a_line_takes_the_first_clock_row_past_its_end(self):
        run = self.root / "run"
        run.mkdir()
        (run / "out.txt").write_bytes(b"one\r\ntwo\nthree\n")  # ends at 5, 9, 15
        (run / "out.txt.clock.csv").write_text("time,bytes\nT0,0\nT1,5\nT2,9\nT3,12\n", encoding="utf-8")
        lines = session.timed_lines(run, "out.txt")
        self.assertEqual([(line["text"], line["time"]) for line in lines], [("one", "T1"), ("two", "T2"), ("three", None)])

    def test_the_server_clock_comes_from_the_date_header(self):
        sample = {"local_before": "2026-12-14T20:00:00.0000000+09:00", "local_after": "2026-12-14T20:00:02.0000000+09:00",
                  "server_date": "Mon, 14 Dec 2026 11:00:06 GMT"}
        self.assertAlmostEqual(session.clock_offset([{"server_date": ""}, sample]), 5.0)
        self.assertIsNone(session.clock_offset([]))
        self.assertEqual(session.parse_time("2026-12-14T20:00:00.1234567+09:00").microsecond, 123456)

    def test_zips_from_windows_and_cloud_drives_unpack_alike(self):
        archive = self.root / "kit-win2-client-default-20261214-200000.zip"
        with zipfile.ZipFile(archive, "w") as handle:
            handle.writestr("wrapped\\run.json", json.dumps({"role": "client", "revisions": {"machine": "win2"},
                                                              "streams": ["client-stderr.txt"], "clock": []}))
            handle.writestr("wrapped\\client-stderr.txt", "scene: menu\n")
            handle.writestr("wrapped\\data\\default\\save.json", "{}")
        sessions = self.root / "session"
        session.collect(sessions, [archive])
        run = sessions / "runs" / "win2" / archive.stem
        self.assertTrue((run / "run.json").is_file())
        self.assertTrue((run / "data" / "default" / "save.json").is_file())
        self.assertTrue((sessions / "received" / archive.name).is_file())

    def test_an_entry_outside_the_folder_is_refused(self):
        archive = self.root / "bad.zip"
        with zipfile.ZipFile(archive, "w") as handle:
            handle.writestr("../outside.txt", "no")
        with self.assertRaises(ValueError):
            session.unpack(archive, (self.root / "target"))
        self.assertFalse((self.root / "outside.txt").exists())


class RunnerTests(unittest.TestCase):
    """Each runner as the players run it, with stand-in programs: the server answers, the client runs and ends,
    both zip their run, and session.py reads the zips."""

    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.port = free_port()
        self.spec = write_spec(self.root / "spec", self.port)
        windows = WINDOWS_POWERSHELL is not None
        platform, executable = ("windows-x64", ".exe") if windows else ("macos-x64", "")
        arguments = ["--spec", str(self.spec), "--out", str(self.root / "out"), "--name", "sample-lan",
                     "--package", f"{platform}={write_package(self.root / 'pkg', REVISION, 'game' + executable)}",
                     "--server-package", f"{platform}={write_package(self.root / 'srv', REVISION, 'server' + executable)}",
                     "--machine", f"m1={platform}:server,client"]
        self.assertEqual(make_kit.main(arguments), 0)
        self.kit = self.root / "out" / "m1"

    def command(self, *arguments):
        if WINDOWS_POWERSHELL:
            return [WINDOWS_POWERSHELL, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(self.kit / "kit.ps1"), *arguments]
        return [sys.executable, "-B", str(self.kit / "kit.py"), *arguments]

    def wait_for_server(self, server: subprocess.Popen) -> None:
        for _ in range(240):
            if server.poll() is not None:
                self.fail(f"the server runner ended early with {server.returncode}")
            try:
                with socket.create_connection(("127.0.0.1", self.port), timeout=0.5):
                    return
            except OSError:
                time.sleep(0.25)
        self.fail("the stand-in server never listened")

    def zips(self, role: str) -> list[Path]:
        return sorted(self.kit.glob(f"sample-lan-m1-{role}*.zip"))

    @unittest.skipIf(os.name == "nt" and WINDOWS_POWERSHELL is None, "Windows without Windows PowerShell")
    def test_server_and_client_runs(self):
        if WINDOWS_POWERSHELL:
            server_arguments, client_arguments = ("-Action", "server", "-Ip", "127.0.0.1"), \
                ("-Action", "client", "-Server", "127.0.0.1", "-PlayerProfile", "default")
        else:
            server_arguments, client_arguments = ("server", "--ip", "127.0.0.1"), \
                ("client", "--server", "127.0.0.1", "--profile", "default")
        server = subprocess.Popen(self.command(*server_arguments), stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, text=True)
        try:
            self.wait_for_server(server)
            client = subprocess.run(self.command(*client_arguments), stdin=subprocess.DEVNULL, capture_output=True,
                                    text=True, timeout=120)
            self.assertEqual(client.returncode, 0, client.stdout + client.stderr)
            server_output, _ = server.communicate("mrehearsal mark\nkcq" + "y\n", timeout=120)
        finally:
            if server.poll() is None:
                server.kill()
        self.assertEqual(server.returncode, 0, server_output)
        self.assertIn("SMOKE OK 127.0.0.1", server_output)
        self.assertEqual(len(self.zips("server")), 1, server_output)
        self.assertEqual(len(self.zips("client-default")), 1, client.stdout)

        sessions = self.root / "session"
        session.main(["collect", str(sessions), *map(str, self.zips("server") + self.zips("client-default")),
                      "--spec", str(self.spec)])
        report = json.loads((sessions / "summary.json").read_text(encoding="utf-8"))
        runs = {record["role"]: record for record in report["runs"].values()}
        self.assertEqual(set(runs), {"server", "client"})
        self.assertIsNotNone(runs["server"]["exit_code"])
        self.assertEqual(runs["client"]["exit_code"], 0)
        self.assertTrue(any("rehearsal mark" in mark for mark in runs["server"]["marks"]), runs["server"]["marks"])
        self.assertTrue(any(mark.startswith("# end=") for mark in runs["server"]["marks"]))
        self.assertTrue(any("warning: a line of interest" in line["text"] and line["time"] for line in runs["server"]["lines"]))
        self.assertTrue(any("error: a line of interest" in line["text"] and line["time"] for line in runs["client"]["lines"]))
        self.assertIsNotNone(runs["client"]["clock_offset_seconds"])
        self.assertLess(abs(runs["client"]["clock_offset_seconds"]), 3)
        self.assertEqual(runs["client"]["sections"], [["scenes", ["scene: menu"]]])
        client_run = next(sessions.glob("runs/m1/sample-lan-m1-client-default-*"))
        self.assertTrue((client_run / "data" / "settings.json").is_file())
        self.assertTrue((client_run / "data" / "default" / "save.json").is_file())
        server_run = next(sessions.glob("runs/m1/sample-lan-m1-server-*"))
        self.assertTrue((server_run / "data" / "state.json").is_file())
        self.assertTrue(list(server_run.glob("smoke-*")))
        record = json.loads((client_run / "run.json").read_text(encoding="utf-8-sig"))
        self.assertTrue(record["marker_present"])
        self.assertEqual(record["revisions"]["source_revision"], REVISION)
        self.assertEqual(len(record["clock"]), 2)

    def test_a_client_that_finds_no_server_starts_nothing(self):
        if WINDOWS_POWERSHELL:
            arguments = ("-Action", "client", "-Server", "127.0.0.1", "-PlayerProfile", "default")
        elif os.name == "nt":
            self.skipTest("Windows without Windows PowerShell")
        else:
            arguments = ("client", "--server", "127.0.0.1")
        result = subprocess.run(self.command(*arguments), stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 2, result.stdout + result.stderr)
        self.assertEqual(self.zips("client"), [])
        self.assertEqual(list(self.kit.glob("sample-lan-m1-client-*")), [])


if __name__ == "__main__":
    unittest.main()
