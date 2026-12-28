// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_period.c: the planes of the points, the equal ones by one sort, and the candidates by another
#include "exact_period.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// a point with the axis first and the other two after it
typedef struct
{
    long long along[EXACT_PERIOD_AXES];
    unsigned int value;
} PeriodPoint;

// A plane: its points, its place among the planes, and the number of its arrangement, which equal planes share
typedef struct
{
    const PeriodPoint *points;
    unsigned int count;
    unsigned int plane;
} PeriodPlane;

typedef struct
{
    long long lag;
    unsigned int agrees;
} PeriodLag;

static int period_number_order(long long left, long long right)
{
    return (left < right) ? -1 : ((left > right) ? 1 : 0);
}

// the order of what two points have past the axis
static int period_rest_order(const PeriodPoint *left, const PeriodPoint *right)
{
    int order = period_number_order(left->along[1], right->along[1]);
    order = (order != 0) ? order : period_number_order(left->along[2], right->along[2]);
    return (order != 0) ? order : period_number_order((long long)left->value, (long long)right->value);
}

static int period_point_order(const void *left, const void *right)
{
    const PeriodPoint *const one = (const PeriodPoint *)left;
    const PeriodPoint *const other = (const PeriodPoint *)right;
    const int order = period_number_order(one->along[0], other->along[0]);
    return (order != 0) ? order : period_rest_order(one, other);
}

static int period_plane_order(const void *left, const void *right)
{
    const PeriodPlane *const one = (const PeriodPlane *)left;
    const PeriodPlane *const other = (const PeriodPlane *)right;
    int order = period_number_order((long long)one->count, (long long)other->count);
    for (unsigned int at = 0u; (at < one->count) && (order == 0); at += 1u)
    {
        order = period_rest_order(&one->points[at], &other->points[at]);
    }
    return order;
}

static int period_lag_order(const void *left, const void *right)
{
    return period_number_order(((const PeriodLag *)left)->lag, ((const PeriodLag *)right)->lag);
}

// Each plane of the sorted points, and then the number of its arrangement and its coordinate, by its place
static unsigned int period_planes(const PeriodPoint *points, unsigned int count, PeriodPlane *planes,
                                  PeriodPlane *spare, long long *where, unsigned int *arrangement)
{
    unsigned int made = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((at == 0u) || (points[at].along[0] != points[at - 1u].along[0]))
        {
            planes[made] = (PeriodPlane){.points = &points[at], .plane = made};
            where[made] = points[at].along[0];
            made += 1u;
        }
        planes[made - 1u].count += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = planes, .bytes = EMBED_SIZEOF(PeriodPlane), .scratch = spare,
                     .count = made, .order = period_plane_order);
    unsigned int number = 0u;
    for (unsigned int at = 0u; at < made; at += 1u)
    {
        number += ((at != 0u) && (period_plane_order(&planes[at - 1u], &planes[at]) != 0)) ? 1u : 0u;
        arrangement[planes[at].plane] = number;
    }
    return made;
}

// The different lags in their order, each with the count of its equal planes
static unsigned int period_lags(const long long *where, const unsigned int *arrangement, unsigned int planes,
                                PeriodLag *lags, PeriodLag *spare)
{
    unsigned int pairs = 0u;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < planes; at += 1u)
    {
        for (unsigned int after = at + 1u; after < planes; after += 1u)
        {
            lags[pairs] = (PeriodLag){.lag = where[after] - where[at],
                                      .agrees = (arrangement[after] == arrangement[at]) ? 1u : 0u};
            pairs += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = lags, .bytes = EMBED_SIZEOF(PeriodLag), .scratch = spare,
                     .count = pairs, .order = period_lag_order);
    for (unsigned int at = 0u; at < pairs; at += 1u)
    {
        if ((kept != 0u) && (lags[kept - 1u].lag == lags[at].lag))
        {
            lags[kept - 1u].agrees += lags[at].agrees;
        }
        else
        {
            lags[kept] = lags[at];
            kept += 1u;
        }
    }
    return kept;
}

// The candidate with the highest mean over itself and its double, and the first of equal ones. The lags and their
// doubles both go up, and one walk thus finds every double
static void period_scored(const PeriodLag *lags, unsigned int count, ExactPeriod *period)
{
    unsigned int twice = 0u;
    unsigned int best = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // Explicit cast: a lag is above 0, and the double of one can pass 63 bits and not 64
        const unsigned long long wanted = 2ULL * (unsigned long long)lags[at].lag;
        while ((twice < count) && ((unsigned long long)lags[twice].lag < wanted))
        {
            twice += 1u;
        }
        if ((twice < count) && ((unsigned long long)lags[twice].lag == wanted))
        {
            const unsigned int sum = lags[at].agrees + lags[twice].agrees;
            if (!period->found || (sum > best))
            {
                period->found = 1;
                period->period = lags[at].lag;
                period->agrees = lags[at].agrees;
                best = sum;
            }
        }
        period->best = (lags[at].agrees > period->best) ? lags[at].agrees : period->best;
    }
    for (unsigned int at = 0u; (at < count) && period->found; at += 1u)
    {
        const int apart = (lags[at].lag % period->period) != 0LL;
        period->next = (apart && (lags[at].agrees > period->next)) ? lags[at].agrees : period->next;
    }
}

int exact_period(const ExactPoint *points, unsigned int count, unsigned int axis, unsigned int place,
                 ExactPeriod *period)
{
    *period = (ExactPeriod){0};
    if (count == 0u)
    {
        return 1;
    }
    // Each cell goes back at the end of the call: the temporary tier
    PeriodPoint *const sorted =
        (PeriodPoint *)platform_cell_taken(2ULL * count * EMBED_SIZEOF(PeriodPoint), place, PLATFORM_TIER_TEMPORARY);
    PeriodPlane *const planes =
        (PeriodPlane *)platform_cell_taken(2ULL * count * EMBED_SIZEOF(PeriodPlane), place, PLATFORM_TIER_TEMPORARY);
    long long *const where = (long long *)platform_cell_taken((unsigned long long)count * EMBED_SIZEOF(long long),
                                                              place, PLATFORM_TIER_TEMPORARY);
    unsigned int *const arrangement = (unsigned int *)platform_cell_taken(
        (unsigned long long)count * EMBED_SIZEOF(unsigned int), place, PLATFORM_TIER_TEMPORARY);
    int ok = (sorted != EMBED_NULL) && (planes != EMBED_NULL) && (where != EMBED_NULL) && (arrangement != EMBED_NULL);
    if (ok)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const long long *const along = points[at].along;
            sorted[at] = (PeriodPoint){
                .along = {along[axis], along[(axis + 1u) % EXACT_PERIOD_AXES], along[(axis + 2u) % EXACT_PERIOD_AXES]},
                .value = points[at].value};
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = sorted, .bytes = EMBED_SIZEOF(PeriodPoint),
                         .scratch = &sorted[count], .count = count, .order = period_point_order);
        period->planes = period_planes(sorted, count, planes, &planes[count], where, arrangement);
    }
    if (ok && (period->planes >= EXACT_PERIOD_PLANES))
    {
        const unsigned long long pairs = ((unsigned long long)period->planes * (period->planes - 1ULL)) / 2ULL;
        PeriodLag *const lags = (pairs <= 0xFFFFFFFFULL)
                                    ? (PeriodLag *)platform_cell_taken(2ULL * pairs * EMBED_SIZEOF(PeriodLag), place,
                                                                       PLATFORM_TIER_TEMPORARY)
                                    : EMBED_NULL;
        ok = lags != EMBED_NULL;
        if (ok)
        {
            period->candidates = period_lags(where, arrangement, period->planes, lags, &lags[pairs]);
            period_scored(lags, period->candidates, period);
        }
        platform_cell_released(lags, place);
    }
    platform_cell_released(arrangement, place);
    platform_cell_released(where, place);
    platform_cell_released(planes, place);
    platform_cell_released(sorted, place);
    return ok;
}
