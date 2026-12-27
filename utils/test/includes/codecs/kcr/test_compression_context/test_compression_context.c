// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_compression_context.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// src/cu/engine/analysis/compression/compression_context.c
#include "includes/codecs/kcr/compression.h"
#include "includes/codecs/kcr/kcr_strip.h"
#include "includes/file_defs/kcr/kcr_codec.h"
#include "src/cu/engine/analysis/tower/tower.h"
#include "unity.h"

#define CONTEXT_CODE_LANES 4096u

// A lattice whose finest floor holds 65,536 values or more, and so codes in strips: 300 x 300 leaves 67,500 values
// on the finest floor
#define CONTEXT_STRIP_SIDE 300u
#define CONTEXT_STRIP_LANES (CONTEXT_STRIP_SIDE * CONTEXT_STRIP_SIDE)

static int s_original[CONTEXT_CODE_LANES];
static int s_coefficients[CONTEXT_CODE_LANES];
static int s_decoded[CONTEXT_CODE_LANES];
// the tower's scratch: tower_host_scratch_ints gives at most two ints a lane
static int s_scratch[2u * CONTEXT_CODE_LANES];
static unsigned char s_bytes[CONTEXT_CODE_LANES * 8u];
static KcrModel s_model;
static KcrApm s_apm;
static int s_strip_original[CONTEXT_STRIP_LANES];
static int s_strip_coefficients[CONTEXT_STRIP_LANES];
static int s_strip_decoded[CONTEXT_STRIP_LANES];
static int s_strip_scratch[2u * CONTEXT_STRIP_LANES];
static unsigned long long s_state;
static EngineError s_error;
// the cells of each encode's answer, which tearDown gives back
static CompressionCells s_cells;
static CompressionCells s_other_cells;

void setUp(void)
{
    s_state = 0x9E3779B97F4A7C15ULL;
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_error); at += 1u)
    {
        ((unsigned char *)&s_error)[at] = 0u;
    }
}

void tearDown(void)
{
    compression_cells_release(&s_cells);
    compression_cells_release(&s_other_cells);
}

// a value in [-span, span] from xorshift64, the same draw on every run
static int context_code_draw(long long span)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return (int)((long long)(s_state % (2ULL * (unsigned long long)span + 1ULL)) - span);
}

// The lattice of `extent` drawn in [-span, span], lifted by the host's tower, coded, decoded and lowered. The stream's
// bits into `bits` and its chunks into `chunks`
static void context_code_round_trip(const unsigned long long extent[4], long long span, unsigned long long *bits,
                                    unsigned long long *chunks)
{
    const unsigned int count = (unsigned int)(extent[0] * extent[1] * extent[2] * extent[3]);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_original[at] = context_code_draw(span);
        s_coefficients[at] = s_original[at];
    }
    unsigned int floors = 0u;
    TEST_ASSERT_TRUE(tower_host_scratch_ints(extent) <= (EMBED_SIZEOF(s_scratch) / EMBED_SIZEOF(s_scratch[0])));
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift(extent, s_coefficients, s_scratch, &floors));
    const unsigned long long *offsets = 0;
    const unsigned int *stream = 0;
    const CompressionContextEncodeRequest code = {
        s_coefficients, {extent[0], extent[1], extent[2], extent[3]}, chunks, bits, &offsets, &stream, &s_error, 1u,
        &s_cells};
    TEST_ASSERT_EQUAL_INT64(0L, compression_context_encode(&code));
    TEST_ASSERT_EQUAL_UINT64(0ULL, *bits % 8ULL);
    TEST_ASSERT_EQUAL_UINT64((*bits + COMPRESSION_CONTEXT_CHUNK_BITS - 1ULL) / COMPRESSION_CONTEXT_CHUNK_BITS, *chunks);
    for (unsigned long long chunk = 0ULL; chunk < *chunks; chunk += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT64(chunk * COMPRESSION_CONTEXT_CHUNK_BITS, offsets[chunk]);
    }
    const CompressionContextDecodeRequest back = {stream,    *bits,    {extent[0], extent[1], extent[2], extent[3]},
                                                  s_decoded, &s_error, 1u};
    TEST_ASSERT_EQUAL_INT64(0L, compression_context_decode(&back));
    TEST_ASSERT_EQUAL_INT_ARRAY(s_coefficients, s_decoded, count);
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lower(extent, s_decoded, s_scratch));
    TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_decoded, count);
}

// A lattice of four axes codes and reads back, its coefficients and its samples, and its chunks are spans of the stream
void test_compression_context_encode_reads_back_a_lattice_of_four_axes(void)
{
    const unsigned long long extent[4] = {2ULL, 3ULL, 16ULL, 40ULL};
    unsigned long long bits = 0ULL;
    unsigned long long chunks = 0ULL;
    context_code_round_trip(extent, 2000LL, &bits, &chunks);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, bits);
}

// the head's visit of the walk: one value through the model and the APM in their order
typedef struct
{
    KcrModel *model;
    KcrApm *apm;
    KcrRange *range;
} ContextHeadVisit;

static void context_head_visited(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    const ContextHeadVisit *const head = (const ContextHeadVisit *)user;
    kcr_head_value(head->range, head->model, head->apm, contexts, &values[at], KCR_ROLE_ENCODE);
}

// The stream's bytes are the coder's, limb by limb, least byte first. A lattice under 65,536 values a floor is all
// head: the same lattice through the walk and kcr_head_value alone gives the same bytes
void test_compression_context_encode_writes_the_coder_bytes_least_first(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 37ULL, 53ULL};
    const unsigned int count = 37u * 53u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_coefficients[at] = context_code_draw(300LL);
    }
    unsigned int floors = 0u;
    TEST_ASSERT_TRUE(tower_host_scratch_ints(extent) <= (EMBED_SIZEOF(s_scratch) / EMBED_SIZEOF(s_scratch[0])));
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift(extent, s_coefficients, s_scratch, &floors));
    unsigned long long bits = 0ULL;
    unsigned long long chunks = 0ULL;
    const unsigned long long *offsets = 0;
    const unsigned int *stream = 0;
    const CompressionContextEncodeRequest code = {
        s_coefficients, {1ULL, 1ULL, 37ULL, 53ULL}, &chunks, &bits, &offsets, &stream, &s_error, 1u, &s_cells};
    TEST_ASSERT_EQUAL_INT64(0L, compression_context_encode(&code));
    const KcrContextSource source = {0};
    KcrRange range;
    kcr_model_reset(&s_model, 1u);
    kcr_apm_reset(&s_apm[0][0][0], (unsigned long long)KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, EMBED_SIZEOF(s_bytes));
    ContextHeadVisit head = {&s_model, &s_apm, &range};
    kcr_context_walk(extent, floors, s_coefficients, &source, context_head_visited, &head);
    const unsigned long long length = kcr_range_finish(&range);
    TEST_ASSERT_EQUAL_UINT64(8ULL * length, bits);
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT8(s_bytes[at],
                                (unsigned char)((stream[at / 4ULL] >> (8u * (unsigned int)(at % 4ULL))) & 0xFFu));
    }
}

// Values near 2^28 code past 2 bytes each, the first room. The encode takes a larger room and codes again, and the
// stream still reads back
void test_compression_context_encode_takes_a_larger_room_for_wide_values(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 32ULL, 32ULL};
    unsigned long long bits = 0ULL;
    unsigned long long chunks = 0ULL;
    context_code_round_trip(extent, 1LL << 27, &bits, &chunks);
    TEST_ASSERT_GREATER_THAN_UINT64(8ULL * 2ULL * 1024ULL, bits);
}

// The encode refuses an extent with an axis of 0, no coefficients and no cells. The decode refuses bits that are no
// whole bytes
void test_compression_context_refuses_an_empty_extent_and_a_part_byte(void)
{
    unsigned long long bits = 0ULL;
    unsigned long long chunks = 0ULL;
    const unsigned long long *offsets = 0;
    const unsigned int *stream = 0;
    const CompressionContextEncodeRequest empty = {
        s_coefficients, {1ULL, 0ULL, 4ULL, 4ULL}, &chunks, &bits, &offsets, &stream, &s_error, 1u, &s_cells};
    TEST_ASSERT_EQUAL_INT64(COMPRESSION_ERROR, compression_context_encode(&empty));
    const CompressionContextEncodeRequest none = {
        0, {1ULL, 1ULL, 4ULL, 4ULL}, &chunks, &bits, &offsets, &stream, &s_error, 1u, &s_cells};
    TEST_ASSERT_EQUAL_INT64(COMPRESSION_ERROR, compression_context_encode(&none));
    const CompressionContextEncodeRequest no_cells = {
        s_coefficients, {1ULL, 1ULL, 4ULL, 4ULL}, &chunks, &bits, &offsets, &stream, &s_error, 1u, 0};
    TEST_ASSERT_EQUAL_INT64(COMPRESSION_ERROR, compression_context_encode(&no_cells));
    const unsigned int limbs[2] = {0u, 0u};
    const CompressionContextDecodeRequest part = {limbs, 12ULL, {1ULL, 1ULL, 4ULL, 4ULL}, s_decoded, &s_error, 1u};
    TEST_ASSERT_EQUAL_INT64(COMPRESSION_ERROR, compression_context_decode(&part));
}

// Two encodes into cells of their own each keep their stream: the second leaves the first's offsets and words as the
// first wrote them. A worker of its own per tile rests on this
void test_compression_context_encode_into_cells_of_its_own_leaves_the_other_cells_as_they_were(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 37ULL, 53ULL};
    const unsigned int count = 37u * 53u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_coefficients[at] = context_code_draw(300LL);
    }
    unsigned long long bits = 0ULL;
    unsigned long long chunks = 0ULL;
    const unsigned long long *offsets = 0;
    const unsigned int *stream = 0;
    const CompressionContextEncodeRequest first = {
        s_coefficients, {1ULL, 1ULL, 37ULL, 53ULL}, &chunks, &bits, &offsets, &stream, &s_error, 1u, &s_cells};
    TEST_ASSERT_EQUAL_INT64(0L, compression_context_encode(&first));
    const unsigned long long limbs = (bits + 31ULL) / 32ULL;
    TEST_ASSERT_TRUE(limbs <= CONTEXT_CODE_LANES);
    for (unsigned long long at = 0ULL; at < limbs; at += 1ULL)
    {
        s_original[at] = (int)stream[at];
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_coefficients[at] = context_code_draw(2000LL);
    }
    unsigned long long other_bits = 0ULL;
    unsigned long long other_chunks = 0ULL;
    const unsigned long long *other_offsets = 0;
    const unsigned int *other_stream = 0;
    const CompressionContextEncodeRequest second = {s_coefficients, {extent[0], extent[1], extent[2], extent[3]},
                                                    &other_chunks,  &other_bits,
                                                    &other_offsets, &other_stream,
                                                    &s_error,       1u,
                                                    &s_other_cells};
    TEST_ASSERT_EQUAL_INT64(0L, compression_context_encode(&second));
    TEST_ASSERT_TRUE(other_stream != stream);
    TEST_ASSERT_TRUE(other_bits != bits);
    for (unsigned long long at = 0ULL; at < limbs; at += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT32((unsigned int)s_original[at], stream[at]);
    }
    for (unsigned long long chunk = 0ULL; chunk < chunks; chunk += 1ULL)
    {
        TEST_ASSERT_EQUAL_UINT64(chunk * COMPRESSION_CONTEXT_CHUNK_BITS, offsets[chunk]);
    }
}

// The lattice of `extent` drawn in [-span, span] into the strip test's cells, lifted unless `flat`, coded with `flat`,
// decoded, and lowered unless `flat`. Each value reads back. The stream's bits into `bits`
static void context_strip_round_trip(const unsigned long long extent[4], long long span, unsigned int flat,
                                     unsigned long long *bits)
{
    const unsigned int count = (unsigned int)(extent[0] * extent[1] * extent[2] * extent[3]);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a smooth ramp plus noise: the lift leaves small coefficients, as an image's do
        s_strip_original[at] = (int)((at % CONTEXT_STRIP_SIDE) + (at / CONTEXT_STRIP_SIDE)) + context_code_draw(span);
        s_strip_coefficients[at] = s_strip_original[at];
    }
    unsigned int floors = 0u;
    if (flat == 0u)
    {
        TEST_ASSERT_TRUE(tower_host_scratch_ints(extent) <=
                         (EMBED_SIZEOF(s_strip_scratch) / EMBED_SIZEOF(s_strip_scratch[0])));
        TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift(extent, s_strip_coefficients, s_strip_scratch, &floors));
    }
    unsigned long long chunks = 0ULL;
    const unsigned long long *offsets = 0;
    const unsigned int *stream = 0;
    CompressionContextEncodeRequest code = {s_strip_coefficients,
                                            {extent[0], extent[1], extent[2], extent[3]},
                                            &chunks,
                                            bits,
                                            &offsets,
                                            &stream,
                                            &s_error,
                                            1u,
                                            &s_cells};
    code.flat = flat;
    TEST_ASSERT_EQUAL_INT64(0L, compression_context_encode(&code));
    CompressionContextDecodeRequest back = {stream,          *bits,    {extent[0], extent[1], extent[2], extent[3]},
                                            s_strip_decoded, &s_error, 1u};
    back.flat = flat;
    TEST_ASSERT_EQUAL_INT64(0L, compression_context_decode(&back));
    TEST_ASSERT_EQUAL_INT_ARRAY(s_strip_coefficients, s_strip_decoded, count);
    if (flat == 0u)
    {
        TEST_ASSERT_EQUAL_INT64(0L, tower_host_lower(extent, s_strip_decoded, s_strip_scratch));
    }
    TEST_ASSERT_EQUAL_INT_ARRAY(s_strip_original, s_strip_decoded, count);
}

// A floor of 65,536 values or more codes in strips, and its values read back
void test_compression_context_encode_codes_a_large_floor_in_strips(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, CONTEXT_STRIP_SIDE, CONTEXT_STRIP_SIDE};
    unsigned long long bits = 0ULL;
    context_strip_round_trip(extent, 40LL, 0u, &bits);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, bits);
}

// A flat lattice is one root band. At 65,536 values or more it codes in strips, and its values read back
void test_compression_context_encode_codes_a_flat_lattice_as_one_band(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, CONTEXT_STRIP_SIDE, CONTEXT_STRIP_SIDE};
    unsigned long long bits = 0ULL;
    context_strip_round_trip(extent, 3LL, 1u, &bits);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, bits);
}
