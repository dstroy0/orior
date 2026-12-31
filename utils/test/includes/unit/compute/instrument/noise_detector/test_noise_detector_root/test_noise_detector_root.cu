// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_noise_detector_root.cu: the root pattern of a box of 2 frames, 2 planes, 3 rows and 4 columns. The cost of this
// suite is the sum of the sizes of the values, which gives each price by hand.
#include "compute/instrument/noise_detector/noise_detector_root_wrap.cu"
#include "memoria_operor/memoria_operor.h"
#include "unity.h"

#define ROOT_TEST_ROWS 3u
#define ROOT_TEST_COLUMNS 4u
#define ROOT_TEST_PLANES 4u
#define ROOT_TEST_VOXELS (ROOT_TEST_PLANES * ROOT_TEST_ROWS * ROOT_TEST_COLUMNS)
#define ROOT_TEST_UNSET 0x5a5a5a5a

static unsigned short s_volume[ROOT_TEST_VOXELS];
static int s_residual[ROOT_TEST_VOXELS];
static int s_pattern[ROOT_TEST_VOXELS];
static int s_values[ROOT_TEST_VOXELS];
static NoiseRootMeasurement s_measurement;
static EngineError s_error;
static NoiseRootRequest s_request;
static NoiseReturnRequest s_return;
// what the cost of the suite adds to each price, and the answer that it gives
static unsigned long long s_cost_added;
static long s_cost_answer;

static long cost_of_sizes(const int *values, const unsigned long long extent[4], unsigned long long *bits,
                          EngineError *error)
{
    (void)error;
    const unsigned long long count = extent[0] * extent[1] * extent[2] * extent[3];
    *bits = s_cost_added;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        *bits += (unsigned long long)((values[at] < 0) ? -values[at] : values[at]);
    }
    return s_cost_answer;
}

// one row of one plane at one value
static void row_set(unsigned int plane, unsigned int row, unsigned short value)
{
    for (unsigned int column = 0u; column < ROOT_TEST_COLUMNS; column += 1u)
    {
        s_volume[(((plane * ROOT_TEST_ROWS) + row) * ROOT_TEST_COLUMNS) + column] = value;
    }
}

static void refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_root_box(&s_request));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
}

static void return_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_root_return(&s_return));
    TEST_ASSERT_EQUAL_INT((int)ENGINE_ERROR_REQUEST, (int)s_error.type);
}

// one row of each plane at 90, and not the same row in each plane. The rows then hold the whole box
void setUp(void)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_volume, .bytes = EMBED_SIZEOF(s_volume), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_residual, .bytes = EMBED_SIZEOF(s_residual), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_pattern, .bytes = EMBED_SIZEOF(s_pattern), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_values, .bytes = EMBED_SIZEOF(s_values), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_measurement, .bytes = EMBED_SIZEOF(s_measurement), .val = 0x5a);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_error, .bytes = EMBED_SIZEOF(s_error), .val = 0);
    for (unsigned int plane = 0u; plane < ROOT_TEST_PLANES; plane += 1u)
    {
        row_set(plane, plane % ROOT_TEST_ROWS, 90u);
    }
    s_cost_added = 0ULL;
    s_cost_answer = 0L;
    s_request = {s_volume,       {2ULL, 2ULL, 3ULL, 4ULL},
                 {0ULL, 0ULL, 0ULL, 0ULL}, {2ULL, 2ULL, 3ULL, 4ULL},
                 cost_of_sizes,  &s_measurement,
                 s_residual,     s_pattern,
                 (unsigned int)platform_place_g_engine_owner, &s_error};
    s_return = {s_residual, s_pattern, NOISE_ROOT_ROWS, {2ULL, 2ULL, 3ULL, 4ULL}, s_values, &s_error};
}

void tearDown(void)
{
}

void test_the_rows_are_the_root_of_a_box_of_rows(void)
{
    TEST_ASSERT_EQUAL_INT64(0L, noise_root_box(&s_request));
    TEST_ASSERT_EQUAL_UINT(NOISE_ROOT_ROWS, s_measurement.root);
    // four planes with one row of four voxels at 90, and a pattern of one value for each row
    TEST_ASSERT_EQUAL_UINT64(1440ULL, s_measurement.box_bits);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_measurement.residual_bits[NOISE_ROOT_ROWS]);
    TEST_ASSERT_EQUAL_UINT64(360ULL, s_measurement.pattern_bits[NOISE_ROOT_ROWS]);
    TEST_ASSERT_EQUAL_INT64(1080LL, s_measurement.saved[NOISE_ROOT_ROWS]);
}

void test_a_term_that_costs_more_than_the_box_saves_less_than_nothing(void)
{
    TEST_ASSERT_EQUAL_INT64(0L, noise_root_box(&s_request));
    // each column of a plane has the mean 30, which leaves 60, 30 and 30
    TEST_ASSERT_EQUAL_UINT64(1920ULL, s_measurement.residual_bits[NOISE_ROOT_COLUMNS]);
    TEST_ASSERT_EQUAL_UINT64(480ULL, s_measurement.pattern_bits[NOISE_ROOT_COLUMNS]);
    TEST_ASSERT_EQUAL_INT64(-960LL, s_measurement.saved[NOISE_ROOT_COLUMNS]);
    TEST_ASSERT_EQUAL_UINT64(120ULL, s_measurement.pattern_bits[NOISE_ROOT_PLANES]);
    TEST_ASSERT_EQUAL_INT64(-600LL, s_measurement.saved[NOISE_ROOT_PLANES]);
}

void test_the_box_returns_from_the_residual_and_the_pattern(void)
{
    TEST_ASSERT_EQUAL_INT64(0L, noise_root_box(&s_request));
    TEST_ASSERT_EACH_EQUAL_INT(0, s_residual, ROOT_TEST_VOXELS);
    TEST_ASSERT_EQUAL_INT(90, s_pattern[0]);
    TEST_ASSERT_EQUAL_INT(0, s_pattern[1]);
    // the pattern has one value for each row, and the call writes no more
    TEST_ASSERT_EQUAL_INT(ROOT_TEST_UNSET, s_pattern[ROOT_TEST_PLANES * ROOT_TEST_ROWS]);
    TEST_ASSERT_EQUAL_INT64(0L, noise_root_return(&s_return));
    for (unsigned int at = 0u; at < ROOT_TEST_VOXELS; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT((int)s_volume[at], s_values[at]);
    }
}

void test_the_first_of_two_equal_terms_is_the_root(void)
{
    for (unsigned int plane = 0u; plane < ROOT_TEST_PLANES; plane += 1u)
    {
        row_set(plane, plane % ROOT_TEST_ROWS, 0u);
        row_set(plane, 1u, 90u);
    }
    TEST_ASSERT_EQUAL_INT64(0L, noise_root_box(&s_request));
    TEST_ASSERT_EQUAL_INT64(s_measurement.saved[NOISE_ROOT_ROWS], s_measurement.saved[NOISE_ROOT_PIXELS]);
    TEST_ASSERT_EQUAL_UINT(NOISE_ROOT_ROWS, s_measurement.root);
}

void test_a_box_where_no_term_saves_has_no_root(void)
{
    for (unsigned int plane = 0u; plane < ROOT_TEST_PLANES; plane += 1u)
    {
        row_set(plane, plane % ROOT_TEST_ROWS, 0u);
    }
    TEST_ASSERT_EQUAL_INT64(0L, noise_root_box(&s_request));
    TEST_ASSERT_EQUAL_UINT(NOISE_ROOT_TERMS, s_measurement.root);
    // the call then leaves the box as the residual, and it leaves the pattern alone
    TEST_ASSERT_EACH_EQUAL_INT(0, s_residual, ROOT_TEST_VOXELS);
    TEST_ASSERT_EACH_EQUAL_INT(ROOT_TEST_UNSET, s_pattern, ROOT_TEST_VOXELS);
}

void test_a_mean_rounds_down_and_the_residual_keeps_the_rest(void)
{
    static const int s_row[ROOT_TEST_COLUMNS] = {1, 2, 2, 2};
    static const int s_left[ROOT_TEST_COLUMNS] = {0, 1, 1, 1};
    const unsigned long long box[4] = {1ULL, 1ULL, 1ULL, 4ULL};
    unsigned long long sums[ROOT_TEST_COLUMNS];
    int pattern[ROOT_TEST_COLUMNS];
    int residual[ROOT_TEST_COLUMNS];
    noise_root_pattern(s_row, box, 4ULL, NOISE_ROOT_ROWS, sums, pattern);
    TEST_ASSERT_EQUAL_INT(1, pattern[0]);
    noise_root_spread(s_row, box, 4ULL, NOISE_ROOT_ROWS, pattern, -1, residual);
    TEST_ASSERT_EQUAL_INT_ARRAY(s_left, residual, ROOT_TEST_COLUMNS);
}

void test_a_box_inside_the_volume_takes_its_own_voxels(void)
{
    // frame 1, plane 0, rows 1 and 2, columns 2 and 3
    static const int s_expected[4] = {30, 31, 34, 35};
    for (unsigned int at = 0u; at < ROOT_TEST_VOXELS; at += 1u)
    {
        s_volume[at] = (unsigned short)at;
    }
    const unsigned long long box[4] = {1ULL, 1ULL, 2ULL, 2ULL};
    s_request.low[0] = 1ULL;
    s_request.low[2] = 1ULL;
    s_request.low[3] = 2ULL;
    s_request.high[1] = 1ULL;
    noise_root_take(&s_request, box, s_values);
    TEST_ASSERT_EQUAL_INT_ARRAY(s_expected, s_values, 4u);
    TEST_ASSERT_EQUAL_INT64(0L, noise_root_box(&s_request));
    TEST_ASSERT_EQUAL_UINT64(130ULL, s_measurement.box_bits);
}

void test_the_count_of_the_voxels_has_a_bound(void)
{
    const unsigned long long most[4] = {1ULL << 31u, 1ULL, 1ULL, 1ULL};
    const unsigned long long past[4] = {1ULL << 31u, 1ULL, 1ULL, 2ULL};
    const unsigned long long wrapped[4] = {1ULL << 32u, 1ULL << 32u, 1ULL, 1ULL};
    const unsigned long long empty[4] = {2ULL, 0ULL, 3ULL, 4ULL};
    TEST_ASSERT_EQUAL_UINT64(1ULL << 31u, noise_root_voxels(most));
    TEST_ASSERT_EQUAL_UINT64(0ULL, noise_root_voxels(past));
    TEST_ASSERT_EQUAL_UINT64(0ULL, noise_root_voxels(wrapped));
    TEST_ASSERT_EQUAL_UINT64(0ULL, noise_root_voxels(empty));
}

void test_no_request_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_root_box(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_root_return(EMBED_NULL));
}

void test_a_request_with_no_place_for_the_error_is_refused(void)
{
    s_request.error = EMBED_NULL;
    s_return.error = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_root_box(&s_request));
    TEST_ASSERT_EQUAL_INT64(NOISE_DETECTOR_ERROR, noise_root_return(&s_return));
}

void test_an_empty_box_is_refused(void)
{
    s_request.low[2] = 3ULL;
    refused();
}

void test_a_box_past_the_volume_is_refused(void)
{
    s_request.high[3] = 5ULL;
    refused();
}

void test_a_request_with_no_volume_is_refused(void)
{
    s_request.volume = EMBED_NULL;
    refused();
}

void test_a_request_with_no_cost_is_refused(void)
{
    s_request.cost = EMBED_NULL;
    refused();
}

void test_a_request_with_no_measurement_is_refused(void)
{
    s_request.measurement = EMBED_NULL;
    refused();
}

void test_a_cost_that_refuses_ends_the_call(void)
{
    s_cost_answer = -1L;
    refused();
    TEST_ASSERT_EACH_EQUAL_INT(ROOT_TEST_UNSET, s_residual, ROOT_TEST_VOXELS);
}

void test_a_price_past_its_bound_is_refused(void)
{
    s_cost_added = NOISE_ROOT_BITS_MAX;
    refused();
}

void test_a_return_of_a_term_past_the_last_is_refused(void)
{
    s_return.term = NOISE_ROOT_TERMS;
    return_refused();
}

void test_a_return_of_an_empty_box_is_refused(void)
{
    s_return.box[1] = 0ULL;
    return_refused();
}
