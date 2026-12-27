// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tower_host.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// src/cu/engine/analysis/tower/tower_host.c
#include "includes/codecs/tower/tower_lifting.h"
#include "includes/file_defs/kcr/tower_format.h"
#include "unity.h"

#define TOWER_HOST_TEST_LANES 168000u

static int s_values[TOWER_HOST_TEST_LANES];
static int s_original[TOWER_HOST_TEST_LANES];
static int s_scratch[TOWER_HOST_TEST_LANES];
static unsigned long long s_state;

void setUp(void)
{
    s_state = 0x9E3779B97F4A7C15ULL;
}

void tearDown(void)
{
}

static int tower_host_draw(void)
{
    s_state ^= s_state << 13;
    s_state ^= s_state >> 7;
    s_state ^= s_state << 17;
    return (int)(s_state % 65536ULL) - 32768;
}

// The floors halve every extent, the odd one up, until each reaches 1. A lattice of one value has none
void test_tower_floors_halves_each_extent_until_each_is_one(void)
{
    TowerFloors floors;
    const unsigned long long frame[4] = {2ULL, 6ULL, 20ULL, 700ULL};
    tower_floors(frame, &floors);
    TEST_ASSERT_EQUAL_UINT(10u, floors.count);
    TEST_ASSERT_EQUAL_UINT64(700ULL, floors.step[0].extent[3]);
    TEST_ASSERT_EQUAL_UINT64(350ULL, floors.step[1].extent[3]);
    TEST_ASSERT_EQUAL_UINT64(3ULL, floors.step[1].extent[1]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, floors.step[9].extent[3]);
    TEST_ASSERT_EQUAL_UINT64(1ULL, floors.step[1].stride[3]);
    TEST_ASSERT_EQUAL_UINT64(700ULL * 20ULL * 6ULL, floors.step[1].stride[0]);
    const unsigned long long one[4] = {1ULL, 1ULL, 1ULL, 1ULL};
    tower_floors(one, &floors);
    TEST_ASSERT_EQUAL_UINT(0u, floors.count);
}

// The line 10, 20, 30, 50 by hand. The highs are 20 - (10 + 30) / 2 = 0 and 50 - 30 = 20, the end read again. The lows
// are 10 + (0 + 0 + 2) / 4 = 10 and 30 + (0 + 20 + 2) / 4 = 35. The floor of 2 then lifts 10 and 35: the high is
// 35 - 10 = 25 and the low 10 + (25 + 25 + 2) / 4 = 23. The lower gives the line back
void test_tower_host_lift_gives_the_5_3_of_a_line_worked_by_hand(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 1ULL, 4ULL};
    int values[4] = {10, 20, 30, 50};
    // two lines of the longest extent, as the lift reads its scratch
    int scratch[8];
    unsigned int floors = 0u;
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift(extent, values, scratch, &floors));
    TEST_ASSERT_EQUAL_UINT(2u, floors);
    const int lifted[4] = {23, 25, 0, 20};
    TEST_ASSERT_EQUAL_INT_ARRAY(lifted, values, 4u);
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lower(extent, values, scratch));
    const int line[4] = {10, 20, 30, 50};
    TEST_ASSERT_EQUAL_INT_ARRAY(line, values, 4u);
}

// The lower gives back each lattice that the lift took, of four axes, of three, of odd extents and of one value
void test_tower_host_lower_gives_back_each_lattice_that_the_lift_took(void)
{
    static const unsigned long long extents[6][4] = {{2ULL, 6ULL, 20ULL, 700ULL}, {3ULL, 5ULL, 17ULL, 9ULL},
                                                     {1ULL, 1ULL, 37ULL, 53ULL},  {7ULL, 3ULL, 2ULL, 33ULL},
                                                     {1ULL, 1ULL, 1ULL, 37ULL},   {1ULL, 1ULL, 1ULL, 1ULL}};
    for (unsigned int which = 0u; which < 6u; which += 1u)
    {
        const unsigned long long *extent = extents[which];
        const unsigned long long lanes = extent[0] * extent[1] * extent[2] * extent[3];
        for (unsigned long long at = 0ULL; at < lanes; at += 1ULL)
        {
            s_original[at] = tower_host_draw();
            s_values[at] = s_original[at];
        }
        unsigned int floors = 0u;
        TEST_ASSERT_TRUE(tower_host_scratch_ints(extent) <= TOWER_HOST_TEST_LANES);
        TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift(extent, s_values, s_scratch, &floors));
        TEST_ASSERT_EQUAL_INT64(0L, tower_host_lower(extent, s_values, s_scratch));
        TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_values, (unsigned int)lanes);
    }
}

// A high of 2^31 - 2 passes ENGINE_COEFFICIENT_LIMIT, and the lift errors there as the device's lift does
void test_tower_host_lift_refuses_a_coefficient_past_the_limit(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 1ULL, 3ULL};
    int values[3] = {-((1 << 30) - 1), (1 << 30) - 1, -((1 << 30) - 1)};
    int scratch[6];
    unsigned int floors = 0u;
    TEST_ASSERT_EQUAL_INT64(TOWER_ERROR, tower_host_lift(extent, values, scratch, &floors));
}

void test_tower_floor_shift_rounds_toward_minus_infinity_on_either_sign(void)
{
    TEST_ASSERT_EQUAL_INT64(2LL, tower_floor_shift(5LL, 1u));
    TEST_ASSERT_EQUAL_INT64(-3LL, tower_floor_shift(-5LL, 1u));
    TEST_ASSERT_EQUAL_INT64(-1LL, tower_floor_shift(-4LL, 2u));
    TEST_ASSERT_EQUAL_INT64(-2LL, tower_floor_shift(-3LL, 1u));
    TEST_ASSERT_EQUAL_INT64(0LL, tower_floor_shift(0LL, 3u));
    TEST_ASSERT_EQUAL_INT64(-1LL, tower_floor_shift(-1LL, 30u));
}

// A floor of 5 x 8 splits y and x. Its subband high in x starts at 4 along x, and the one high in y at 3 along y, the
// longer low half first. An axis of 1 does not split, and every subband holds it whole
void test_tower_split_and_subband_place_each_subband_of_a_floor(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 5ULL, 8ULL};
    const unsigned int split = tower_split(extent);
    TEST_ASSERT_EQUAL_UINT(4u | 8u, split);
    unsigned long long origin[4];
    unsigned long long size[4];
    tower_subband(extent, split, 8u, origin, size);
    TEST_ASSERT_EQUAL_UINT64(0ULL, origin[2]);
    TEST_ASSERT_EQUAL_UINT64(3ULL, size[2]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, origin[3]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, size[3]);
    tower_subband(extent, split, 4u, origin, size);
    TEST_ASSERT_EQUAL_UINT64(3ULL, origin[2]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, size[2]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, origin[3]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, size[3]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, origin[0]);
    TEST_ASSERT_EQUAL_UINT64(1ULL, size[0]);
    const unsigned long long one[4] = {1ULL, 1ULL, 1ULL, 1ULL};
    TEST_ASSERT_EQUAL_UINT(0u, tower_split(one));
}

// A cap lowers the count of floors and never raises it, and a capped tower lowers what it lifted
void test_tower_host_lift_by_caps_the_floors_and_the_lattice_reads_back(void)
{
    const unsigned long long extent[4] = {1ULL, 1ULL, 13ULL, 29ULL};
    const unsigned int count = 13u * 29u;
    unsigned int floors = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_values[at] = tower_host_draw();
    }
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift_by(extent, 0, 0u, 99u, s_values, s_scratch, &floors));
    TEST_ASSERT_EQUAL_UINT(5u, floors);
    for (unsigned int cap = 1u; cap <= 2u; cap += 1u)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            s_original[at] = tower_host_draw();
            s_values[at] = s_original[at];
        }
        TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift_by(extent, 0, 0u, cap, s_values, s_scratch, &floors));
        TEST_ASSERT_EQUAL_UINT(cap, floors);
        TEST_ASSERT_EQUAL_INT64(0L, tower_host_lower_by(extent, 0, 0u, cap, s_values, s_scratch));
        TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_values, count);
    }
}

// The 5/3 written as steps, as tower_record.cu writes it, lifts to the 5/3's coefficients value for value
void test_tower_host_lift_by_the_5_3_as_steps_gives_the_5_3(void)
{
    static const TowerLiftingStep steps[2] = {
        {TOWER_BAND_HIGH, -1, 2u, {0, 1, 0, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0, 0, 0}, 0u, 1u},
        {TOWER_BAND_LOW, 1, 2u, {-1, 0, 0, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0, 0, 0}, 2u, 2u}};
    const unsigned long long extent[4] = {3ULL, 2ULL, 7ULL, 5ULL};
    const unsigned int count = 3u * 2u * 7u * 5u;
    unsigned int floors = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_original[at] = tower_host_draw();
        s_values[at] = s_original[at];
    }
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift(extent, s_values, s_scratch, &floors));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_values[count + at] = s_original[at];
    }
    TEST_ASSERT_EQUAL_INT64(0L, tower_host_lift_by(extent, steps, 2u, 99u, &s_values[count], s_scratch, &floors));
    TEST_ASSERT_EQUAL_INT_ARRAY(s_values, &s_values[count], count);
}

// Each ruleset lowers what it lifted, on a lattice of 4 axes, a line of odd length and a column. It refuses a
// coefficient past the limit as the 5/3 does
void test_tower_host_lift_by_each_ruleset_lowers_what_it_lifted(void)
{
    const TowerLiftingStep *rulesets[2] = {TOWER_RULESET_97M, TOWER_RULESET_137};
    const unsigned long long extents[3][4] = {
        {3ULL, 2ULL, 7ULL, 5ULL}, {1ULL, 1ULL, 1ULL, 37ULL}, {1ULL, 1ULL, 9ULL, 1ULL}};
    unsigned int floors = 0u;
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        for (unsigned int case_at = 0u; case_at < 3u; case_at += 1u)
        {
            const unsigned long long *extent = extents[case_at];
            const unsigned int count = (unsigned int)(extent[0] * extent[1] * extent[2] * extent[3]);
            for (unsigned int at = 0u; at < count; at += 1u)
            {
                s_original[at] = tower_host_draw();
                s_values[at] = s_original[at];
            }
            TEST_ASSERT_EQUAL_INT64(0L,
                                    tower_host_lift_by(extent, rulesets[which], 2u, 99u, s_values, s_scratch, &floors));
            TEST_ASSERT_EQUAL_INT64(0L, tower_host_lower_by(extent, rulesets[which], 2u, 99u, s_values, s_scratch));
            TEST_ASSERT_EQUAL_INT_ARRAY(s_original, s_values, count);
        }
    }
    const unsigned long long line[4] = {1ULL, 1ULL, 1ULL, 3ULL};
    const int wide = (1 << 30) - 1;
    int values[3] = {wide, -wide, wide};
    int scratch[8];
    TEST_ASSERT_EQUAL_INT64(TOWER_ERROR,
                            tower_host_lift_by(line, TOWER_RULESET_137, 2u, 99u, values, scratch, &floors));
}

// The scratch of a lift is two lines along each axis, times the lines the host lifts at once there. That is one line
// along x, and up to TOWER_HOST_BLOCK neighbors along x on the other axes. It is never past two ints a lane
void test_tower_host_scratch_ints_gives_two_lines_times_the_block_of_each_axis(void)
{
    const unsigned long long one[4] = {1ULL, 1ULL, 1ULL, 1ULL};
    const unsigned long long line[4] = {1ULL, 1ULL, 1ULL, 37ULL};
    const unsigned long long narrow[4] = {3ULL, 5ULL, 17ULL, 9ULL};
    const unsigned long long frame[4] = {1ULL, 1ULL, 37ULL, 53ULL};
    const unsigned long long wide[4] = {2ULL, 6ULL, 20ULL, 700ULL};
    TEST_ASSERT_EQUAL_UINT64(2ULL, tower_host_scratch_ints(one));
    TEST_ASSERT_EQUAL_UINT64(74ULL, tower_host_scratch_ints(line));
    // nine columns lift at once along y: 2 x 17 x 9
    TEST_ASSERT_EQUAL_UINT64(306ULL, tower_host_scratch_ints(narrow));
    // sixteen columns lift at once along y: 2 x 37 x 16
    TEST_ASSERT_EQUAL_UINT64(1184ULL, tower_host_scratch_ints(frame));
    // the line along x is the longest: 2 x 700
    TEST_ASSERT_EQUAL_UINT64(1400ULL, tower_host_scratch_ints(wide));
    const unsigned long long *extents[5] = {one, line, narrow, frame, wide};
    for (unsigned int which = 0u; which < 5u; which += 1u)
    {
        const unsigned long long *extent = extents[which];
        TEST_ASSERT_TRUE(tower_host_scratch_ints(extent) <= (2ULL * extent[0] * extent[1] * extent[2] * extent[3]));
    }
}
