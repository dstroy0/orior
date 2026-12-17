// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_kcr_context.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// src/cu/engine/analysis/compression/kcr_context.c
#include "src/cu/engine/analysis/compression/kcr_internal.h"
#include "unity.h"

#define CONTEXT_TEST_VALUES 4096u
#define CONTEXT_TEST_BYTES (CONTEXT_TEST_VALUES * 8u)

static KcrModel s_encoder;
static KcrModel s_decoder;
static int s_original[CONTEXT_TEST_VALUES];
static int s_lifted[CONTEXT_TEST_VALUES];
static int s_previous[CONTEXT_TEST_VALUES];
static int s_decoded[CONTEXT_TEST_VALUES];
// the scratch of the tower; each round trip checks that tower_host_scratch_ints fits it
static int s_scratch[CONTEXT_TEST_VALUES];
static unsigned char s_bytes[CONTEXT_TEST_BYTES];
static unsigned long long s_state;
// the floors that context_round_trip caps its tower at; setUp leaves every floor
static unsigned int s_floors;
// the wavelet that context_round_trip lifts by; setUp gives the 5/3
static const TowerLiftingStep *s_rules;

void setUp(void)
{
    s_state = 0xD1B54A32D192ED03ULL;
    s_floors = 99u;
    s_rules = 0;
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
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_lifted[at] = s_original[at];
        s_decoded[at] = 0;
    }
    unsigned int floors = 0u;
    TEST_ASSERT_TRUE(tower_host_scratch_ints(extent) <= (sizeof(s_scratch) / sizeof(s_scratch[0])));
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift_by(extent, s_rules, 2u, s_floors, s_lifted, s_scratch, &floors));
    const KcrContextSource source = {previous};
    KcrRange range;
    kcr_range_start(&range, KCR_ROLE_ENCODE, s_bytes, CONTEXT_TEST_BYTES);
    kcr_context_code(extent, floors, s_lifted, &source, &s_encoder, &range);
    const unsigned long long length = kcr_range_finish(&range);
    TEST_ASSERT_EQUAL_INT(0, range.overflow);
    kcr_range_start(&range, KCR_ROLE_DECODE, s_bytes, length);
    kcr_context_code(extent, floors, s_decoded, &source, &s_decoder, &range);
    TEST_ASSERT_EQUAL_INT_ARRAY(s_lifted, s_decoded, count);
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lower_by(extent, s_rules, 2u, s_floors, s_decoded, s_scratch));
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

// The walk's record: each visit's index, its value and its first model's context, in the walk's order
typedef struct
{
    unsigned int visits;
    unsigned int at[CONTEXT_TEST_VALUES];
    int value[CONTEXT_TEST_VALUES];
    unsigned int context[CONTEXT_TEST_VALUES];
    unsigned int seen[CONTEXT_TEST_VALUES];
    int placing;
    unsigned int mismatches;
} ContextWalk;

static ContextWalk s_walk;

// The first walk's visit keeps each value and its context. The second walk's visit writes the value kept at its turn,
// as a decoder does, and counts each context that differs from the kept one
static void context_walk_visit(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    ContextWalk *walk = (ContextWalk *)user;
    const unsigned int turn = walk->visits;
    const unsigned int context = (contexts->class_at * KCR_BUCKETS) + contexts->bucket;
    if (walk->placing != 0)
    {
        walk->mismatches += ((walk->at[turn] != (unsigned int)at) || (walk->context[turn] != context)) ? 1u : 0u;
        values[at] = walk->value[turn];
    }
    else
    {
        walk->at[turn] = (unsigned int)at;
        walk->value[turn] = values[at];
        walk->context[turn] = context;
        walk->seen[at] += 1u;
    }
    walk->visits = turn + 1u;
}

// The walk visits each value of a lifted volume once, with the previous lattice in its context. A second walk starts
// from zeros and puts each value back at its turn. It meets the same indexes and the same contexts. Thus each context
// reads only the values put before it, and a decoder can rebuild it
void test_kcr_context_walk_visits_each_value_once_in_contexts_a_decoder_rebuilds(void)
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
    (void)context_round_trip(extent, s_previous);
    const KcrContextSource source = {s_previous};
    s_walk.visits = 0u;
    s_walk.placing = 0;
    s_walk.mismatches = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_walk.seen[at] = 0u;
    }
    kcr_context_walk(extent, TOWER_FLOORS_MAX, s_lifted, &source, context_walk_visit, &s_walk);
    TEST_ASSERT_EQUAL_UINT(count, s_walk.visits);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(1u, s_walk.seen[at]);
        TEST_ASSERT_LESS_THAN_UINT(KCR_CLASSES * KCR_BUCKETS, s_walk.context[at]);
        s_decoded[at] = 0;
    }
    s_walk.visits = 0u;
    s_walk.placing = 1;
    kcr_context_walk(extent, TOWER_FLOORS_MAX, s_decoded, &source, context_walk_visit, &s_walk);
    TEST_ASSERT_EQUAL_UINT(0u, s_walk.mismatches);
    TEST_ASSERT_EQUAL_INT_ARRAY(s_lifted, s_decoded, count);
}

// A frame lifted by each of 9/7-M and 13/7 codes and reads back, its coefficients and its samples
void test_kcr_context_code_reads_back_a_frame_of_each_ruleset(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 37ULL, 53ULL};
    const TowerLiftingStep *rulesets[2] = {TOWER_RULESET_97M, TOWER_RULESET_137};
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        s_rules = rulesets[which];
        context_lattice(extent);
        TEST_ASSERT_GREATER_THAN_UINT64(0ULL, context_round_trip(extent, 0));
    }
}
