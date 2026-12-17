// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_order.c: the known order of queries put through the query protocol, timed exactly on a clock that is an address
#include "query_order.h"
#include "embed_types.h"

// The reads of the clock word from now until it next turns over through `reads`, and the word it turns over to
// through `edge`. 1, or 0 where the word did not turn inside `turns` reads, at least one read as QUERY_ADVANCES takes
static int query_order_to_edge(unsigned long long clock, unsigned long long turns, unsigned long long *reads,
                               unsigned int *edge)
{
    const unsigned long long max = (turns > 1ULL) ? turns : 1ULL;
    const unsigned int was = host_read(clock);
    unsigned int now = was;
    *reads = 0ULL;
    while ((now == was) && (*reads < max))
    {
        now = host_read(clock);
        *reads += 1ULL;
    }
    *edge = now;
    return (now != was) ? 1 : 0;
}

// `given`, a count, as an exact integer
static void query_order_exact(OriorExactInteger *value, unsigned long long given)
{
    orior_exact_zero(value);
    value->limb[0] = (embed_u32)(given & 0xffffffffULL);
    value->limb[1] = (embed_u32)(given >> 32);
    value->sign = (given != 0ULL) ? 1 : 0;
}

// the cost of a run multiplies two counts of 64 bits, and takes one such product from another. Four limbs hold every
// term, and the exact calls below get no width that they can refuse
_Static_assert((unsigned long long)(ORIOR_EXACT_LIMBS) >= 4ULL, "a run's cost represents two 64-bit counts multiplied");

// The links that `covered` marks, each put `repeat` times, timed on a clock that turns over now and then, and read
// finely by a count. The run starts on a turn of the clock. When it ends, the call counts the reads of the clock word
// until its next turn. It also counts the reads across the whole turn after that.
//
// The cost of the run is the advance of the clock from its start turn to the turn after it ended, less the tail. The
// tail is the share of the next turn that the counted reads cover. That is `spanned - tail * turn_span / turn_reads`,
// kept as the rational that it is, through `cost`. The return is 1, or 0 where the clock did not turn inside the turns
// of the order. That is at one of the three turns that the run waits on
static int query_order_run(const QueryOrder *order, const unsigned char *covered, QueryCost *cost)
{
    unsigned long long waited = 0ULL;
    unsigned int start = 0u;
    if (query_order_to_edge(order->clock, order->turns, &waited, &start) == 0)
    {
        return 0;
    }
    for (unsigned long long turn = 0ULL; turn < order->repeat; turn += 1ULL)
    {
        for (unsigned int link = 0u; link < order->links; link += 1u)
        {
            if (covered[link] != 0u)
            {
                Query query = order->link[link];
                query.clock = 0ULL;
                query.bound = 0ULL;
                query_put(&query);
            }
        }
    }
    unsigned int after = 0u;
    unsigned long long tail = 0ULL;
    unsigned int next = 0u;
    unsigned long long turn_reads = 0ULL;
    if ((query_order_to_edge(order->clock, order->turns, &tail, &after) == 0) ||
        (query_order_to_edge(order->clock, order->turns, &turn_reads, &next) == 0))
    {
        return 0;
    }
    // each advance in the clock word's own width, which represents one wrap of the counter
    const unsigned long long spanned = (unsigned long long)(after - start);
    const unsigned long long turn_span = (unsigned long long)(next - after);
    OriorExactInteger left;
    OriorExactInteger right;
    OriorExactInteger product;
    OriorExactInteger taken;
    query_order_exact(&left, spanned);
    query_order_exact(&right, turn_reads);
    orior_exact_multiply(&left, &right, &product);
    query_order_exact(&left, tail);
    query_order_exact(&right, turn_span);
    orior_exact_multiply(&left, &right, &taken);
    orior_exact_subtract(&product, &taken, &cost->numerator);
    query_order_exact(&cost->denominator, turn_reads);
    return 1;
}

int query_order_put(const QueryOrder *order, QueryCost *cost)
{
    if ((hadamard_order_fits(order->links) == 0) || (order->clock == 0ULL))
    {
        return 0;
    }
    unsigned char covered[HADAMARD_ORDER_LINKS_MAX];
    // The call keeps the answer of every pass as it came back. It sums nothing away, and cuts nothing to a least. The
    // spread across passes is the noise floor, read and not set
    for (unsigned int pass = 0u; pass < order->passes; pass += 1u)
    {
        for (unsigned int row = 0u; row < order->links; row += 1u)
        {
            for (unsigned int link = 0u; link < order->links; link += 1u)
            {
                // hadamard_order_covers answers 1 or 0
                covered[link] = (unsigned char)hadamard_order_covers(order->links, row, link);
            }
            if (query_order_run(order, covered, &cost[(pass * order->links) + row]) == 0)
            {
                return 0;
            }
        }
    }
    return 1;
}

int query_order_solve(unsigned int links, const QueryCost *cost, OriorExactInteger *numerator,
                      OriorExactInteger *denominator)
{
    if (hadamard_order_fits(links) == 0)
    {
        return 0;
    }
    // every query's denominator but its own, multiplied together: the factor its numerator takes onto the common one
    OriorExactInteger others[HADAMARD_ORDER_LINKS_MAX];
    OriorExactInteger factor;
    for (unsigned int row = 0u; row < links; row += 1u)
    {
        query_order_exact(&others[row], 1ULL);
        for (unsigned int other = 0u; other < links; other += 1u)
        {
            if (other == row)
            {
                continue;
            }
            OriorExactInteger product;
            if (orior_exact_multiply(&others[row], &cost[other].denominator, &product) != ORIOR_EXACT_OK)
            {
                return 0;
            }
            others[row] = product;
        }
    }
    // the common denominator: links + 1 times every query's denominator
    OriorExactInteger every;
    if (orior_exact_multiply(&others[0], &cost[0].denominator, &every) != ORIOR_EXACT_OK)
    {
        return 0;
    }
    query_order_exact(&factor, (unsigned long long)links + 1ULL);
    if (orior_exact_multiply(&every, &factor, denominator) != ORIOR_EXACT_OK)
    {
        return 0;
    }
    // Link c: the sum over every query r of (4 when r covers c, else 0, less 2) times r's numerator times the others.
    // The weight is 2 or -2, put as twice the term added or taken away
    for (unsigned int link = 0u; link < links; link += 1u)
    {
        orior_exact_zero(&numerator[link]);
        for (unsigned int row = 0u; row < links; row += 1u)
        {
            OriorExactInteger term;
            OriorExactInteger twice;
            OriorExactInteger sum;
            if ((orior_exact_multiply(&cost[row].numerator, &others[row], &term) != ORIOR_EXACT_OK) ||
                (orior_exact_add(&term, &term, &twice) != ORIOR_EXACT_OK))
            {
                return 0;
            }
            OriorExactStatus moved = ORIOR_EXACT_OK;
            if (hadamard_order_covers(links, row, link) != 0)
            {
                moved = orior_exact_add(&numerator[link], &twice, &sum);
            }
            else
            {
                moved = orior_exact_subtract(&numerator[link], &twice, &sum);
            }
            if (moved != ORIOR_EXACT_OK)
            {
                return 0;
            }
            numerator[link] = sum;
        }
    }
    return 1;
}

int query_order_sweep(const QueryOrder *order, unsigned int seed, unsigned int sweeps, QueryCost *sweep_cost)
{
    if ((hadamard_order_fits(order->links) == 0) || (order->clock == 0ULL))
    {
        return 0;
    }
    unsigned char covered[HADAMARD_ORDER_LINKS_MAX];
    for (unsigned int row = 0u; row < sweeps; row += 1u)
    {
        hadamard_sweep_covers(order->links, seed, row, covered);
        if (query_order_run(order, covered, &sweep_cost[row]) == 0)
        {
            return 0;
        }
    }
    return 1;
}
