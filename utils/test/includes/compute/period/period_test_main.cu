// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period_test_main.cu: volumes, errors and main
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "period_test_internal.h"

static void test_volume(SimResults *results, const char *name, const unsigned short *volume, unsigned int rank,
                        const unsigned long long *extent, const unsigned long long *expected, int print)
{
    const unsigned long long entries = period_agreement_entries(rank, extent);
    const embed_word entry_count = (embed_word)((entries != 0ULL) ? entries : 1ULL);
    unsigned long long *const counts = (unsigned long long *)platform_cell_cleared(
        entry_count, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const reference = (unsigned long long *)platform_cell_cleared(
        entry_count, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    PeriodMargin *const band =
        (PeriodMargin *)platform_cell_cleared((embed_word)(TEST_DRAWS * rank), EMBED_SIZEOF(PeriodMargin),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    PeriodMargin *const band_again =
        (PeriodMargin *)platform_cell_cleared((embed_word)(TEST_DRAWS * rank), EMBED_SIZEOF(PeriodMargin),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    PeriodMeasurement measurement;
    PeriodMeasurement measurement_again;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int read = (counts != EMBED_NULL) && (reference != EMBED_NULL) && (band != EMBED_NULL) &&
                     (band_again != EMBED_NULL) &&
                     test_read(volume, rank, extent, &measurement, counts, entries, band, &error) &&
                     test_read(volume, rank, extent, &measurement_again, EMBED_NULL, 0ULL, band_again, &error);
    sim_check(results, read, name);
    sim_check(results,
              read &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &measurement, .other = &measurement_again,
                              .bytes = EMBED_SIZEOF(measurement)) == 0) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = band, .other = band_again,
                              .bytes = (embed_word)(TEST_DRAWS * rank) * EMBED_SIZEOF(PeriodMargin)) == 0),
              name);
    sim_check(results, read && test_draws_and_given_top(volume, rank, extent, &measurement, band), name);
    if (read != 0)
    {
        test_reference_counts(volume, rank, extent, reference);
        unsigned long long differ = 0ULL;
        for (unsigned long long entry = 0ULL; entry < entries; entry += 1ULL)
        {
            differ += (counts[entry] != reference[entry]) ? 1ULL : 0ULL;
        }
        sim_check(results, differ == 0ULL, name);
        unsigned long long voxels = 1ULL;
        unsigned long long histogram_check = 0ULL;
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            voxels *= extent[axis];
        }
        unsigned int *const histogram = (unsigned int *)platform_cell_cleared(
            65536u, EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        for (unsigned long long voxel = 0ULL; (histogram != EMBED_NULL) && (voxel < voxels); voxel += 1ULL)
        {
            histogram[volume[voxel]] += 1u;
        }
        for (unsigned int value = 0u; (histogram != EMBED_NULL) && (value < 65536u); value += 1u)
        {
            histogram_check += (unsigned long long)histogram[value] * histogram[value];
        }
        platform_cell_released(histogram, platform_place_g_program_owner);
        sim_check(results, (measurement.voxels == voxels) && (measurement.collisions == histogram_check), name);
        unsigned long long first = 0ULL;
        for (unsigned int axis = 0u; axis < rank; axis += 1u)
        {
            const unsigned long long lags = extent[axis] / 2ULL;
            const unsigned long long pairs = (extent[axis] - lags) * (voxels / extent[axis]);
            PeriodMargin top;
            if (measurement.axis[axis].band_count != 0ULL)
            {
                top = measurement.axis[axis].band_top;
            }
            else
            {
                top.numerator = 0ULL;
                top.denominator = pairs;
            }
            PeriodMargin margin;
            unsigned long long candidate = 0ULL;
            const unsigned long long period =
                test_reference_select(&reference[first], lags, pairs, &top, &candidate, &margin);
            sim_check(results,
                      (measurement.axis[axis].pairs_per_lag == pairs) && (measurement.axis[axis].lags == lags) &&
                          (measurement.axis[axis].candidate == candidate) &&
                          (measurement.axis[axis].period == period) &&
                          (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &measurement.axis[axis].margin, .other = &margin,
                                      .bytes = EMBED_SIZEOF(margin)) == 0) &&
                          test_band_valid(&measurement.axis[axis], &band[axis * TEST_DRAWS]),
                      name);
            if (expected != EMBED_NULL)
            {
                sim_check(results, measurement.axis[axis].period == expected[axis], name);
            }
            first += lags;
        }
        if (print != 0)
        {
            mmgr_line_put(&results->line, "  ");
            mmgr_line_put(&results->line, name);
            mmgr_line_ch(&results->line, '\n');
            sim_flush(results);
            period_print(&measurement, platform_line_out());
            platform_line_out_ended();
        }
    }
    platform_cell_released(counts, platform_place_g_program_owner);
    platform_cell_released(reference, platform_place_g_program_owner);
    platform_cell_released(band, platform_place_g_program_owner);
    platform_cell_released(band_again, platform_place_g_program_owner);
}

static void test_error(SimResults *results, const char *name, const unsigned short *device_lanes, unsigned int rank,
                       const unsigned long long *extent, unsigned long long draws, unsigned long long *counts,
                       unsigned long long capacity, PeriodMargin *band, unsigned long long band_capacity)
{
    PeriodMeasurement measurement;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.lanes = device_lanes;
    request.rank = rank;
    for (unsigned int axis = 0u; (axis < rank) && (axis < ENGINE_ARRAY_RANK); axis += 1u)
    {
        request.extent[axis] = extent[axis];
    }
    request.draws = draws;
    request.agreement = counts;
    request.agreement_capacity = capacity;
    request.band = band;
    request.band_capacity = band_capacity;
    request.measurement = &measurement;
    request.error = &error;
    const long result = period_read(&request);
    sim_check(results,
              (result == PERIOD_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                  (error.module == ENGINE_MODULE_PERIOD),
              name);
}

int program_main(int count, char **arguments)
{
    char line_buffer[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, line_buffer);
    // The max the test places on the device at once: the period pool, taken once for the largest volume and the max
    // agreement entries, and beside it the lanes of the largest volume. The lanes of the error cases are fewer
    const unsigned long long declared = platform_cell_bytes(TEST_VOXELS_MAX * EMBED_SIZEOF(unsigned short)) +
                                        period_reserve_bytes(TEST_VOXELS_MAX, TEST_ENTRIES_MAX);
    const int admitted = sim_job_submit(&results, "period_test", count, arguments, declared);
    if (admitted == 0)
    {
        return sim_close(&results, "period test");
    }
    EngineError reserve_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reserve_error, .bytes = EMBED_SIZEOF(reserve_error), .val = 0);
    sim_check(&results, period_reserve(TEST_VOXELS_MAX, TEST_ENTRIES_MAX, &reserve_error),
              "the test reserves the period pool once, at its largest volume");

    static unsigned short line_volume[4096];
    for (unsigned int at = 0u; at < 4096u; at += 1u)
    {
        line_volume[at] = (unsigned short)(at % 7u);
    }
    const unsigned long long line_extent[1] = {4096ULL};
    const unsigned long long line_expected[1] = {7ULL};
    test_volume(&results, "one axis, period 7", line_volume, 1u, line_extent, line_expected, 1);

    static unsigned short block_volume[24u * 48u * 60u];
    for (unsigned int z = 0u; z < 24u; z += 1u)
    {
        for (unsigned int y = 0u; y < 48u; y += 1u)
        {
            for (unsigned int x = 0u; x < 60u; x += 1u)
            {
                // at max 11 + 12 * 4 + 60 * 47, below 65536
                block_volume[(((z * 48u) + y) * 60u) + x] = (unsigned short)((x % 12u) + (12u * (z % 5u)) + (60u * y));
            }
        }
    }
    const unsigned long long block_extent[3] = {24ULL, 48ULL, 60ULL};
    const unsigned long long block_expected[3] = {5ULL, 0ULL, 12ULL};
    test_volume(&results, "three axes, periods 5 in z and 12 in x, none in y", block_volume, 3u, block_extent,
                block_expected, 1);

    static unsigned short smooth_volume[24u * 64u * 64u];
    const unsigned long long smooth_extent[3] = {24ULL, 64ULL, 64ULL};
    unsigned long long smooth_axes = 0ULL;
    unsigned long long smooth_periods = 0ULL;
    for (unsigned int volume = 0u; volume < TEST_SMOOTH_VOLUMES; volume += 1u)
    {
        for (unsigned int z = 0u; z < 24u; z += 1u)
        {
            for (unsigned int y = 0u; y < 64u; y += 1u)
            {
                for (unsigned int x = 0u; x < 64u; x += 1u)
                {
                    // at max 64 + 64 + 2 * 24 + 63, below 65536
                    smooth_volume[(((z * 64u) + y) * 64u) + x] =
                        (unsigned short)(x + y + (2u * z) + (unsigned int)(test_next() % 64ULL));
                }
            }
        }
        const unsigned long long before = results.failures;
        PeriodMeasurement measurement;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        test_volume(&results, "a smooth ramp and noise", smooth_volume, 3u, smooth_extent, EMBED_NULL,
                    (volume == 0u) ? 1 : 0);
        if ((results.failures == before) &&
            test_read(smooth_volume, 3u, smooth_extent, &measurement, EMBED_NULL, 0ULL, EMBED_NULL, &error))
        {
            for (unsigned int axis = 0u; axis < 3u; axis += 1u)
            {
                smooth_axes += 1ULL;
                smooth_periods += (measurement.axis[axis].period != 0ULL) ? 1ULL : 0ULL;
            }
        }
    }
    mmgr_line_put(&results.line,
                  "  a smooth ramp and noise, 16 volumes of 24 x 64 x 64, 8 shuffles each: a period found on ");
    mmgr_line_decimal(&results.line, smooth_periods, 1u);
    mmgr_line_put(&results.line, " of ");
    mmgr_line_decimal(&results.line, smooth_axes, 1u);
    mmgr_line_put(&results.line, " axes\n");

    static unsigned short flat_volume[16u * 16u * 16u];
    for (unsigned int at = 0u; at < (16u * 16u * 16u); at += 1u)
    {
        flat_volume[at] = 4321u;
    }
    const unsigned long long flat_extent[3] = {16ULL, 16ULL, 16ULL};
    const unsigned long long flat_expected[3] = {0ULL, 0ULL, 0ULL};
    test_volume(&results, "a constant volume", flat_volume, 3u, flat_extent, flat_expected, 0);

    static unsigned short odd_volume[1u * 7u * 33u];
    for (unsigned int at = 0u; at < (7u * 33u); at += 1u)
    {
        // the draw is reduced below 65536 first
        odd_volume[at] = (unsigned short)(test_next() % 5ULL);
    }
    const unsigned long long odd_extent[3] = {1ULL, 7ULL, 33ULL};
    test_volume(&results, "extents 1, 7 and 33", odd_volume, 3u, odd_extent, EMBED_NULL, 0);

    static unsigned short rank_volume[2u * 3u * 2u * 3u * 2u * 3u * 4u * 5u];
    for (unsigned int at = 0u; at < (2u * 3u * 2u * 3u * 2u * 3u * 4u * 5u); at += 1u)
    {
        // the draw is reduced below 65536 first
        rank_volume[at] = (unsigned short)(test_next() % 3ULL);
    }
    const unsigned long long rank_extent[8] = {2ULL, 3ULL, 2ULL, 3ULL, 2ULL, 3ULL, 4ULL, 5ULL};
    test_volume(&results, "rank 8", rank_volume, 8u, rank_extent, EMBED_NULL, 0);

    static unsigned short random_volume[32u * 64u * 64u];
    const unsigned long long random_extent[3] = {32ULL, 64ULL, 64ULL};
    unsigned long long random_axes = 0ULL;
    unsigned long long random_periods = 0ULL;
    for (unsigned int volume = 0u; volume < TEST_RANDOM_VOLUMES; volume += 1u)
    {
        for (unsigned int at = 0u; at < (32u * 64u * 64u); at += 1u)
        {
            // the low 16 bits of the draw, exactly
            random_volume[at] = (unsigned short)(test_next() & 0xFFFFULL);
        }
        const unsigned long long before = results.failures;
        test_volume(&results, "uniform random", random_volume, 3u, random_extent, EMBED_NULL, 0);
        if (results.failures == before)
        {
            PeriodMeasurement measurement;
            EngineError error;
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
            if (test_read(random_volume, 3u, random_extent, &measurement, EMBED_NULL, 0ULL, EMBED_NULL, &error))
            {
                for (unsigned int axis = 0u; axis < 3u; axis += 1u)
                {
                    random_axes += 1ULL;
                    random_periods += (measurement.axis[axis].period != 0ULL) ? 1ULL : 0ULL;
                }
            }
        }
    }
    mmgr_line_put(&results.line,
                  "  uniform random u16, 64 volumes of 32 x 64 x 64, 8 shuffles each: a period found on ");
    mmgr_line_decimal(&results.line, random_periods, 1u);
    mmgr_line_put(&results.line, " of ");
    mmgr_line_decimal(&results.line, random_axes, 1u);
    mmgr_line_put(&results.line, " axes\n");

    unsigned short *device_lanes = EMBED_NULL;
    const int allocated = platform_device_room_taken(64u * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner,
                                                     1, (void **)&device_lanes);
    sim_check(&results, allocated, "device allocation for the errors");
    if (allocated != 0)
    {
        const unsigned long long small[2] = {8ULL, 8ULL};
        const unsigned long long empty[2] = {8ULL, 0ULL};
        const unsigned long long huge[2] = {65536ULL, 65536ULL};
        const unsigned long long nine[9] = {1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL, 1ULL};
        unsigned long long counts[8];
        PeriodMargin band[16];
        test_error(&results, "no lanes", EMBED_NULL, 2u, small, 8ULL, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL);
        test_error(&results, "rank 0", device_lanes, 0u, small, 8ULL, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL);
        test_error(&results, "rank 9", device_lanes, 9u, nine, 8ULL, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL);
        test_error(&results, "an extent of 0", device_lanes, 2u, empty, 8ULL, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL);
        test_error(&results, "2^32 voxels", device_lanes, 2u, huge, 8ULL, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL);
        test_error(&results, "agreement capacity short by one", device_lanes, 2u, small, 8ULL, counts, 7ULL, EMBED_NULL,
                   0ULL);
        test_error(&results, "no draws", device_lanes, 2u, small, 0ULL, EMBED_NULL, 0ULL, EMBED_NULL, 0ULL);
        test_error(&results, "band capacity short by one", device_lanes, 2u, small, 8ULL, EMBED_NULL, 0ULL, band,
                   15ULL);
        PeriodMargin tops[2] = {{1ULL, 32ULL}, {1ULL, 32ULL}};
        PeriodMeasurement measurement;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        PeriodRequest request;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
        request.lanes = device_lanes;
        request.rank = 2u;
        request.extent[0] = 8ULL;
        request.extent[1] = 8ULL;
        request.draws = 8ULL;
        request.null_top = tops;
        request.measurement = &measurement;
        request.error = &error;
        sim_check(&results,
                  (period_read(&request) == PERIOD_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                      (error.module == ENGINE_MODULE_PERIOD),
                  "a given band with draws of its own");
        platform_device_given(device_lanes, platform_place_g_program_owner);
    }

    sim_check(&results, period_reserve_bytes(0ULL, 1ULL) == 0ULL, "a pool for no voxels is 0 bytes");
    sim_check(&results, period_reserve_bytes(0x100000000ULL, 1ULL) == 0ULL,
              "a pool for 2^32 voxels, which the calls error, is 0 bytes");
    // the three cells: the values of 256 KiB, the agreement of 16 KiB and the lanes of 256 KiB, each with 16 bytes of
    // header and owner word
    sim_check(&results, period_reserve_bytes(TEST_VOXELS_MAX, TEST_ENTRIES_MAX) == ((528ULL << 10u) + 48ULL),
              "the test's largest pool is its three cells of 528 KiB and their 48 bytes of headers");
    return sim_close(&results, "period test");
}
