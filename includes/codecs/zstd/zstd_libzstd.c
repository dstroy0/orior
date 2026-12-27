// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zstd_libzstd.c: a zstd frame written as libzstd 1.5.6's ZSTD_compress writes it, byte for byte
//
// A file's zstd data comes back byte for byte only where the writer makes the same choices as the one that wrote it.
// RFC 8878 leaves those choices open. This writer therefore follows libzstd 1.5.6 (zstd_compress.c, clevels.h and
// zstd_double_fast.c, Meta Platforms, BSD license) step for step. It takes the level's parameters from libzstd's
// tables and fits them to the input's size. It keeps the two hash tables of the double-fast search, its steps, its
// repeat offsets and the blocks of 128 KiB. Each block goes compressed, raw or as one repeated byte by libzstd's tests,
// and zstd_libzstd_entropy.c codes its literals and sequences.
//
// The input is whole at the call. A zarr or numcodecs writer gives ZSTD_compress one chunk at a time, in the same way.
// Releases 1.5.2 to 1.5.6 of libzstd write the same frames there; 1.5.7 searches level 3 otherwise. A level that
// libzstd searches by another strategy than double-fast has no writer here yet, and its request is an error
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "zstd_internal.h"

// libzstd's levels: the most, the default that level 0 names, and the least
#define ZSTD_LIBZSTD_LEVEL_MAX 22
#define ZSTD_LIBZSTD_LEVEL_DEFAULT 3
#define ZSTD_LIBZSTD_LEVEL_MIN (-131072)
// the index of the first byte of the input (ZSTD_WINDOW_START_INDEX): an index of 0 in a hash table is empty
#define ZSTD_LIBZSTD_START 2u
// libzstd corrects its indexes past 3.5 GiB, which this writer does not, and so it takes no longer input
#define ZSTD_LIBZSTD_INPUT_MAX ((3ULL << 29u) + (1ULL << 31u) - (unsigned long long)ZSTD_LIBZSTD_START)
// the bytes a hash reads, and the step of the search's skip, 2 to the power 8
#define ZSTD_LIBZSTD_HASH_READ 8ULL
#define ZSTD_LIBZSTD_STEP_GROWTH 256ULL
// a block shorter than this goes raw untried. A compressed block shorter than the other takes a test for one byte
#define ZSTD_LIBZSTD_BLOCK_LEAST 7ULL
#define ZSTD_LIBZSTD_RLE_MAX 25ULL
// the room of one block's coded bytes: its literals raw, and its sequences at their longest
#define ZSTD_LIBZSTD_BLOCK_ROOM ((3ULL * ZSTD_BLOCK_MAXIMUM) + 1024ULL)
// libzstd's sizes: the least window, the bits of the window a resize starts at, and the least source bits
#define ZSTD_LIBZSTD_WINDOW_LOG_MIN 10u
#define ZSTD_LIBZSTD_WINDOW_RESIZE (1ULL << 30u)
#define ZSTD_LIBZSTD_HASH_LOG_MIN 6u
// the strategy from which libzstd's cycle of a chain is one bit shorter
#define ZSTD_LIBZSTD_BTLAZY2 6u
// the repeat offsets a frame starts from
#define ZSTD_LIBZSTD_REPEAT_ONE 1u
#define ZSTD_LIBZSTD_REPEAT_TWO 4u
#define ZSTD_LIBZSTD_REPEAT_THREE 8u

// libzstd's ZSTD_defaultCParameters (clevels.h), for inputs past 256 KiB, to 256 KiB, to 128 KiB and to 16 KiB. A row
// holds the window, chain and hash bits of a level, its search bits, least match, target length and strategy
static const unsigned short zstd_libzstd_levels[4][ZSTD_LIBZSTD_LEVEL_MAX + 1][7] = {
    {{19u, 12u, 13u, 1u, 6u, 1u, 1u},   {19u, 13u, 14u, 1u, 7u, 0u, 1u},   {20u, 15u, 16u, 1u, 6u, 0u, 1u},
     {21u, 16u, 17u, 1u, 5u, 0u, 2u},   {21u, 18u, 18u, 1u, 5u, 0u, 2u},   {21u, 18u, 19u, 3u, 5u, 2u, 3u},
     {21u, 18u, 19u, 3u, 5u, 4u, 4u},   {21u, 19u, 20u, 4u, 5u, 8u, 4u},   {21u, 19u, 20u, 4u, 5u, 16u, 5u},
     {22u, 20u, 21u, 4u, 5u, 16u, 5u},  {22u, 21u, 22u, 5u, 5u, 16u, 5u},  {22u, 21u, 22u, 6u, 5u, 16u, 5u},
     {22u, 22u, 23u, 6u, 5u, 32u, 5u},  {22u, 22u, 22u, 4u, 5u, 32u, 6u},  {22u, 22u, 23u, 5u, 5u, 32u, 6u},
     {22u, 23u, 23u, 6u, 5u, 32u, 6u},  {22u, 22u, 22u, 5u, 5u, 48u, 7u},  {23u, 23u, 22u, 5u, 4u, 64u, 7u},
     {23u, 23u, 22u, 6u, 3u, 64u, 8u},  {23u, 24u, 22u, 7u, 3u, 256u, 9u}, {25u, 25u, 23u, 7u, 3u, 256u, 9u},
     {26u, 26u, 24u, 7u, 3u, 512u, 9u}, {27u, 27u, 25u, 9u, 3u, 999u, 9u}},
    {{18u, 12u, 13u, 1u, 5u, 1u, 1u},    {18u, 13u, 14u, 1u, 6u, 0u, 1u},   {18u, 14u, 14u, 1u, 5u, 0u, 2u},
     {18u, 16u, 16u, 1u, 4u, 0u, 2u},    {18u, 16u, 17u, 3u, 5u, 2u, 3u},   {18u, 17u, 18u, 5u, 5u, 2u, 3u},
     {18u, 18u, 19u, 3u, 5u, 4u, 4u},    {18u, 18u, 19u, 4u, 4u, 4u, 4u},   {18u, 18u, 19u, 4u, 4u, 8u, 5u},
     {18u, 18u, 19u, 5u, 4u, 8u, 5u},    {18u, 18u, 19u, 6u, 4u, 8u, 5u},   {18u, 18u, 19u, 5u, 4u, 12u, 6u},
     {18u, 19u, 19u, 7u, 4u, 12u, 6u},   {18u, 18u, 19u, 4u, 4u, 16u, 7u},  {18u, 18u, 19u, 4u, 3u, 32u, 7u},
     {18u, 18u, 19u, 6u, 3u, 128u, 7u},  {18u, 19u, 19u, 6u, 3u, 128u, 8u}, {18u, 19u, 19u, 8u, 3u, 256u, 8u},
     {18u, 19u, 19u, 6u, 3u, 128u, 9u},  {18u, 19u, 19u, 8u, 3u, 256u, 9u}, {18u, 19u, 19u, 10u, 3u, 512u, 9u},
     {18u, 19u, 19u, 12u, 3u, 512u, 9u}, {18u, 19u, 19u, 13u, 3u, 999u, 9u}},
    {{17u, 12u, 12u, 1u, 5u, 1u, 1u},    {17u, 12u, 13u, 1u, 6u, 0u, 1u},   {17u, 13u, 15u, 1u, 5u, 0u, 1u},
     {17u, 15u, 16u, 2u, 5u, 0u, 2u},    {17u, 17u, 17u, 2u, 4u, 0u, 2u},   {17u, 16u, 17u, 3u, 4u, 2u, 3u},
     {17u, 16u, 17u, 3u, 4u, 4u, 4u},    {17u, 16u, 17u, 3u, 4u, 8u, 5u},   {17u, 16u, 17u, 4u, 4u, 8u, 5u},
     {17u, 16u, 17u, 5u, 4u, 8u, 5u},    {17u, 16u, 17u, 6u, 4u, 8u, 5u},   {17u, 17u, 17u, 5u, 4u, 8u, 6u},
     {17u, 18u, 17u, 7u, 4u, 12u, 6u},   {17u, 18u, 17u, 3u, 4u, 12u, 7u},  {17u, 18u, 17u, 4u, 3u, 32u, 7u},
     {17u, 18u, 17u, 6u, 3u, 256u, 7u},  {17u, 18u, 17u, 6u, 3u, 128u, 8u}, {17u, 18u, 17u, 8u, 3u, 256u, 8u},
     {17u, 18u, 17u, 10u, 3u, 512u, 8u}, {17u, 18u, 17u, 5u, 3u, 256u, 9u}, {17u, 18u, 17u, 7u, 3u, 512u, 9u},
     {17u, 18u, 17u, 9u, 3u, 512u, 9u},  {17u, 18u, 17u, 11u, 3u, 999u, 9u}},
    {{14u, 12u, 13u, 1u, 5u, 1u, 1u},   {14u, 14u, 15u, 1u, 5u, 0u, 1u},   {14u, 14u, 15u, 1u, 4u, 0u, 1u},
     {14u, 14u, 15u, 2u, 4u, 0u, 2u},   {14u, 14u, 14u, 4u, 4u, 2u, 3u},   {14u, 14u, 14u, 3u, 4u, 4u, 4u},
     {14u, 14u, 14u, 4u, 4u, 8u, 5u},   {14u, 14u, 14u, 6u, 4u, 8u, 5u},   {14u, 14u, 14u, 8u, 4u, 8u, 5u},
     {14u, 15u, 14u, 5u, 4u, 8u, 6u},   {14u, 15u, 14u, 9u, 4u, 8u, 6u},   {14u, 15u, 14u, 3u, 4u, 12u, 7u},
     {14u, 15u, 14u, 4u, 3u, 24u, 7u},  {14u, 15u, 14u, 5u, 3u, 32u, 8u},  {14u, 15u, 15u, 6u, 3u, 64u, 8u},
     {14u, 15u, 15u, 7u, 3u, 256u, 8u}, {14u, 15u, 15u, 5u, 3u, 48u, 9u},  {14u, 15u, 15u, 6u, 3u, 128u, 9u},
     {14u, 15u, 15u, 7u, 3u, 256u, 9u}, {14u, 15u, 15u, 8u, 3u, 256u, 9u}, {14u, 15u, 15u, 8u, 3u, 512u, 9u},
     {14u, 15u, 15u, 9u, 3u, 512u, 9u}, {14u, 15u, 15u, 10u, 3u, 999u, 9u}}};

// The repeat offsets and the entropy tables a block leaves (ZSTD_compressedBlockState_t)
typedef struct
{
    unsigned int rep[ZSTD_REPEATS];
    ZstdLibzstdEntropy entropy;
} ZstdLibzstdBlockState;

// The state of one frame. It holds the parameters, the input, the two hash tables and the window. It also holds the
// sequences of the block, the two block states, and the output with the frame to match
typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned int window_log;
    unsigned int chain_log;
    unsigned int hash_log;
    unsigned int min_match;
    unsigned int strategy;
    unsigned long long block_size;
    unsigned int *hash_long;
    unsigned int *hash_small;
    unsigned int dict_limit;
    ZstdLibzstdSequence *sequences;
    unsigned long long sequence_count;
    unsigned long long sequence_room;
    unsigned char *literals;
    unsigned long long literal_count;
    unsigned char *codes;
    unsigned char *block;
    ZstdLibzstdBlockState *previous;
    ZstdLibzstdBlockState *next;
    unsigned int first_block;
    unsigned char *out;
    unsigned long long out_capacity;
    const unsigned char *against;
    unsigned long long against_bytes;
    unsigned long long written;
    unsigned int differs;
    unsigned int overflow;
} ZstdLibzstdFrame;

// `bytes` after the frame's bytes before them: into `out` where there is one, and against the frame to match
static void zstd_libzstd_emitted(ZstdLibzstdFrame *f, const unsigned char *bytes, unsigned long long count)
{
    if ((count == 0ULL) || (f->differs != 0u))
    {
        return;
    }
    if ((f->against != EMBED_NULL) &&
        ((f->written > f->against_bytes) || ((f->against_bytes - f->written) < count) ||
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &f->against[f->written], .other = bytes, .bytes = count) != 0)))
    {
        f->differs = 1u;
        return;
    }
    if (f->out != EMBED_NULL)
    {
        if ((f->written > f->out_capacity) || ((f->out_capacity - f->written) < count))
        {
            f->overflow = 1u;
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &f->out[f->written], .src = bytes, .bytes = count);
        }
    }
    f->written += count;
}

// `value` as `count` bytes, the low byte first, after the frame's bytes
static void zstd_libzstd_emitted_word(ZstdLibzstdFrame *f, unsigned long long value, unsigned int count)
{
    unsigned char bytes[8];
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = bytes, .val = value, .width = (mmgr_endian_width)count);
    zstd_libzstd_emitted(f, bytes, count);
}

// ZSTD_hashPtr for the short hash: the least match's bytes, 4 to 7, times libzstd's prime, the top `bits` bits
static unsigned int zstd_libzstd_hash(const unsigned char *at, unsigned int bits, unsigned int match)
{
    if (match == 4u)
    {
        const unsigned int word =
            (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_32);
        return (word * 2654435761u) >> (32u - bits);
    }
    static const unsigned long long primes[4] = {889523592379ULL, 227718039650203ULL, 58295818150454627ULL,
                                                 0xCF1BBCDCB7A56463ULL};
    const unsigned long long word = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_64);
    return (unsigned int)(((word << (64u - (8u * match))) * primes[match - 5u]) >> (64u - bits));
}

// ZSTD_count: the bytes at `a` that equal those at `b`, up to `limit`
static unsigned long long zstd_libzstd_count(const unsigned char *in, unsigned long long a, unsigned long long b,
                                             unsigned long long limit)
{
    const unsigned long long start = a;
    while (((a + 8ULL) <= limit) &&
           (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[a], .width = MMGR_ENDIAN_64) ==
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[b], .width = MMGR_ENDIAN_64)))
    {
        a += 8ULL;
        b += 8ULL;
    }
    while ((a < limit) && (in[a] == in[b]))
    {
        a += 1ULL;
        b += 1ULL;
    }
    return a - start;
}

// ZSTD_getLowestPrefixIndex: the least index a match may reach, the window back from `current`
static unsigned int zstd_libzstd_lowest(const ZstdLibzstdFrame *f, unsigned int current)
{
    const unsigned int distance = 1u << f->window_log;
    return ((current - f->dict_limit) > distance) ? (current - distance) : f->dict_limit;
}

// ZSTD_storeSeq: a sequence of `literal_length` literals from `anchor`, then a match of `match_length`
static void zstd_libzstd_stored(ZstdLibzstdFrame *f, unsigned long long literal_length, unsigned long long anchor,
                                unsigned int off_base, unsigned long long match_length)
{
    if (literal_length != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &f->literals[f->literal_count], .src = &f->in[anchor],
                   .bytes = literal_length);
    }
    f->literal_count += literal_length;
    ZstdLibzstdSequence *const one = &f->sequences[f->sequence_count];
    one->literal_length = (unsigned int)literal_length;
    one->match_base = (unsigned int)(match_length - 3ULL);
    one->off_base = off_base;
    f->sequence_count += 1ULL;
}

// ZSTD_compressBlock_doubleFast_noDict_generic: the sequences of the block from `start` of `size` bytes, its repeat
// offsets in `rep`. A long hash of 8 bytes and a short one of the least match each name the latest place of a key.
// The search tries the repeat offset, then the long match, then the short one with a long one a byte on. It steps
// faster through bytes that match nothing. The answer is the literals the block ends with
static unsigned long long zstd_libzstd_dfast(ZstdLibzstdFrame *f, unsigned int *rep, unsigned long long start,
                                             unsigned long long size)
{
    const unsigned char *const in = f->in;
    unsigned int *const hash_long = f->hash_long;
    unsigned int *const hash_small = f->hash_small;
    const unsigned int bits_long = f->hash_log;
    const unsigned int bits_small = f->chain_log;
    const unsigned int match = f->min_match;
    const unsigned long long end = start + size;
    const unsigned int prefix_index = zstd_libzstd_lowest(f, (unsigned int)end + ZSTD_LIBZSTD_START);
    const unsigned long long prefix = prefix_index - ZSTD_LIBZSTD_START;
    unsigned long long anchor = start;
    unsigned int offset_1 = rep[0];
    unsigned int offset_2 = rep[1];
    unsigned int saved_1 = 0u;
    unsigned int saved_2 = 0u;
    unsigned long long ip = start + ((start == prefix) ? 1ULL : 0ULL);
    {
        const unsigned int current = (unsigned int)ip + ZSTD_LIBZSTD_START;
        const unsigned int max_rep = current - zstd_libzstd_lowest(f, current);
        if (offset_2 > max_rep)
        {
            saved_2 = offset_2;
            offset_2 = 0u;
        }
        if (offset_1 > max_rep)
        {
            saved_1 = offset_1;
            offset_1 = 0u;
        }
    }
    while ((ip + 1ULL + ZSTD_LIBZSTD_HASH_READ) <= end)
    {
        unsigned long long step = 1ULL;
        unsigned long long next_step = ip + ZSTD_LIBZSTD_STEP_GROWTH;
        unsigned long long ip1 = ip + step;
        unsigned long long length = 0ULL;
        unsigned int offset = 0u;
        unsigned int current = 0u;
        unsigned int stored_rep = 0u;
        unsigned int found = 0u;
        unsigned int long_0 = zstd_libzstd_hash(&in[ip], bits_long, 8u);
        unsigned int index_long_0 = hash_long[long_0];
        unsigned int long_1 = 0u;
        unsigned int index_long_1 = 0u;
        unsigned int index_small = 0u;
        do
        {
            const unsigned int small = zstd_libzstd_hash(&in[ip], bits_small, match);
            index_small = hash_small[small];
            current = (unsigned int)ip + ZSTD_LIBZSTD_START;
            hash_long[long_0] = current;
            hash_small[small] = current;
            if ((offset_1 > 0u) &&
                (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[ip + 1ULL - offset_1],
                            .width = MMGR_ENDIAN_32) ==
                 EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[ip + 1ULL], .width = MMGR_ENDIAN_32)))
            {
                length = zstd_libzstd_count(in, ip + 5ULL, ip + 5ULL - offset_1, end) + 4ULL;
                ip += 1ULL;
                stored_rep = 1u;
            }
            if (stored_rep == 0u)
            {
                long_1 = zstd_libzstd_hash(&in[ip1], bits_long, 8u);
            }
            if ((stored_rep == 0u) && (index_long_0 > prefix_index))
            {
                unsigned long long candidate = index_long_0 - ZSTD_LIBZSTD_START;
                if (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[candidate], .width = MMGR_ENDIAN_64) ==
                    EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[ip], .width = MMGR_ENDIAN_64))
                {
                    length = zstd_libzstd_count(in, ip + 8ULL, candidate + 8ULL, end) + 8ULL;
                    offset = (unsigned int)(ip - candidate);
                    while ((ip > anchor) && (candidate > prefix) && (in[ip - 1ULL] == in[candidate - 1ULL]))
                    {
                        ip -= 1ULL;
                        candidate -= 1ULL;
                        length += 1ULL;
                    }
                    found = 1u;
                }
            }
            if ((stored_rep == 0u) && (found == 0u))
            {
                index_long_1 = hash_long[long_1];
            }
            if ((stored_rep == 0u) && (found == 0u) && (index_small > prefix_index))
            {
                const unsigned long long candidate = index_small - ZSTD_LIBZSTD_START;
                if (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[candidate], .width = MMGR_ENDIAN_32) ==
                    EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[ip], .width = MMGR_ENDIAN_32))
                {
                    found = 2u;
                }
            }
            if ((stored_rep == 0u) && (found == 0u))
            {
                if (ip1 >= next_step)
                {
                    step += 1ULL;
                    next_step += ZSTD_LIBZSTD_STEP_GROWTH;
                }
                ip = ip1;
                ip1 += step;
                long_0 = long_1;
                index_long_0 = index_long_1;
            }
        } while ((stored_rep == 0u) && (found == 0u) && ((ip1 + ZSTD_LIBZSTD_HASH_READ) <= end));
        if ((stored_rep == 0u) && (found == 0u))
        {
            break;
        }
        if (stored_rep != 0u)
        {
            zstd_libzstd_stored(f, ip - anchor, anchor, ZSTD_LIBZSTD_REPEAT_ONE, length);
        }
        else
        {
            if (found == 2u)
            {
                // _search_next_long: a long match a byte on wins over the short one here
                unsigned int long_next = 0u;
                if (index_long_1 > prefix_index)
                {
                    unsigned long long candidate = index_long_1 - ZSTD_LIBZSTD_START;
                    if (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[candidate], .width = MMGR_ENDIAN_64) ==
                        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[ip1], .width = MMGR_ENDIAN_64))
                    {
                        ip = ip1;
                        length = zstd_libzstd_count(in, ip + 8ULL, candidate + 8ULL, end) + 8ULL;
                        offset = (unsigned int)(ip - candidate);
                        while ((ip > anchor) && (candidate > prefix) && (in[ip - 1ULL] == in[candidate - 1ULL]))
                        {
                            ip -= 1ULL;
                            candidate -= 1ULL;
                            length += 1ULL;
                        }
                        long_next = 1u;
                    }
                }
                if (long_next == 0u)
                {
                    unsigned long long candidate = index_small - ZSTD_LIBZSTD_START;
                    length = zstd_libzstd_count(in, ip + 4ULL, candidate + 4ULL, end) + 4ULL;
                    offset = (unsigned int)(ip - candidate);
                    while ((ip > anchor) && (candidate > prefix) && (in[ip - 1ULL] == in[candidate - 1ULL]))
                    {
                        ip -= 1ULL;
                        candidate -= 1ULL;
                        length += 1ULL;
                    }
                }
            }
            offset_2 = offset_1;
            offset_1 = offset;
            // libzstd writes the long hash a byte on back only while that place stays inside the match
            if (step < 4ULL)
            {
                hash_long[long_1] = (unsigned int)ip1 + ZSTD_LIBZSTD_START;
            }
            zstd_libzstd_stored(f, ip - anchor, anchor, offset + ZSTD_REPEATS, length);
        }
        ip += length;
        anchor = ip;
        if ((ip + ZSTD_LIBZSTD_HASH_READ) <= end)
        {
            const unsigned int insert = current + 2u;
            const unsigned long long insert_at = insert - ZSTD_LIBZSTD_START;
            hash_long[zstd_libzstd_hash(&in[insert_at], bits_long, 8u)] = insert;
            hash_long[zstd_libzstd_hash(&in[ip - 2ULL], bits_long, 8u)] =
                (unsigned int)(ip - 2ULL) + ZSTD_LIBZSTD_START;
            hash_small[zstd_libzstd_hash(&in[insert_at], bits_small, match)] = insert;
            hash_small[zstd_libzstd_hash(&in[ip - 1ULL], bits_small, match)] =
                (unsigned int)(ip - 1ULL) + ZSTD_LIBZSTD_START;
            while (((ip + ZSTD_LIBZSTD_HASH_READ) <= end) && (offset_2 > 0u) &&
                   (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[ip], .width = MMGR_ENDIAN_32) ==
                    EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &in[ip - offset_2], .width = MMGR_ENDIAN_32)))
            {
                const unsigned long long repeat = zstd_libzstd_count(in, ip + 4ULL, ip + 4ULL - offset_2, end) + 4ULL;
                const unsigned int held = offset_2;
                offset_2 = offset_1;
                offset_1 = held;
                hash_small[zstd_libzstd_hash(&in[ip], bits_small, match)] = (unsigned int)ip + ZSTD_LIBZSTD_START;
                hash_long[zstd_libzstd_hash(&in[ip], bits_long, 8u)] = (unsigned int)ip + ZSTD_LIBZSTD_START;
                zstd_libzstd_stored(f, 0ULL, anchor, ZSTD_LIBZSTD_REPEAT_ONE, repeat);
                ip += repeat;
                anchor = ip;
            }
        }
    }
    // an offset that started out of the window and came back in moves the saved one down a place
    saved_2 = ((saved_1 != 0u) && (offset_1 != 0u)) ? saved_1 : saved_2;
    rep[0] = (offset_1 != 0u) ? offset_1 : saved_1;
    rep[1] = (offset_2 != 0u) ? offset_2 : saved_2;
    return end - anchor;
}

// ZSTD_isRLE
static int zstd_libzstd_one_byte(const unsigned char *bytes, unsigned long long length)
{
    for (unsigned long long at = 1ULL; at < length; at += 1ULL)
    {
        if (bytes[at] != bytes[0])
        {
            return 0;
        }
    }
    return 1;
}

// ZSTD_compressBlock_internal: the block from `start` coded into `f->block`. The answer is its coded bytes, 1 where it
// goes as one repeated byte, 0 where it goes raw, or -1 where libzstd gives an error
static long long zstd_libzstd_block_coded(ZstdLibzstdFrame *f, unsigned long long start, unsigned long long size)
{
    if (size < ZSTD_LIBZSTD_BLOCK_LEAST)
    {
        return 0LL;
    }
    f->sequence_count = 0ULL;
    f->literal_count = 0ULL;
    for (unsigned int at = 0u; at < ZSTD_REPEATS; at += 1u)
    {
        f->next->rep[at] = f->previous->rep[at];
    }
    const unsigned long long last = zstd_libzstd_dfast(f, f->next->rep, start, size);
    if (last != 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &f->literals[f->literal_count], .src = &f->in[start + size - last],
                   .bytes = last);
    }
    f->literal_count += last;
    ZstdWriter writer = {f->block, ZSTD_LIBZSTD_BLOCK_ROOM, 0ULL, 0ULL, 0u, 0};
    const unsigned int suspect =
        ((f->sequence_count == 0ULL) || ((f->literal_count / f->sequence_count) >= 20ULL)) ? 1u : 0u;
    (void)zstd_libzstd_literals_put(&writer, f->literals, f->literal_count, &f->previous->entropy, &f->next->entropy,
                                    f->strategy, suspect);
    const ZstdLibzstdSequences block = {f->sequences, f->sequence_count, f->codes, f->codes + f->sequence_room,
                                        f->codes + (2ULL * f->sequence_room)};
    const int coded = (writer.overflow != 0) ? 0
                                             : zstd_libzstd_sequences_put(&writer, &block, &f->previous->entropy,
                                                                          &f->next->entropy, f->strategy);
    if (coded < 0)
    {
        return -1LL;
    }
    // the room is more than the bytes of the block. A block that overflows it saves nothing and goes raw. libzstd
    // also sends a block raw where its room runs short
    unsigned long long bytes = ((coded == 0) || (writer.overflow != 0)) ? 0ULL : writer.written;
    if ((bytes != 0ULL) && (bytes >= (size - ((size >> 6u) + 2ULL))))
    {
        bytes = 0ULL;
    }
    // libzstd sends no first block as one repeated byte: zstd 1.4.3 and earlier read such a frame as corrupt
    if ((f->first_block == 0u) && (bytes < ZSTD_LIBZSTD_RLE_MAX) && zstd_libzstd_one_byte(&f->in[start], size))
    {
        bytes = 1ULL;
    }
    if (bytes > 1ULL)
    {
        ZstdLibzstdBlockState *const held = f->previous;
        f->previous = f->next;
        f->next = held;
    }
    return (long long)bytes;
}

// ZSTD_compress_frameChunk: every block of the input, each with its header
static int zstd_libzstd_blocks(ZstdLibzstdFrame *f)
{
    const unsigned int distance = 1u << f->window_log;
    unsigned long long start = 0ULL;
    while ((start < f->in_bytes) && (f->differs == 0u))
    {
        const unsigned long long remaining = f->in_bytes - start;
        const unsigned int last = (f->block_size >= remaining) ? 1u : 0u;
        const unsigned long long size = (remaining < f->block_size) ? remaining : f->block_size;
        // ZSTD_window_enforceMaxDist, which libzstd calls with the block's start
        const unsigned int start_index = (unsigned int)start + ZSTD_LIBZSTD_START;
        if ((start_index > distance) && (f->dict_limit < (start_index - distance)))
        {
            f->dict_limit = start_index - distance;
        }
        const long long coded = zstd_libzstd_block_coded(f, start, size);
        if (coded < 0LL)
        {
            return 0;
        }
        if (coded == 0LL)
        {
            zstd_libzstd_emitted_word(f, last + (size << 3u), 3u);
            zstd_libzstd_emitted(f, &f->in[start], size);
        }
        else if (coded == 1LL)
        {
            zstd_libzstd_emitted_word(f, last + (1ULL << 1u) + (size << 3u), 3u);
            zstd_libzstd_emitted(f, &f->in[start], 1ULL);
        }
        else
        {
            zstd_libzstd_emitted_word(f, last + (2ULL << 1u) + ((unsigned long long)coded << 3u), 3u);
            zstd_libzstd_emitted(f, f->block, (unsigned long long)coded);
        }
        f->first_block = 0u;
        start += size;
    }
    return 1;
}

// ZSTD_getCParams_internal and ZSTD_adjustCParams_internal: the row of the level for the size of the input. The
// window shrinks to the input, and the hash and chain bits to the window
static void zstd_libzstd_parameters(ZstdLibzstdFrame *f, int level)
{
    const unsigned long long size = f->in_bytes;
    const unsigned int table = ((size <= (256ULL * 1024ULL)) ? 1u : 0u) + ((size <= (128ULL * 1024ULL)) ? 1u : 0u) +
                               ((size <= (16ULL * 1024ULL)) ? 1u : 0u);
    int row = level;
    if (level == 0)
    {
        row = ZSTD_LIBZSTD_LEVEL_DEFAULT;
    }
    else if (level < 0)
    {
        row = 0;
    }
    else if (level > ZSTD_LIBZSTD_LEVEL_MAX)
    {
        row = ZSTD_LIBZSTD_LEVEL_MAX;
    }
    const unsigned short *const chosen = zstd_libzstd_levels[table][row];
    f->window_log = chosen[0];
    f->chain_log = chosen[1];
    f->hash_log = chosen[2];
    f->min_match = chosen[4];
    f->strategy = chosen[6];
    if (size <= ZSTD_LIBZSTD_WINDOW_RESIZE)
    {
        const unsigned int total = (unsigned int)size;
        const unsigned int source_log = (total < (1u << ZSTD_LIBZSTD_HASH_LOG_MIN))
                                            ? ZSTD_LIBZSTD_HASH_LOG_MIN
                                            : (zstd_high_bit((unsigned long long)(total - 1u)) + 1u);
        f->window_log = (f->window_log > source_log) ? source_log : f->window_log;
    }
    const unsigned int cycle_log = f->chain_log - ((f->strategy >= ZSTD_LIBZSTD_BTLAZY2) ? 1u : 0u);
    f->hash_log = (f->hash_log > (f->window_log + 1u)) ? (f->window_log + 1u) : f->hash_log;
    if (cycle_log > f->window_log)
    {
        f->chain_log -= cycle_log - f->window_log;
    }
    f->window_log = (f->window_log < ZSTD_LIBZSTD_WINDOW_LOG_MIN) ? ZSTD_LIBZSTD_WINDOW_LOG_MIN : f->window_log;
    const unsigned long long window = 1ULL << f->window_log;
    const unsigned long long fitted = (window < size) ? window : size;
    const unsigned long long block = (fitted == 0ULL) ? 1ULL : fitted;
    f->block_size = (block < ZSTD_BLOCK_MAXIMUM) ? block : ZSTD_BLOCK_MAXIMUM;
}

// ZSTD_writeFrameHeader: the magic number, the descriptor, and the window where the frame is not one segment. Then
// the size of the content, in the fewest bytes that libzstd takes for it
static void zstd_libzstd_header(ZstdLibzstdFrame *f, unsigned int checksum)
{
    const unsigned long long size = f->in_bytes;
    const unsigned int single = ((1ULL << f->window_log) >= size) ? 1u : 0u;
    const unsigned int size_code =
        ((size >= 256ULL) ? 1u : 0u) + ((size >= (65536ULL + 256ULL)) ? 1u : 0u) + ((size >= 0xFFFFFFFFULL) ? 1u : 0u);
    zstd_libzstd_emitted_word(f, ZSTD_FRAME_MAGIC, 4u);
    zstd_libzstd_emitted_word(f, (checksum << 2u) + (single << 5u) + (size_code << 6u), 1u);
    if (single == 0u)
    {
        zstd_libzstd_emitted_word(f, (unsigned long long)(f->window_log - ZSTD_LIBZSTD_WINDOW_LOG_MIN) << 3u, 1u);
    }
    if (size_code == 0u)
    {
        if (single != 0u)
        {
            zstd_libzstd_emitted_word(f, size, 1u);
        }
    }
    else if (size_code == 1u)
    {
        zstd_libzstd_emitted_word(f, size - 256ULL, 2u);
    }
    else if (size_code == 2u)
    {
        zstd_libzstd_emitted_word(f, size, 4u);
    }
    else
    {
        zstd_libzstd_emitted_word(f, size, 8u);
    }
}

static void zstd_libzstd_released(ZstdLibzstdFrame *f)
{
    platform_cell_released(f->next, platform_place_g_program_owner);
    platform_cell_released(f->previous, platform_place_g_program_owner);
    platform_cell_released(f->block, platform_place_g_program_owner);
    platform_cell_released(f->codes, platform_place_g_program_owner);
    platform_cell_released(f->literals, platform_place_g_program_owner);
    platform_cell_released(f->sequences, platform_place_g_program_owner);
    platform_cell_released(f->hash_small, platform_place_g_program_owner);
    platform_cell_released(f->hash_long, platform_place_g_program_owner);
}

// The cells of the frame: the hash tables, empty, and the room of the sequences, literals, codes and coded bytes of a
// block. Then the two block states, the first as ZSTD_reset_compressedBlockState leaves it. 0 where the pool has no
// room
static int zstd_libzstd_begun(ZstdLibzstdFrame *f)
{
    f->sequence_room = (f->block_size / 4ULL) + 1ULL;
    // the frame's tables end with the encode that begins them: cells of the temporary tier
    f->hash_long = (unsigned int *)platform_cell_cleared(1ULL << f->hash_log, EMBED_SIZEOF(unsigned int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    f->hash_small = (unsigned int *)platform_cell_cleared(1ULL << f->chain_log, EMBED_SIZEOF(unsigned int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    f->sequences = (ZstdLibzstdSequence *)platform_cell_taken(f->sequence_room * EMBED_SIZEOF(ZstdLibzstdSequence),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    f->literals =
        (unsigned char *)platform_cell_taken(f->block_size, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    f->codes = (unsigned char *)platform_cell_taken(3ULL * f->sequence_room, platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY);
    f->block = (unsigned char *)platform_cell_taken(ZSTD_LIBZSTD_BLOCK_ROOM, platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY);
    f->previous = (ZstdLibzstdBlockState *)platform_cell_cleared(
        1u, EMBED_SIZEOF(ZstdLibzstdBlockState), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    f->next = (ZstdLibzstdBlockState *)platform_cell_cleared(1u, EMBED_SIZEOF(ZstdLibzstdBlockState),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((f->hash_long == EMBED_NULL) || (f->hash_small == EMBED_NULL) || (f->sequences == EMBED_NULL) ||
        (f->literals == EMBED_NULL) || (f->codes == EMBED_NULL) || (f->block == EMBED_NULL) ||
        (f->previous == EMBED_NULL) || (f->next == EMBED_NULL))
    {
        return 0;
    }
    f->previous->rep[0] = ZSTD_LIBZSTD_REPEAT_ONE;
    f->previous->rep[1] = ZSTD_LIBZSTD_REPEAT_TWO;
    f->previous->rep[2] = ZSTD_LIBZSTD_REPEAT_THREE;
    f->dict_limit = ZSTD_LIBZSTD_START;
    f->first_block = 1u;
    return 1;
}

long long zstd_libzstd_encode(const ZstdLibzstdRequest *request)
{
    if ((request == EMBED_NULL) || ((request->in == EMBED_NULL) && (request->in_bytes != 0ULL)) ||
        ((request->out == EMBED_NULL) && (request->against == EMBED_NULL)) ||
        (request->in_bytes > ZSTD_LIBZSTD_INPUT_MAX) || (request->recipe.level < ZSTD_LIBZSTD_LEVEL_MIN) ||
        (request->recipe.checksum > 1u))
    {
        return ENGINE_BYTES_ERROR;
    }
    ZstdLibzstdFrame f;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &f, .bytes = EMBED_SIZEOF(f), .val = 0);
    f.in = request->in;
    f.in_bytes = request->in_bytes;
    f.out = request->out;
    f.out_capacity = request->out_capacity;
    f.against = request->against;
    f.against_bytes = request->against_bytes;
    zstd_libzstd_parameters(&f, request->recipe.level);
    if (f.strategy != ZSTD_LIBZSTD_DFAST)
    {
        return ENGINE_BYTES_ERROR;
    }
    if (!zstd_libzstd_begun(&f))
    {
        zstd_libzstd_released(&f);
        return ENGINE_BYTES_ERROR;
    }
    zstd_libzstd_header(&f, request->recipe.checksum);
    const int whole = zstd_libzstd_blocks(&f);
    if (whole && (f.in_bytes == 0ULL))
    {
        // ZSTD_writeEpilogue: an empty input ends on an empty raw block, the last
        zstd_libzstd_emitted_word(&f, 1ULL, 3u);
    }
    if (whole && (request->recipe.checksum != 0u))
    {
        zstd_libzstd_emitted_word(&f, zstd_xxh64(f.in, f.in_bytes) & 0xFFFFFFFFULL, 4u);
    }
    zstd_libzstd_released(&f);
    if (f.differs != 0u)
    {
        return ZSTD_LIBZSTD_DIFFERS;
    }
    return (!whole || (f.overflow != 0u)) ? ENGINE_BYTES_ERROR : (long long)f.written;
}

// A frame coded a piece at a time. The frame's input is the window `held`, which holds the bytes of the input from
// `base`, `kept` of them. `next` is the place in the window of the next block to code, and `total` is the input's
// bytes in all. The frame's indexes count from the window's first byte, as the search keeps them for the input whole
typedef struct
{
    ZstdLibzstdFrame f;
    unsigned char *held;
    unsigned long long capacity;
    unsigned long long kept;
    unsigned long long base;
    unsigned long long next;
    unsigned long long total;
    int failed;
} ZstdLibzstdStreamState;

// Every block whose bytes the window holds whole, coded as zstd_libzstd_blocks codes it
static void zstd_libzstd_stream_blocks(ZstdLibzstdStreamState *s)
{
    ZstdLibzstdFrame *const f = &s->f;
    const unsigned int distance = 1u << f->window_log;
    while ((s->failed == 0) && ((s->base + s->next) < s->total))
    {
        const unsigned long long remaining = s->total - (s->base + s->next);
        const unsigned int last = (f->block_size >= remaining) ? 1u : 0u;
        const unsigned long long size = (remaining < f->block_size) ? remaining : f->block_size;
        if ((s->kept - s->next) < size)
        {
            return;
        }
        const unsigned long long start = s->next;
        const unsigned int start_index = (unsigned int)start + ZSTD_LIBZSTD_START;
        if ((start_index > distance) && (f->dict_limit < (start_index - distance)))
        {
            f->dict_limit = start_index - distance;
        }
        const long long coded = zstd_libzstd_block_coded(f, start, size);
        if (coded < 0LL)
        {
            s->failed = 1;
            return;
        }
        if (coded == 0LL)
        {
            zstd_libzstd_emitted_word(f, last + (size << 3u), 3u);
            zstd_libzstd_emitted(f, &f->in[start], size);
        }
        else if (coded == 1LL)
        {
            zstd_libzstd_emitted_word(f, last + (1ULL << 1u) + (size << 3u), 3u);
            zstd_libzstd_emitted(f, &f->in[start], 1ULL);
        }
        else
        {
            zstd_libzstd_emitted_word(f, last + (2ULL << 1u) + ((unsigned long long)coded << 3u), 3u);
            zstd_libzstd_emitted(f, f->block, (unsigned long long)coded);
        }
        f->first_block = 0u;
        s->next += size;
    }
}

// The window moved down past the bytes below the floor of the search, `dict_limit`. Each index of the hash tables and
// the floor move down by the same count. Each test of the search between two indexes thus gives what it gave. An
// index below the bytes that move out names no byte the search may reach, and it goes to 0, the empty index
static void zstd_libzstd_stream_slid(ZstdLibzstdStreamState *s)
{
    ZstdLibzstdFrame *const f = &s->f;
    const unsigned int move = f->dict_limit - ZSTD_LIBZSTD_START;
    if (move == 0u)
    {
        return;
    }
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = s->held, .src = &s->held[move],
               .bytes = (embed_word)(s->kept - move));
    s->kept -= move;
    s->next -= move;
    s->base += move;
    f->dict_limit -= move;
    const unsigned long long longs = 1ULL << f->hash_log;
    const unsigned long long smalls = 1ULL << f->chain_log;
    const unsigned int floor = move + ZSTD_LIBZSTD_START;
    for (unsigned long long at = 0ULL; at < longs; at += 1ULL)
    {
        f->hash_long[at] = (f->hash_long[at] >= floor) ? (f->hash_long[at] - move) : 0u;
    }
    for (unsigned long long at = 0ULL; at < smalls; at += 1ULL)
    {
        f->hash_small[at] = (f->hash_small[at] >= floor) ? (f->hash_small[at] - move) : 0u;
    }
}

long zstd_libzstd_stream_begun(ZstdLibzstdStream *stream, unsigned long long in_bytes, ZstdLibzstdRecipe recipe,
                               unsigned char *out, unsigned long long out_capacity)
{
    if ((stream == EMBED_NULL) || (out == EMBED_NULL) || (in_bytes > ZSTD_LIBZSTD_INPUT_MAX) ||
        (recipe.level < ZSTD_LIBZSTD_LEVEL_MIN) || (recipe.checksum != 0u))
    {
        return -1L;
    }
    stream->state = EMBED_NULL;
    // The state lasts past this call until zstd_libzstd_stream_released. No call below the caller holds that life: the
    // persistent tier
    ZstdLibzstdStreamState *const s = (ZstdLibzstdStreamState *)platform_cell_cleared(
        1u, EMBED_SIZEOF(ZstdLibzstdStreamState), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (s == EMBED_NULL)
    {
        return -1L;
    }
    stream->state = s;
    ZstdLibzstdFrame *const f = &s->f;
    f->in_bytes = in_bytes;
    f->out = out;
    f->out_capacity = out_capacity;
    zstd_libzstd_parameters(f, recipe.level);
    // The window keeps the bytes that a block's search may reach. Eight blocks more take the input as it comes, and so
    // the window moves once in eight blocks at most
    s->capacity = (1ULL << f->window_log) + (8ULL * f->block_size);
    s->total = in_bytes;
    s->held = (f->strategy == ZSTD_LIBZSTD_DFAST)
                  ? (unsigned char *)platform_cell_taken((embed_word)s->capacity, platform_place_g_program_owner,
                                                         PLATFORM_TIER_PERSISTENT)
                  : EMBED_NULL;
    f->in = s->held;
    if ((s->held == EMBED_NULL) || !zstd_libzstd_begun(f))
    {
        zstd_libzstd_stream_released(stream);
        return -1L;
    }
    zstd_libzstd_header(f, 0u);
    return 0L;
}

long zstd_libzstd_stream_put(ZstdLibzstdStream *stream, const unsigned char *bytes, unsigned long long count)
{
    ZstdLibzstdStreamState *const s = (stream != EMBED_NULL) ? (ZstdLibzstdStreamState *)stream->state : EMBED_NULL;
    if ((s == EMBED_NULL) || (s->failed != 0) || ((bytes == EMBED_NULL) && (count != 0ULL)) ||
        (count > (s->total - (s->base + s->kept))))
    {
        return -1L;
    }
    unsigned long long done = 0ULL;
    while ((done < count) && (s->failed == 0))
    {
        if (s->kept == s->capacity)
        {
            zstd_libzstd_stream_slid(s);
        }
        const unsigned long long room = s->capacity - s->kept;
        if (room == 0ULL)
        {
            s->failed = 1;
            break;
        }
        const unsigned long long taken = ((count - done) < room) ? (count - done) : room;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s->held[s->kept], .src = &bytes[done], .bytes = (embed_word)taken);
        s->kept += taken;
        done += taken;
        zstd_libzstd_stream_blocks(s);
    }
    return (s->failed == 0) ? 0L : -1L;
}

long long zstd_libzstd_stream_ended(ZstdLibzstdStream *stream)
{
    ZstdLibzstdStreamState *const s = (stream != EMBED_NULL) ? (ZstdLibzstdStreamState *)stream->state : EMBED_NULL;
    if (s == EMBED_NULL)
    {
        return ENGINE_BYTES_ERROR;
    }
    zstd_libzstd_stream_blocks(s);
    const int whole = (s->failed == 0) && ((s->base + s->next) == s->total);
    if (whole && (s->total == 0ULL))
    {
        // ZSTD_writeEpilogue: an empty input ends on an empty raw block, the last
        zstd_libzstd_emitted_word(&s->f, 1ULL, 3u);
    }
    const long long written = (whole && (s->f.overflow == 0u)) ? (long long)s->f.written : ENGINE_BYTES_ERROR;
    zstd_libzstd_stream_released(stream);
    return written;
}

unsigned long long zstd_libzstd_window(unsigned long long in_bytes, int level)
{
    ZstdLibzstdFrame f;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &f, .bytes = EMBED_SIZEOF(f), .val = 0);
    f.in_bytes = in_bytes;
    zstd_libzstd_parameters(&f, level);
    return 1ULL << f.window_log;
}

unsigned long long zstd_libzstd_stream_held(unsigned long long in_bytes, int level)
{
    // the cells of zstd_libzstd_stream_begun and zstd_libzstd_begun, each at the size that they take
    ZstdLibzstdFrame f;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &f, .bytes = EMBED_SIZEOF(f), .val = 0);
    f.in_bytes = in_bytes;
    zstd_libzstd_parameters(&f, level);
    const unsigned long long room = (f.block_size / 4ULL) + 1ULL;
    return EMBED_SIZEOF(ZstdLibzstdStreamState) + (1ULL << f.window_log) + (8ULL * f.block_size) +
           ((1ULL << f.hash_log) * EMBED_SIZEOF(unsigned int)) + ((1ULL << f.chain_log) * EMBED_SIZEOF(unsigned int)) +
           (room * EMBED_SIZEOF(ZstdLibzstdSequence)) + f.block_size + (3ULL * room) + ZSTD_LIBZSTD_BLOCK_ROOM +
           (2ULL * EMBED_SIZEOF(ZstdLibzstdBlockState));
}

void zstd_libzstd_stream_released(ZstdLibzstdStream *stream)
{
    ZstdLibzstdStreamState *const s = (stream != EMBED_NULL) ? (ZstdLibzstdStreamState *)stream->state : EMBED_NULL;
    if (s == EMBED_NULL)
    {
        return;
    }
    zstd_libzstd_released(&s->f);
    platform_cell_released(s->held, platform_place_g_program_owner);
    platform_cell_released(s, platform_place_g_program_owner);
    stream->state = EMBED_NULL;
}
