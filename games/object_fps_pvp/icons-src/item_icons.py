#!/usr/bin/env python3
"""The items' icons (assets/object_fps_pvp/icons), drawn from the outlines below: white with the shape in the alpha, since
the page that shows one gives it its colour.

Only the standard library: the same bytes wherever it runs with the same zlib.

    python3 games/object_fps_pvp/icons-src/item_icons.py assets/object_fps_pvp/icons
"""

import math
import pathlib
import struct
import sys
import zlib

BOX = 40  # The outlines' square.
SIZE = 256  # The picture's, in pixels: the page shows it at 68 at most, on a screen of up to three times its canvas.
ROWS = 8  # Lines a pixel is measured on.

# Each outline: where it begins, then points, or arcs (radius, large, sweep, x, y) as SVG writes them. What lies inside an
# outline inside another is a hole.
ICONS = {
    # A roll of cloth seen from its end, a cross on it, its loose end lying to the right.
    "bandage": [
        [(16, 5), (13, 1, 0, 16, 31), (37.5, 31), (37.5, 24.5), (25.3, 24.5), (13, 0, 0, 16, 5)],
        [(13.5, 11), (18.5, 11), (18.5, 15.5), (23, 15.5), (23, 20.5), (18.5, 20.5), (18.5, 25), (13.5, 25), (13.5, 20.5), (9, 20.5),
         (9, 15.5), (13.5, 15.5)],
    ],
    # A slim flask, two arrowheads to the right cut out of it.
    "swift": [
        [(14.2, 2.5), (25.8, 2.5), (1.2, 0, 1, 27, 3.7), (27, 6.3), (1.2, 0, 1, 25.8, 7.5), (14.2, 7.5), (1.2, 0, 1, 13, 6.3), (13, 3.7),
         (1.2, 0, 1, 14.2, 2.5)],
        [(15.5, 9.5), (24.5, 9.5), (24.5, 14), (31, 20), (31, 35), (2.5, 0, 1, 28.5, 37.5), (11.5, 37.5), (2.5, 0, 1, 9, 35), (9, 20), (15.5, 14)],
        [(12.5, 21.5), (17.5, 27), (12.5, 32.5), (16.5, 32.5), (21.5, 27), (16.5, 21.5)],
        [(20, 21.5), (25, 27), (20, 32.5), (24, 32.5), (29, 27), (24, 21.5)],
    ],
}


def arc(x0, y0, radius, large, sweep, x1, y1):
    """The points of a circle's arc after its first, a degree or less apart."""
    half = math.hypot(x1 - x0, y1 - y0) / 2
    off = math.sqrt(max(radius * radius - half * half, 0.0)) * (1 if large != sweep else -1) / (2 * half)
    cx, cy = (x0 + x1) / 2 - off * (y1 - y0), (y0 + y1) / 2 + off * (x1 - x0)
    begin, end = math.atan2(y0 - cy, x0 - cx), math.atan2(y1 - cy, x1 - cx)
    if sweep and end <= begin:
        end += 2 * math.pi
    if not sweep and end >= begin:
        end -= 2 * math.pi
    steps = max(math.ceil(abs(end - begin) * 180 / math.pi), 1)
    return [(cx + radius * math.cos(begin + (end - begin) * i / steps), cy + radius * math.sin(begin + (end - begin) * i / steps)) for i in range(1, steps + 1)]


def edges(outlines):
    for outline in outlines:
        points = [outline[0]]
        for part in outline[1:]:
            points += [part] if len(part) == 2 else arc(*points[-1], *part)
        yield from zip(points, points[1:] + points[:1])


def alpha(outlines):
    """How much of each pixel is inside, row by row: across a line exactly, down a pixel on ROWS lines."""
    sides = list(edges(outlines))
    picture = []
    for row in range(SIZE):
        covered = [0.0] * SIZE
        for line in range(ROWS):
            y = (row + (line + 0.5) / ROWS) * BOX / SIZE
            crossed = sorted((x0 + (y - y0) * (x1 - x0) / (y1 - y0)) * SIZE / BOX for (x0, y0), (x1, y1) in sides if (y0 <= y) != (y1 <= y))
            for left, right in zip(crossed[::2], crossed[1::2]):
                for x in range(int(left), min(int(right) + 1, SIZE)):
                    covered[x] += min(right, x + 1) - max(left, x)
        picture.append([round(255 * each / ROWS) for each in covered])
    return picture


def png(rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    pixels = b"".join(b"\0" + b"".join(bytes((255, 255, 255, a)) for a in row) for row in rows)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(pixels, 9))
            + chunk(b"IEND", b""))


if __name__ == "__main__":
    for name, outlines in ICONS.items():
        (pathlib.Path(sys.argv[1]) / f"{name}.png").write_bytes(png(alpha(outlines)))
