// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_noise_detector_structure.cu: the fit of the structure pass on the host. The macros below stand in for the
// device: the suite gives the sums that a kernel would give. The points of a test lie on a plane y = a + b M + c q.
// The fit must give c as the slope and a + b M at the mean of M as the intercept, with no rounding.
#include "includes/compute/instrument/noise_detector/noise_detector_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_device.h"
#include "unity.h"

#define STRUCTURE_TEST_POINTS 4u
// the frames of the volume, and their square, by which the pass scales a slope
#define STRUCTURE_TEST_FRAMES 4ULL
#define STRUCTURE_TEST_SCALE 16LL

static unsigned long long s_sums[NOISE_STRUCTURE_CELLS];
static unsigned int s_crossings;
static int s_waited;

static int structure_test_crossed(void)
{
    s_crossings += 1u;
    return 1;
}

static int structure_test_read(void *into, unsigned long long bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = s_sums, .bytes = (embed_word)bytes);
    return 1;
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(...) ((void)0)
#define platform_device_waited() (s_waited)
#define noise_lanes_crossed(cells_, volume_, lane_bytes_, sum_bytes_, lanes_, sums_, error_) structure_test_crossed()
#define tessera_job_crossed_out(into_, cell_, bytes_) structure_test_read((into_), (bytes_))
#include "compute/instrument/noise_detector/noise_detector_structure_wrap.cu"
#undef tessera_job_crossed_out
#undef noise_lanes_crossed
#undef platform_device_waited

static const unsigned short s_volume[1] = {0u};
static unsigned long long s_extent[4];
static NoiseSettings s_settings;
static NoiseStructureMeasurement s_measurement;
static EngineError s_error;
static const unsigned int s_place = (unsigned int)platform_place_g_engine_owner;

// the levels M and the squares q of the points, which lie on no line
static const long long s_level[STRUCTURE_TEST_POINTS] = {10LL, 20LL, 30LL, 40LL};
static const long long s_along[STRUCTURE_TEST_POINTS] = {1LL, 4LL, 2LL, 9LL};

// one pair of voxels at a lag and a level bin
static void point_add(unsigned int lag, unsigned int level_bin, long long level, long long along, long long measured)
{
    unsigned long long *const cell = &s_sums[((lag * NOISE_STRUCTURE_BINS) + level_bin) * NOISE_STRUCTURE_WORDS];
    // each value of a test is positive, and an unsigned word holds it
    cell[NOISE_STRUCTURE_PAIRS] += 1ULL;
    cell[NOISE_STRUCTURE_LEVEL] += (unsigned long long)level;
    cell[NOISE_STRUCTURE_LEVEL_SQUARE] += (unsigned long long)(level * level);
    cell[NOISE_STRUCTURE_ALONG] += (unsigned long long)along;
    cell[NOISE_STRUCTURE_ALONG_SQUARE] += (unsigned long long)(along * along);
    cell[NOISE_STRUCTURE_LEVEL_ALONG] += (unsigned long long)(level * along);
    cell[NOISE_STRUCTURE_MEASURED] += (unsigned long long)measured;
    cell[NOISE_STRUCTURE_LEVEL_MEASURED] += (unsigned long long)(level * measured);
    cell[NOISE_STRUCTURE_CROSS] += (unsigned long long)(along * measured);
}

// the points on the plane `base + 2 M + slope q`
static void plane_add(unsigned int lag, unsigned int level_bin, long long base, long long slope)
{
    for (unsigned int point = 0u; point < STRUCTURE_TEST_POINTS; point += 1u)
    {
        point_add(lag, level_bin, s_level[point], s_along[point],
                  base + (2LL * s_level[point]) + (slope * s_along[point]));
    }
}

// 1 where the numerator is `expected` times the denominator, and the denominator is positive
static int ratio_is(const OriorExactInteger *numerator, const OriorExactInteger *denominator, long long expected)
{
    OriorExactInteger wanted;
    noise_exact_word(&wanted, (unsigned long long)((expected < 0LL) ? -expected : expected));
    wanted.sign = (expected < 0LL) ? -wanted.sign : wanted.sign;
    return (denominator->sign > 0) && (orior_exact_multiply(&wanted, denominator, &wanted) == ORIOR_EXACT_OK) &&
           (orior_exact_compare(numerator, &wanted) == 0);
}

static long read_volume(void)
{
    return noise_structure_volume(s_volume, s_extent, &s_settings, &s_measurement, s_place, &s_error);
}

// the pass refuses the request before the device takes a byte, and it leaves the measurement as it was
static void refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_volume());
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_crossings);
    TEST_ASSERT_EQUAL_UINT64(77ULL, s_measurement.pairs[0]);
}

static void extent_set(unsigned long long frames, unsigned long long depth, unsigned long long height,
                       unsigned long long width)
{
    s_extent[0] = frames;
    s_extent[1] = depth;
    s_extent[2] = height;
    s_extent[3] = width;
}

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_sums, .bytes = EMBED_SIZEOF(s_sums), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_settings, .bytes = EMBED_SIZEOF(s_settings), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_measurement, .bytes = EMBED_SIZEOF(s_measurement), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    s_settings.static_share = 1ULL;
    s_settings.quiet_floor = 100000000ULL;
    s_settings.level_past = NOISE_STRUCTURE_BINS * NOISE_LEVEL_GRAIN;
    s_measurement.pairs[0] = 77ULL;
    s_crossings = 0u;
    s_waited = 1;
    extent_set(STRUCTURE_TEST_FRAMES, 1ULL, 1ULL, 2ULL);
}

void tearDown(void)
{
}

void test_the_fit_gives_the_plane_of_the_points(void)
{
    plane_add(0u, 0u, 5LL, 3LL);
    TEST_ASSERT_EQUAL_INT64(0, read_volume());
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_measurement.pairs[0]);
    TEST_ASSERT_EQUAL_INT(1, s_measurement.read[0]);
    TEST_ASSERT_TRUE(
        ratio_is(&s_measurement.slope[0], &s_measurement.slope_denominator[0], 3LL * STRUCTURE_TEST_SCALE));
    // the mean of M is 25
    TEST_ASSERT_TRUE(ratio_is(&s_measurement.intercept[0], &s_measurement.intercept_denominator[0], 55LL));
}

void test_a_falling_plane_has_a_negative_slope_over_a_positive_denominator(void)
{
    plane_add(0u, 0u, 100LL, -3LL);
    TEST_ASSERT_EQUAL_INT64(0, read_volume());
    TEST_ASSERT_TRUE(
        ratio_is(&s_measurement.slope[0], &s_measurement.slope_denominator[0], -3LL * STRUCTURE_TEST_SCALE));
    TEST_ASSERT_TRUE(ratio_is(&s_measurement.intercept[0], &s_measurement.intercept_denominator[0], 150LL));
}

void test_the_own_noise_of_a_level_bin_does_not_change_the_slope(void)
{
    // the second bin lies 1000 above the first, and the slope inside each is the same
    plane_add(0u, 0u, 5LL, 3LL);
    plane_add(0u, NOISE_STRUCTURE_BINS - 1u, 1005LL, 3LL);
    TEST_ASSERT_EQUAL_INT64(0, read_volume());
    TEST_ASSERT_EQUAL_UINT64(8ULL, s_measurement.pairs[0]);
    TEST_ASSERT_TRUE(
        ratio_is(&s_measurement.slope[0], &s_measurement.slope_denominator[0], 3LL * STRUCTURE_TEST_SCALE));
    TEST_ASSERT_TRUE(ratio_is(&s_measurement.intercept[0], &s_measurement.intercept_denominator[0], 555LL));
}

void test_each_lag_has_a_fit_of_its_own(void)
{
    plane_add(0u, 0u, 5LL, 3LL);
    plane_add(NOISE_FLICKER_LAGS - 1u, 0u, 5LL, 7LL);
    TEST_ASSERT_EQUAL_INT64(0, read_volume());
    const unsigned int last = NOISE_FLICKER_LAGS - 1u;
    TEST_ASSERT_TRUE(
        ratio_is(&s_measurement.slope[0], &s_measurement.slope_denominator[0], 3LL * STRUCTURE_TEST_SCALE));
    TEST_ASSERT_TRUE(
        ratio_is(&s_measurement.slope[last], &s_measurement.slope_denominator[last], 7LL * STRUCTURE_TEST_SCALE));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_measurement.pairs[1]);
    TEST_ASSERT_EQUAL_INT(0, s_measurement.read[1]);
}

void test_a_square_that_is_a_line_in_the_level_gives_no_reading(void)
{
    for (unsigned int point = 0u; point < STRUCTURE_TEST_POINTS; point += 1u)
    {
        point_add(0u, 0u, s_level[point], 2LL * s_level[point], 7LL);
    }
    TEST_ASSERT_EQUAL_INT64(0, read_volume());
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_measurement.pairs[0]);
    TEST_ASSERT_EQUAL_INT(0, s_measurement.read[0]);
    TEST_ASSERT_EQUAL_INT(0, s_measurement.slope[0].sign);
    TEST_ASSERT_EQUAL_INT(0, s_measurement.slope_denominator[0].sign);
}

void test_a_sum_of_two_words_has_its_high_word_above_its_low_word(void)
{
    static const unsigned long long words[2] = {5ULL, 3ULL};
    OriorExactInteger value;
    OriorExactInteger half;
    OriorExactInteger expected;
    OriorExactInteger low;
    noise_exact_words(&value, words);
    // 3 times 2^64 and 5
    noise_exact_word(&half, 1ULL << 32u);
    noise_exact_word(&expected, 3ULL << 32u);
    noise_exact_word(&low, 5ULL);
    TEST_ASSERT_EQUAL_INT((int)ORIOR_EXACT_OK, (int)orior_exact_multiply(&half, &expected, &expected));
    TEST_ASSERT_EQUAL_INT((int)ORIOR_EXACT_OK, (int)orior_exact_add(&expected, &low, &expected));
    TEST_ASSERT_EQUAL_INT(0, orior_exact_compare(&value, &expected));
}

void test_a_volume_of_one_frame_or_one_column_is_refused(void)
{
    extent_set(1ULL, 1ULL, 1ULL, 2ULL);
    refused();
    extent_set(STRUCTURE_TEST_FRAMES, 1ULL, 2ULL, 1ULL);
    refused();
}

void test_a_volume_whose_count_of_voxels_passes_a_word_is_refused(void)
{
    // the product is 2^65 + 1, which a word holds as 1
    extent_set(STRUCTURE_TEST_FRAMES, 1ULL, 0xAAAAAAAAAAAAAAABULL, 3ULL);
    refused();
}

void test_a_volume_whose_sums_could_pass_two_words_is_refused(void)
{
    extent_set(1024ULL, 1ULL, 1ULL, 2ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_volume());
    s_crossings = 0u;
    s_measurement.pairs[0] = 77ULL;
    // the fourth power of 65535 T is almost 2^128 at the most frames that the pass takes
    extent_set(65536ULL, 1ULL, 1ULL, 2ULL);
    refused();
    extent_set(65537ULL, 1ULL, 1ULL, 2ULL);
    refused();
}

void test_settings_of_more_level_bins_than_the_pass_holds_are_refused(void)
{
    s_settings.level_past += NOISE_LEVEL_GRAIN;
    refused();
    // the count of the bins binds, and not the level at which they end
    s_settings.level_least = NOISE_LEVEL_GRAIN;
    TEST_ASSERT_EQUAL_INT64(0, read_volume());
}

void test_a_call_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_structure_volume(s_volume, s_extent, &s_settings,
                                                                         &s_measurement, s_place, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_structure_volume(EMBED_NULL, s_extent, &s_settings,
                                                                         &s_measurement, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_structure_volume(s_volume, s_extent, EMBED_NULL, &s_measurement, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT(0u, s_crossings);
}

void test_a_device_that_refuses_leaves_the_measurement_as_it_was(void)
{
    plane_add(0u, 0u, 5LL, 3LL);
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_volume());
    TEST_ASSERT_EQUAL_UINT64(77ULL, s_measurement.pairs[0]);
}
