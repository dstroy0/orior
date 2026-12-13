// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tower_host.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// src/cu/engine/analysis/tower/tower_host.c
//
// The suite takes the source in whole. The source is plain C, and the engine's library holds it, which the CLI's
// library does not
#include "src/cu/engine/analysis/tower/tower_host.c"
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
    int scratch[4];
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
    int scratch[3];
    unsigned int floors = 0u;
    TEST_ASSERT_EQUAL_INT64(TOWER_ERROR, tower_host_lift(extent, values, scratch, &floors));
}
