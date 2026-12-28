// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// value_levels.c: the two sums by the method of Neumaier (1974), and the levels
#include "value_levels.h"
#include "base/arith/arith.h"

// a sum, and the bits that it lost
typedef struct
{
    double sum;
    double lost;
} LevelsSum;

static void levels_added(LevelsSum *total, double value)
{
    const double sum = total->sum + value;
    const double size = (total->sum < 0.0) ? -total->sum : total->sum;
    const double other = (value < 0.0) ? -value : value;
    total->lost += (size >= other) ? ((total->sum - sum) + value) : ((value - sum) + total->sum);
    total->sum = sum;
}

void value_levels_spread(const double *values, unsigned int count, double *mean, double *deviation)
{
    LevelsSum total = {0};
    LevelsSum squares = {0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        levels_added(&total, values[at]);
    }
    *mean = (total.sum + total.lost) / (double)count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        levels_added(&squares, (values[at] - *mean) * (values[at] - *mean));
    }
    *deviation = arith_root((squares.sum + squares.lost) / (double)count);
}

int value_levels(double *values, unsigned int count)
{
    double mean = 0.0;
    double deviation = 0.0;
    if (count == 0u)
    {
        return 0;
    }
    value_levels_spread(values, count, &mean, &deviation);
    for (unsigned int at = 0u; (deviation > 0.0) && (at < count); at += 1u)
    {
        const double level = (((values[at] - mean) / deviation) * VALUE_LEVELS_DEVIATION) + VALUE_LEVELS_MIDDLE;
        values[at] = arith_clamp(arith_round_even(level), 0.0, VALUE_LEVELS_MOST);
    }
    return deviation > 0.0;
}
