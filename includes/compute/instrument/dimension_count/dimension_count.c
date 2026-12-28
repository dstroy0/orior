// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// dimension_count.c: the roughness at each step, and the score of each count against drawn orders
#include "dimension_count.h"
#include "base/arith/arith.h"

#define DIMENSION_COUNT_DRAWS 200u
#define DIMENSION_COUNT_DRAWS_LEAST 20u
// a count with a group of fewer than two marks
#define DIMENSION_COUNT_NO_SCORE (-1.0)

unsigned int dimension_count_roughness(const double *line, unsigned int count, double marks[DIMENSION_COUNT_STEPS])
{
    unsigned int held = 0u;
    while ((held < DIMENSION_COUNT_STEPS) && ((1u << held) < count))
    {
        const unsigned int step = 1u << held;
        double sum = 0.0;
        for (unsigned int at = step; at < count; at += 1u)
        {
            sum += arith_abs(line[at] - line[at - step]);
        }
        marks[held] = sum / (double)(count - step);
        held += 1u;
    }
    return held;
}

// The variance of the means of the groups over the mean of their variances, where mark `at` is in group `at` modulo
// `count`
static double dimension_count_grouped(const double *marks, unsigned int mark_count, unsigned int count)
{
    double means[DIMENSION_COUNT_STEPS];
    double inside = 0.0;
    double middle = 0.0;
    if (mark_count < (2u * count))
    {
        return DIMENSION_COUNT_NO_SCORE;
    }
    for (unsigned int group = 0u; group < count; group += 1u)
    {
        double sum = 0.0;
        double squares = 0.0;
        unsigned int held = 0u;
        for (unsigned int at = group; at < mark_count; at += count)
        {
            sum += marks[at];
            held += 1u;
        }
        means[group] = sum / (double)held;
        for (unsigned int at = group; at < mark_count; at += count)
        {
            squares += (marks[at] - means[group]) * (marks[at] - means[group]);
        }
        inside += (squares / (double)held) / (double)count;
        middle += means[group] / (double)count;
    }
    double between = 0.0;
    for (unsigned int group = 0u; group < count; group += 1u)
    {
        between += ((means[group] - middle) * (means[group] - middle)) / (double)count;
    }
    return (inside > 0.0) ? (between / inside) : 0.0;
}

// the logarithms of the marks less the line of least squares through them
static void dimension_count_levelled(const double *marks, unsigned int count, double *left)
{
    const double middle = ((double)count - 1.0) / 2.0;
    double height = 0.0;
    double products = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        left[at] = arith_log2(marks[at]);
        height += left[at] / (double)count;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        products += ((double)at - middle) * (left[at] - height);
        squares += ((double)at - middle) * ((double)at - middle);
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        left[at] -= height + ((products / squares) * ((double)at - middle));
    }
}

unsigned int dimension_count_scored(const double *marks, unsigned int mark_count, Pcg64 *draw,
                                    DimensionCountScore scores[DIMENSION_COUNT_CANDIDATES])
{
    double left[DIMENSION_COUNT_STEPS];
    unsigned int held = 0u;
    if ((mark_count < DIMENSION_COUNT_STEPS_LEAST) || (mark_count > DIMENSION_COUNT_STEPS))
    {
        return 0u;
    }
    dimension_count_levelled(marks, mark_count, left);
    for (unsigned int at = 0u; at < DIMENSION_COUNT_CANDIDATES; at += 1u)
    {
        const unsigned int count = DIMENSION_COUNT_FIRST + at;
        const double real = dimension_count_grouped(left, mark_count, count);
        double drawn[DIMENSION_COUNT_DRAWS];
        double mean = 0.0;
        double squares = 0.0;
        if (real == DIMENSION_COUNT_NO_SCORE)
        {
            continue;
        }
        for (unsigned int trial = 0u; trial < DIMENSION_COUNT_DRAWS; trial += 1u)
        {
            unsigned int order[DIMENSION_COUNT_STEPS];
            double mixed[DIMENSION_COUNT_STEPS];
            for (unsigned int mark = 0u; mark < mark_count; mark += 1u)
            {
                order[mark] = mark;
            }
            pcg64_shuffled(draw, order, mark_count);
            for (unsigned int mark = 0u; mark < mark_count; mark += 1u)
            {
                mixed[mark] = left[order[mark]];
            }
            drawn[trial] = dimension_count_grouped(mixed, mark_count, count);
            mean += drawn[trial] / (double)DIMENSION_COUNT_DRAWS;
        }
        for (unsigned int trial = 0u; trial < DIMENSION_COUNT_DRAWS; trial += 1u)
        {
            squares += (drawn[trial] - mean) * (drawn[trial] - mean);
        }
        const double deviation = arith_root(squares / (double)DIMENSION_COUNT_DRAWS);
        if (deviation <= 0.0)
        {
            continue;
        }
        // five scores at most, and each one goes before the lower ones
        const DimensionCountScore one = {.score = (real - mean) / deviation, .count = count};
        unsigned int to = held;
        while ((to > 0u) && (scores[to - 1u].score <= one.score))
        {
            scores[to] = scores[to - 1u];
            to -= 1u;
        }
        scores[to] = one;
        held += 1u;
    }
    return held;
}
