// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period_test_reference.cu: the reference counts, peaks and margins
#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "period_test_internal.h"

static unsigned long long s_test_state = 0x9E3779B97F4A7C15ULL;

unsigned long long test_next(void)
{
    s_test_state ^= s_test_state << 13u;
    s_test_state ^= s_test_state >> 7u;
    s_test_state ^= s_test_state << 17u;
    return s_test_state;
}

static TestWide test_wide_product(unsigned long long left, unsigned long long right)
{
    const unsigned long long cross_one = (left >> 32u) * (right & TEST_LOW_HALF);
    const unsigned long long cross_other = (left & TEST_LOW_HALF) * (right >> 32u);
    const unsigned long long bottom = (left & TEST_LOW_HALF) * (right & TEST_LOW_HALF);
    const unsigned long long carry =
        ((bottom >> 32u) + (cross_one & TEST_LOW_HALF) + (cross_other & TEST_LOW_HALF)) >> 32u;
    TestWide product;
    product.low = left * right;
    product.high = ((left >> 32u) * (right >> 32u)) + (cross_one >> 32u) + (cross_other >> 32u) + carry;
    return product;
}

static int test_wide_above(TestWide one, TestWide other, int or_equal)
{
    if (one.high != other.high)
    {
        return one.high > other.high;
    }
    return or_equal ? (one.low >= other.low) : (one.low > other.low);
}

unsigned long long test_reference_counts(const unsigned short *volume, unsigned int rank,
                                         const unsigned long long *extent, unsigned long long *counts)
{
    unsigned long long voxels = 1ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        voxels *= extent[axis];
    }
    unsigned long long entry = 0ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        unsigned long long stride = 1ULL;
        for (unsigned int later = axis + 1u; later < rank; later += 1u)
        {
            stride *= extent[later];
        }
        const unsigned long long lags = extent[axis] / 2ULL;
        const unsigned long long usable = extent[axis] - lags;
        for (unsigned long long lag = 1ULL; lag <= lags; lag += 1ULL)
        {
            unsigned long long same = 0ULL;
            for (unsigned long long voxel = 0ULL; voxel < voxels; voxel += 1ULL)
            {
                const unsigned long long along = (voxel / stride) % extent[axis];
                if (along < usable)
                {
                    same += (volume[voxel] == volume[voxel + (lag * stride)]) ? 1ULL : 0ULL;
                }
            }
            counts[entry] = same;
            entry += 1ULL;
        }
    }
    return entry;
}

static int test_margin_above(const PeriodMargin *one, const PeriodMargin *other, int or_equal);

static int test_reference_peak(const unsigned long long *same, unsigned long long candidate, unsigned long long lags,
                               unsigned long long *height)
{
    if (((2ULL * candidate) + 1ULL) > lags)
    {
        return 0;
    }
    unsigned long long least = 0ULL;
    for (unsigned long long multiple = 1ULL; multiple <= 2ULL; multiple += 1ULL)
    {
        const unsigned long long lag = multiple * candidate;
        const unsigned long long here = same[lag - 1ULL];
        const unsigned long long left = same[lag - 2ULL];
        const unsigned long long right = same[lag];
        if ((here <= left) || (here <= right))
        {
            return 0;
        }
        const unsigned long long rise = here - ((left > right) ? left : right);
        least = (multiple == 1ULL) ? rise : ((rise < least) ? rise : least);
    }
    *height = least;
    return 1;
}

// Mirrors period_select: the smallest candidate whose height clears the top, else the strongest peak
// with no period.
unsigned long long test_reference_select(const unsigned long long *same, unsigned long long lags,
                                         unsigned long long pairs, const PeriodMargin *top,
                                         unsigned long long *candidate_out, PeriodMargin *margin)
{
    unsigned long long strongest = 0ULL;
    unsigned long long strongest_height = 0ULL;
    for (unsigned long long candidate = 2ULL; ((2ULL * candidate) + 1ULL) <= lags; candidate += 1ULL)
    {
        unsigned long long height = 0ULL;
        if (test_reference_peak(same, candidate, lags, &height) == 0)
        {
            continue;
        }
        const PeriodMargin here = {height, pairs};
        if (test_margin_above(&here, top, 0))
        {
            *candidate_out = candidate;
            margin->numerator = height;
            margin->denominator = pairs;
            return candidate;
        }
        if ((strongest == 0ULL) || (height > strongest_height))
        {
            strongest = candidate;
            strongest_height = height;
        }
    }
    *candidate_out = strongest;
    margin->numerator = (strongest != 0ULL) ? strongest_height : 0ULL;
    margin->denominator = (strongest != 0ULL) ? pairs : 0ULL;
    return 0ULL;
}

static EngineSignum test_content(const unsigned short *volume, unsigned long long voxels)
{
    EngineSignum content;
    unsigned long long running = 0xCBF29CE484222325ULL;
    for (unsigned int byte = 0u; byte < ENGINE_SIGNUM_BYTES; byte += 1u)
    {
        for (unsigned long long voxel = byte; voxel < voxels; voxel += ENGINE_SIGNUM_BYTES)
        {
            running = (running ^ volume[voxel]) * 0x100000001B3ULL;
        }
        // the byte is the top 8 bits of the running hash
        content.bytes[byte] = (unsigned char)(running >> 56u);
    }
    return content;
}

int test_read(const unsigned short *volume, unsigned int rank, const unsigned long long *extent,
              PeriodMeasurement *measurement, unsigned long long *counts, unsigned long long capacity,
              PeriodMargin *band, EngineError *error)
{
    unsigned long long voxels = 1ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        voxels *= extent[axis];
    }
    unsigned short *device_lanes = EMBED_NULL;
    if (!platform_device_room_taken((embed_word)voxels * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner,
                                    1, (void **)&device_lanes))
    {
        return 0;
    }
    int ok = platform_device_crossed_into(device_lanes, volume, (embed_word)voxels * EMBED_SIZEOF(unsigned short));
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.lanes = device_lanes;
    request.rank = rank;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.extent, .src = extent,
               .bytes = rank * EMBED_SIZEOF(unsigned long long));
    request.draws = TEST_DRAWS;
    request.content = test_content(volume, voxels);
    request.agreement = counts;
    request.agreement_capacity = capacity;
    request.band = band;
    request.band_capacity = (band != EMBED_NULL) ? (TEST_DRAWS * rank) : 0ULL;
    request.measurement = measurement;
    request.error = error;
    ok = ok && (period_read(&request) == 0L);
    platform_device_given(device_lanes, platform_place_g_program_owner);
    return ok;
}

static int test_margin_above(const PeriodMargin *one, const PeriodMargin *other, int or_equal)
{
    return test_wide_above(test_wide_product(one->numerator, other->denominator),
                           test_wide_product(other->numerator, one->denominator), or_equal);
}

int test_band_valid(const PeriodAxis *axis, const PeriodMargin *band)
{
    int ok = axis->band_count <= TEST_DRAWS;
    for (unsigned long long at = 1ULL; ok && (at < axis->band_count); at += 1ULL)
    {
        ok = test_margin_above(&band[at], &band[at - 1ULL], 1);
    }
    if (ok && (axis->band_count != 0ULL))
    {
        ok = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &axis->band_bottom, .other = &band[0],
                         .bytes = EMBED_SIZEOF(PeriodMargin)) == 0) &&
             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &axis->band_top, .other = &band[axis->band_count - 1ULL],
                         .bytes = EMBED_SIZEOF(PeriodMargin)) == 0);
    }
    return ok;
}

static int test_margin_before(const void *one, const void *other)
{
    const PeriodMargin *const left = (const PeriodMargin *)one;
    const PeriodMargin *const right = (const PeriodMargin *)other;
    return test_margin_above(left, right, 0) ? 1 : (test_margin_above(right, left, 0) ? -1 : 0);
}

int test_draws_and_given_top(const unsigned short *volume, unsigned int rank, const unsigned long long *extent,
                             const PeriodMeasurement *measurement, const PeriodMargin *band)
{
    unsigned long long voxels = 1ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        voxels *= extent[axis];
    }
    unsigned short *device_lanes = EMBED_NULL;
    if (!platform_device_room_taken((embed_word)voxels * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner,
                                    1, (void **)&device_lanes))
    {
        return 0;
    }
    int ok = platform_device_crossed_into(device_lanes, volume, (embed_word)voxels * EMBED_SIZEOF(unsigned short));
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    PeriodRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    request.lanes = device_lanes;
    request.rank = rank;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.extent, .src = extent,
               .bytes = rank * EMBED_SIZEOF(unsigned long long));
    request.content = test_content(volume, voxels);
    request.error = &error;
    PeriodMargin drawn[TEST_DRAWS * ENGINE_ARRAY_RANK];
    unsigned long long drawn_counts[ENGINE_ARRAY_RANK] = {0ULL};
    for (unsigned long long draw = 0ULL; ok && (draw < TEST_DRAWS); draw += 1ULL)
    {
        PeriodMargin heights[ENGINE_ARRAY_RANK];
        ok = period_draw(&request, draw, heights) == 0L;
        for (unsigned int axis = 0u; ok && (axis < rank); axis += 1u)
        {
            if (heights[axis].numerator != 0ULL)
            {
                drawn[(axis * TEST_DRAWS) + drawn_counts[axis]] = heights[axis];
                drawn_counts[axis] += 1ULL;
            }
        }
    }
    PeriodMargin tops[ENGINE_ARRAY_RANK];
    for (unsigned int axis = 0u; ok && (axis < rank); axis += 1u)
    {
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch =
                platform_cell_taken((unsigned long long)((embed_word)drawn_counts[axis]) * (EMBED_SIZEOF(PeriodMargin)),
                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = &drawn[axis * TEST_DRAWS],
                             .bytes = EMBED_SIZEOF(PeriodMargin), .scratch = sort_scratch,
                             .count = (embed_word)drawn_counts[axis], .order = test_margin_before);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
        ok = (drawn_counts[axis] == measurement->axis[axis].band_count) &&
             ((drawn_counts[axis] == 0ULL) ||
              (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &drawn[axis * TEST_DRAWS], .other = &band[axis * TEST_DRAWS],
                          .bytes = (embed_word)drawn_counts[axis] * EMBED_SIZEOF(PeriodMargin)) == 0));
        tops[axis] = (drawn_counts[axis] != 0ULL) ? measurement->axis[axis].band_top : drawn[axis * TEST_DRAWS];
        tops[axis].numerator = (drawn_counts[axis] != 0ULL) ? tops[axis].numerator : 0ULL;
        tops[axis].denominator = measurement->axis[axis].pairs_per_lag;
    }
    PeriodMeasurement judged;
    request.null_top = tops;
    request.measurement = &judged;
    ok = ok && (period_read(&request) == 0L);
    for (unsigned int axis = 0u; ok && (axis < rank); axis += 1u)
    {
        ok = (judged.axis[axis].period == measurement->axis[axis].period) &&
             (judged.axis[axis].candidate == measurement->axis[axis].candidate);
    }
    platform_device_given(device_lanes, platform_place_g_program_owner);
    return ok;
}
