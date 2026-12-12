// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_kcr_tower.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/codecs/kcr/kcr_tower.c
#include "includes/codecs/kcr/kcr_internal.h"
#include "unity.h"

// the largest lattice of the cases, and room for two of its longest lines
#define TOWER_TEST_VALUES 512u
#define TOWER_TEST_LINE 128u

static int s_values[TOWER_TEST_VALUES];
static int s_original[TOWER_TEST_VALUES];
static int s_line[TOWER_TEST_LINE];
static unsigned long long s_state;

void setUp(void)
{
    s_state = 0x9E3779B97F4A7C15ULL;
}

void tearDown(void)
{
}

// a value in [-span, span] from xorshift64, the same draw on every run
static int tower_draw(int span)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return (int)(s_state % (2ULL * (unsigned long long)span + 1ULL)) - span;
}

void test_kcr_floor_shift_rounds_toward_minus_infinity_on_either_sign(void)
{
    TEST_ASSERT_EQUAL_INT64(2LL, kcr_floor_shift(5LL, 1u));
    TEST_ASSERT_EQUAL_INT64(-3LL, kcr_floor_shift(-5LL, 1u));
    TEST_ASSERT_EQUAL_INT64(-1LL, kcr_floor_shift(-4LL, 2u));
    TEST_ASSERT_EQUAL_INT64(-2LL, kcr_floor_shift(-3LL, 1u));
    TEST_ASSERT_EQUAL_INT64(0LL, kcr_floor_shift(0LL, 3u));
    TEST_ASSERT_EQUAL_INT64(-1LL, kcr_floor_shift(-1LL, 30u));
}

void test_kcr_tower_plan_halves_each_extent_until_every_extent_is_1(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 5ULL, 8ULL};
    KcrTower tower;
    kcr_tower_plan(extent, &tower);
    TEST_ASSERT_EQUAL_UINT(3u, tower.count);
    TEST_ASSERT_EQUAL_UINT64(40ULL, tower.stride[0]);
    TEST_ASSERT_EQUAL_UINT64(40ULL, tower.stride[1]);
    TEST_ASSERT_EQUAL_UINT64(8ULL, tower.stride[2]);
    TEST_ASSERT_EQUAL_UINT64(1ULL, tower.stride[3]);
    TEST_ASSERT_EQUAL_UINT64(5ULL, tower.floor[0].extent[2]);
    TEST_ASSERT_EQUAL_UINT64(8ULL, tower.floor[0].extent[3]);
    TEST_ASSERT_EQUAL_UINT64(3ULL, tower.floor[1].extent[2]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, tower.floor[1].extent[3]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, tower.floor[2].extent[2]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, tower.floor[2].extent[3]);
    const unsigned long long one[4] = {1ULL, 1ULL, 1ULL, 1ULL};
    kcr_tower_plan(one, &tower);
    TEST_ASSERT_EQUAL_UINT(0u, tower.count);
}

// The line 10, 20, 30, 50. Floor 0: the highs are 20 - floor((10 + 30) / 2) = 0 and 50 - floor((30 + 30) / 2) = 20,
// and the lows 10 + floor((0 + 0 + 2) / 4) = 10 and 30 + floor((0 + 20 + 2) / 4) = 35. Floor 1 lifts the lows 10, 35:
// the high is 35 - floor((10 + 10) / 2) = 25, and the low 10 + floor((25 + 25 + 2) / 4) = 23
void test_kcr_tower_lift_gives_the_53_coefficients_worked_by_hand(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 1ULL, 4ULL};
    const int line[4] = {10, 20, 30, 50};
    const int lifted[4] = {23, 25, 0, 20};
    KcrTower tower;
    kcr_tower_plan(extent, &tower);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_values[at] = line[at];
    }
    TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&tower, s_values, s_line));
    TEST_ASSERT_EQUAL_INT_ARRAY(lifted, s_values, 4u);
    kcr_tower_lower(&tower, s_values, s_line);
    TEST_ASSERT_EQUAL_INT_ARRAY(line, s_values, 4u);
}

void test_kcr_tower_lower_rebuilds_each_lattice_that_the_lift_lifted(void)
{
    // a 4D lattice, a line of odd length, a column, and a lattice along t alone
    const unsigned long long extents[4][4] = {{3ULL, 2ULL, 7ULL, 5ULL},
                                              {1ULL, 1ULL, 1ULL, 37ULL},
                                              {1ULL, 1ULL, 9ULL, 1ULL},
                                              {2ULL, 1ULL, 1ULL, 1ULL}};
    for (unsigned int case_at = 0u; case_at < 4u; case_at += 1u)
    {
        const unsigned long long *extent = extents[case_at];
        const unsigned int count = (unsigned int)(extent[0] * extent[1] * extent[2] * extent[3]);
        KcrTower tower;
        kcr_tower_plan(extent, &tower);
        unsigned int changed = 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            s_original[at] = tower_draw(1 << 20);
            s_values[at] = s_original[at];
        }
        TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&tower, s_values, s_line));
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            changed += (s_values[at] != s_original[at]) ? 1u : 0u;
        }
        TEST_ASSERT_GREATER_THAN_UINT(0u, changed);
        kcr_tower_lower(&tower, s_values, s_line);
        TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_values, count);
    }
}

// A line L, -L, L with L = 2^30 - 1 has the high -L - floor((L + L) / 2) = -2L, past the engine's limit
void test_kcr_tower_lift_refuses_a_coefficient_at_the_engine_limit(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 1ULL, 3ULL};
    const int wide = (1 << 30) - 1;
    KcrTower tower;
    kcr_tower_plan(extent, &tower);
    s_values[0] = wide;
    s_values[1] = -wide;
    s_values[2] = wide;
    TEST_ASSERT_EQUAL_INT(0, kcr_tower_lift(&tower, s_values, s_line));
    s_values[0] = 1 << 27;
    s_values[1] = -(1 << 27);
    s_values[2] = 1 << 27;
    TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&tower, s_values, s_line));
}

// A cap lowers the count of floors and never raises it, and a capped tower lowers what it lifted
void test_kcr_tower_limit_caps_the_floors_and_the_lattice_reads_back(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 13ULL, 29ULL};
    const unsigned int count = 13u * 29u;
    KcrTower tower;
    kcr_tower_plan(extent, &tower);
    const unsigned int floors = tower.count;
    kcr_tower_limit(&tower, 99u);
    TEST_ASSERT_EQUAL_UINT(floors, tower.count);
    for (unsigned int cap = 1u; cap <= 2u; cap += 1u)
    {
        kcr_tower_plan(extent, &tower);
        kcr_tower_limit(&tower, cap);
        TEST_ASSERT_EQUAL_UINT(cap, tower.count);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            s_original[at] = tower_draw(1 << 16);
            s_values[at] = s_original[at];
        }
        TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&tower, s_values, s_line));
        kcr_tower_lower(&tower, s_values, s_line);
        TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_values, count);
    }
}

// The 5/3 written as steps lifts to the built-in 5/3's coefficients, value for value
void test_kcr_tower_steps_of_the_53_give_the_built_in_53(void)
{
    static const KcrLiftStep steps[2] = {{1u, -1, 2u, {0, 1}, {1, 1}, 0LL, 1u}, {0u, 1, 2u, {-1, 0}, {1, 1}, 2LL, 2u}};
    const unsigned long long extent[4] = {3ULL, 2ULL, 7ULL, 5ULL};
    const unsigned int count = 3u * 2u * 7u * 5u;
    KcrTower built_in;
    KcrTower stepped;
    kcr_tower_plan(extent, &built_in);
    kcr_tower_plan(extent, &stepped);
    stepped.steps = steps;
    stepped.step_count = 2u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_original[at] = tower_draw(1 << 20);
        s_values[at] = s_original[at];
    }
    TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&built_in, s_values, s_line));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_values[count + at] = s_original[at];
    }
    TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&stepped, &s_values[count], s_line));
    TEST_ASSERT_EQUAL_INT_ARRAY(s_values, &s_values[count], count);
}

// Each ruleset lowers what it lifted, on a lattice of 4 axes, a line of odd length and a column
void test_kcr_tower_each_ruleset_lowers_what_it_lifted(void)
{
    const unsigned long long extents[3][4] = {{3ULL, 2ULL, 7ULL, 5ULL}, {1ULL, 1ULL, 1ULL, 37ULL}, {1ULL, 1ULL, 9ULL, 1ULL}};
    for (unsigned int which = KCR_RULESET_97M; which < KCR_RULESETS; which += 1u)
    {
        for (unsigned int case_at = 0u; case_at < 3u; case_at += 1u)
        {
            const unsigned long long *extent = extents[case_at];
            const unsigned int count = (unsigned int)(extent[0] * extent[1] * extent[2] * extent[3]);
            KcrTower tower;
            kcr_tower_plan(extent, &tower);
            kcr_tower_ruleset(&tower, which);
            TEST_ASSERT_EQUAL_UINT(2u, tower.step_count);
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                s_original[at] = tower_draw(1 << 20);
                s_values[at] = s_original[at];
            }
            TEST_ASSERT_EQUAL_INT(1, kcr_tower_lift(&tower, s_values, s_line));
            kcr_tower_lower(&tower, s_values, s_line);
            TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_values, count);
        }
    }
    KcrTower plain;
    const unsigned long long one[4] = {1ULL, 1ULL, 1ULL, 4ULL};
    kcr_tower_plan(one, &plain);
    kcr_tower_ruleset(&plain, KCR_RULESETS);
    TEST_ASSERT_EQUAL_UINT(0u, plain.step_count);
}

// The ruleset path refuses a coefficient at the engine's limit, as the 5/3 does
void test_kcr_tower_ruleset_refuses_a_coefficient_at_the_engine_limit(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 1ULL, 3ULL};
    const int wide = (1 << 30) - 1;
    KcrTower tower;
    kcr_tower_plan(extent, &tower);
    kcr_tower_ruleset(&tower, KCR_RULESET_137);
    s_values[0] = wide;
    s_values[1] = -wide;
    s_values[2] = wide;
    TEST_ASSERT_EQUAL_INT(0, kcr_tower_lift(&tower, s_values, s_line));
}
