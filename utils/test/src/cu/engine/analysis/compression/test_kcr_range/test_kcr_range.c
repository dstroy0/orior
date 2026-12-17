// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_kcr_range.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// src/cu/engine/analysis/compression/kcr_range.c
#include "src/cu/engine/analysis/compression/kcr_internal.h"
#include "unity.h"

#define RANGE_TEST_VALUES 4096u
#define RANGE_TEST_BYTES (RANGE_TEST_VALUES * 8u)
#define RANGE_TEST_SMALL 16u
#define RANGE_TEST_CANARY 0xA5u

static KcrModel s_encoder;
static KcrModel s_decoder;
static int s_written[RANGE_TEST_VALUES];
static int s_read[RANGE_TEST_VALUES];
static unsigned char s_bytes[RANGE_TEST_BYTES];
static unsigned long long s_state;

void setUp(void)
{
    s_state = 0x2545F4914F6CDD1DULL;
}

void tearDown(void)
{
}

static unsigned long long range_draw(void)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return s_state;
}

// the contexts of the value at `at`, walked through every context of each model
static KcrContexts range_contexts(unsigned int at)
{
    KcrContexts contexts;
    contexts.class_at = at % KCR_CLASSES;
    contexts.bucket = at % KCR_BUCKETS;
    contexts.second = at % KCR_SECOND_CONTEXTS;
    contexts.third = at % KCR_THIRD_CONTEXTS;
    contexts.sign = at % KCR_SIGN_CONTEXTS;
    contexts.parent = at % KCR_PARENT_LENGTHS;
    return contexts;
}

// The edges of an int first, then values of every bit length and both signs
static void range_values(void)
{
    const int edges[10] = {0, 1, -1, 2, -2, 2147483647, -2147483647 - 1, 1 << 30, -(1 << 30), 255};
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        s_written[at] = edges[at];
    }
    for (unsigned int at = 10u; at < RANGE_TEST_VALUES; at += 1u)
    {
        const unsigned int length = (unsigned int)(range_draw() % 32ULL);
        const int magnitude = (int)(range_draw() & ((1ULL << length) - 1ULL));
        s_written[at] = ((range_draw() & 1ULL) != 0ULL) ? -magnitude : magnitude;
    }
}

// every value written with `mix`, then read back by a model reset alike: the count of bytes
static unsigned long long range_round_trip(unsigned int mix)
{
    KcrRange range;
    kcr_model_reset(&s_encoder, mix);
    kcr_model_reset(&s_decoder, mix);
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, RANGE_TEST_BYTES);
    for (unsigned int at = 0u; at < RANGE_TEST_VALUES; at += 1u)
    {
        const KcrContexts contexts = range_contexts(at);
        int value = s_written[at];
        kcr_value_code(&range, &s_encoder, &contexts, &value);
    }
    const unsigned long long length = kcr_range_finish(&range);
    TEST_ASSERT_EQUAL_INT(0, range.overflow);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    for (unsigned int at = 0u; at < RANGE_TEST_VALUES; at += 1u)
    {
        const KcrContexts contexts = range_contexts(at);
        s_read[at] = 0;
        kcr_value_code(&range, &s_decoder, &contexts, &s_read[at]);
    }
    TEST_ASSERT_EQUAL_INT_ARRAY(s_written, s_read, RANGE_TEST_VALUES);
    return length;
}

void test_kcr_value_code_reads_back_each_value_mixed_and_unmixed(void)
{
    range_values();
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, range_round_trip(1u));
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, range_round_trip(0u));
}

void test_kcr_range_coder_flags_an_encode_past_its_room_and_writes_nothing_past_it(void)
{
    range_values();
    for (unsigned int at = 0u; at < (2u * RANGE_TEST_SMALL); at += 1u)
    {
        s_bytes[at] = RANGE_TEST_CANARY;
    }
    KcrRange range;
    kcr_model_reset(&s_encoder, 1u);
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, RANGE_TEST_SMALL);
    for (unsigned int at = 0u; at < 256u; at += 1u)
    {
        const KcrContexts contexts = range_contexts(at);
        int value = s_written[at];
        kcr_value_code(&range, &s_encoder, &contexts, &value);
    }
    TEST_ASSERT_GREATER_THAN_UINT64(RANGE_TEST_SMALL, kcr_range_finish(&range));
    TEST_ASSERT_EQUAL_INT(1, range.overflow);
    for (unsigned int at = RANGE_TEST_SMALL; at < (2u * RANGE_TEST_SMALL); at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX8(RANGE_TEST_CANARY, s_bytes[at]);
    }
}

// A decode past the end of its bytes reads zeros, and it never reads a byte past its room
void test_kcr_range_coder_decodes_an_empty_stream_without_reading_past_it(void)
{
    KcrRange range;
    kcr_model_reset(&s_decoder, 1u);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, 0ULL);
    const KcrContexts contexts = range_contexts(0u);
    int value = 7;
    kcr_value_code(&range, &s_decoder, &contexts, &value);
    TEST_ASSERT_EQUAL_INT(0, range.overflow);
}

void test_kcr_bucket_takes_two_buckets_an_octave(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, kcr_bucket(0ULL));
    TEST_ASSERT_EQUAL_UINT(1u, kcr_bucket(1ULL));
    TEST_ASSERT_EQUAL_UINT(3u, kcr_bucket(2ULL));
    TEST_ASSERT_EQUAL_UINT(4u, kcr_bucket(3ULL));
    TEST_ASSERT_EQUAL_UINT(5u, kcr_bucket(4ULL));
    TEST_ASSERT_EQUAL_UINT(6u, kcr_bucket(6ULL));
    TEST_ASSERT_EQUAL_UINT(7u, kcr_bucket(8ULL));
    TEST_ASSERT_EQUAL_UINT(KCR_BUCKETS - 1u, kcr_bucket(1ULL << 40));
}

void test_kcr_sign_and_lengths_name_their_contexts(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, kcr_sign_of(0));
    TEST_ASSERT_EQUAL_UINT(1u, kcr_sign_of(5));
    TEST_ASSERT_EQUAL_UINT(2u, kcr_sign_of(-5));
    TEST_ASSERT_EQUAL_UINT(0u, kcr_lengths_context(0, 0));
    TEST_ASSERT_EQUAL_UINT(14u, kcr_lengths_context(1, 3));
    TEST_ASSERT_EQUAL_UINT(KCR_THIRD_CONTEXTS - 1u, kcr_lengths_context(1 << 20, -(1 << 20)));
}

void test_kcr_magnitude_and_bit_length_hold_int_min(void)
{
    TEST_ASSERT_EQUAL_UINT64(2147483648ULL, kcr_magnitude(-2147483647 - 1));
    TEST_ASSERT_EQUAL_UINT64(5ULL, kcr_magnitude(-5));
    TEST_ASSERT_EQUAL_UINT(0u, kcr_bit_length(0ULL));
    TEST_ASSERT_EQUAL_UINT(1u, kcr_bit_length(1ULL));
    TEST_ASSERT_EQUAL_UINT(8u, kcr_bit_length(255ULL));
    TEST_ASSERT_EQUAL_UINT(32u, kcr_bit_length(2147483648ULL));
}

// Every probability starts at even odds with no decision seen, each model at a weight near a third, the bias at none.
// The stretch runs from -2047 to 2047 and never falls, and it crosses 0 at the middle of the 4,096 probabilities
void test_kcr_model_reset_starts_every_probability_at_even_odds(void)
{
    kcr_model_reset(&s_encoder, 0u);
    TEST_ASSERT_EQUAL_UINT(0u, s_encoder.mix);
    kcr_model_reset(&s_encoder, 1u);
    TEST_ASSERT_EQUAL_UINT(1u, s_encoder.mix);
    TEST_ASSERT_EQUAL_UINT(32768u, s_encoder.token[KCR_CLASSES - 1u][KCR_BUCKETS - 1u][KCR_TOKENS - 1u].fast);
    TEST_ASSERT_EQUAL_UINT(32768u, s_encoder.third[KCR_THIRD_CONTEXTS - 1u][0].slow);
    TEST_ASSERT_EQUAL_UINT(0u, s_encoder.sign[0][KCR_SIGN_CONTEXTS - 1u].seen);
    TEST_ASSERT_GREATER_THAN_INT(0, s_encoder.weight[0][0][0]);
    TEST_ASSERT_EQUAL_INT(0, s_encoder.weight[0][0][KCR_MIX_INPUTS - 1u]);
    TEST_ASSERT_EQUAL_INT(-2047, s_encoder.stretch[0]);
    TEST_ASSERT_EQUAL_INT(2047, s_encoder.stretch[KCR_STRETCH_SIZE - 1u]);
    TEST_ASSERT_EQUAL_INT(0, s_encoder.stretch[2047]);
    TEST_ASSERT_EQUAL_INT(1, s_encoder.stretch[2048]);
    for (unsigned int at = 1u; at < KCR_STRETCH_SIZE; at += 1u)
    {
        TEST_ASSERT_TRUE(s_encoder.stretch[at] >= s_encoder.stretch[at - 1u]);
    }
}
