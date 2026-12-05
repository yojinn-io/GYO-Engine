"""Writes a synthesized clip as the game's clips are: 48 kHz stereo 16-bit PCM, the same samples on both sides,
normalized so the loudest sample is at 0.8 of full scale. Shared by the clip scripts in this directory."""
import struct
import wave
from pathlib import Path

RATE = 48000
OUT = Path(__file__).resolve().parents[3] / "assets" / "object_fps_pvp" / "audio"


def write(name, samples):
    peak = max(1e-9, max(abs(s) for s in samples))
    frames = b"".join(struct.pack("<hh", v, v) for v in (int(round(s / peak * 0.8 * 32767)) for s in samples))
    with wave.open(str(OUT / name), "wb") as out:
        out.setnchannels(2)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(frames)
