// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_print_pair.cu: the program of print_pair.cu, which gives two members' prints a closeness. It reads each band of
// both members, takes the size of each difference, and sums the sizes. The output is the ceiling less that sum.
#include "engine/nbody/print_pair/print_pair_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

static EngineRecordStep s_program[PRINT_PAIR_STEPS];
static unsigned int s_outputs[PRINT_PAIR_OUTPUTS];

// the place of the last sum of the sizes, after the first sum and one sum for each band past the second
static const unsigned int s_distance = (4u * PRINT_PAIR_BANDS) + PRINT_PAIR_BANDS - 2u;

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_program, .bytes = EMBED_SIZEOF(s_program), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_outputs, .bytes = EMBED_SIZEOF(s_outputs), .val = 0);
    (void)print_pair_program(s_program, s_outputs);
}

void tearDown(void)
{
}

void test_the_program_fills_every_step(void)
{
    TEST_ASSERT_EQUAL_INT64((long)PRINT_PAIR_STEPS, print_pair_program(s_program, s_outputs));
    TEST_ASSERT_EQUAL_UINT(36u, PRINT_PAIR_STEPS);
}

void test_each_band_is_read_from_both_members(void)
{
    for (unsigned int band = 0u; band < PRINT_PAIR_BANDS; band += 1u)
    {
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD_SIGNED, (int)s_program[band].operation);
        TEST_ASSERT_EQUAL_UINT(band, s_program[band].left);
        TEST_ASSERT_EQUAL_UINT(0u, s_program[band].member);
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_FIELD_SIGNED, (int)s_program[PRINT_PAIR_BANDS + band].operation);
        TEST_ASSERT_EQUAL_UINT(band, s_program[PRINT_PAIR_BANDS + band].left);
        TEST_ASSERT_EQUAL_UINT(1u, s_program[PRINT_PAIR_BANDS + band].member);
    }
}

void test_each_band_takes_the_size_of_its_difference(void)
{
    for (unsigned int band = 0u; band < PRINT_PAIR_BANDS; band += 1u)
    {
        const EngineRecordStep *const apart = &s_program[(2u * PRINT_PAIR_BANDS) + band];
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_DIFFERENCE, (int)apart->operation);
        TEST_ASSERT_EQUAL_UINT(band, apart->left);
        TEST_ASSERT_EQUAL_UINT(PRINT_PAIR_BANDS + band, apart->right);
        const EngineRecordStep *const size = &s_program[(3u * PRINT_PAIR_BANDS) + band];
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_ABSOLUTE, (int)size->operation);
        TEST_ASSERT_EQUAL_UINT((2u * PRINT_PAIR_BANDS) + band, size->left);
    }
}

void test_the_sizes_are_summed_in_a_chain(void)
{
    const unsigned int sizes = 3u * PRINT_PAIR_BANDS;
    const unsigned int first = 4u * PRINT_PAIR_BANDS;
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_SUM, (int)s_program[first].operation);
    TEST_ASSERT_EQUAL_UINT(sizes, s_program[first].left);
    TEST_ASSERT_EQUAL_UINT(sizes + 1u, s_program[first].right);
    for (unsigned int band = 2u; band < PRINT_PAIR_BANDS; band += 1u)
    {
        const EngineRecordStep *const sum = &s_program[first + band - 1u];
        TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_SUM, (int)sum->operation);
        TEST_ASSERT_EQUAL_UINT(first + band - 2u, sum->left);
        TEST_ASSERT_EQUAL_UINT(sizes + band, sum->right);
    }
}

void test_the_ceiling_is_written_as_its_low_and_high_words(void)
{
    TEST_ASSERT_EQUAL_UINT64(1275ULL, PRINT_PAIR_CEILING);
    const EngineRecordStep *const ceiling = &s_program[s_distance + 1u];
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_CONSTANT, (int)ceiling->operation);
    TEST_ASSERT_EQUAL_UINT(1275u, ceiling->left);
    TEST_ASSERT_EQUAL_UINT(0u, ceiling->right);
}

void test_the_output_is_the_ceiling_less_the_summed_sizes(void)
{
    TEST_ASSERT_EQUAL_UINT(PRINT_PAIR_STEPS - 1u, s_outputs[0]);
    const EngineRecordStep *const closeness = &s_program[s_outputs[0]];
    TEST_ASSERT_EQUAL_INT((int)ENGINE_RECORD_DIFFERENCE, (int)closeness->operation);
    TEST_ASSERT_EQUAL_UINT(s_distance + 1u, closeness->left);
    TEST_ASSERT_EQUAL_UINT(s_distance, closeness->right);
}
