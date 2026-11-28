// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// What the zstd_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef ZSTD_INTERNAL_H
#define ZSTD_INTERNAL_H

#include "zstd.h"

#include <stdlib.h>

#define ZSTD_FRAME_MAGIC 0xFD2FB528ULL
#define ZSTD_SKIPPABLE_MAGIC 0x184D2A50ULL
#define ZSTD_SKIPPABLE_MASK 0xFFFFFFF0ULL
#define ZSTD_BLOCK_MAXIMUM 131072ULL
#define ZSTD_RESULT_MAXIMUM 0x7FFFFFFFFFFFFFFFULL
#define ZSTD_REPEATS 3u
#define ZSTD_HUFFMAN_BITS_MAXIMUM 11u
#define ZSTD_HUFFMAN_CELLS 2048u
#define ZSTD_HUFFMAN_WEIGHTS 256u
#define ZSTD_HUFFMAN_DESCRIBED_MAXIMUM 255u
#define ZSTD_WEIGHT_ACCURACY_MAXIMUM 6u
#define ZSTD_WEIGHT_SYMBOLS 12u
#define ZSTD_FSE_ACCURACY_MAXIMUM 9u
#define ZSTD_FSE_CELLS 512u
#define ZSTD_FSE_SYMBOLS 64u
#define ZSTD_LITERAL_LENGTH_SYMBOLS 36u
#define ZSTD_MATCH_LENGTH_SYMBOLS 53u
#define ZSTD_OFFSET_SYMBOLS 32u
#define ZSTD_OFFSET_PREDEFINED_SYMBOLS 29u
#define ZSTD_XXH64_PRIME_ONE 0x9E3779B185EBCA87ULL
#define ZSTD_XXH64_PRIME_TWO 0xC2B2AE3D27D4EB4FULL
#define ZSTD_XXH64_PRIME_THREE 0x165667B19E3779F9ULL
#define ZSTD_XXH64_PRIME_FOUR 0x85EBCA77C2B2AE63ULL
#define ZSTD_XXH64_PRIME_FIVE 0x27D4EB2F165667C5ULL

// the predefined distributions of the literal lengths, the match lengths and the offsets (RFC 8878, 3.1.1.3.2.2)
static const long zstd_literal_length_predefined[ZSTD_LITERAL_LENGTH_SYMBOLS] = {
    4L, 3L, 2L, 2L, 2L, 2L, 2L, 2L, 2L, 2L, 2L, 2L, 2L, 1L, 1L,  1L,  2L,  2L,
    2L, 2L, 2L, 2L, 2L, 2L, 2L, 3L, 2L, 1L, 1L, 1L, 1L, 1L, -1L, -1L, -1L, -1L};

static const long zstd_match_length_predefined[ZSTD_MATCH_LENGTH_SYMBOLS] = {
    1L, 4L, 3L, 2L, 2L, 2L, 2L, 2L, 2L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L,  1L,  1L,  1L,  1L,  1L,  1L, 1L,
    1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, 1L, -1L, -1L, -1L, -1L, -1L, -1L, -1L};

static const long zstd_offset_predefined[ZSTD_OFFSET_PREDEFINED_SYMBOLS] = {1L, 1L, 1L, 1L, 1L,  1L,  2L,  2L,  2L, 1L,
                                                                            1L, 1L, 1L, 1L, 1L,  1L,  1L,  1L,  1L, 1L,
                                                                            1L, 1L, 1L, 1L, -1L, -1L, -1L, -1L, -1L};

// the baseline and the extra bits of each code of the literal lengths and of the match lengths (RFC 8878, 3.1.1.3.2.1.1)
static const unsigned int zstd_literal_length_baselines[ZSTD_LITERAL_LENGTH_SYMBOLS] = {
    0u,  1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,   9u,   10u,  11u,   12u,   13u,   14u,   15u,    16u,    18u,
    20u, 22u, 24u, 28u, 32u, 40u, 48u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u, 32768u, 65536u};

static const unsigned int zstd_literal_length_extra[ZSTD_LITERAL_LENGTH_SYMBOLS] = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,  0u,  0u,  0u,  0u,  1u,  1u,
    1u, 1u, 2u, 2u, 3u, 3u, 4u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u};

static const unsigned int zstd_match_length_baselines[ZSTD_MATCH_LENGTH_SYMBOLS] = {
    3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u,  11u,  12u,  13u,   14u,   15u,   16u,   17u,    18u,    19u,   20u,
    21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u,  29u,  30u,  31u,   32u,   33u,   34u,   35u,    37u,    39u,   41u,
    43u, 47u, 51u, 59u, 67u, 83u, 99u, 131u, 259u, 515u, 1027u, 2051u, 4099u, 8195u, 16387u, 32771u, 65539u};

static const unsigned int zstd_match_length_extra[ZSTD_MATCH_LENGTH_SYMBOLS] = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u,
    0u, 0u, 0u, 0u, 0u, 1u, 1u, 1u, 1u, 2u, 2u, 3u, 3u, 4u, 4u, 5u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u};

typedef struct
{
    const unsigned char *bytes;
    unsigned long long length;
} ZstdSpan;

typedef struct
{
    const unsigned char *bytes;
    unsigned long long length;
    unsigned long long position;
} ZstdForwardStream;

typedef struct
{
    const unsigned char *bytes;
    unsigned long long length;
    long long position;
} ZstdBackwardStream;

typedef struct
{
    unsigned short baseline;
    unsigned char symbol;
    unsigned char bits;
} ZstdFseCell;

typedef struct
{
    ZstdFseCell cells[ZSTD_FSE_CELLS];
    unsigned int accuracy;
    int ready;
} ZstdFseTable;

typedef struct
{
    const long *predefined;
    unsigned int predefined_symbols;
    unsigned int predefined_accuracy;
    unsigned int symbols;
    unsigned int accuracy;
} ZstdTableType;

typedef struct
{
    unsigned char symbol;
    unsigned char bits;
} ZstdHuffmanCell;

typedef struct
{
    unsigned char literal_buffer[ZSTD_BLOCK_MAXIMUM];
    ZstdHuffmanCell huffman[ZSTD_HUFFMAN_CELLS];
    unsigned int huffman_bits;
    int huffman_ready;
    ZstdFseTable literal_lengths;
    ZstdFseTable match_lengths;
    ZstdFseTable offsets;
    unsigned long long repeat[ZSTD_REPEATS];
    const unsigned char *literals;
    unsigned long long literal_count;
    unsigned long long literals_used;
    unsigned char *out;
    unsigned long long out_capacity;
    unsigned long long written;
    unsigned long long frame_start;
    unsigned long long block_start;
    unsigned long long window;
    unsigned long long block_max;
} ZstdDecoder;

unsigned long long zstd_little_endian(const unsigned char *bytes, unsigned int count);

void zstd_advance(ZstdSpan *span, unsigned long long count);

unsigned int zstd_high_bit(unsigned long long value);

int zstd_backward_open(ZstdBackwardStream *stream, const unsigned char *bytes, unsigned long long length);

unsigned long long zstd_backward_peek(const ZstdBackwardStream *stream, unsigned int count);

unsigned long long zstd_backward_read(ZstdBackwardStream *stream, unsigned int count);

int zstd_fse_describe(ZstdSpan *input, const ZstdTableType *type, long *counts, unsigned int *accuracy);

int zstd_fse_build(ZstdFseTable *table, const long *counts, unsigned int symbols, unsigned int accuracy);

int zstd_weights_decode(const ZstdFseTable *table, const ZstdSpan *payload, unsigned char *weights,
                        unsigned int *described);

int zstd_literals(ZstdDecoder *decoder, ZstdSpan *input);

int zstd_table_prepare(ZstdSpan *input, unsigned int mode, const ZstdTableType *type, ZstdFseTable *table);

int zstd_output_fits(const ZstdDecoder *decoder, unsigned long long length);

int zstd_literal_copy(ZstdDecoder *decoder, unsigned long long length);

int zstd_match_copy(ZstdDecoder *decoder, unsigned long long offset, unsigned long long length);

int zstd_offset_resolve(ZstdDecoder *decoder, unsigned long long offset_value, unsigned long long literal_length,
                        unsigned long long *offset);

#endif
