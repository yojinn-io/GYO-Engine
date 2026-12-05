"""Writes the PNG inputs of test_texture_tool.py: a 16 by 8 and a 6 by 8 8-bit RGBA image.

    python3 -I make_tool_inputs.py <output directory>
"""
import struct
import sys
import zlib
from pathlib import Path


def png(width, height):
    raw = b"".join(b"\x00" + bytes((4 * x, 8 * y, 100, 255)[c] for x in range(width) for c in range(4))
                   for y in range(height))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


Path(sys.argv[1], "gradient_16x8.png").write_bytes(png(16, 8))
Path(sys.argv[1], "gradient_6x8.png").write_bytes(png(6, 8))
