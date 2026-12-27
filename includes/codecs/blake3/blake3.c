// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// blake3.c: BLAKE3 as its reference implementation states it. The constants are those of the reference. The mix G,
// the round, the permutation and the compression are its own, and so are the chunk, the parent and the tree
#include "blake3.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(8 == 8, "blake3: a byte contains 8 bits");
_Static_assert(0xFFFFFFFFu >= 0xFFFFFFFFu, "blake3: an unsigned int represents a 32-bit word");

// the flags of the domain of a compression: the first and the last block of a chunk, a parent and the root
#define BLAKE3_CHUNK_START 1u
#define BLAKE3_CHUNK_END 2u
#define BLAKE3_PARENT 4u
#define BLAKE3_ROOT 8u

// the words of a state, of a block and of a chaining value; and the rounds of a compression
#define BLAKE3_STATE_WORDS 16u
#define BLAKE3_BLOCK_WORDS 16u
#define BLAKE3_CHAINING_WORDS 8u
#define BLAKE3_ROUNDS 7u

// the initial value, the same words that SHA-256 starts from
static const unsigned int s_initial[BLAKE3_CHAINING_WORDS] = {0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au,
                                                              0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u};

// the place of each word of the block in the next round
static const unsigned int s_permutation[BLAKE3_BLOCK_WORDS] = {2u, 6u,  3u,  10u, 7u, 0u,  4u,  13u,
                                                               1u, 11u, 12u, 5u,  9u, 14u, 15u, 8u};

// What a chunk or a parent gives before the choice between its chaining value and the bytes of the root. It holds the
// chaining value that goes in, the words of its block, its counter, the bytes of its block, and its flags
typedef struct
{
    unsigned int chaining[BLAKE3_CHAINING_WORDS];
    unsigned int block[BLAKE3_BLOCK_WORDS];
    unsigned long long counter;
    unsigned int block_bytes;
    unsigned int flags;
} Blake3Output;

// `word` rotated right by `count`, 0 < count < 32, limited to 32 bits
static unsigned int blake3_rotate(unsigned int word, unsigned int count)
{
    return ((word >> count) | (word << (32u - count))) & 0xFFFFFFFFu;
}

// the mix G of the words `a`, `b`, `c` and `d` of `state` with the message words `first` and `second`
static void blake3_mix(unsigned int state[BLAKE3_STATE_WORDS], unsigned int a, unsigned int b, unsigned int c,
                       unsigned int d, unsigned int first, unsigned int second)
{
    state[a] = (state[a] + state[b] + first) & 0xFFFFFFFFu;
    state[d] = blake3_rotate(state[d] ^ state[a], 16u);
    state[c] = (state[c] + state[d]) & 0xFFFFFFFFu;
    state[b] = blake3_rotate(state[b] ^ state[c], 12u);
    state[a] = (state[a] + state[b] + second) & 0xFFFFFFFFu;
    state[d] = blake3_rotate(state[d] ^ state[a], 8u);
    state[c] = (state[c] + state[d]) & 0xFFFFFFFFu;
    state[b] = blake3_rotate(state[b] ^ state[c], 7u);
}

// one round of `state` with the message `words`: the columns, then the diagonals
static void blake3_round(unsigned int state[BLAKE3_STATE_WORDS], const unsigned int words[BLAKE3_BLOCK_WORDS])
{
    blake3_mix(state, 0u, 4u, 8u, 12u, words[0], words[1]);
    blake3_mix(state, 1u, 5u, 9u, 13u, words[2], words[3]);
    blake3_mix(state, 2u, 6u, 10u, 14u, words[4], words[5]);
    blake3_mix(state, 3u, 7u, 11u, 15u, words[6], words[7]);
    blake3_mix(state, 0u, 5u, 10u, 15u, words[8], words[9]);
    blake3_mix(state, 1u, 6u, 11u, 12u, words[10], words[11]);
    blake3_mix(state, 2u, 7u, 8u, 13u, words[12], words[13]);
    blake3_mix(state, 3u, 4u, 9u, 14u, words[14], words[15]);
}

// The compression of `block` with the chaining value `chaining`, the counter, the bytes of the block and the flags,
// its 16 words into `state`
static void blake3_compress(const unsigned int chaining[BLAKE3_CHAINING_WORDS],
                            const unsigned int block[BLAKE3_BLOCK_WORDS], unsigned long long counter,
                            unsigned int block_bytes, unsigned int flags, unsigned int state[BLAKE3_STATE_WORDS])
{
    for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
    {
        state[at] = chaining[at];
    }
    state[8] = s_initial[0];
    state[9] = s_initial[1];
    state[10] = s_initial[2];
    state[11] = s_initial[3];
    // the low and the high 32 bits of the counter
    state[12] = (unsigned int)(counter & 0xFFFFFFFFULL);
    state[13] = (unsigned int)((counter >> 32u) & 0xFFFFFFFFULL);
    state[14] = block_bytes;
    state[15] = flags;
    unsigned int words[BLAKE3_BLOCK_WORDS];
    for (unsigned int at = 0u; at < BLAKE3_BLOCK_WORDS; at += 1u)
    {
        words[at] = block[at];
    }
    for (unsigned int round = 0u; round < BLAKE3_ROUNDS; round += 1u)
    {
        blake3_round(state, words);
        unsigned int permuted[BLAKE3_BLOCK_WORDS];
        for (unsigned int at = 0u; at < BLAKE3_BLOCK_WORDS; at += 1u)
        {
            permuted[at] = words[s_permutation[at]];
        }
        for (unsigned int at = 0u; at < BLAKE3_BLOCK_WORDS; at += 1u)
        {
            words[at] = permuted[at];
        }
    }
    for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
    {
        state[at] ^= state[at + 8u];
        state[at + 8u] ^= chaining[at];
    }
}

// the 64 bytes at `bytes` read as 16 little-endian words into `words`
static void blake3_words_read(const unsigned char bytes[BLAKE3_BLOCK_BYTES], unsigned int words[BLAKE3_BLOCK_WORDS])
{
    for (unsigned int at = 0u; at < BLAKE3_BLOCK_WORDS; at += 1u)
    {
        const unsigned char *const four = &bytes[4u * at];
        words[at] = (unsigned int)four[0] | ((unsigned int)four[1] << 8) | ((unsigned int)four[2] << 16) |
                    ((unsigned int)four[3] << 24);
    }
}

// the chaining value of `output` into `chaining`
static void blake3_output_chaining(const Blake3Output *output, unsigned int chaining[BLAKE3_CHAINING_WORDS])
{
    unsigned int state[BLAKE3_STATE_WORDS];
    blake3_compress(output->chaining, output->block, output->counter, output->block_bytes, output->flags, state);
    for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
    {
        chaining[at] = state[at];
    }
}

// the output of the parent of the chaining values `left` and `right`
static void blake3_parent(const unsigned int left[BLAKE3_CHAINING_WORDS],
                          const unsigned int right[BLAKE3_CHAINING_WORDS], Blake3Output *output)
{
    for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
    {
        output->chaining[at] = s_initial[at];
        output->block[at] = left[at];
        output->block[at + BLAKE3_CHAINING_WORDS] = right[at];
    }
    output->counter = 0ULL;
    output->block_bytes = BLAKE3_BLOCK_BYTES;
    output->flags = BLAKE3_PARENT;
}

// the flag of the first block of a chunk, where the chunk of `hash` holds no compressed block yet
static unsigned int blake3_start_flag(const Blake3 *hash)
{
    return (hash->blocks == 0u) ? BLAKE3_CHUNK_START : 0u;
}

// the output of the chunk that fills now, its last block the block of `hash`
static void blake3_chunk_output(const Blake3 *hash, Blake3Output *output)
{
    for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
    {
        output->chaining[at] = hash->chaining[at];
    }
    unsigned char padded[BLAKE3_BLOCK_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = padded, .val = 0, .bytes = BLAKE3_BLOCK_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = padded, .src = hash->block, .bytes = hash->block_bytes);
    blake3_words_read(padded, output->block);
    output->counter = hash->chunk;
    output->block_bytes = hash->block_bytes;
    output->flags = blake3_start_flag(hash) | BLAKE3_CHUNK_END;
}

// The chaining value `chaining` of a whole chunk put on the stack, with `chunks` whole chunks so far. Each subtree that
// the chunk makes whole merges with the value on top of the stack. The count of those is the count of the 0 bits at the
// low end of `chunks`
static void blake3_stack_merged(Blake3 *hash, unsigned int chaining[BLAKE3_CHAINING_WORDS], unsigned long long chunks)
{
    unsigned long long left = chunks;
    while ((left & 1ULL) == 0ULL)
    {
        hash->stacked -= 1u;
        Blake3Output parent;
        blake3_parent(hash->stack[hash->stacked], chaining, &parent);
        blake3_output_chaining(&parent, chaining);
        left >>= 1u;
    }
    for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
    {
        hash->stack[hash->stacked][at] = chaining[at];
    }
    hash->stacked += 1u;
}

void blake3_begun(Blake3 *hash)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = hash, .val = 0, .bytes = EMBED_SIZEOF(*hash));
    for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
    {
        hash->chaining[at] = s_initial[at];
    }
}

void blake3_taken(Blake3 *hash, const void *data, unsigned long long bytes)
{
    const unsigned char *from = (const unsigned char *)data;
    unsigned long long left = bytes;
    while (left > 0ULL)
    {
        // A whole chunk that more bytes follow is no root, and its chaining value goes on the stack
        if ((hash->blocks * BLAKE3_BLOCK_BYTES + hash->block_bytes) == BLAKE3_CHUNK_BYTES)
        {
            Blake3Output output;
            blake3_chunk_output(hash, &output);
            unsigned int chaining[BLAKE3_CHAINING_WORDS];
            blake3_output_chaining(&output, chaining);
            const unsigned long long chunks = hash->chunk + 1ULL;
            blake3_stack_merged(hash, chaining, chunks);
            for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
            {
                hash->chaining[at] = s_initial[at];
            }
            hash->chunk = chunks;
            hash->block_bytes = 0u;
            hash->blocks = 0u;
        }
        // A whole block that more bytes follow is not the last of its chunk, and it compresses now
        if (hash->block_bytes == BLAKE3_BLOCK_BYTES)
        {
            unsigned int words[BLAKE3_BLOCK_WORDS];
            blake3_words_read(hash->block, words);
            unsigned int state[BLAKE3_STATE_WORDS];
            blake3_compress(hash->chaining, words, hash->chunk, BLAKE3_BLOCK_BYTES, blake3_start_flag(hash), state);
            for (unsigned int at = 0u; at < BLAKE3_CHAINING_WORDS; at += 1u)
            {
                hash->chaining[at] = state[at];
            }
            hash->blocks += 1u;
            hash->block_bytes = 0u;
        }
        const unsigned long long room = BLAKE3_BLOCK_BYTES - hash->block_bytes;
        const unsigned long long took = (left < room) ? left : room;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &hash->block[hash->block_bytes], .src = from, .bytes = took);
        // a take of a block's room at most, below 64
        hash->block_bytes += (unsigned int)took;
        from += took;
        left -= took;
    }
}

void blake3_digest(const Blake3 *hash, unsigned char digest[BLAKE3_BYTES])
{
    // the output of the chunk that fills now, merged with each value of the stack along the right edge of the tree
    Blake3Output output;
    blake3_chunk_output(hash, &output);
    for (unsigned int left = hash->stacked; left > 0u; left -= 1u)
    {
        unsigned int chaining[BLAKE3_CHAINING_WORDS];
        blake3_output_chaining(&output, chaining);
        blake3_parent(hash->stack[left - 1u], chaining, &output);
    }
    unsigned int state[BLAKE3_STATE_WORDS];
    blake3_compress(output.chaining, output.block, 0ULL, output.block_bytes, output.flags | BLAKE3_ROOT, state);
    for (unsigned int at = 0u; at < (BLAKE3_BYTES / 4u); at += 1u)
    {
        // each byte of the word in turn, the low one first
        digest[4u * at] = (unsigned char)(state[at] & 0xFFu);
        digest[(4u * at) + 1u] = (unsigned char)((state[at] >> 8u) & 0xFFu);
        digest[(4u * at) + 2u] = (unsigned char)((state[at] >> 16u) & 0xFFu);
        digest[(4u * at) + 3u] = (unsigned char)((state[at] >> 24u) & 0xFFu);
    }
}

void blake3(const void *data, unsigned long long bytes, unsigned char digest[BLAKE3_BYTES])
{
    Blake3 hash;
    blake3_begun(&hash);
    blake3_taken(&hash, data, bytes);
    blake3_digest(&hash, digest);
}
