// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bit_volume.c: the points of a corpus, the counts of their bits alone and in pairs, and the entropy of the spectrum of
// their correlation. The counts are whole numbers, and so the correlation has no error of a sum
#include "bit_volume.h"
#include "../symmetric_eigen/symmetric_eigen.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the bits of a symbol, and the least points for each bit of the width
#define BIT_VOLUME_BITS 8u
#define BIT_VOLUME_POINTS_LEAST 4u
// the least deviation of a bit that changes, the least of those bits, and the least eigenvalue
#define BIT_VOLUME_DEVIATION 1e-6
#define BIT_VOLUME_LIVE_LEAST 3u
#define BIT_VOLUME_EIGEN_LEAST 1e-12

// how many points have each bit at 1, alone on the diagonal and in pairs off it
typedef struct
{
    unsigned int held[BIT_VOLUME_WIDTH_MOST][BIT_VOLUME_WIDTH_MOST];
} BitVolumeCounts;

// The point at bit `start` into the counts. The first bit of a symbol is its highest
static void bit_volume_counted(const BitVolumeCfg *args, unsigned int start, BitVolumeCounts *counts)
{
    unsigned int set[BIT_VOLUME_WIDTH_MOST];
    unsigned int set_count = 0u;
    for (unsigned int bit = 0u; bit < args->width; bit += 1u)
    {
        const unsigned int at = start + bit;
        const unsigned int value = args->values[at / BIT_VOLUME_BITS];
        const unsigned int gray = value ^ (value >> 1u);
        if (((gray >> (BIT_VOLUME_BITS - 1u - (at % BIT_VOLUME_BITS))) & 1u) != 0u)
        {
            set[set_count] = bit;
            set_count += 1u;
        }
    }
    for (unsigned int one = 0u; one < set_count; one += 1u)
    {
        for (unsigned int other = one; other < set_count; other += 1u)
        {
            counts->held[set[one]][set[other]] += 1u;
        }
    }
}

// the gap from the counts of `points` points
static BitVolumeAnswer bit_volume_measured(const BitVolumeCounts *counts, unsigned int width, unsigned int points,
                                           double *gap)
{
    double matrix[BIT_VOLUME_WIDTH_MOST * BIT_VOLUME_WIDTH_MOST];
    double values[BIT_VOLUME_WIDTH_MOST];
    double deviations[BIT_VOLUME_WIDTH_MOST];
    unsigned int live[BIT_VOLUME_WIDTH_MOST];
    unsigned int size = 0u;
    for (unsigned int bit = 0u; bit < width; bit += 1u)
    {
        const double mean = (double)counts->held[bit][bit] / (double)points;
        deviations[size] = arith_root(mean * (1.0 - mean));
        live[size] = bit;
        size += (deviations[size] > BIT_VOLUME_DEVIATION) ? 1u : 0u;
    }
    if (size < BIT_VOLUME_LIVE_LEAST)
    {
        return BIT_VOLUME_NONE;
    }
    for (unsigned int one = 0u; one < size; one += 1u)
    {
        const double first = (double)counts->held[live[one]][live[one]] / (double)points;
        for (unsigned int other = one; other < size; other += 1u)
        {
            const double second = (double)counts->held[live[other]][live[other]] / (double)points;
            const double both = (double)counts->held[live[one]][live[other]] / (double)points;
            const double value = (both - (first * second)) / (deviations[one] * deviations[other]);
            matrix[(one * size) + other] = value;
            matrix[(other * size) + one] = value;
        }
    }
    if (!symmetric_eigen_values(matrix, size, values))
    {
        return BIT_VOLUME_NONE;
    }
    double sum = 0.0;
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        values[at] = arith_max(values[at], BIT_VOLUME_EIGEN_LEAST);
        sum += values[at];
    }
    double entropy = 0.0;
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        const double share = values[at] / sum;
        entropy -= share * arith_log2(share);
    }
    *gap = arith_log2((double)size) - entropy;
    return BIT_VOLUME_MADE;
}

BitVolumeAnswer bit_volume_gap(const BitVolumeCfg *args, double *gap)
{
    const unsigned int bits = args->count * BIT_VOLUME_BITS;
    if ((args->width == 0u) || (args->width > BIT_VOLUME_WIDTH_MOST) ||
        (bits < (args->width * (BIT_VOLUME_POINTS_LEAST + 1u))))
    {
        return BIT_VOLUME_NONE;
    }
    const unsigned int usable = bits - args->width;
    BitVolumeCounts counts = {{{0u}}};
    if (usable <= BIT_VOLUME_POINTS)
    {
        for (unsigned int start = 0u; start < usable; start += 1u)
        {
            bit_volume_counted(args, start, &counts);
        }
        return bit_volume_measured(&counts, args->width, usable, gap);
    }
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const places = (unsigned int *)platform_cell_taken(((unsigned long long)usable + BIT_VOLUME_POINTS) *
                                                                         EMBED_SIZEOF(unsigned int),
                                                                     args->place, PLATFORM_TIER_TEMPORARY);
    if (places == EMBED_NULL)
    {
        return BIT_VOLUME_NO_ROOM;
    }
    Pcg64 draw;
    pcg64_seeded(&draw, args->seed);
    const unsigned int *const starts = pcg64_chosen(&draw, usable, BIT_VOLUME_POINTS, places);
    for (unsigned int at = 0u; (starts != EMBED_NULL) && (at < BIT_VOLUME_POINTS); at += 1u)
    {
        bit_volume_counted(args, starts[at], &counts);
    }
    const BitVolumeAnswer answer =
        (starts != EMBED_NULL) ? bit_volume_measured(&counts, args->width, BIT_VOLUME_POINTS, gap) : BIT_VOLUME_NONE;
    platform_cell_released(places, args->place);
    return answer;
}

BitVolumeAnswer bit_volume_excess(const BitVolumeCfg *args, double *excess)
{
    double live = 0.0;
    double dead = 0.0;
    BitVolumeAnswer answer = bit_volume_gap(args, &live);
    if (answer != BIT_VOLUME_MADE)
    {
        return answer;
    }
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const shuffled = (unsigned int *)platform_cell_taken(
        (unsigned long long)args->count * EMBED_SIZEOF(unsigned int), args->place, PLATFORM_TIER_TEMPORARY);
    if (shuffled == EMBED_NULL)
    {
        return BIT_VOLUME_NO_ROOM;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = args->values,
               .bytes = (embed_word)args->count * EMBED_SIZEOF(unsigned int));
    Pcg64 draw;
    pcg64_seeded(&draw, args->seed);
    pcg64_shuffled(&draw, shuffled, args->count);
    BitVolumeCfg null = *args;
    null.values = shuffled;
    answer = bit_volume_gap(&null, &dead);
    platform_cell_released(shuffled, args->place);
    *excess = live - dead;
    return answer;
}

BitVolumeAnswer bit_volume_renumbered(const BitVolumeCfg *args, Pcg64 *draw, unsigned int draws, unsigned int *room,
                                      BitVolumeRenumbered *renumbered)
{
    BitVolumeCfg other = *args;
    double squares = 0.0;
    BitVolumeAnswer answer = bit_volume_excess(args, &renumbered->given);
    other.values = room;
    renumbered->mean = 0.0;
    renumbered->drawn = 0u;
    for (unsigned int turn = 0u; (turn < draws) && (answer == BIT_VOLUME_MADE); turn += 1u)
    {
        unsigned int numbers[BIT_VOLUME_LEVELS];
        double excess = 0.0;
        for (unsigned int level = 0u; level < BIT_VOLUME_LEVELS; level += 1u)
        {
            numbers[level] = level;
        }
        pcg64_shuffled(draw, numbers, BIT_VOLUME_LEVELS);
        for (unsigned int at = 0u; at < args->count; at += 1u)
        {
            room[at] = numbers[args->values[at]];
        }
        const BitVolumeAnswer one = bit_volume_excess(&other, &excess);
        if (one == BIT_VOLUME_MADE)
        {
            // the mean and the sum of the squares one value at a time (Welford, 1962)
            const double before = excess - renumbered->mean;
            renumbered->drawn += 1u;
            renumbered->mean += before / (double)renumbered->drawn;
            squares += before * (excess - renumbered->mean);
        }
        answer = (one == BIT_VOLUME_NO_ROOM) ? BIT_VOLUME_NO_ROOM : answer;
    }
    renumbered->deviation = (renumbered->drawn != 0u) ? arith_root(squares / (double)renumbered->drawn) : 0.0;
    return answer;
}
