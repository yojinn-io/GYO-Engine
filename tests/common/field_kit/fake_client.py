"""A stand-in client program for the field kit runners' tests: writes lines to stderr over about two seconds, its
settings and a profile file into DATA, then exits with 0.

    python fake_client.py DATA PROFILE
"""
import sys
import time
from pathlib import Path

data, profile = Path(sys.argv[1]), sys.argv[2]
print("client start", file=sys.stderr, flush=True)
time.sleep(1.2)
print("scene: menu", file=sys.stderr, flush=True)
time.sleep(1.2)
print("client error: a line of interest", file=sys.stderr, flush=True)
(data / "settings.json").write_text('{"window":"windowed"}\n', encoding="utf-8")
(data / profile).mkdir(parents=True, exist_ok=True)
(data / profile / "save.json").write_text('{"runs":1}\n', encoding="utf-8")
print("client done", flush=True)
