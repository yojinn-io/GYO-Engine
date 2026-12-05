"""Writes bc7_srgb_8x8_4levels.ktx2, the "image"/"ktx2" Data Contract's example
(docs/architecture/target/v2/image.zh-Hant.md section 6), for
tests/common/image/Ktx2LoaderTests.cpp. Written here from the KTX 2.0
specification, apart from the engine's WriteKtx2: BC7_SRGB_BLOCK, 8 by 8, four
levels, block k of level i all bytes 16 * i + k; a basic data format
descriptor; the levels stored from the smallest, each 16-byte aligned. Run once;
the file is checked in.

    python3 -I make_ktx2_example.py <output directory>
"""

import struct
import sys
from pathlib import Path

VK_FORMAT_BC7_SRGB_BLOCK = 146
WIDTH, HEIGHT, LEVELS = 8, 8, 4


def level_blocks(i: int) -> int:
    w, h = max(1, WIDTH >> i), max(1, HEIGHT >> i)
    return ((w + 3) // 4) * ((h + 3) // 4)


def main() -> None:
    levels = [b"".join(bytes([16 * i + k]) * 16 for k in range(level_blocks(i))) for i in range(LEVELS)]
    # Khronos Data Format 1.3 basic block: BC7 model (134), BT.709, sRGB transfer, 4x4 texel block, 16 bytes, one sample.
    block = struct.pack("<IIBBBBBBBBII", 0, 2 | ((24 + 16) << 16), 134, 1, 2, 0, 3, 3, 0, 0, 16, 0)
    block += struct.pack("<IIII", 0 | (127 << 16) | (0 << 24), 0, 0, 0xFFFFFFFF)
    dfd = struct.pack("<I", 4 + len(block)) + block
    index_end = 80 + 24 * LEVELS
    dfd_offset = index_end
    offsets, end = [0] * LEVELS, dfd_offset + len(dfd)
    for i in reversed(range(LEVELS)):
        offsets[i] = (end + 15) // 16 * 16
        end = offsets[i] + len(levels[i])
    out = bytearray(end)
    out[0:12] = b"\xabKTX 20\xbb\r\n\x1a\n"
    struct.pack_into("<9I", out, 12, VK_FORMAT_BC7_SRGB_BLOCK, 1, WIDTH, HEIGHT, 0, 0, 1, LEVELS, 0)
    struct.pack_into("<IIIIQQ", out, 48, dfd_offset, len(dfd), 0, 0, 0, 0)
    for i in range(LEVELS):
        struct.pack_into("<QQQ", out, 80 + 24 * i, offsets[i], len(levels[i]), len(levels[i]))
        out[offsets[i]:offsets[i] + len(levels[i])] = levels[i]
    out[dfd_offset:dfd_offset + len(dfd)] = dfd
    Path(sys.argv[1], "bc7_srgb_8x8_4levels.ktx2").write_bytes(bytes(out))


if __name__ == "__main__":
    main()
