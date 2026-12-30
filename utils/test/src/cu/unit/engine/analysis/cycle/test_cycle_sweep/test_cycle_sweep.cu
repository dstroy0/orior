// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cycle_sweep.cu: the reflection of cycle_sweep.cu, which folds a position into a row of a length as a mirror at
// each end does. A place inside the row stays. A place past an end comes back from that end.
#include "engine/analysis/cycle/cycle_sweep_wrap.cu"
#include "unity.h"

void setUp(void)
{
}

void tearDown(void)
{
}

void test_a_place_inside_the_row_stays(void)
{
    for (long long place = 0LL; place < 5LL; place += 1LL)
    {
        TEST_ASSERT_EQUAL_UINT64((unsigned long long)place, cycle_reflect(place, 5LL));
    }
}

void test_a_place_before_the_row_comes_back_from_its_start(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_reflect(-1LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, cycle_reflect(-2LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, cycle_reflect(-5LL, 5LL));
}

void test_a_place_after_the_row_comes_back_from_its_end(void)
{
    TEST_ASSERT_EQUAL_UINT64(4ULL, cycle_reflect(5LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, cycle_reflect(6LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_reflect(9LL, 5LL));
}

void test_a_place_more_than_one_row_away_folds_again(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_reflect(10LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, cycle_reflect(11LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, cycle_reflect(15LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, cycle_reflect(-6LL, 5LL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_reflect(-11LL, 5LL));
}

void test_a_row_of_one_place_holds_every_place_at_zero(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_reflect(-7LL, 1LL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_reflect(0LL, 1LL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cycle_reflect(1000LL, 1LL));
}

void test_the_fold_repeats_at_twice_the_length_and_mirrors_about_the_start(void)
{
    for (long long place = -40LL; place < 40LL; place += 1LL)
    {
        const unsigned long long folded = cycle_reflect(place, 7LL);
        TEST_ASSERT_TRUE(folded < 7ULL);
        TEST_ASSERT_EQUAL_UINT64(folded, cycle_reflect(place + 14LL, 7LL));
        TEST_ASSERT_EQUAL_UINT64(folded, cycle_reflect(-1LL - place, 7LL));
    }
}
