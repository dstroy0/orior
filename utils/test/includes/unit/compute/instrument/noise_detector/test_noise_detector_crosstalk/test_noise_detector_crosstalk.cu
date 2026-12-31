// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_noise_detector_crosstalk.cu: the host side of the crosstalk pass and of the charge pass. The macros below stand
// in for the device: the suite gives the sums that a kernel would give. The expected values come from hand arithmetic.
#include "includes/compute/instrument/noise_detector/noise_detector_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_device.h"
#include "unity.h"

#define CROSSTALK_TEST_PASSES 2u

static unsigned long long s_sums[CROSSTALK_TEST_PASSES][NOISE_CROSSTALK_CELLS];
static const unsigned short *s_crossed[CROSSTALK_TEST_PASSES];
static unsigned long long s_lane_bytes;
static unsigned int s_crossings;
// the passes whose lanes the device takes
static unsigned int s_room;
static int s_waited;

static int crosstalk_test_crossed(const unsigned short *volume, unsigned long long lane_bytes)
{
    if (s_crossings >= s_room)
    {
        return 0;
    }
    s_crossed[s_crossings] = volume;
    s_lane_bytes = lane_bytes;
    s_crossings += 1u;
    return 1;
}

static int crosstalk_test_read(void *into, unsigned long long bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = s_sums[s_crossings - 1u], .bytes = (embed_word)bytes);
    return 1;
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(...) ((void)0)
#define platform_device_waited() (s_waited)
#define noise_lanes_crossed(cells_, volume_, lane_bytes_, sum_bytes_, lanes_, sums_, error_)                           \
    crosstalk_test_crossed((volume_), (lane_bytes_))
#define tessera_job_crossed_out(into_, cell_, bytes_) crosstalk_test_read((into_), (bytes_))
#include "compute/instrument/noise_detector/noise_detector_crosstalk_wrap.cu"
#undef tessera_job_crossed_out
#undef noise_lanes_crossed
#undef platform_device_waited

static const unsigned short s_volume[1] = {0u};
static const unsigned short s_dark[1] = {0u};
static unsigned long long s_extent[4];
static NoiseCrosstalkMeasurement s_crosstalk;
static NoiseChargeMeasurement s_charge;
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

static long read_crosstalk(void)
{
    return noise_crosstalk_volume(s_volume, s_extent, &s_crosstalk, s_place, &s_error);
}

static long read_charge(void)
{
    return noise_charge_series(s_volume, s_dark, s_extent, &s_charge, s_place, &s_error);
}

// both passes refuse the extent before the device takes a byte, and neither changes its measurement
static void both_refuse(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_crosstalk());
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_PTR(s_extent, (const void *)s_error.evacaddr);
    s_error.type = (EngineErrorType)0;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_charge());
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_crossings);
    TEST_ASSERT_EQUAL_UINT64(77ULL, s_crosstalk.pairs[0]);
    TEST_ASSERT_EQUAL_INT(77, s_charge.gain_read);
}

static void charge_sums(unsigned long long bias_total, unsigned long long bias_squares, unsigned long long dark_total,
                        unsigned long long dark_squares)
{
    s_sums[0][0] = bias_total;
    s_sums[0][1] = bias_squares;
    s_sums[1][0] = dark_total;
    s_sums[1][1] = dark_squares;
}

static void extent_set(unsigned long long frames, unsigned long long depth, unsigned long long height,
                       unsigned long long width)
{
    s_extent[0] = frames;
    s_extent[1] = depth;
    s_extent[2] = height;
    s_extent[3] = width;
}

// three frames of four voxels, and a device that takes both series
void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_sums, .bytes = EMBED_SIZEOF(s_sums), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_crosstalk, .bytes = EMBED_SIZEOF(s_crosstalk), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_charge, .bytes = EMBED_SIZEOF(s_charge), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    s_crosstalk.pairs[0] = 77ULL;
    s_charge.gain_read = 77;
    s_crossings = 0u;
    s_lane_bytes = 0ULL;
    s_room = CROSSTALK_TEST_PASSES;
    s_waited = 1;
    extent_set(3ULL, 1ULL, 2ULL, 2ULL);
}

void tearDown(void)
{
}

void test_the_voxels_of_a_frame_are_0_where_their_count_passes_a_word(void)
{
    TEST_ASSERT_EQUAL_UINT64(4ULL, noise_frame_voxels(s_extent));
    extent_set(3ULL, 5ULL, 0ULL, 7ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, noise_frame_voxels(s_extent));
    extent_set(3ULL, 1ULL, 0xFFFFFFFFULL, 0x100000001ULL);
    TEST_ASSERT_EQUAL_UINT64(~0ULL, noise_frame_voxels(s_extent));
    extent_set(3ULL, 0x100000000ULL, 0x100000000ULL, 1ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, noise_frame_voxels(s_extent));
    // the product is 2^65 + 1, which a word holds as 1
    extent_set(3ULL, 1ULL, 0xAAAAAAAAAAAAAAABULL, 3ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, noise_frame_voxels(s_extent));
}

void test_a_volume_whose_count_of_voxels_passes_a_word_is_refused(void)
{
    extent_set(3ULL, 1ULL, 0xAAAAAAAAAAAAAAABULL, 3ULL);
    both_refuse();
}

void test_one_frame_or_no_voxel_is_refused(void)
{
    s_extent[0] = 1ULL;
    both_refuse();
    extent_set(3ULL, 1ULL, 0ULL, 2ULL);
    both_refuse();
}

void test_a_volume_whose_sums_could_pass_a_word_is_refused(void)
{
    // the most voxel-frames is 4295098371, as 65535 squared times that is the last below 2^64
    extent_set(3ULL, 1ULL, 1ULL, 1431699457ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_crosstalk());
    TEST_ASSERT_EQUAL_UINT64(4295098371ULL * 2ULL, s_lane_bytes);
    s_crossings = 0u;
    s_crosstalk.pairs[0] = 77ULL;
    s_extent[3] += 1ULL;
    both_refuse();
}

void test_a_call_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_crosstalk_volume(s_volume, s_extent, &s_crosstalk, s_place, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_crosstalk_volume(EMBED_NULL, s_extent, &s_crosstalk, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_charge_series(s_volume, s_dark, s_extent, &s_charge, s_place, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_charge_series(s_volume, EMBED_NULL, s_extent, &s_charge, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT(0u, s_crossings);
}

void test_each_axis_has_its_steps_as_raised_less_lowered_products(void)
{
    static const unsigned long long sums[NOISE_CROSSTALK_CELLS] = {10ULL, 100ULL, 30ULL, 5ULL, 8ULL, 20ULL, 0ULL, 0ULL,
                                                                   4ULL,  50ULL,  0ULL,  7ULL, 20ULL, 0ULL, 3ULL, 3ULL};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_sums[0], .src = sums, .bytes = EMBED_SIZEOF(sums));
    TEST_ASSERT_EQUAL_INT64(0, read_crosstalk());
    TEST_ASSERT_EQUAL_UINT64(10ULL, s_crosstalk.pairs[0]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_crosstalk.pairs[1]);
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.squares[0], 100LL));
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.steps[0][0], 25LL));
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.steps[0][1], -12LL));
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.steps[0][2], 0LL));
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.steps[1][0], -7LL));
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.steps[1][1], 20LL));
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.steps[1][2], 0LL));
}

void test_the_spread_is_the_squares_less_twice_the_second_step(void)
{
    s_sums[0][1] = 100ULL;
    s_sums[0][5] = 12ULL;
    s_sums[0][NOISE_CROSSTALK_SUMS + 1u] = 50ULL;
    s_sums[0][NOISE_CROSSTALK_SUMS + 4u] = 30ULL;
    TEST_ASSERT_EQUAL_INT64(0, read_crosstalk());
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.spread[0], 124LL));
    TEST_ASSERT_TRUE(exact_is(&s_crosstalk.spread[1], -10LL));
}

void test_a_device_that_refuses_leaves_the_measurement_as_it_was(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_crosstalk());
    TEST_ASSERT_EQUAL_UINT64(77ULL, s_crosstalk.pairs[0]);
    s_waited = 1;
    s_crossings = 0u;
    // the device takes the bias series and not the dark one
    s_room = 1u;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_charge());
    TEST_ASSERT_EQUAL_UINT(1u, s_crossings);
    TEST_ASSERT_EQUAL_INT(77, s_charge.gain_read);
}

void test_the_charge_pass_reads_the_bias_series_and_then_the_dark_one(void)
{
    TEST_ASSERT_EQUAL_INT64(0, read_charge());
    TEST_ASSERT_EQUAL_UINT(2u, s_crossings);
    TEST_ASSERT_EQUAL_PTR(s_volume, s_crossed[0]);
    TEST_ASSERT_EQUAL_PTR(s_dark, s_crossed[1]);
    TEST_ASSERT_EQUAL_UINT64(24ULL, s_lane_bytes);
}

void test_the_gain_is_the_dark_square_over_the_dark_level(void)
{
    charge_sums(1200ULL, 40ULL, 1800ULL, 120ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_charge());
    TEST_ASSERT_TRUE(exact_is(&s_charge.offset, 1200LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.offset_denominator, 12LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.level_free, 40LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.level_free_denominator, 16LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.dark_level, 600LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.dark_level_denominator, 12LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.dark_square, 80LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.dark_square_denominator, 16LL));
    // (80 / 16) over (600 / 12) is 960 / 9600
    TEST_ASSERT_EQUAL_INT(1, s_charge.gain_read);
    TEST_ASSERT_TRUE(exact_is(&s_charge.gain, 960LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.gain_denominator, 9600LL));
}

void test_a_dark_level_below_the_bias_gives_a_negative_gain_over_a_positive_denominator(void)
{
    charge_sums(1200ULL, 40ULL, 600ULL, 120ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_charge());
    TEST_ASSERT_TRUE(exact_is(&s_charge.dark_level, -600LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.gain, -960LL));
    TEST_ASSERT_TRUE(exact_is(&s_charge.gain_denominator, 9600LL));
}

void test_equal_levels_give_no_gain(void)
{
    charge_sums(1200ULL, 40ULL, 1200ULL, 120ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_charge());
    TEST_ASSERT_EQUAL_INT(0, s_charge.gain_read);
    TEST_ASSERT_TRUE(exact_is(&s_charge.dark_square, 80LL));
}
