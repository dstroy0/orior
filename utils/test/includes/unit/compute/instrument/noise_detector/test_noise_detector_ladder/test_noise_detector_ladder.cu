// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_noise_detector_ladder.cu: the ladder of one voxel over ten frames, which are two blocks of five. The first block
// is 10, 10, 10, 10 and 15, with k2 = 5, k3 = 25 and k4 = 125. The second block has one value, and its cumulants are 0.
// The level of a block is the mean of the other block. The lines through two such points come from hand arithmetic.
#include "compute/instrument/noise_detector/noise_detector_ladder_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

#define LADDER_TEST_FRAMES 10u

static unsigned short s_volume[LADDER_TEST_FRAMES];
static unsigned long long s_extent[4];
static NoiseSettings s_settings;
static NoiseLadderSums s_sums;
static NoiseLadderMeasurement s_measurement;
static EngineError s_error;
static const unsigned int s_place = (unsigned int)platform_place_g_engine_owner;

// 1 where the exact integer has the value `expected`
static int exact_is(const OriorExactInteger *value, long long expected)
{
    OriorExactInteger wanted;
    noise_exact_word(&wanted, (unsigned long long)((expected < 0LL) ? -expected : expected));
    wanted.sign = (expected < 0LL) ? -wanted.sign : wanted.sign;
    return orior_exact_compare(value, &wanted) == 0;
}

// the second block at one value
static void second_block(unsigned short value)
{
    for (unsigned int frame = 5u; frame < LADDER_TEST_FRAMES; frame += 1u)
    {
        s_volume[frame] = value;
    }
}

static long read_volume(void)
{
    return noise_ladder_volume(s_volume, s_extent, &s_settings, &s_measurement, s_place, &s_error);
}

// the call refuses the volume, and it leaves the measurement as the test gave it
static void refused(long answer)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, answer);
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT64(77ULL, s_measurement.blocks);
}

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_settings, .bytes = EMBED_SIZEOF(s_settings), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_measurement, .bytes = EMBED_SIZEOF(s_measurement), .val = 0);
    s_measurement.blocks = 77ULL;
    // every voxel that changes is in the share, and none is too loud
    s_settings.static_share = 1ULL;
    s_settings.quiet_floor = 100000000ULL;
    s_settings.level_past = NOISE_LEVEL_GRAIN;
    s_extent[0] = LADDER_TEST_FRAMES;
    s_extent[1] = 1ULL;
    s_extent[2] = 1ULL;
    s_extent[3] = 1ULL;
    for (unsigned int frame = 0u; frame < 5u; frame += 1u)
    {
        s_volume[frame] = (frame == 4u) ? 15u : 10u;
    }
    second_block(20u);
}

void tearDown(void)
{
}

void test_the_sums_of_the_two_blocks(void)
{
    unsigned long long left_out = 9ULL;
    TEST_ASSERT_EQUAL_INT64(
        0L, noise_ladder_sample(s_volume, s_extent, &s_settings, &s_sums, &left_out, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT64(0ULL, left_out);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_sums.blocks);
    // the first block sits at the 100 of the second, and the second at the 55 of the first
    TEST_ASSERT_EQUAL_UINT64(155ULL, s_sums.along.low);
    TEST_ASSERT_EQUAL_UINT64(13025ULL, s_sums.along_square.low);
    TEST_ASSERT_EQUAL_UINT64(100ULL, s_sums.measured[0].raised.low);
    TEST_ASSERT_EQUAL_UINT64(1500ULL, s_sums.measured[1].raised.low);
    TEST_ASSERT_EQUAL_UINT64(15000ULL, s_sums.measured[2].raised.low);
    TEST_ASSERT_EQUAL_UINT64(10000ULL, s_sums.cross[0].raised.low);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_sums.measured[1].lowered.low);
}

void test_a_block_with_a_value_far_from_its_mean_is_left_out(void)
{
    unsigned long long left_out = 9ULL;
    s_volume[9] = 2000u;
    TEST_ASSERT_EQUAL_INT64(
        0L, noise_ladder_sample(s_volume, s_extent, &s_settings, &s_sums, &left_out, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT64(1ULL, left_out);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_sums.blocks);
    // the call leaves the second block out, and that block still gives the first one its level
    TEST_ASSERT_EQUAL_UINT64(2080ULL, s_sums.along.low);
}

void test_the_line_of_the_variance(void)
{
    TEST_ASSERT_EQUAL_INT64(0L, read_volume());
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_measurement.blocks);
    // k2 goes from 0 at the level 11 to 5 at the level 20
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[0].slope, 22500LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[0].intercept, -247500LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[0].denominator, 40500LL));
}

void test_the_lines_of_the_third_and_the_fourth_cumulant(void)
{
    TEST_ASSERT_EQUAL_INT64(0L, read_volume());
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[1].slope, 337500LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[1].denominator, 121500LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[2].slope, 3375000LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[2].denominator, 243000LL));
}

void test_the_offset_is_the_level_where_the_lines_meet_zero(void)
{
    TEST_ASSERT_EQUAL_INT64(0L, read_volume());
    TEST_ASSERT_EQUAL_INT(1, s_measurement.rising);
    TEST_ASSERT_EQUAL_INT(1, s_measurement.convex);
    TEST_ASSERT_EQUAL_INT(1, s_measurement.tail);
    // 3712500 over 337500 is the level 11, where the variance is 0 too
    TEST_ASSERT_TRUE(exact_is(&s_measurement.offset, 3712500LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.offset_denominator, 337500LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.read_square, 0LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.read_square_denominator, 13668750000LL));
}

void test_a_falling_ladder_keeps_a_positive_denominator(void)
{
    // the noise is now at the level 5, below the level 11 of the quiet block
    second_block(5u);
    TEST_ASSERT_EQUAL_INT64(0L, read_volume());
    TEST_ASSERT_EQUAL_INT(0, s_measurement.rising);
    TEST_ASSERT_TRUE(exact_is(&s_measurement.cumulant[1].slope, -225000LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.offset, 2475000LL));
    TEST_ASSERT_TRUE(exact_is(&s_measurement.offset_denominator, 225000LL));
}

void test_a_volume_of_one_block_is_refused(void)
{
    s_extent[0] = 9ULL;
    refused(read_volume());
}

void test_a_volume_of_too_many_frames_is_refused(void)
{
    s_extent[0] = 65540ULL;
    refused(read_volume());
}

void test_a_volume_with_no_voxel_is_refused(void)
{
    s_extent[2] = 0ULL;
    refused(read_volume());
}

void test_a_volume_whose_count_of_voxels_passes_a_word_is_refused(void)
{
    // the product is 2^65 + 1, which a word holds as 1
    s_extent[2] = 0xAAAAAAAAAAAAAAABULL;
    s_extent[3] = 3ULL;
    refused(read_volume());
}

void test_two_blocks_at_one_level_are_refused(void)
{
    second_block(10u);
    s_volume[9] = 15u;
    refused(read_volume());
}

void test_a_volume_that_never_changes_is_refused(void)
{
    s_volume[4] = 10u;
    second_block(10u);
    refused(read_volume());
}

void test_settings_that_are_not_valid_are_refused(void)
{
    s_settings.static_share = 0ULL;
    refused(read_volume());
}

void test_a_call_with_no_volume_or_extent_is_refused(void)
{
    refused(noise_ladder_volume(EMBED_NULL, s_extent, &s_settings, &s_measurement, s_place, &s_error));
    refused(noise_ladder_volume(s_volume, EMBED_NULL, &s_settings, &s_measurement, s_place, &s_error));
}

void test_a_call_with_no_place_for_the_answer_or_the_error_is_refused(void)
{
    refused(noise_ladder_volume(s_volume, s_extent, &s_settings, EMBED_NULL, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_ladder_volume(s_volume, s_extent, &s_settings, &s_measurement,
                                                                     s_place, EMBED_NULL));
}
