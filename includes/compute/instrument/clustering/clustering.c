// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// clustering.c: the groups in a list. The two that join go out of it, and the new one goes to its end
#include "clustering.h"
#include "base/arith/arith.h"

// a group by the join that made it, or by its one item
typedef struct
{
    unsigned int join;
    unsigned int item;
} ClusteringGroup;

// the members of a group and their count
static const unsigned int *clustering_members(const ClusteringGroup *group, const ClusteringJoin *joins,
                                              unsigned int *count)
{
    if (group->join == CLUSTERING_ITEM)
    {
        *count = 1u;
        return &group->item;
    }
    *count = joins[group->join].count;
    return joins[group->join].members;
}

static double clustering_between(const double *apart, unsigned int count, const ClusteringJoin *joins,
                                 const ClusteringGroup *left, const ClusteringGroup *right)
{
    unsigned int left_count = 0u;
    unsigned int right_count = 0u;
    const unsigned int *const ones = clustering_members(left, joins, &left_count);
    const unsigned int *const others = clustering_members(right, joins, &right_count);
    double sum = 0.0;
    for (unsigned int one = 0u; one < left_count; one += 1u)
    {
        for (unsigned int other = 0u; other < right_count; other += 1u)
        {
            sum += apart[(ones[one] * count) + others[other]];
        }
    }
    return sum / ((double)left_count * (double)right_count);
}

int clustering_joined(const double *apart, unsigned int count, ClusteringJoin *joins)
{
    ClusteringGroup groups[CLUSTERING_MOST];
    if (count > CLUSTERING_MOST)
    {
        return 0;
    }
    for (unsigned int item = 0u; item < count; item += 1u)
    {
        groups[item] = (ClusteringGroup){.join = CLUSTERING_ITEM, .item = item};
    }
    for (unsigned int left_groups = count, made = 0u; left_groups > 1u; left_groups -= 1u, made += 1u)
    {
        unsigned int first = 0u;
        unsigned int second = 1u;
        double height = clustering_between(apart, count, joins, &groups[0], &groups[1]);
        for (unsigned int one = 0u; one < left_groups; one += 1u)
        {
            for (unsigned int other = one + 1u; other < left_groups; other += 1u)
            {
                const double here = clustering_between(apart, count, joins, &groups[one], &groups[other]);
                if (here < height)
                {
                    height = here;
                    first = one;
                    second = other;
                }
            }
        }
        ClusteringJoin *const join = &joins[made];
        *join = (ClusteringJoin){.height = height, .left = groups[first].join, .right = groups[second].join};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            unsigned int members = 0u;
            const unsigned int *const from =
                clustering_members((side == 0u) ? &groups[first] : &groups[second], joins, &members);
            for (unsigned int at = 0u; at < members; at += 1u)
            {
                join->members[join->count + at] = from[at];
            }
            join->count += members;
            join->left_count = (side == 0u) ? members : join->left_count;
        }
        unsigned int kept = 0u;
        for (unsigned int at = 0u; at < left_groups; at += 1u)
        {
            if ((at != first) && (at != second))
            {
                groups[kept] = groups[at];
                kept += 1u;
            }
        }
        groups[kept] = (ClusteringGroup){.join = made};
    }
    return 1;
}

// the height of the join that first put two items in one group
static double clustering_height(const ClusteringJoin *joins, unsigned int one, unsigned int other)
{
    unsigned int at = 0u;
    for (;; at += 1u)
    {
        unsigned int sides[2] = {0u, 0u};
        for (unsigned int member = 0u; member < joins[at].count; member += 1u)
        {
            const unsigned int item = joins[at].members[member];
            const unsigned int side = (member < joins[at].left_count) ? 1u : 2u;
            sides[0] = (item == one) ? side : sides[0];
            sides[1] = (item == other) ? side : sides[1];
        }
        // two items of one side met in an earlier join
        if ((sides[0] + sides[1]) == 3u)
        {
            return joins[at].height;
        }
    }
}

double clustering_cophenetic(const double *apart, unsigned int count, const ClusteringJoin *joins)
{
    // the measured distances, then the heights
    double means[2] = {0.0, 0.0};
    double squares[2] = {0.0, 0.0};
    double products = 0.0;
    const double pairs = ((double)count * ((double)count - 1.0)) / 2.0;
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        for (unsigned int one = 0u; one < count; one += 1u)
        {
            for (unsigned int other = one + 1u; other < count; other += 1u)
            {
                const double measured = apart[(one * count) + other];
                const double height = clustering_height(joins, one, other);
                if (pass == 0u)
                {
                    means[0] += measured / pairs;
                    means[1] += height / pairs;
                    continue;
                }
                products += (measured - means[0]) * (height - means[1]);
                squares[0] += (measured - means[0]) * (measured - means[0]);
                squares[1] += (height - means[1]) * (height - means[1]);
            }
        }
    }
    const double spread = arith_root(squares[0]) * arith_root(squares[1]);
    return (spread != 0.0) ? (products / spread) : arith_nan();
}

void clustering_standardized(double *values, unsigned int count, unsigned int width)
{
    for (unsigned int column = 0u; column < width; column += 1u)
    {
        double mean = 0.0;
        double squares = 0.0;
        for (unsigned int row = 0u; row < count; row += 1u)
        {
            mean += values[(row * width) + column];
        }
        mean /= (double)count;
        for (unsigned int row = 0u; row < count; row += 1u)
        {
            const double apart = values[(row * width) + column] - mean;
            squares += apart * apart;
        }
        const double deviation = arith_root(squares / (double)count);
        for (unsigned int row = 0u; row < count; row += 1u)
        {
            double *const value = &values[(row * width) + column];
            *value = (*value - mean) / ((deviation != 0.0) ? deviation : 1.0);
        }
    }
}
