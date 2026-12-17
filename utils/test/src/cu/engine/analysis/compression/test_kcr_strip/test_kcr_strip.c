// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_kcr_strip.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// src/cu/engine/analysis/compression/kcr_strip.c
#include "src/cu/engine/analysis/compression/kcr_internal.h"
#include "src/cu/engine/analysis/compression/kcr_strip.h"
#include "src/cu/engine/analysis/tower/tower.h"
#include "unity.h"

#define STRIP_TEST_VALUES 2048u
#define STRIP_TEST_BYTES (STRIP_TEST_VALUES * 8u)
#define STRIP_TEST_BANDS 64u

static KcrModel s_shared;
static KcrApm s_head;
static KcrStripModel s_encoder;
static KcrStripModel s_decoder;
static KcrStripModel s_left;
static KcrBand s_bands[STRIP_TEST_BANDS];
static KcrStrip s_strips[STRIP_TEST_BANDS * 8u];
static int s_written[STRIP_TEST_VALUES];
static int s_read[STRIP_TEST_VALUES];
static KcrContexts s_contexts[STRIP_TEST_VALUES];
static unsigned char s_bytes[STRIP_TEST_BYTES];
static unsigned long long s_state;

void setUp(void)
{
    s_state = 0x9E3779B97F4A7C15ULL;
    kcr_model_reset(&s_shared, 1u);
    kcr_apm_reset(&s_head[0][0][0], (unsigned long long)KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
}

void tearDown(void)
{
}

static unsigned long long strip_draw(void)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return s_state;
}

// a value of a few bits and its contexts, drawn alike on every run
static void strip_values_drawn(unsigned int class_at)
{
    for (unsigned int at = 0u; at < STRIP_TEST_VALUES; at += 1u)
    {
        const unsigned long long draw = strip_draw();
        s_written[at] = (int)(draw % 257ULL) - 128;
        s_contexts[at].class_at = class_at;
        s_contexts[at].bucket = (unsigned int)((draw >> 16) % KCR_BUCKETS);
        s_contexts[at].second = (unsigned int)((draw >> 24) % KCR_SECOND_CONTEXTS);
        s_contexts[at].third = (unsigned int)((draw >> 32) % KCR_THIRD_CONTEXTS);
        s_contexts[at].sign = (unsigned int)((draw >> 40) % KCR_SIGN_CONTEXTS);
        s_contexts[at].parent = 0u;
    }
}

// The strips of a floor are KCR_STRIP_COLUMNS wide from each band's first column, the last one narrower. Strip k of a
// band starts one round after strip k - 1, and the floor's steps reach the end of its last strip
void test_kcr_strip_strips_of_level_lays_each_band_out_in_strips(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 300ULL, 300ULL};
    const unsigned int bands = kcr_context_bands(extent, TOWER_FLOORS_MAX, s_bands, STRIP_TEST_BANDS);
    TEST_ASSERT_TRUE(bands <= STRIP_TEST_BANDS);
    unsigned long long steps = 0ULL;
    const unsigned int count = kcr_strips_of_level(s_bands, bands, 1u, s_strips, STRIP_TEST_BANDS * 8u, &steps);
    // three bands of 150 x 150 on the finest floor, three strips each: 64, 64 and 22 columns
    TEST_ASSERT_EQUAL_UINT(9u, count);
    for (unsigned int strip = 0u; strip < count; strip += 1u)
    {
        const unsigned long long column = (unsigned long long)(strip % 3u) * KCR_STRIP_COLUMNS;
        TEST_ASSERT_EQUAL_UINT64(column, s_strips[strip].column);
        TEST_ASSERT_EQUAL_UINT64(column, s_strips[strip].start);
        TEST_ASSERT_EQUAL_UINT64(((strip % 3u) == 2u) ? 22ULL : 64ULL, s_strips[strip].columns);
        TEST_ASSERT_EQUAL_UINT64(150ULL, s_strips[strip].rows);
        TEST_ASSERT_EQUAL_UINT(s_bands[s_strips[strip].band].class_at, s_strips[strip].class_at);
    }
    TEST_ASSERT_EQUAL_UINT64(128ULL + (150ULL * KCR_STRIP_COLUMNS), steps);
}

// A strip that starts with its floor takes the shared model's cells of its class, its mixers at their start, and the
// head's APM
void test_kcr_strip_model_begun_takes_the_shared_cells_and_the_head(void)
{
    const unsigned int class_at = 3u;
    s_shared.token[class_at][5][2].slow = 1234u;
    s_head[4][6][7] = 777;
    kcr_strip_model_begun(&s_encoder, &s_shared, &s_head, class_at);
    TEST_ASSERT_EQUAL_UINT16(1234u, s_encoder.token[5][2].slow);
    TEST_ASSERT_EQUAL_INT(777, s_encoder.apm[4][6][7]);
    TEST_ASSERT_EQUAL_INT(KCR_STRIP_WEIGHT_START, s_encoder.weight[0][0]);
    TEST_ASSERT_EQUAL_INT(0, s_encoder.weight[0][KCR_STRIP_INPUTS - 1u]);
    TEST_ASSERT_EQUAL_INT(KCR_SMALL_WEIGHT_START, s_encoder.sign_weight[0][0]);
}

// A strip that starts later takes the shared model's cells and the mixers and the APM of the strip to its left
void test_kcr_strip_model_taken_takes_the_left_mixers(void)
{
    kcr_strip_model_begun(&s_left, &s_shared, &s_head, 0u);
    s_left.weight[3][2] = 4321;
    s_left.apm[1][2][3] = 999;
    s_left.token[0][0].slow = 1u;
    s_shared.token[0][0][0].slow = 2222u;
    kcr_strip_model_taken(&s_encoder, &s_shared, &s_left, 0u);
    TEST_ASSERT_EQUAL_INT(4321, s_encoder.weight[3][2]);
    TEST_ASSERT_EQUAL_INT(999, s_encoder.apm[1][2][3]);
    TEST_ASSERT_EQUAL_UINT16(2222u, s_encoder.token[0][0].slow);
}

// A run of values through a strip's own model encodes and decodes alike, and the shared model does not change
void test_kcr_strip_value_reads_back(void)
{
    strip_values_drawn(2u);
    kcr_strip_model_begun(&s_encoder, &s_shared, &s_head, 2u);
    kcr_strip_model_begun(&s_decoder, &s_shared, &s_head, 2u);
    const unsigned short before = s_shared.token[2][0][0].fast;
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, STRIP_TEST_BYTES);
    for (unsigned int at = 0u; at < STRIP_TEST_VALUES; at += 1u)
    {
        kcr_strip_value(&range, &s_encoder, &s_shared, &s_contexts[at], &s_written[at], KCR_ROLE_ENCODE);
    }
    const unsigned long long length = kcr_range_finish(&range);
    TEST_ASSERT_EQUAL_INT(0, range.overflow);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    for (unsigned int at = 0u; at < STRIP_TEST_VALUES; at += 1u)
    {
        kcr_strip_value(&range, &s_decoder, &s_shared, &s_contexts[at], &s_read[at], KCR_ROLE_DECODE);
    }
    TEST_ASSERT_EQUAL_INT_ARRAY(s_written, s_read, STRIP_TEST_VALUES);
    TEST_ASSERT_EQUAL_UINT16(before, s_shared.token[2][0][0].fast);
}

// A run of values through the head's model and APM encodes and decodes alike
void test_kcr_head_value_reads_back(void)
{
    strip_values_drawn(1u);
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, STRIP_TEST_BYTES);
    for (unsigned int at = 0u; at < STRIP_TEST_VALUES; at += 1u)
    {
        kcr_head_value(&range, &s_shared, &s_head, &s_contexts[at], &s_written[at], KCR_ROLE_ENCODE);
    }
    const unsigned long long length = kcr_range_finish(&range);
    kcr_model_reset(&s_shared, 1u);
    kcr_apm_reset(&s_head[0][0][0], (unsigned long long)KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    for (unsigned int at = 0u; at < STRIP_TEST_VALUES; at += 1u)
    {
        kcr_head_value(&range, &s_shared, &s_head, &s_contexts[at], &s_read[at], KCR_ROLE_DECODE);
    }
    TEST_ASSERT_EQUAL_INT_ARRAY(s_written, s_read, STRIP_TEST_VALUES);
}

// The decisions of a value of bit length 3: four token steps of three models, two mantissa bits and the sign
void test_kcr_strip_decisions_lists_each_decision(void)
{
    const KcrContexts contexts = {1u, 2u, 3u, 4u, 5u, 0u};
    unsigned int cells[KCR_VALUE_DECISIONS];
    unsigned char bits[KCR_VALUE_DECISIONS];
    TEST_ASSERT_EQUAL_UINT((4u * 3u) + 2u + 1u, kcr_strip_decisions(&contexts, -5, cells, bits));
    TEST_ASSERT_EQUAL_PTR(&s_shared.token[1][2][0], kcr_cell_prob(&s_shared, cells[0]));
    TEST_ASSERT_EQUAL_PTR(&s_shared.second[3][0], kcr_cell_prob(&s_shared, cells[1]));
    TEST_ASSERT_EQUAL_PTR(&s_shared.third[4][0], kcr_cell_prob(&s_shared, cells[2]));
    TEST_ASSERT_EQUAL_PTR(&s_shared.token[1][2][3], kcr_cell_prob(&s_shared, cells[9]));
    TEST_ASSERT_EQUAL_UINT8(0u, bits[9]);
    TEST_ASSERT_EQUAL_PTR(&s_shared.mantissa[1][3][0], kcr_cell_prob(&s_shared, cells[12]));
    // 5 is 101: the bit under the leading 1 is 0, and the next bit's cell reads it
    TEST_ASSERT_EQUAL_UINT8(0u, bits[12]);
    TEST_ASSERT_EQUAL_PTR(&s_shared.mantissa[1][3][1], kcr_cell_prob(&s_shared, cells[13]));
    TEST_ASSERT_EQUAL_PTR(&s_shared.sign[1][5], kcr_cell_prob(&s_shared, cells[14]));
    TEST_ASSERT_EQUAL_UINT8(1u, bits[14]);
}

// A young probability learns counts one step at a time, as kcr_prob_update steps toward the round's mean. An old one
// learns them at once, and many 0s bring it near certainty and keep it under 65,536
void test_kcr_prob_merged_learns_counts(void)
{
    KcrProb young = {32768u, 32768u, 0u};
    KcrProb stepped = {32768u, 32768u, 0u};
    kcr_prob_merged(&young, 3u, 0u);
    for (unsigned int step = 0u; step < 3u; step += 1u)
    {
        kcr_prob_update(&stepped, 0u);
    }
    TEST_ASSERT_EQUAL_UINT16(stepped.fast, young.fast);
    TEST_ASSERT_EQUAL_UINT16(stepped.slow, young.slow);
    TEST_ASSERT_EQUAL_UINT8(3u, young.seen);
    KcrProb old = {32768u, 32768u, KCR_SEEN_CAP};
    kcr_prob_merged(&old, 100000u, 0u);
    TEST_ASSERT_TRUE(old.fast > 65000u);
    TEST_ASSERT_TRUE(old.slow > 65000u);
    TEST_ASSERT_TRUE(old.slow <= 65535u);
    KcrProb even = {32768u, 32768u, KCR_SEEN_CAP};
    kcr_prob_merged(&even, 50u, 50u);
    TEST_ASSERT_EQUAL_UINT16(32768u, even.fast);
}
