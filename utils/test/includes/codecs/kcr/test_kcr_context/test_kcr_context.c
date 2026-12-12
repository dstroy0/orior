// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_kcr_context.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/codecs/kcr/kcr_context.c
#include "includes/codecs/kcr/kcr_internal.h"
#include "unity.h"

#define CONTEXT_TEST_VALUES 4096u
#define CONTEXT_TEST_LINE 256u
#define CONTEXT_TEST_BYTES (CONTEXT_TEST_VALUES * 8u)

static KcrModel s_encoder;
static KcrModel s_decoder;
static int s_original[CONTEXT_TEST_VALUES];
static int s_lifted[CONTEXT_TEST_VALUES];
static int s_previous[CONTEXT_TEST_VALUES];
static int s_decoded[CONTEXT_TEST_VALUES];
static int s_line[CONTEXT_TEST_LINE];
static unsigned char s_bytes[CONTEXT_TEST_BYTES];
static unsigned long long s_state;
// the floors that context_round_trip caps its tower at; setUp leaves every floor
static unsigned int s_floors;
// the wavelet that context_round_trip lifts by; setUp gives the 5/3
static unsigned int s_ruleset;

void setUp(void)
{
    s_state = 0xD1B54A32D192ED03ULL;
    s_floors = 99u;
    s_ruleset = KCR_RULESET_53;
    kcr_model_reset(&s_encoder, 1u);
    kcr_model_reset(&s_decoder, 1u);
}

void tearDown(void)
{
}

static int context_draw(int span)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return (int)(s_state % (2ULL * (unsigned long long)span + 1ULL)) - span;
}

static unsigned int context_count(const unsigned long long extent[4])
{
    return (unsigned int)(extent[0] * extent[1] * extent[2] * extent[3]);
}

// a lattice as a frame difference reads: a smooth ramp where something moved, and a small noise everywhere
static void context_lattice(const unsigned long long extent[4])
{
    const unsigned int count = context_count(extent);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int ramp = ((at % 17u) < 5u) ? (int)(at % 61u) - 30 : 0;
        s_original[at] = ramp + context_draw(3);
    }
}

// The lattice `s_original` lifted and coded, with `previous` in the context where it is not 0, then decoded and
// lowered: the count of bytes. The decode reads the coefficients back, and the lower the samples
static unsigned long long context_round_trip(const unsigned long long extent[4], const int *previous)
{
    const unsigned int count = context_count(extent);
    KcrTower tower;
    kcr_tower_plan(extent, &tower);
    kcr_tower_limit(&tower, s_floors);
    kcr_tower_ruleset(&tower, s_ruleset);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_lifted[at] = s_original[at];
        s_decoded[at] = 0;
    }
    TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&tower, s_lifted, s_line));
    const KcrContextSource source = {previous};
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, CONTEXT_TEST_BYTES);
    kcr_context_code(&tower, s_lifted, &source, &s_encoder, &range);
    const unsigned long long length = kcr_range_finish(&range);
    TEST_ASSERT_EQUAL_INT(0, range.overflow);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    kcr_context_code(&tower, s_decoded, &source, &s_decoder, &range);
    TEST_ASSERT_EQUAL_INT_ARRAY(s_lifted, s_decoded, count);
    kcr_tower_lower(&tower, s_decoded, s_line);
    TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_decoded, count);
    return length;
}

void test_kcr_context_code_reads_back_a_lifted_frame(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 37ULL, 53ULL};
    context_lattice(extent);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(extent, 0));
}

// The coder codes the second volume with the first one's coefficients in its context, as a decoder has them by then
void test_kcr_context_code_reads_back_a_volume_with_the_previous_lattice_in_its_context(void)
{
    const unsigned long long extent[4] = {4ULL, 1ULL, 16ULL, 24ULL};
    const unsigned int count = context_count(extent);
    context_lattice(extent);
    (void)context_round_trip(extent, 0);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_previous[at] = s_lifted[at];
    }
    context_lattice(extent);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(extent, s_previous));
}

// Each of the 4,096 zeros sits in the bucket of zero neighbors, which learns them at a small fraction of a bit
void test_kcr_context_code_packs_a_lattice_of_zeros_into_a_few_bytes(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 64ULL, 64ULL};
    for (unsigned int at = 0u; at < context_count(extent); at += 1u)
    {
        s_original[at] = 0;
    }
    TEST_ASSERT_LESS_THAN_UINT64(64ULL, context_round_trip(extent, 0));
}

void test_kcr_context_code_reads_back_one_value_and_a_line_of_odd_length(void)
{
    const unsigned long long one[4] = {1ULL, 1ULL, 1ULL, 1ULL};
    s_original[0] = -12345;
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(one, 0));
    const unsigned long long line[4] = {1ULL, 1ULL, 1ULL, 37ULL};
    context_lattice(line);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(line, 0));
}

// A tower capped at one floor and at two: the root is then most of the lattice, and it reads back
void test_kcr_context_code_reads_back_a_tower_of_one_floor_and_of_two(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 37ULL, 53ULL};
    for (unsigned int floors = 1u; floors <= 2u; floors += 1u)
    {
        s_floors = floors;
        context_lattice(extent);
        TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(extent, 0));
    }
}

// Each of the four axes splits. Thus the last subband of a floor reads the 14 subbands coded before it, at the same
// place. Each extent is odd. Thus a sibling is one shorter than its subband on an axis, and it reads its last index there
void test_kcr_context_code_reads_back_a_lattice_whose_subbands_read_their_siblings(void)
{
    const unsigned long long extent[4] = {3ULL, 3ULL, 11ULL, 13ULL};
    context_lattice(extent);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(extent, 0));
}

// A frame lifted by each of 9/7-M and 13/7 codes and reads back, its coefficients and its samples
void test_kcr_context_code_reads_back_a_frame_of_each_ruleset(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 37ULL, 53ULL};
    for (unsigned int which = KCR_RULESET_97M; which < KCR_RULESETS; which += 1u)
    {
        s_ruleset = which;
        context_lattice(extent);
        TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(extent, 0));
    }
}
