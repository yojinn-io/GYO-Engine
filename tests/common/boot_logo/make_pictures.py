# Writes the boot logo tests' pictures into content/ (plain zlib; run with python3 make_pictures.py):
# - author_16x8.png: an author's picture, a gradient (red across, green down, alpha 255);
# - wide_40x4.png: red, wider than a third of its height allows (the "made smaller when wider than the target" case).
import struct
import zlib


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def write(name, width, height, pixel):
    rows = b"".join(b"\x00" + b"".join(bytes(pixel(x, y)) for x in range(width)) for y in range(height))
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")
    with open("content/" + name, "wb") as out:
        out.write(png)


write("author_16x8.png", 16, 8, lambda x, y: (x * 16, y * 32, 128, 255))
write("wide_40x4.png", 40, 4, lambda x, y: (255, 0, 0, 255))
