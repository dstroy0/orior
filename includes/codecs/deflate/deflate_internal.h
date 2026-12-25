// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the deflate_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef DEFLATE_INTERNAL_H
#define DEFLATE_INTERNAL_H

#include "deflate.h"
#include "mmgr.h"

#define DEFLATE_WINDOW 32768ULL
#define DEFLATE_MATCH_FLOOR 3ULL
#define DEFLATE_MATCH_CEILING 258ULL
#define DEFLATE_STORED_CEILING 65535ULL
#define DEFLATE_STORED_FRAME 5ULL
// the chains of the matcher at most, whose heads stay in the cache of a processor
#define DEFLATE_KEYS (1ULL << 16u)
// The bytes of the word that the matcher reads at a place, which is its key
#define DEFLATE_WORD_BYTES 4ULL
// The roots of the keys of three bytes. Each has the nearest place alone, for a match shorter than a word
#define DEFLATE_SHORT_BITS 15u
// The shortest match that a block keeps is DEFLATE_MATCH_FLOOR or DEFLATE_LEAST_LONG bytes. The block takes the one
// that gives it fewer bits
#define DEFLATE_LEAST_LONG 5u
// A token whose match gave way to its bytes. The mark joins its length, and the bytes come from the input
#define DEFLATE_PLAIN 0x8000u
// The bounds of a find. It reads the places of a chain that its level gives at most. After a match of
// DEFLATE_MATCH_GOOD bytes, the next find reads a quarter of them. A match of DEFLATE_MATCH_LAZY bytes needs no next
// find
#define DEFLATE_MATCH_GOOD 8ULL
#define DEFLATE_MATCH_LAZY 64ULL
// the tokens of a block at most
#define DEFLATE_BLOCK_TOKENS 65536ULL
// The bytes of a part of an input, a whole count of stored blocks. The sum of the bounds of the parts is thus the bound
// of the input. Then come the parts of an input at most, and the threads that take them at most
#define DEFLATE_PART_BYTES (32ULL * DEFLATE_STORED_CEILING)
#define DEFLATE_PARTS_CEILING 2049u
#define DEFLATE_WORKERS 8u
// the most bytes of an input, whose places plus 1 fit the 32 bits of a link
#define DEFLATE_INPUT_CEILING 0xFFFFFFFEULL
// the multiplier of the hash of a key: 2^32 over the golden ratio, odd
#define DEFLATE_KEY_MULTIPLIER 2654435761ULL
#define DEFLATE_LITERAL_CODES 286u
#define DEFLATE_DISTANCE_CODES 30u
#define DEFLATE_CODE_LENGTH_CODES 19u
#define DEFLATE_END_OF_BLOCK 256u
#define DEFLATE_CODE_BITS 15u
#define DEFLATE_CODE_LENGTH_BITS 7u
#define DEFLATE_LENGTH_CODES 29u

typedef struct
{
    unsigned short length;
    unsigned short value;
} DeflateToken;

// the tokens of a block and their count
typedef struct
{
    DeflateToken *tokens;
    unsigned long long count;
} DeflateTokens;

typedef struct
{
    unsigned int weight;
    unsigned int leaf;
    unsigned int left;
    unsigned int right;
} DeflateNode;

// The matcher of one input. `heads` holds the nearest place of each key, plus 1, and 0 for none. `chain` holds a ring
// of DEFLATE_WINDOW links, each the place before with the same key, plus 1. `shorts` holds the nearest place of each
// key of three bytes, plus 1.
//
// A find reads `places` places of a chain at most. `ahead` is the place plus 1 of the last find, and `ahead_length` and
// `ahead_distance` are its answer. The caller sets `ahead` to 0
typedef struct
{
    const unsigned char *in;
    unsigned long long in_bytes;
    embed_u32 *heads;
    embed_u32 *chain;
    embed_u32 *shorts;
    unsigned int key_bits;
    unsigned int places;
    unsigned long long ahead;
    unsigned long long ahead_length;
    unsigned long long ahead_distance;
} DeflateMatcher;

// The codes of the lengths and of the distances, which a call fills once. A length less DEFLATE_MATCH_FLOOR is a place
// of `length`. A distance less 1 is a place of `near` below 256. From there, `far` has a place for each 128 of them
typedef struct
{
    unsigned char length[256];
    unsigned char near[256];
    unsigned char far[256];
} DeflateCodes;

// The writer of a stream. `bits` holds the last `count` bits, fewer than 8 between two puts
typedef struct
{
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long written;
    unsigned long long bits;
    unsigned int count;
    int overflow;
} DeflateWriter;

// the count of each code of a block, the literals and the lengths first, then the distances
typedef struct
{
    unsigned long long literal[DEFLATE_LITERAL_CODES];
    unsigned long long distance[DEFLATE_DISTANCE_CODES];
} DeflateCounts;

typedef struct
{
    unsigned char lengths[DEFLATE_LITERAL_CODES + DEFLATE_DISTANCE_CODES];
    unsigned int codes[DEFLATE_LITERAL_CODES + DEFLATE_DISTANCE_CODES];
    unsigned char code_length_lengths[DEFLATE_CODE_LENGTH_CODES];
    unsigned int code_length_codes[DEFLATE_CODE_LENGTH_CODES];
    unsigned char run_symbols[DEFLATE_LITERAL_CODES + DEFLATE_DISTANCE_CODES];
    unsigned char run_extras[DEFLATE_LITERAL_CODES + DEFLATE_DISTANCE_CODES];
    unsigned int run_count;
    unsigned int literal_count;
    unsigned int distance_count;
    unsigned int code_length_count;
} DeflateTrees;

static const unsigned short deflate_length_base[DEFLATE_LENGTH_CODES] = {
    3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u,  13u,  15u,  17u,  19u,  23u, 27u,
    31u, 35u, 43u, 51u, 59u, 67u, 83u, 99u, 115u, 131u, 163u, 195u, 227u, 258u};

static const unsigned short deflate_distance_base[DEFLATE_DISTANCE_CODES] = {
    1u,   2u,   3u,   4u,   5u,   7u,    9u,    13u,   17u,   25u,   33u,   49u,   65u,    97u,    129u,
    193u, 257u, 385u, 513u, 769u, 1025u, 1537u, 2049u, 3073u, 4097u, 6145u, 8193u, 12289u, 16385u, 24577u};

// The room of deflate_lengths. The nodes are the leaves and the packages of each level. The weights of a block are its
// tokens, and the sums of all its levels fit 32 bits
#define DEFLATE_LENGTHS_LIST (2u * DEFLATE_LITERAL_CODES)
typedef struct
{
    DeflateNode nodes[DEFLATE_CODE_BITS * DEFLATE_LENGTHS_LIST];
    unsigned int leaves[DEFLATE_LITERAL_CODES];
    unsigned int list[DEFLATE_LENGTHS_LIST];
    unsigned int next[DEFLATE_LENGTHS_LIST];
} DeflateLengthsRoom;

// What one worker of the encoder uses, whole in one cell of the temporary tier. The worker takes the cell before its
// first part and gives it back after its last, and each call below borrows its part of it.
//
// First come the tables of the matcher. Then come the tokens of the parse of a block, and those of its long matches. A
// short match is at most DEFLATE_LEAST_LONG - 1 bytes, each a token there. The codes are those of each parse, then the
// fixed ones. Last comes the window before a part with the part
typedef struct
{
    embed_u32 heads[DEFLATE_KEYS];
    embed_u32 chain[DEFLATE_WINDOW];
    embed_u32 shorts[1u << DEFLATE_SHORT_BITS];
    DeflateToken tokens[DEFLATE_BLOCK_TOKENS * DEFLATE_LEAST_LONG];
    DeflateTrees trees[3];
    DeflateCounts counts[2];
    DeflateLengthsRoom lengths;
    unsigned char in[DEFLATE_WINDOW + DEFLATE_PART_BYTES];
} DeflateRoom;

void deflate_codes_filled(DeflateCodes *codes);

// The code of a distance. It reads both tables, and no branch picks between them
EMBED_INLINE unsigned int deflate_distance_code(const DeflateCodes *codes, unsigned int distance)
{
    const unsigned int over = distance - 1u;
    const unsigned int near = codes->near[over & 255u];
    const unsigned int far = codes->far[over >> 7u];
    return (over < 256u) ? near : far;
}

// The places of the window before `at` put into their chains, for a parse that starts there
void deflate_primed(DeflateMatcher *matcher, unsigned long long at);

// The tokens of the input from the byte at `*at`, at max `room` of them into `tokens`. `*at` takes the byte after the
// last token. The parts of an input give the tokens of the whole, in turn. The answer is the count of tokens
unsigned long long deflate_parse_part(DeflateMatcher *matcher, unsigned long long *at, DeflateToken *tokens,
                                      unsigned long long room);

// The lengths of the codes of `count` symbols from their frequencies, `limit` bits at most, by the package merge. It
// works in the room of the caller [BORROWS]
void deflate_lengths(const unsigned long long *frequency, unsigned int count, unsigned int limit,
                     unsigned char *lengths, DeflateLengthsRoom *room);

void deflate_codes(const unsigned char *lengths, unsigned int count, unsigned int *codes);

// The tokens of the block at `start` with no match shorter than DEFLATE_LEAST_LONG, put after the DEFLATE_BLOCK_TOKENS
// places of `tokens` (deflate_blocks.c)
DeflateTokens deflate_rejoined(const DeflateMatcher *matcher, unsigned long long start, DeflateToken *tokens,
                               unsigned long long count);

// the fixed codes of the format
void deflate_fixed_trees(DeflateTrees *fixed);

// The block of the bytes of `part`, from the one of its two parses that takes fewer bits. `last` is 1 for the last
// block
void deflate_block_written(DeflateWriter *writer, const DeflateTokens *parses, const EngineBytesRequest *part,
                           const DeflateCodes *codes, DeflateRoom *room, unsigned int last);

// The `in_bytes` bytes at `in` as stored blocks. No bytes give one empty block. `last` is 1 for the last block
void deflate_write_stored(DeflateWriter *writer, const unsigned char *in, unsigned long long in_bytes,
                          unsigned int last);

// zeros up to the next whole byte
void deflate_align(DeflateWriter *writer);

#endif
