# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# deflate_zlib_vectors.py: the streams that zlib 1.3.1 itself writes, for deflate_zlib_check to match byte for byte.
#
#     python3 -I deflate_zlib_vectors.py <folder> <a text file>
#
# The script writes each input to <folder>/in_<n> and every stream to <folder>/streams.bin. A record there holds the
# input's index in 4 bytes, then the level, memLevel, window bits and strategy in a byte each. The stream's bytes
# follow in 8, then the stream. Every number is least byte first. zlib takes the input whole and then Z_FINISH, as a TIFF writer gives
# a chunk.
#
# The expected streams come from the zlib that Python links, outside this tree. Another zlib, or zlib-ng in its place,
# writes other streams, and so the script refuses any runtime but 1.3.1.
import itertools
import os
import random
import struct
import sys
import zlib

if zlib.ZLIB_RUNTIME_VERSION != "1.3.1":
    print("  FAIL: Python's zlib is %s, and the vectors need zlib 1.3.1" % zlib.ZLIB_RUNTIME_VERSION)
    sys.exit(3)

folder, text_path = sys.argv[1], sys.argv[2]
os.makedirs(folder, exist_ok=True)
rng = random.Random(1950)
text = open(text_path, "rb").read()

# Rows of 16-bit samples of a smooth field and noise, each a Predictor 2 difference, as an image chunk holds them
rows = []
for y in range(128):
    row = [1000 + ((x * 7 + y * 3) % 97) * 3 + rng.getrandbits(4) for x in range(512)]
    rows.append(struct.pack("<512H", *([row[0]] + [(row[x] - row[x - 1]) & 0xFFFF for x in range(1, 512)])))
block = bytes(rng.getrandbits(8) for _ in range(32760))
inputs = [
    b"",
    b"a",
    b"ab",
    b"abc",
    b"aaaa",
    bytes(100000),
    bytes(rng.getrandbits(8) for _ in range(5000)),
    # random bytes past two windows of 32 KiB, so that the window slides and the blocks go stored
    bytes(rng.getrandbits(8) for _ in range(150000)),
    text,
    text * 4,
    b"".join(rows),
    # few symbols in long runs: long chains and matches of 258
    b"".join(bytes([rng.choice(b"ab")]) * (1 + rng.getrandbits(8)) for _ in range(1500)),
    # a repeat at the edge of a window of 32 KiB
    block + block[:5000] + bytes(rng.getrandbits(8) for _ in range(40000)) + block[:3000],
]

# Every level and strategy, at the smallest, the default and the largest memLevel, and at windows of 8, 9 and 15
# bits. Then every memLevel and window at zlib's default level and strategy
recipes = list(itertools.product(range(1, 10), (1, 8, 9), (8, 9, 15), range(5)))
recipes += [(6, memory, window, 0) for memory in range(1, 10) for window in range(8, 16)]

with open(os.path.join(folder, "streams.bin"), "wb") as streams:
    for index, data in enumerate(inputs):
        with open(os.path.join(folder, "in_%d" % index), "wb") as f:
            f.write(data)
        for level, memory, window, strategy in recipes:
            z = zlib.compressobj(level, zlib.DEFLATED, window, memory, strategy)
            stream = z.compress(data) + z.flush()
            streams.write(struct.pack("<IBBBBQ", index, level, memory, window, strategy, len(stream)))
            streams.write(stream)
print("  vectors: %d inputs, %d streams each" % (len(inputs), len(recipes)))
