// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// blake3.h: BLAKE3 as its specification and its reference implementation state it. It gives the hash of a message of
// whole bytes in its default mode, with no key and no context. Its output is the default of 32 bytes
#ifndef BLAKE3_H
#define BLAKE3_H

// The bytes of a digest, of a block and of a chunk. Then come the chaining values that the stack of the tree holds.
// They are enough for 2^54 chunks of 1024 bytes, 2^64 bytes in all
#define BLAKE3_BYTES 32u
#define BLAKE3_BLOCK_BYTES 64u
#define BLAKE3_CHUNK_BYTES 1024u
#define BLAKE3_STACK 54u

// The hash of a message that comes in pieces. It holds the chaining value and the count of the chunk that fills now.
// It holds the block that fills, the bytes of that block, and the count of the chunk's compressed blocks. Then it
// holds the stack of the chaining values of the whole subtrees, and their count
typedef struct
{
    unsigned int chaining[8];
    unsigned long long chunk;
    unsigned char block[BLAKE3_BLOCK_BYTES];
    unsigned int block_bytes;
    unsigned int blocks;
    unsigned int stack[BLAKE3_STACK][8];
    unsigned int stacked;
} Blake3;

// the hash begun, with no byte taken
void blake3_begun(Blake3 *hash);

// the `bytes` bytes at `data` taken, after those before them
void blake3_taken(Blake3 *hash, const void *data, unsigned long long bytes);

// the digest of every byte taken into `digest`. The hash does not change, and more bytes can follow
void blake3_digest(const Blake3 *hash, unsigned char digest[BLAKE3_BYTES]);

// the digest of the `bytes` bytes at `data` into `digest`
void blake3(const void *data, unsigned long long bytes, unsigned char digest[BLAKE3_BYTES]);

#endif
