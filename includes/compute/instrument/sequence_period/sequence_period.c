// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sequence_period.c: the correlation at each lag, and the margin of each period over the other lags
#include "sequence_period.h"
#include "../value_levels/value_levels.h"

// the least count of values for one lag of the bound
#define PERIOD_VALUES_OF_LAG 4u

// The correlation of the line with itself at a lag. It is the mean product over the two deviations, with the mean of
// the whole line off each value. It is 0 where a part does not change
static double period_mark(const double *values, unsigned int count, double mean, unsigned int lag)
{
    const unsigned int pairs = count - lag;
    double left_mean = 0.0;
    double left_spread = 0.0;
    double right_mean = 0.0;
    double right_spread = 0.0;
    double sum = 0.0;
    value_levels_spread(values, pairs, &left_mean, &left_spread);
    value_levels_spread(&values[lag], pairs, &right_mean, &right_spread);
    for (unsigned int at = 0u; at < pairs; at += 1u)
    {
        sum += (values[at] - mean) * (values[at + lag] - mean);
    }
    const double spread = left_spread * right_spread;
    return (spread > 0.0) ? ((sum / (double)pairs) / spread) : 0.0;
}

int sequence_period(const double *values, unsigned int count, unsigned int longest, unsigned int *period, double *score)
{
    double marks[SEQUENCE_PERIOD_LAGS_MOST + 1u] = {0.0};
    double mean = 0.0;
    double deviation = 0.0;
    int found = 0;
    if ((longest > SEQUENCE_PERIOD_LAGS_MOST) || (count < (PERIOD_VALUES_OF_LAG * longest)) || (count == 0u))
    {
        return 0;
    }
    value_levels_spread(values, count, &mean, &deviation);
    if (deviation <= 0.0)
    {
        return 0;
    }
    for (unsigned int lag = 1u; lag <= longest; lag += 1u)
    {
        marks[lag] = period_mark(values, count, mean, lag);
    }
    for (unsigned int candidate = 2u; candidate <= (longest / 2u); candidate += 1u)
    {
        double inside = 0.0;
        double outside = 0.0;
        for (unsigned int lag = 1u; lag <= longest; lag += 1u)
        {
            inside += ((lag % candidate) == 0u) ? marks[lag] : 0.0;
            outside += ((lag % candidate) != 0u) ? marks[lag] : 0.0;
        }
        const unsigned int family = longest / candidate;
        const double margin = (inside / (double)family) - (outside / (double)(longest - family));
        // the longer period of two with one score
        if (!found || (margin >= *score))
        {
            *score = margin;
            *period = candidate;
            found = 1;
        }
    }
    return found;
}
