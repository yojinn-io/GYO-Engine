"""Pictures side by side: sheet.py <out.png> <columns> <in.ppm>...  (no library: the Mac's Python has none)"""
import struct
import sys
import zlib


def read(path):
    head = open(path, "rb").read().split(b"\n", 3)
    width, height = map(int, head[1].split())
    return width, height, head[3]


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


def main():
    out, columns, pictures = sys.argv[1], int(sys.argv[2]), [read(p) for p in sys.argv[3:]]
    width, height, gap = pictures[0][0], pictures[0][1], 6 if len(pictures) > 1 else 0
    assert all(p[:2] == (width, height) for p in pictures)
    rows = []
    for first in range(0, len(pictures), columns):
        line = pictures[first:first + columns]
        for y in range(height):
            row = (b"\xff" * (3 * gap)).join(p[2][y * width * 3:(y + 1) * width * 3] for p in line)
            rows.append(row + b"\xff" * (3 * (width * columns + gap * (columns - 1)) - len(row)))
        rows += [b"\xff" * (3 * (width * columns + gap * (columns - 1)))] * (gap if first + columns < len(pictures) else 0)
    data = zlib.compress(b"".join(b"\0" + r for r in rows), 6)
    with open(out, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", len(rows[0]) // 3, len(rows), 8, 2, 0, 0, 0)) + chunk(b"IDAT", data) + chunk(b"IEND", b""))


main()
