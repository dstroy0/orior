// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#include "exact_counts.h"
#include "../../../../../includes/exact_types/integers/exact_integer.h"
#include "../../../../../includes/platform/platform.h"

_Static_assert(ORIOR_EXACT_LIMBS == EXACT_COUNTS_LIMBS, "exact_counts: build at the width that exact_counts.h names");

#define EXACT_COUNTS_PLACE platform_place_g_program_owner
// A leaf of the product tree stays under 2^62: from_i64 takes it whole, and a prime of the sieve fits beside it
#define EXACT_COUNTS_LEAF_LIMIT (1ULL << 62)

struct ExactCountsCtx
{
    unsigned long long total_max;
    // composite[i] is 1 where i is not prime
    unsigned char *composite;
    // the product tree as a stack: two integers of one level become one of the next
    OriorExactInteger *stack[EXACT_COUNTS_LEVELS];
    unsigned int level[EXACT_COUNTS_LEVELS];
    unsigned int depth;
    OriorExactInteger *one;
    // a group's count of each value from its least, and the counts that are not 0
    unsigned int *histogram;
    unsigned long long *parts;
};

static void exact_counts_release(ExactCountsCtx *counts)
{
    for (unsigned int slot = 0u; slot < EXACT_COUNTS_LEVELS; slot += 1u)
    {
        platform_cell_released(counts->stack[slot], EXACT_COUNTS_PLACE);
    }
    platform_cell_released(counts->one, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->composite, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->histogram, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->parts, EXACT_COUNTS_PLACE);
    platform_cell_released(counts, EXACT_COUNTS_PLACE);
}

ExactCountsCtx *exact_counts_open(unsigned long long total_max)
{
    if ((total_max < 2ULL) || (total_max > EXACT_COUNTS_TOTAL_MAX))
    {
        return 0;
    }
    ExactCountsCtx *counts =
        (ExactCountsCtx *)platform_cell_cleared(1ULL, sizeof(ExactCountsCtx), EXACT_COUNTS_PLACE, 0);
    if (counts == 0)
    {
        return 0;
    }
    counts->total_max = total_max;
    counts->composite = (unsigned char *)platform_cell_cleared(total_max + 1ULL, 1ULL, EXACT_COUNTS_PLACE, 0);
    counts->one = (OriorExactInteger *)platform_cell_taken(sizeof(OriorExactInteger), EXACT_COUNTS_PLACE, 0);
    counts->histogram =
        (unsigned int *)platform_cell_cleared(EXACT_COUNTS_SPAN_MAX, sizeof(unsigned int), EXACT_COUNTS_PLACE, 0);
    counts->parts = (unsigned long long *)platform_cell_taken(EXACT_COUNTS_SPAN_MAX * sizeof(unsigned long long),
                                                              EXACT_COUNTS_PLACE, 0);
    int ready = (counts->composite != 0) && (counts->one != 0) && (counts->histogram != 0) && (counts->parts != 0);
    for (unsigned int slot = 0u; ready && (slot < EXACT_COUNTS_LEVELS); slot += 1u)
    {
        counts->stack[slot] =
            (OriorExactInteger *)platform_cell_taken(sizeof(OriorExactInteger), EXACT_COUNTS_PLACE, 0);
        ready = (counts->stack[slot] != 0);
    }
    if (!ready)
    {
        exact_counts_release(counts);
        return 0;
    }
    orior_exact_from_i64(1, counts->one);
    for (unsigned long long p = 2ULL; p <= (total_max / p); p += 1ULL)
    {
        if (counts->composite[p] == 0u)
        {
            for (unsigned long long multiple = p * p; multiple <= total_max; multiple += p)
            {
                counts->composite[multiple] = 1u;
            }
        }
    }
    return counts;
}

void exact_counts_close(ExactCountsCtx *counts)
{
    if (counts != 0)
    {
        exact_counts_release(counts);
    }
}

// One leaf onto the tree. Two integers of one level multiply into one of the next. Thus the stack holds one integer a
// level, and the product of L leaves takes log2 L of them. 1, or 0 where a product does not fit
static int exact_counts_push(ExactCountsCtx *counts, unsigned long long leaf)
{
    if (counts->depth >= EXACT_COUNTS_LEVELS)
    {
        return 0;
    }
    orior_exact_from_i64((embed_i64)leaf, counts->stack[counts->depth]);
    counts->level[counts->depth] = 0u;
    counts->depth += 1u;
    while ((counts->depth >= 2u) && (counts->level[counts->depth - 1u] == counts->level[counts->depth - 2u]))
    {
        OriorExactInteger *into = counts->stack[counts->depth - 2u];
        if (orior_exact_multiply(into, counts->stack[counts->depth - 1u], into) != ORIOR_EXACT_OK)
        {
            return 0;
        }
        counts->level[counts->depth - 2u] += 1u;
        counts->depth -= 1u;
    }
    return 1;
}

// The bit length of a value: the index of its top bit, plus 1, and 0 for zero
static unsigned long long exact_counts_bit_length(const OriorExactInteger *value)
{
    for (unsigned long long limb = ORIOR_EXACT_LIMBS; limb > 0ULL; limb -= 1ULL)
    {
        embed_u32 word = value->limb[limb - 1ULL];
        if (word != 0u)
        {
            unsigned long long bits = (limb - 1ULL) * 32ULL;
            while (word != 0u)
            {
                bits += 1ULL;
                word >>= 1u;
            }
            return bits;
        }
    }
    return 0ULL;
}

int exact_counts_multinomial_bits(ExactCountsCtx *counts, unsigned long long total, const unsigned long long *parts,
                                  unsigned long long count, unsigned long long *bits)
{
    unsigned long long summed = 0ULL;
    unsigned long long largest = 0ULL;
    for (unsigned long long i = 0ULL; i < count; i += 1ULL)
    {
        summed += parts[i];
        largest = (parts[i] > largest) ? parts[i] : largest;
    }
    if ((summed != total) || (total > counts->total_max))
    {
        return 0;
    }
    counts->depth = 0u;
    unsigned long long leaf = 1ULL;
    for (unsigned long long p = 2ULL; p <= total; p += 1ULL)
    {
        if (counts->composite[p] != 0u)
        {
            continue;
        }
        // Legendre: the exponent of p in total! less those in each part's factorial, power by power. No term is
        // negative: the parts sum to the total, and a sum of floors is at most the floor of the sum
        unsigned long long exponent = 0ULL;
        for (unsigned long long power = p;; power *= p)
        {
            exponent += total / power;
            for (unsigned long long i = 0ULL; (power <= largest) && (i < count); i += 1ULL)
            {
                exponent -= parts[i] / power;
            }
            if (power > (total / p))
            {
                break;
            }
        }
        for (unsigned long long times = 0ULL; times < exponent; times += 1ULL)
        {
            if (leaf > (EXACT_COUNTS_LEAF_LIMIT / p))
            {
                if (!exact_counts_push(counts, leaf))
                {
                    return 0;
                }
                leaf = 1ULL;
            }
            leaf *= p;
        }
    }
    if (!exact_counts_push(counts, leaf))
    {
        return 0;
    }
    while (counts->depth >= 2u)
    {
        OriorExactInteger *into = counts->stack[counts->depth - 2u];
        if (orior_exact_multiply(into, counts->stack[counts->depth - 1u], into) != ORIOR_EXACT_OK)
        {
            return 0;
        }
        counts->depth -= 1u;
    }
    // ceil(log2(M)) is the bit length of M - 1, and M is 1 or more: a group of one value costs 0 bits
    if (orior_exact_subtract(counts->stack[0], counts->one, counts->stack[0]) != ORIOR_EXACT_OK)
    {
        return 0;
    }
    *bits = exact_counts_bit_length(counts->stack[0]);
    return 1;
}

int exact_counts_group(ExactCountsCtx *counts, const int *values, const unsigned long long *index, unsigned long long n,
                       ExactCountsBound *bound)
{
    if (n == 0ULL)
    {
        return 1;
    }
    long long least = 0LL;
    long long greatest = 0LL;
    for (unsigned long long i = 0ULL; i < n; i += 1ULL)
    {
        const long long value = (long long)values[(index != 0) ? index[i] : i];
        least = ((i == 0ULL) || (value < least)) ? value : least;
        greatest = ((i == 0ULL) || (value > greatest)) ? value : greatest;
    }
    const unsigned long long span = (unsigned long long)(greatest - least) + 1ULL;
    if (span > EXACT_COUNTS_SPAN_MAX)
    {
        return 0;
    }
    for (unsigned long long i = 0ULL; i < n; i += 1ULL)
    {
        counts->histogram[(unsigned long long)((long long)values[(index != 0) ? index[i] : i] - least)] += 1u;
    }
    unsigned long long count = 0ULL;
    for (unsigned long long v = 0ULL; v < span; v += 1ULL)
    {
        if (counts->histogram[v] != 0u)
        {
            counts->parts[count] = counts->histogram[v];
            count += 1ULL;
            counts->histogram[v] = 0u;
        }
    }
    unsigned long long bits = 0ULL;
    unsigned long long count_bits = 0ULL;
    const unsigned long long stated[2] = {n, span - 1ULL};
    if (!exact_counts_multinomial_bits(counts, n, counts->parts, count, &bits) ||
        !exact_counts_multinomial_bits(counts, n + span - 1ULL, stated, 2ULL, &count_bits))
    {
        return 0;
    }
    bound->bits += bits;
    bound->count_bits += count_bits;
    return 1;
}
