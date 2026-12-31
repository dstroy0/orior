// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_noise_detector_halves.cu: the halves pass and the reads of one volume, on the host. The macros below stand in
// for the device and for the sample passes: the suite gives the sums that they would give.
#include "includes/compute/instrument/noise_detector/noise_detector_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_device.h"
#include "unity.h"

// the settings of a test pool the level bins 1 and 2
#define HALVES_TEST_FIRST_BIN 1u
#define HALVES_TEST_PAST_BIN 3u

static unsigned long long s_sums[NOISE_HALVES_SUMS];
static unsigned long long s_flicker[NOISE_FLICKER_CELLS];
static unsigned long long s_neighbors[NOISE_NEIGHBORS_CELLS];
static NoiseClips s_clips;
static unsigned int s_crossings;
static unsigned int s_samples;
static unsigned int s_blocks;
static int s_waited;
static long s_sampled;

static int halves_test_crossed(void)
{
    s_crossings += 1u;
    return 1;
}

static int halves_test_read(void *into, unsigned long long bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = s_sums, .bytes = (embed_word)bytes);
    return 1;
}

// the sums of a sample pass copied out, or its refusal
static long halves_test_sampled(void *into, const void *from, unsigned long long bytes)
{
    s_samples += 1u;
    if (s_sampled == 0L)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into, .src = from, .bytes = (embed_word)bytes);
    }
    return s_sampled;
}

static long halves_test_lines(NoiseLineCell *cells, NoisePlanePool *pool, NoiseStaticPool *still)
{
    s_samples += 1u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cells, .bytes = NOISE_LINE_CELLS * EMBED_SIZEOF(NoiseLineCell), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pool, .bytes = EMBED_SIZEOF(NoisePlanePool), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = still, .bytes = EMBED_SIZEOF(NoiseStaticPool), .val = 0);
    return s_sampled;
}

#undef PLATFORM_DEVICE_LAUNCH
#define PLATFORM_DEVICE_LAUNCH(kernel_, blocks_, ...) (s_blocks = (blocks_))
#define platform_device_waited() (s_waited)
#define noise_lanes_crossed(cells_, volume_, lane_bytes_, sum_bytes_, lanes_, sums_, error_) halves_test_crossed()
#define tessera_job_crossed_out(into_, cell_, bytes_) halves_test_read((into_), (bytes_))
#define noise_flicker_sample(volume_, extent_, sums_, place_, error_)                                                  \
    halves_test_sampled((sums_), s_flicker, EMBED_SIZEOF(s_flicker))
#define noise_neighbors_sample(volume_, extent_, sums_, place_, error_)                                                \
    halves_test_sampled((sums_), s_neighbors, EMBED_SIZEOF(s_neighbors))
#define noise_clips_sample(volume_, extent_, clips_, place_, error_)                                                   \
    halves_test_sampled((clips_), &s_clips, EMBED_SIZEOF(s_clips))
#define noise_lines_sample(volume_, extent_, settings_, cells_, pool_, still_, table_, name_, place_, error_)          \
    halves_test_lines((cells_), (pool_), (still_))
#include "compute/instrument/noise_detector/noise_detector_halves_wrap.cu"
#undef noise_lines_sample
#undef noise_clips_sample
#undef noise_neighbors_sample
#undef noise_flicker_sample
#undef tessera_job_crossed_out
#undef noise_lanes_crossed
#undef platform_device_waited

static const unsigned short s_volume[1] = {0u};
static unsigned long long s_extent[4];
static NoiseSettings s_settings;
static NoiseHalvesMeasurement s_measurement;
static EngineError s_error;
static const unsigned int s_place = (unsigned int)platform_place_g_engine_owner;

static void extent_set(unsigned long long frames, unsigned long long depth, unsigned long long height,
                       unsigned long long width)
{
    s_extent[0] = frames;
    s_extent[1] = depth;
    s_extent[2] = height;
    s_extent[3] = width;
}

static void sums_set(unsigned long long lower, unsigned long long upper, unsigned long long product_low,
                     unsigned long long product_high)
{
    s_sums[NOISE_HALVES_LOWER] = lower;
    s_sums[NOISE_HALVES_UPPER] = upper;
    s_sums[NOISE_HALVES_PRODUCT] = product_low;
    s_sums[NOISE_HALVES_PRODUCT + 1u] = product_high;
}

// 1 where the value is `expected`
static int value_is(const OriorExactInteger *value, long long expected)
{
    OriorExactInteger wanted;
    noise_exact_word(&wanted, (unsigned long long)((expected < 0LL) ? -expected : expected));
    wanted.sign = (expected < 0LL) ? -wanted.sign : wanted.sign;
    return orior_exact_compare(value, &wanted) == 0;
}

static long read_halves(void)
{
    return noise_halves_volume(s_volume, s_extent, &s_measurement, s_place, &s_error);
}

// the pass refuses the request before the device takes a byte, and it leaves the measurement as it was
static void refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_halves());
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_crossings);
    TEST_ASSERT_TRUE(value_is(&s_measurement.level, 77LL));
}

static unsigned long long *flicker_cell(unsigned int lag, unsigned int level_bin)
{
    return &s_flicker[((lag * NOISE_LEVEL_BINS) + level_bin) * NOISE_FLICKER_SUMS];
}

static unsigned long long *neighbors_cell(unsigned int radius, unsigned int level_bin)
{
    return &s_neighbors[((radius * NOISE_LEVEL_BINS) + level_bin) * NOISE_NEIGHBORS_SUMS];
}

void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_sums, .bytes = EMBED_SIZEOF(s_sums), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_flicker, .bytes = EMBED_SIZEOF(s_flicker), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_neighbors, .bytes = EMBED_SIZEOF(s_neighbors), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_clips, .bytes = EMBED_SIZEOF(s_clips), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_settings, .bytes = EMBED_SIZEOF(s_settings), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_measurement, .bytes = EMBED_SIZEOF(s_measurement), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    s_settings.static_share = 1ULL;
    s_settings.level_least = HALVES_TEST_FIRST_BIN * NOISE_LEVEL_GRAIN;
    s_settings.level_past = HALVES_TEST_PAST_BIN * NOISE_LEVEL_GRAIN;
    noise_exact_word(&s_measurement.level, 77ULL);
    s_crossings = 0u;
    s_samples = 0u;
    s_blocks = 0u;
    s_waited = 1;
    s_sampled = 0L;
    extent_set(1ULL, 2ULL, 1ULL, 2ULL);
}

void tearDown(void)
{
}

void test_the_halves_give_their_covariance_and_their_level(void)
{
    // the pixels hold 1 below 2, and 3 below 6
    sums_set(4ULL, 8ULL, 20ULL, 0ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    TEST_ASSERT_TRUE(value_is(&s_measurement.covariance, 8LL));
    TEST_ASSERT_TRUE(value_is(&s_measurement.covariance_denominator, 4LL));
    TEST_ASSERT_TRUE(value_is(&s_measurement.level, 12LL));
    TEST_ASSERT_TRUE(value_is(&s_measurement.level_denominator, 4LL));
}

void test_halves_that_move_against_each_other_have_a_negative_covariance(void)
{
    sums_set(4ULL, 8ULL, 10ULL, 0ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    TEST_ASSERT_TRUE(value_is(&s_measurement.covariance, -12LL));
}

void test_an_odd_depth_has_its_middle_plane_in_the_upper_half(void)
{
    extent_set(2ULL, 3ULL, 1ULL, 2ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    // 2 pixels squared, 2 frames of 1 plane below, and 2 frames of 2 planes above
    TEST_ASSERT_TRUE(value_is(&s_measurement.covariance_denominator, 32LL));
    TEST_ASSERT_TRUE(value_is(&s_measurement.level_denominator, 12LL));
}

void test_a_product_past_a_word_keeps_its_high_word(void)
{
    OriorExactInteger expected;
    OriorExactInteger half;
    sums_set(0ULL, 0ULL, 0ULL, 1ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    // two pixels times 2^64
    noise_exact_word(&expected, 1ULL << 33u);
    noise_exact_word(&half, 1ULL << 32u);
    TEST_ASSERT_EQUAL_INT((int)ORIOR_EXACT_OK, (int)orior_exact_multiply(&expected, &half, &expected));
    TEST_ASSERT_EQUAL_INT(0, orior_exact_compare(&s_measurement.covariance, &expected));
}

void test_the_launch_has_a_thread_for_each_pixel_up_to_its_most_blocks(void)
{
    extent_set(1ULL, 2ULL, 1ULL, NOISE_DETECTOR_THREADS);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    TEST_ASSERT_EQUAL_UINT(1u, s_blocks);
    extent_set(1ULL, 2ULL, 1ULL, NOISE_DETECTOR_THREADS + 1ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    TEST_ASSERT_EQUAL_UINT(2u, s_blocks);
    extent_set(1ULL, 2ULL, 1ULL, 1ULL << 40u);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    TEST_ASSERT_EQUAL_UINT(65536u, s_blocks);
}

void test_a_volume_of_one_plane_or_of_no_voxel_is_refused(void)
{
    extent_set(1ULL, 1ULL, 1ULL, 2ULL);
    refused();
    extent_set(0ULL, 2ULL, 1ULL, 2ULL);
    refused();
    extent_set(1ULL, 2ULL, 0ULL, 2ULL);
    refused();
}

void test_a_volume_whose_sums_could_pass_a_word_is_refused(void)
{
    // the most voxel-frames whose sum of 65535 each a word holds are 2^48 + 2^32 + 2^16 + 1
    extent_set(1ULL, 2ULL, 1ULL, 0x0000800080008000ULL);
    TEST_ASSERT_EQUAL_INT64(0, read_halves());
    s_crossings = 0u;
    noise_exact_word(&s_measurement.level, 77ULL);
    extent_set(1ULL, 2ULL, 1ULL, 0x0000800080008001ULL);
    refused();
}

void test_a_volume_whose_count_of_pixels_passes_a_word_is_refused(void)
{
    // the product is 2^65 + 1, which a word holds as 1
    extent_set(1ULL, 2ULL, 0xAAAAAAAAAAAAAAABULL, 3ULL);
    refused();
}

void test_a_volume_whose_count_of_voxels_passes_a_word_is_refused(void)
{
    // the product is 2^64, which a word holds as 0
    extent_set(1ULL, 2ULL, 1ULL << 63u, 1ULL);
    refused();
}

void test_a_halves_call_that_lacks_a_part_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_halves_volume(s_volume, s_extent, &s_measurement, s_place, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_halves_volume(EMBED_NULL, s_extent, &s_measurement, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_halves_volume(s_volume, s_extent, EMBED_NULL, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT(0u, s_crossings);
}

void test_a_device_that_refuses_leaves_the_measurement_as_it_was(void)
{
    s_waited = 0;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, read_halves());
    TEST_ASSERT_TRUE(value_is(&s_measurement.level, 77LL));
}

void test_the_flicker_of_each_lag_is_per_mille_of_the_first(void)
{
    unsigned long long per_mille[NOISE_FLICKER_LAGS];
    unsigned long long neighbor[NOISE_FLICKER_LAGS];
    flicker_cell(0u, 1u)[NOISE_FLICKER_PAIRS] = 10ULL;
    flicker_cell(0u, 1u)[NOISE_FLICKER_SQUARES] = 100ULL;
    flicker_cell(0u, 1u)[NOISE_FLICKER_NEIGHBOR_PAIRS] = 5ULL;
    flicker_cell(0u, 1u)[NOISE_FLICKER_NEIGHBOR_SQUARES] = 100ULL;
    // the second lag has its pairs in both bins of the settings
    flicker_cell(1u, 1u)[NOISE_FLICKER_PAIRS] = 4ULL;
    flicker_cell(1u, 1u)[NOISE_FLICKER_SQUARES] = 50ULL;
    flicker_cell(1u, 2u)[NOISE_FLICKER_PAIRS] = 6ULL;
    flicker_cell(1u, 2u)[NOISE_FLICKER_SQUARES] = 150ULL;
    flicker_cell(1u, 2u)[NOISE_FLICKER_NEIGHBOR_PAIRS] = 5ULL;
    flicker_cell(1u, 2u)[NOISE_FLICKER_NEIGHBOR_SQUARES] = 50ULL;
    // the bins on both sides of the settings
    flicker_cell(1u, 0u)[NOISE_FLICKER_SQUARES] = 1000ULL;
    flicker_cell(1u, 3u)[NOISE_FLICKER_SQUARES] = 1000ULL;
    TEST_ASSERT_EQUAL_INT64(
        0, noise_flicker_volume(s_volume, s_extent, &s_settings, per_mille, neighbor, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT64(1000ULL, per_mille[0]);
    TEST_ASSERT_EQUAL_UINT64(2000ULL, per_mille[1]);
    TEST_ASSERT_EQUAL_UINT64(1000ULL, neighbor[0]);
    TEST_ASSERT_EQUAL_UINT64(500ULL, neighbor[1]);
    // a lag of no pair has no reading
    TEST_ASSERT_EQUAL_UINT64(0ULL, per_mille[2]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, neighbor[2]);
}

void test_the_neighbors_of_each_radius_have_a_signed_correlation(void)
{
    long long per_mille[NOISE_NEIGHBOR_RADII];
    const unsigned int last = NOISE_NEIGHBOR_RADII - 1u;
    neighbors_cell(0u, 1u)[NOISE_NEIGHBORS_SQUARES] = 100ULL;
    neighbors_cell(0u, 2u)[NOISE_NEIGHBORS_OTHER_SQUARES] = 100ULL;
    neighbors_cell(0u, 1u)[NOISE_NEIGHBORS_RAISED] = 60ULL;
    neighbors_cell(0u, 2u)[NOISE_NEIGHBORS_LOWERED] = 10ULL;
    neighbors_cell(0u, 3u)[NOISE_NEIGHBORS_RAISED] = 1000ULL;
    neighbors_cell(last, 1u)[NOISE_NEIGHBORS_SQUARES] = 100ULL;
    neighbors_cell(last, 1u)[NOISE_NEIGHBORS_OTHER_SQUARES] = 100ULL;
    neighbors_cell(last, 1u)[NOISE_NEIGHBORS_LOWERED] = 50ULL;
    TEST_ASSERT_EQUAL_INT64(0, noise_neighbors_volume(s_volume, s_extent, &s_settings, per_mille, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(500LL, per_mille[0]);
    TEST_ASSERT_EQUAL_INT64(0LL, per_mille[1]);
    TEST_ASSERT_EQUAL_INT64(-500LL, per_mille[last]);
}

void test_the_clips_give_their_counts_their_box_and_their_spikes(void)
{
    unsigned long long counts[NOISE_CLIPS_COUNTS];
    unsigned int box[NOISE_CLIPS_BOX];
    unsigned long long spikes[NOISE_SPIKE_SUMS];
    s_clips.counts[NOISE_CLIPS_AT_TOP] = 9ULL;
    s_clips.box[NOISE_CLIPS_BOX - 1u] = 4u;
    s_clips.spikes[(1u * NOISE_SPIKE_SUMS) + NOISE_SPIKE_TRIPLES] = 7ULL;
    s_clips.spikes[(2u * NOISE_SPIKE_SUMS) + NOISE_SPIKE_TRIPLES] = 8ULL;
    s_clips.spikes[(3u * NOISE_SPIKE_SUMS) + NOISE_SPIKE_TRIPLES] = 100ULL;
    TEST_ASSERT_EQUAL_INT64(
        0, noise_clips_volume(s_volume, s_extent, &s_settings, counts, box, spikes, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT64(9ULL, counts[NOISE_CLIPS_AT_TOP]);
    TEST_ASSERT_EQUAL_UINT(4u, box[NOISE_CLIPS_BOX - 1u]);
    TEST_ASSERT_EQUAL_UINT64(15ULL, spikes[NOISE_SPIKE_TRIPLES]);
}

void test_lines_of_no_sum_have_readings_of_zero(void)
{
    long long readings[NOISE_PLANE_READINGS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = readings, .bytes = EMBED_SIZEOF(readings), .val = 1);
    TEST_ASSERT_EQUAL_INT64(0, noise_lines_volume(s_volume, s_extent, &s_settings, readings, s_place, &s_error));
    for (unsigned int reading = 0u; reading < NOISE_PLANE_READINGS; reading += 1u)
    {
        TEST_ASSERT_EQUAL_INT64(0LL, readings[reading]);
    }
}

void test_a_sample_that_refuses_leaves_the_readings_as_they_were(void)
{
    unsigned long long flicker[NOISE_FLICKER_LAGS] = {77ULL};
    unsigned long long neighbor[NOISE_FLICKER_LAGS] = {77ULL};
    long long signed_readings[NOISE_NEIGHBOR_RADII] = {77LL};
    unsigned long long counts[NOISE_CLIPS_COUNTS] = {77ULL};
    unsigned int box[NOISE_CLIPS_BOX] = {77u};
    unsigned long long spikes[NOISE_SPIKE_SUMS] = {77ULL};
    s_sampled = NOISE_DETECTOR_ERROR;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_flicker_volume(s_volume, s_extent, &s_settings, flicker,
                                                                       neighbor, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_neighbors_volume(s_volume, s_extent, &s_settings,
                                                                         signed_readings, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_lines_volume(s_volume, s_extent, &s_settings, signed_readings, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_clips_volume(s_volume, s_extent, &s_settings, counts, box,
                                                                     spikes, s_place, &s_error));
    TEST_ASSERT_EQUAL_UINT(4u, s_samples);
    TEST_ASSERT_EQUAL_UINT64(77ULL, flicker[0]);
    TEST_ASSERT_EQUAL_UINT64(77ULL, neighbor[0]);
    TEST_ASSERT_EQUAL_INT64(77LL, signed_readings[0]);
    TEST_ASSERT_EQUAL_UINT64(77ULL, counts[0]);
    TEST_ASSERT_EQUAL_UINT(77u, box[0]);
    TEST_ASSERT_EQUAL_UINT64(77ULL, spikes[0]);
}

void test_a_read_without_settings_takes_no_sample(void)
{
    unsigned long long flicker[NOISE_FLICKER_LAGS];
    long long signed_readings[NOISE_NEIGHBOR_RADII];
    unsigned long long counts[NOISE_CLIPS_COUNTS];
    unsigned int box[NOISE_CLIPS_BOX];
    unsigned long long spikes[NOISE_SPIKE_SUMS];
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_flicker_volume(s_volume, s_extent, EMBED_NULL, flicker, flicker, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_neighbors_volume(s_volume, s_extent, EMBED_NULL, signed_readings, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_lines_volume(s_volume, s_extent, EMBED_NULL, signed_readings, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR,
                            noise_clips_volume(s_volume, s_extent, EMBED_NULL, counts, box, spikes, s_place, &s_error));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
    TEST_ASSERT_EQUAL_UINT(0u, s_samples);
}

void test_each_read_counts_its_cells(void)
{
    const unsigned long long word = EMBED_SIZEOF(unsigned long long);
    extent_set(3ULL, 2ULL, 4ULL, 5ULL);
    const unsigned long long lanes = platform_cell_bytes(120ULL * EMBED_SIZEOF(unsigned short));
    TEST_ASSERT_EQUAL_UINT64(lanes + platform_cell_bytes(NOISE_FLICKER_CELLS * word),
                             noise_read_bytes(NOISE_READ_FLICKER, s_extent));
    TEST_ASSERT_EQUAL_UINT64(lanes + platform_cell_bytes(NOISE_NEIGHBORS_CELLS * word),
                             noise_read_bytes(NOISE_READ_NEIGHBORS, s_extent));
    TEST_ASSERT_EQUAL_UINT64(lanes + platform_cell_bytes(NOISE_HALVES_SUMS * word),
                             noise_read_bytes(NOISE_READ_HALVES, s_extent));
    // two pairs of frames, two planes and the five columns, which are more than the four rows
    const unsigned long long lines =
        lanes + platform_cell_bytes(40ULL) + (7ULL * platform_cell_bytes(2ULL * 2ULL * 5ULL * word));
    TEST_ASSERT_EQUAL_UINT64(lines, noise_read_bytes(NOISE_READ_LINES, s_extent));
    extent_set(3ULL, 2ULL, 5ULL, 4ULL);
    TEST_ASSERT_EQUAL_UINT64(lines, noise_read_bytes(NOISE_READ_LINES, s_extent));
}

void test_a_pattern_keeps_the_axes_that_its_term_does_not_share(void)
{
    static const unsigned long long box[4] = {2ULL, 3ULL, 4ULL, 5ULL};
    static const unsigned long long expected[NOISE_ROOT_TERMS + 1u][4] = {
        {2ULL, 3ULL, 4ULL, 1ULL}, {2ULL, 3ULL, 1ULL, 5ULL}, {2ULL, 3ULL, 1ULL, 1ULL},
        {1ULL, 1ULL, 4ULL, 5ULL}, {2ULL, 1ULL, 4ULL, 5ULL}, {1ULL, 1ULL, 1ULL, 1ULL}};
    for (unsigned int term = 0u; term <= NOISE_ROOT_TERMS; term += 1u)
    {
        unsigned long long pattern[4];
        noise_root_extent(term, box, pattern);
        TEST_ASSERT_EQUAL_UINT64_ARRAY(expected[term], pattern, 4u);
    }
}
