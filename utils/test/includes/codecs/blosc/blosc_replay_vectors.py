# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# blosc_replay_vectors.py: chunks that c-blosc itself writes, for blosc_replay_check to parse and write again byte for
# byte.
#
#     python3 -I blosc_replay_vectors.py <folder> <libblosc.so>
#
# The script writes each input to <folder>/in_<n> and every chunk to <folder>/chunks.bin. A record there holds the
# input's index and the acceleration that the parse tries in 4 bytes each. The chunk's bytes and the parse's bytes
# follow in 8 each, then the chunk. Every number is least byte first. c-blosc gives LZ4 an acceleration of 10 less the
# chunk's level. The record gives that, or 0 for lz4hc, whose streams keep their sequences.
#
# LZ4's fast compressor writes each stream of an lz4 chunk again, and so the parse holds no stream's sequences. Its
# bytes are then the header and starts, 4 for each stream's size and 4 more for each coded stream's acceleration. The
# script counts them by c-blosc's own walk of the chunk (blosc_d), and gives 0 for an lz4hc chunk.
#
# The chunks come from the libblosc at <libblosc.so>, outside this tree. A release of c-blosc 1 from 1.17 to 1.21 codes
# LZ4 at that acceleration, and so the script refuses another.
import ctypes
import os
import random
import struct
import sys

folder, library = sys.argv[1], sys.argv[2]
blosc = ctypes.CDLL(library)
blosc.blosc_get_version_string.restype = ctypes.c_char_p
version = blosc.blosc_get_version_string().decode()
major, minor = (int(part) for part in version.split(".")[:2])
if (major, minor) < (1, 17) or (major, minor) > (1, 21):
    print("  FAIL: libblosc is %s, and the vectors need 1.17 to 1.21" % version)
    sys.exit(3)
blosc.blosc_compress_ctx.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_size_t, ctypes.c_size_t, ctypes.c_char_p,
                                     ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int]

os.makedirs(folder, exist_ok=True)
rng = random.Random(2010)


def smooth(count, width):
    # samples of a smooth field with a little noise, least byte first, each `width` bytes wide
    top = (1 << (8 * width)) - 1
    return b"".join(((1000 + ((x * 7) % 97) * 3 + rng.getrandbits(3)) & top).to_bytes(width, "little")
                    for x in range(count))


def parse_bytes(chunk):
    # c-blosc's decoder splits a block into one stream for each byte of an element where four things hold. The chunk
    # does not forbid it, and the element is at most 16 bytes. The block holds 128 elements or more, and it is not the
    # short last one
    flags, width = chunk[2], chunk[3]
    total, block, _ = struct.unpack_from("<III", chunk, 4)
    if flags & 0x02:
        return 16
    blocks = (total + block - 1) // block
    count = 16 + 4 * blocks
    for number in range(blocks):
        start = struct.unpack_from("<I", chunk, 16 + 4 * number)[0]
        short = number == blocks - 1 and total % block != 0
        size = total % block if short else block
        split = not (flags & 0x10) and width <= 16 and size // width >= 128 and not short
        streams = width if split else 1
        for _ in range(streams):
            packed = struct.unpack_from("<I", chunk, start)[0]
            count += 4 if packed == size // streams else 8
            start += 4 + packed
    return count


inputs = [
    smooth(40000, 1),
    smooth(40000, 2),
    smooth(20000, 4),
    smooth(10000, 8),
    smooth(5000, 16),
    smooth(30001, 3),
    bytes(200000),
    bytes(rng.getrandbits(8) for _ in range(100000)),
    smooth(50, 2),
    smooth(1000, 2),
]
widths = [1, 2, 4, 8, 16, 3, 2, 2, 2, 2]

# each level, each shuffle and both LZ4 codecs. Blosc's own block size, and one of 4 KiB that leaves a short last
# block. One thread and four, whose blocks may land out of order
recipes = []
for index in range(len(inputs)):
    for level in (1, 5, 9):
        for shuffle in (0, 1, 2):
            for codec in (b"lz4", b"lz4hc"):
                for block in (0, 4096):
                    for threads in (1, 4):
                        recipes.append((index, level, shuffle, codec, block, threads))

with open(os.path.join(folder, "chunks.bin"), "wb") as chunks:
    for index, data in enumerate(inputs):
        with open(os.path.join(folder, "in_%d" % index), "wb") as f:
            f.write(data)
    for index, level, shuffle, codec, block, threads in recipes:
        data = inputs[index]
        room = len(data) + 16
        out = ctypes.create_string_buffer(room)
        written = blosc.blosc_compress_ctx(level, shuffle, widths[index], len(data), data, out, room, codec, block,
                                           threads)
        if written <= 0:
            print("  FAIL: libblosc wrote no chunk of input %d" % index)
            sys.exit(3)
        acceleration = (10 - level) if codec == b"lz4" else 0
        chunk = out.raw[:written]
        parsed = parse_bytes(chunk) if codec == b"lz4" else 0
        chunks.write(struct.pack("<IIQQ", index, acceleration, written, parsed) + chunk)
print("  %d inputs, %d chunks from libblosc %s" % (len(inputs), len(recipes), version))
