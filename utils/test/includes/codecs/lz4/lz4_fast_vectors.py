# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# lz4_fast_vectors.py: the blocks that liblz4's fast compressor itself writes, for lz4_fast_check to match byte for byte.
#
#     python3 -I lz4_fast_vectors.py <folder> <liblz4.so> <a text file>
#
# The script writes each input to <folder>/in_<n> and every block to <folder>/blocks.bin. A record there holds the
# input's index and the acceleration in 4 bytes each, then the block's bytes in 8, then the block. Every number is least
# byte first. LZ4_compress_fast writes each block from a fresh state, as Blosc calls it for each stream.
#
# The expected blocks come from the liblz4 at <liblz4.so>, outside this tree. Its fast compressor writes one parse from
# 1.9.3 to 1.10.0, and so the script refuses a release outside them.
import ctypes
import os
import random
import struct
import sys

folder, library, text_path = sys.argv[1], sys.argv[2], sys.argv[3]
lz4 = ctypes.CDLL(library)
version = lz4.LZ4_versionNumber()
if not 10903 <= version <= 11000:
    print("  FAIL: liblz4 is %d, and the vectors need 1.9.3 to 1.10.0" % version)
    sys.exit(3)
lz4.LZ4_compress_fast.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int, ctypes.c_int, ctypes.c_int]
lz4.LZ4_compressBound.argtypes = [ctypes.c_int]

os.makedirs(folder, exist_ok=True)
rng = random.Random(1996)
text = open(text_path, "rb").read()
smooth = b"".join(struct.pack("<H", 1000 + ((x * 7) % 97) * 3 + rng.getrandbits(3)) for x in range(40000))
# the high bytes of 16-bit samples, as Blosc's shuffle lays them, then the low ones
shuffled = smooth[1::2] + smooth[0::2]
inputs = [
    b"",
    b"a",
    bytes(12),
    bytes(13),
    bytes(range(14)),
    bytes(100000),
    bytes(rng.getrandbits(8) for _ in range(5000)),
    bytes(rng.getrandbits(8) for _ in range(200000)),
    text,
    # each side of the 64 KiB limit, where the compressor changes its table and its hash
    (text * 8)[:65546],
    (text * 8)[:65547],
    (text * 8)[:65548],
    smooth,
    shuffled,
    # repeats farther apart than 65535 bytes, which no match may reach
    bytes(rng.getrandbits(8) for _ in range(70000)) * 2,
    b"".join(bytes([rng.choice(b"ab")]) * (1 + rng.getrandbits(8)) for _ in range(1500)),
    # Five bytes again 65535 bytes on, the farthest a match reaches, and 65536 bytes on, past it. Zeros between keep
    # every other sequence out of their slot of the table. The bytes after the five differ, and so no match one byte on
    # stands in for a refused one. A run of zeros that ends where the five start tests the place after a match. One
    # that ends a byte before them tests the search
    b"orior-lz" + bytes(65535 - 8) + b"oriorXYZ" + bytes(rng.getrandbits(8) for _ in range(100)),
    b"orior-lz" + bytes(65536 - 8) + b"oriorXYZ" + bytes(rng.getrandbits(8) for _ in range(100)),
    b"orior-lz" + bytes(65535 - 9) + b"U" + b"oriorXYZ" + bytes(rng.getrandbits(8) for _ in range(100)),
    b"orior-lz" + bytes(65536 - 9) + b"U" + b"oriorXYZ" + bytes(rng.getrandbits(8) for _ in range(100)),
]
accelerations = list(range(1, 10)) + [33, 70000]

with open(os.path.join(folder, "blocks.bin"), "wb") as blocks:
    for index, data in enumerate(inputs):
        with open(os.path.join(folder, "in_%d" % index), "wb") as f:
            f.write(data)
        for acceleration in accelerations:
            room = lz4.LZ4_compressBound(len(data))
            out = ctypes.create_string_buffer(room)
            written = lz4.LZ4_compress_fast(data, out, len(data), room, acceleration)
            if written <= 0:
                print("  FAIL: liblz4 wrote no block of input %d" % index)
                sys.exit(3)
            blocks.write(struct.pack("<IIQ", index, acceleration, written) + out.raw[:written])
print("  %d inputs, %d blocks from liblz4 %d" % (len(inputs), len(inputs) * len(accelerations), version))
