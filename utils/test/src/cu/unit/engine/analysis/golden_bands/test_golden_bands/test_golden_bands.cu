// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_golden_bands.cu: the golden ladder of golden_bands.cu, whose rungs are the Fibonacci numbers from zero. A value's
// band counts the rungs from the second that do not pass it. A band's floor is its rung, and the last rung holds above it.
#include "engine/analysis/golden_bands/golden_bands_wrap.cu"
#include "unity.h"

// F(91), the last rung of a ladder of 92 rungs, and the largest Fibonacci number below 2 to the 63
static const unsigned long long s_last_rung = 4660046610375530309ULL;

void setUp(void)
{
}

void tearDown(void)
{
}

void test_the_ladder_has_the_rungs_the_engine_names(void)
{
    TEST_ASSERT_EQUAL_UINT(92u, DAMP_BANDS);
}

void test_zero_is_in_band_zero(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, band_of(0ULL));
}

void test_one_passes_both_rungs_of_one(void)
{
    TEST_ASSERT_EQUAL_UINT(2u, band_of(1ULL));
}

void test_a_value_between_two_rungs_takes_the_band_of_the_lower(void)
{
    TEST_ASSERT_EQUAL_UINT(3u, band_of(2ULL));
    TEST_ASSERT_EQUAL_UINT(4u, band_of(3ULL));
    TEST_ASSERT_EQUAL_UINT(4u, band_of(4ULL));
    TEST_ASSERT_EQUAL_UINT(5u, band_of(5ULL));
    TEST_ASSERT_EQUAL_UINT(5u, band_of(7ULL));
    TEST_ASSERT_EQUAL_UINT(6u, band_of(8ULL));
}

void test_the_largest_value_is_in_the_last_band(void)
{
    TEST_ASSERT_EQUAL_UINT(91u, band_of(s_last_rung));
    TEST_ASSERT_EQUAL_UINT(91u, band_of(~0ULL));
    TEST_ASSERT_EQUAL_UINT(90u, band_of(s_last_rung - 1ULL));
}

void test_a_band_floor_is_its_rung(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, band_floor(0u));
    TEST_ASSERT_EQUAL_UINT64(1ULL, band_floor(1u));
    TEST_ASSERT_EQUAL_UINT64(1ULL, band_floor(2u));
    TEST_ASSERT_EQUAL_UINT64(2ULL, band_floor(3u));
    TEST_ASSERT_EQUAL_UINT64(55ULL, band_floor(10u));
    TEST_ASSERT_EQUAL_UINT64(s_last_rung, band_floor(91u));
}

void test_a_band_past_the_ladder_takes_the_last_rung(void)
{
    TEST_ASSERT_EQUAL_UINT64(s_last_rung, band_floor(92u));
    TEST_ASSERT_EQUAL_UINT64(s_last_rung, band_floor(4000000000u));
}

void test_a_value_stands_from_the_floor_of_its_band_up_to_the_next(void)
{
    static const unsigned long long values[] = {1ULL, 4ULL, 5ULL, 6ULL, 100ULL, 1000000ULL, 123456789012ULL};
    for (unsigned int each = 0u; each < (unsigned int)(sizeof(values) / sizeof(values[0])); each += 1u)
    {
        const unsigned int band = band_of(values[each]);
        TEST_ASSERT_TRUE(band_floor(band) <= values[each]);
        TEST_ASSERT_TRUE(values[each] < band_floor(band + 1u));
    }
}

void test_a_count_goes_through_whole_where_bands_are_off(void)
{
    TEST_ASSERT_EQUAL_UINT64(7ULL, band_or_count(0u, 7ULL));
    TEST_ASSERT_EQUAL_UINT64(~0ULL, band_or_count(0u, ~0ULL));
}

void test_a_count_goes_through_as_its_band_where_bands_are_on(void)
{
    TEST_ASSERT_EQUAL_UINT64(5ULL, band_or_count(1u, 7ULL));
    TEST_ASSERT_EQUAL_UINT64(5ULL, band_or_count(9u, 7ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, band_or_count(1u, 0ULL));
}
