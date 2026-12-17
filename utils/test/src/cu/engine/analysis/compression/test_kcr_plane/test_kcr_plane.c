// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_kcr_plane.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// src/cu/engine/analysis/compression/kcr_plane.c
#include "src/cu/engine/analysis/compression/kcr_internal.h"
#include "unity.h"

#define PLANE_TEST_WIDTH 64u
#define PLANE_TEST_HEIGHT 64u
#define PLANE_TEST_VALUES (PLANE_TEST_WIDTH * PLANE_TEST_HEIGHT)
#define PLANE_TEST_BYTES (PLANE_TEST_VALUES * 8u)

static KcrModel s_encoder;
static KcrModel s_decoder;
static int s_values[PLANE_TEST_VALUES];
static int s_previous[PLANE_TEST_VALUES];
static int s_decoded[PLANE_TEST_VALUES];
static int s_scratch[KCR_PLANE_SCRATCH(PLANE_TEST_WIDTH)];
static unsigned char s_bytes[PLANE_TEST_BYTES];
static unsigned char s_other[PLANE_TEST_BYTES];
static unsigned long long s_state;

void setUp(void)
{
    s_state = 0xBF58476D1CE4E5B9ULL;
}

void tearDown(void)
{
}

static int plane_draw(int span)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return (int)(s_state % (2ULL * (unsigned long long)span + 1ULL)) - span;
}

// a plane as a frame difference reads: a moving edge, a smooth patch and a small noise
static void plane_filled(int *values, unsigned long long width, unsigned long long height)
{
    for (unsigned long long y = 0ULL; y < height; y += 1ULL)
    {
        for (unsigned long long x = 0ULL; x < width; x += 1ULL)
        {
            const int edge = ((x + y) % 23ULL < 4ULL) ? 40 : 0;
            const int patch = ((x > 10ULL) && (x < 30ULL) && (y > 5ULL)) ? (int)(x + y) - 30 : 0;
            values[(y * width) + x] = edge + patch + plane_draw(2);
        }
    }
}

// `plane` coded from s_values into `bytes` and decoded back, with both models reset alike: the count of bytes
static unsigned long long plane_round_trip(KcrPlane plane, const int *previous, unsigned char *bytes)
{
    const unsigned long long count = plane.width * plane.height;
    KcrRange range;
    kcr_model_reset(&s_encoder, 1u);
    kcr_model_reset(&s_decoder, 1u);
    plane.previous = previous;
    plane.scratch = s_scratch;
    kcr_range_start(&range, KCR_ROLE_ENCODE, bytes, PLANE_TEST_BYTES);
    TEST_ASSERT_EQUAL_INT(1, kcr_plane_code(&plane, s_values, &s_encoder, &range));
    const unsigned long long length = kcr_range_finish(&range);
    TEST_ASSERT_EQUAL_INT(0, range.overflow);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        s_decoded[at] = 0;
    }
    kcr_range_start(&range, KCR_ROLE_DECODE, bytes, length);
    TEST_ASSERT_EQUAL_INT(1, kcr_plane_code(&plane, s_decoded, &s_decoder, &range));
    TEST_ASSERT_EQUAL_INT_ARRAY(s_values, s_decoded, (unsigned int)count);
    return length;
}

static KcrPlane plane_of(unsigned long long width, unsigned long long height, unsigned int predictor,
                         unsigned int context)
{
    KcrPlane plane = {width, height, predictor, context, 0, s_scratch, 0u, 0};
    return plane;
}

void test_kcr_plane_code_reads_back_each_predictor_in_each_context(void)
{
    plane_filled(s_previous, 29ULL, 19ULL);
    plane_filled(s_values, 29ULL, 19ULL);
    for (unsigned int predictor = KCR_PREDICT_NONE; predictor <= KCR_PREDICT_SELF_CORRECTING; predictor += 1u)
    {
        for (unsigned int context = KCR_CONTEXT_VALUES; context <= KCR_CONTEXT_MAX_ERROR; context += 1u)
        {
            const KcrPlane plane = plane_of(29ULL, 19ULL, predictor, context);
            TEST_ASSERT_GREATER_THAN_UINT64(0ULL, plane_round_trip(plane, 0, s_bytes));
            TEST_ASSERT_GREATER_THAN_UINT64(0ULL, plane_round_trip(plane, s_previous, s_bytes));
        }
    }
}

// Weighted over its first subpredictor alone, which predicts 0, the weighted predictor predicts as no predictor does,
// and the two write the same bytes
void test_kcr_weighted_predictor_of_one_subpredictor_writes_the_stream_of_no_prediction(void)
{
    plane_filled(s_values, PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT);
    KcrPlane weighted = plane_of(PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT, KCR_PREDICT_WEIGHTED, KCR_CONTEXT_RESIDUALS);
    weighted.subpredictors = 1u;
    const KcrPlane none = plane_of(PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT, KCR_PREDICT_NONE, KCR_CONTEXT_RESIDUALS);
    const unsigned long long length = plane_round_trip(weighted, 0, s_bytes);
    TEST_ASSERT_EQUAL_UINT64(length, plane_round_trip(none, 0, s_other));
    TEST_ASSERT_EQUAL_MEMORY(s_bytes, s_other, length);
}

// A plane 3x + 5y. The gradient west + north - north-west is exact inside it. The first row and the first column each
// leave one residual over and over, 3 and 5
void test_kcr_plane_code_packs_a_ramp_into_a_few_bytes_with_the_gradient_predictor(void)
{
    for (unsigned int y = 0u; y < PLANE_TEST_HEIGHT; y += 1u)
    {
        for (unsigned int x = 0u; x < PLANE_TEST_WIDTH; x += 1u)
        {
            s_values[(y * PLANE_TEST_WIDTH) + x] = (int)((3u * x) + (5u * y));
        }
    }
    const KcrPlane plane = plane_of(PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT, KCR_PREDICT_GRADIENT, KCR_CONTEXT_RESIDUALS);
    TEST_ASSERT_LESS_THAN_UINT64(96ULL, plane_round_trip(plane, 0, s_bytes));
}

// A checkerboard of +-200,000 leaves every subpredictor an error past 2^15 at once, where each weight's quotient is 0.
// The floor of 1 keeps the sum of the weights above 0, and the plane reads back
void test_kcr_plane_code_reads_back_a_plane_where_every_subpredictor_errs_wide(void)
{
    for (unsigned int y = 0u; y < 16u; y += 1u)
    {
        for (unsigned int x = 0u; x < 16u; x += 1u)
        {
            s_values[(y * 16u) + x] = (((x + y) & 1u) != 0u) ? 200000 : -200000;
        }
    }
    for (unsigned int context = KCR_CONTEXT_VALUES; context <= KCR_CONTEXT_ERROR; context += 1u)
    {
        const KcrPlane plane = plane_of(16ULL, 16ULL, KCR_PREDICT_WEIGHTED, context);
        TEST_ASSERT_GREATER_THAN_UINT64(0ULL, plane_round_trip(plane, 0, s_bytes));
    }
}

void test_kcr_plane_code_refuses_to_encode_a_sample_outside_the_limit(void)
{
    plane_filled(s_values, 8ULL, 8ULL);
    s_values[20] = KCR_PLANE_LIMIT - 1;
    s_values[21] = -(KCR_PLANE_LIMIT - 1);
    KcrPlane plane = plane_of(8ULL, 8ULL, KCR_PREDICT_WEIGHTED, KCR_CONTEXT_RESIDUALS);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, plane_round_trip(plane, 0, s_bytes));
    s_values[30] = KCR_PLANE_LIMIT;
    KcrRange range;
    kcr_model_reset(&s_encoder, 1u);
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, PLANE_TEST_BYTES);
    TEST_ASSERT_EQUAL_INT(0, kcr_plane_code(&plane, s_values, &s_encoder, &range));
}

// kcr_value_code writes a residual of 2^30 in the contexts that the plane's first sample reads. The stream decodes to a
// sample past the limit, and the decode refuses it before it becomes a sample
void test_kcr_plane_code_refuses_a_decoded_sample_outside_the_limit(void)
{
    KcrRange range;
    kcr_model_reset(&s_encoder, 1u);
    kcr_model_reset(&s_decoder, 1u);
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, PLANE_TEST_BYTES);
    const KcrContexts first = {0u, 0u, 0u, 0u, 0u};
    int residual = 1 << 30;
    kcr_value_code(&range, &s_encoder, &first, &residual);
    const unsigned long long length = kcr_range_finish(&range);
    const KcrPlane plane = plane_of(1ULL, 1ULL, KCR_PREDICT_NONE, KCR_CONTEXT_RESIDUALS);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    s_decoded[0] = 0;
    TEST_ASSERT_EQUAL_INT(0, kcr_plane_code(&plane, s_decoded, &s_decoder, &range));
    TEST_ASSERT_EQUAL_INT(0, s_decoded[0]);
}

static int s_encode_residuals[2][PLANE_TEST_VALUES];
static int s_decode_residuals[2][PLANE_TEST_VALUES];

// Three planes in a row, each with the residuals of the one before in its context. The encoder and the decoder each
// keep their own residuals, and they agree on every sample; each plane reads back
void test_kcr_plane_code_carries_the_residuals_of_the_plane_before(void)
{
    const unsigned long long count = PLANE_TEST_VALUES;
    for (unsigned int plane_at = 0u; plane_at < 3u; plane_at += 1u)
    {
        const unsigned int now = plane_at & 1u;
        const unsigned int before = now ^ 1u;
        plane_filled(s_values, PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT);
        KcrPlane plane = plane_of(PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT, KCR_PREDICT_SELF_CORRECTING,
                                  KCR_CONTEXT_RESIDUALS);
        KcrRange range;
        kcr_model_reset(&s_encoder, 1u);
        kcr_model_reset(&s_decoder, 1u);
        plane.previous = (plane_at > 0u) ? s_encode_residuals[before] : 0;
        plane.residuals = s_encode_residuals[now];
        kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, PLANE_TEST_BYTES);
        TEST_ASSERT_EQUAL_INT(1, kcr_plane_code(&plane, s_values, &s_encoder, &range));
        const unsigned long long length = kcr_range_finish(&range);
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            s_decoded[at] = 0;
        }
        plane.previous = (plane_at > 0u) ? s_decode_residuals[before] : 0;
        plane.residuals = s_decode_residuals[now];
        kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
        TEST_ASSERT_EQUAL_INT(1, kcr_plane_code(&plane, s_decoded, &s_decoder, &range));
        TEST_ASSERT_EQUAL_INT_ARRAY(s_values, s_decoded, (unsigned int)count);
        TEST_ASSERT_EQUAL_INT_ARRAY(s_encode_residuals[now], s_decode_residuals[now], (unsigned int)count);
    }
}

// A row and a column, where every neighbor of the self-correcting predictor falls back by libjxl's rules
void test_kcr_self_correcting_predictor_reads_back_a_row_and_a_column(void)
{
    plane_filled(s_values, 37ULL, 1ULL);
    for (unsigned int context = KCR_CONTEXT_VALUES; context <= KCR_CONTEXT_MAX_ERROR; context += 1u)
    {
        TEST_ASSERT_GREATER_THAN_UINT64(
            0ULL, plane_round_trip(plane_of(37ULL, 1ULL, KCR_PREDICT_SELF_CORRECTING, context), 0, s_bytes));
        TEST_ASSERT_GREATER_THAN_UINT64(
            0ULL, plane_round_trip(plane_of(1ULL, 37ULL, KCR_PREDICT_SELF_CORRECTING, context), 0, s_bytes));
    }
}

// On a plane of one value the subpredictors' errors fall to 0 after the first samples. The predictor then predicts
// each sample exactly, and the whole plane takes a few bytes
void test_kcr_self_correcting_predictor_packs_a_flat_plane_into_a_few_bytes(void)
{
    for (unsigned int at = 0u; at < PLANE_TEST_VALUES; at += 1u)
    {
        s_values[at] = 1234;
    }
    const KcrPlane plane = plane_of(PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT, KCR_PREDICT_SELF_CORRECTING,
                                    KCR_CONTEXT_MAX_ERROR);
    TEST_ASSERT_LESS_THAN_UINT64(64ULL, plane_round_trip(plane, 0, s_bytes));
}

static int s_reference[PLANE_TEST_VALUES];
static int s_decoded_reference[PLANE_TEST_VALUES];

// s_values coded with s_reference as the reference, then decoded with s_decoded_reference: the bytes
static unsigned long long plane_referenced(KcrPlane plane)
{
    const unsigned long long count = plane.width * plane.height;
    KcrRange range;
    kcr_model_reset(&s_encoder, 1u);
    kcr_model_reset(&s_decoder, 1u);
    plane.reference = s_reference;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, PLANE_TEST_BYTES);
    TEST_ASSERT_EQUAL_INT(1, kcr_plane_code(&plane, s_values, &s_encoder, &range));
    const unsigned long long length = kcr_range_finish(&range);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        s_decoded[at] = 0;
    }
    plane.reference = s_decoded_reference;
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    TEST_ASSERT_EQUAL_INT(1, kcr_plane_code(&plane, s_decoded, &s_decoder, &range));
    TEST_ASSERT_EQUAL_INT_ARRAY(s_values, s_decoded, (unsigned int)count);
    return length;
}

// Three planes in a row, each with the one before as its reference; the decoder reads its own copy
void test_kcr_plane_code_reads_back_planes_with_the_plane_before_as_reference(void)
{
    const unsigned long long count = PLANE_TEST_VALUES;
    plane_filled(s_values, PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT);
    for (unsigned int round = 0u; round < 3u; round += 1u)
    {
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            s_reference[at] = s_values[at];
            s_decoded_reference[at] = (round == 0u) ? s_values[at] : s_decoded[at];
            s_values[at] = s_values[at] + plane_draw(3);
        }
        const KcrPlane plane = plane_of(PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT, KCR_PREDICT_WEIGHTED,
                                        KCR_CONTEXT_RESIDUALS);
        TEST_ASSERT_GREATER_THAN_UINT64(0ULL, plane_referenced(plane));
    }
}

// A plane that repeats its reference up to +-1 takes fewer bytes with the reference than without it
void test_kcr_plane_code_takes_fewer_bytes_with_a_reference_that_repeats(void)
{
    const unsigned long long count = PLANE_TEST_VALUES;
    plane_filled(s_reference, PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        s_reference[at] = s_reference[at] * 40;
        s_decoded_reference[at] = s_reference[at];
        s_values[at] = s_reference[at] + plane_draw(1);
    }
    const KcrPlane plane = plane_of(PLANE_TEST_WIDTH, PLANE_TEST_HEIGHT, KCR_PREDICT_WEIGHTED, KCR_CONTEXT_RESIDUALS);
    const unsigned long long with = plane_referenced(plane);
    TEST_ASSERT_LESS_THAN_UINT64(plane_round_trip(plane, 0, s_bytes), with);
}
