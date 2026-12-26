"""Writes the "image"/"ktx2" Data Contract's examples
(docs/architecture/target/v2/image.zh-Hant.md section 6), for
tests/common/image/Ktx2LoaderTests.cpp. Written here from the KTX 2.0
specification, apart from the engine's WriteKtx2; each with a basic data format
descriptor and its levels stored from the smallest, each aligned to lcm(4, the
texel block's bytes). Run once; the files are checked in.

- bc7_srgb_8x8_4levels.ktx2: BC7_SRGB_BLOCK, 8 by 8, four levels, block k of
  level i all bytes 16 * i + k; 16-byte aligned.
- rgba16f_cube_4x4_3levels.ktx2 (format version 2): R16G16B16A16_SFLOAT, a cube
  (faceCount 6) of 4 by 4 faces, three levels, a level's faces +X, -X, +Y, -Y,
  +Z, -Z one after another, every half of face f of level i the value
  16 * i + f; typeSize 2, samples signed floats from -1.0 to 1.0; 8-byte
  aligned.

    python3 -I make_ktx2_example.py <output directory>
"""

import struct
import sys
from pathlib import Path

VK_FORMAT_BC7_SRGB_BLOCK = 146
VK_FORMAT_R16G16B16A16_SFLOAT = 97
WIDTH, HEIGHT, LEVELS = 8, 8, 4
CUBE_SIZE, CUBE_LEVELS = 4, 3


def level_blocks(i: int) -> int:
    w, h = max(1, WIDTH >> i), max(1, HEIGHT >> i)
    return ((w + 3) // 4) * ((h + 3) // 4)


def write_cube(directory: str) -> None:
    def level(i: int) -> bytes:
        side = max(1, CUBE_SIZE >> i)
        return b"".join(struct.pack("<e", float(16 * i + f)) * (side * side * 4) for f in range(6))

    levels = [level(i) for i in range(CUBE_LEVELS)]
    # Khronos Data Format 1.3 basic block: RGBSDA model (1), BT.709, linear transfer, 8 bytes, four samples of 16
    # bits, each KHR_DF_SAMPLE_DATATYPE_FLOAT | SIGNED (0xC0) with its channel (R 0, G 1, B 2, A 15), lower -1.0f,
    # upper 1.0f.
    block = struct.pack("<IIBBBBBBBBII", 0, 2 | ((24 + 16 * 4) << 16), 1, 1, 1, 0, 0, 0, 0, 0, 8, 0)
    for offset, channel in ((0, 0), (16, 1), (32, 2), (48, 15)):
        block += struct.pack("<IIII", offset | (15 << 16) | ((channel | 0xC0) << 24), 0, 0xBF800000, 0x3F800000)
    dfd = struct.pack("<I", 4 + len(block)) + block
    dfd_offset = 80 + 24 * CUBE_LEVELS
    offsets, end = [0] * CUBE_LEVELS, dfd_offset + len(dfd)
    for i in reversed(range(CUBE_LEVELS)):
        offsets[i] = (end + 7) // 8 * 8
        end = offsets[i] + len(levels[i])
    out = bytearray(end)
    out[0:12] = b"\xabKTX 20\xbb\r\n\x1a\n"
    struct.pack_into("<9I", out, 12, VK_FORMAT_R16G16B16A16_SFLOAT, 2, CUBE_SIZE, CUBE_SIZE, 0, 0, 6, CUBE_LEVELS, 0)
    struct.pack_into("<IIIIQQ", out, 48, dfd_offset, len(dfd), 0, 0, 0, 0)
    for i in range(CUBE_LEVELS):
        struct.pack_into("<QQQ", out, 80 + 24 * i, offsets[i], len(levels[i]), len(levels[i]))
        out[offsets[i]:offsets[i] + len(levels[i])] = levels[i]
    out[dfd_offset:dfd_offset + len(dfd)] = dfd
    Path(directory, "rgba16f_cube_4x4_3levels.ktx2").write_bytes(bytes(out))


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
    write_cube(sys.argv[1])


if __name__ == "__main__":
    main()
