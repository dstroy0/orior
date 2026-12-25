// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "exact_counts.h"
#include "../../../../../includes/base/exact_types/integers/exact_integer_internal.h"
#include "../../../../../includes/platform/platform.h"

#define EXACT_COUNTS_PLACE platform_place_g_program_owner
// A leaf of the product tree stays under 2^62: two limbs hold it, and a prime of the sieve multiplies into it
#define EXACT_COUNTS_LEAF_LIMIT (1ULL << 62)

// Each number here is a run of limbs as long as its value, least significant first. The product tree keeps its
// numbers in one arena as a stack, each beside the one below it. Thus a leaf of 62 bits costs 2 limbs, and a product
// costs the limbs of its two factors
struct ExactCountsCtx
{
    unsigned long long total_max;
    // composite[i] is 1 where i is not prime
    unsigned char *composite;
    // exponent[p], the exponent of the prime p in the multinomial
    unsigned int *exponent;
    embed_u32 *arena;
    unsigned long long arena_used;
    unsigned long long offset[EXACT_COUNTS_LEVELS];
    unsigned long long count[EXACT_COUNTS_LEVELS];
    unsigned int level[EXACT_COUNTS_LEVELS];
    unsigned int depth;
    // a product before it goes back into the arena or into the power
    embed_u32 *product;
    // the running power of the multinomial, B_K^2 * B_(K-1), squared and multiplied down to B_0
    embed_u32 *power;
    unsigned long long power_count;
    // a group's count of each value from its least, and the counts that are not 0
    unsigned int *histogram;
    unsigned long long *parts;
    // the multiplicity of each integer in a product of Laplace's counts, taken at the first such count
    long long *multiplicity;
};

static void exact_counts_release(ExactCountsCtx *counts)
{
    platform_cell_released(counts->composite, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->exponent, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->arena, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->product, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->power, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->histogram, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->parts, EXACT_COUNTS_PLACE);
    platform_cell_released(counts->multiplicity, EXACT_COUNTS_PLACE);
    platform_cell_released(counts, EXACT_COUNTS_PLACE);
}

ExactCountsCtx *exact_counts_open(unsigned long long total_max)
{
    if ((total_max < 2ULL) || (total_max > EXACT_COUNTS_SIEVE_MAX))
    {
        return 0;
    }
    // the command that opens the counts closes them before it returns: cells of the temporary tier
    ExactCountsCtx *counts = (ExactCountsCtx *)platform_cell_cleared(1ULL, sizeof(ExactCountsCtx), EXACT_COUNTS_PLACE,
                                                                     PLATFORM_TIER_TEMPORARY);
    if (counts == 0)
    {
        return 0;
    }
    const unsigned long long limb_bytes = EXACT_COUNTS_LIMBS_MAX * sizeof(embed_u32);
    counts->total_max = total_max;
    counts->composite = (unsigned char *)platform_cell_cleared(total_max + 1ULL, 1ULL, EXACT_COUNTS_PLACE,
                                                               PLATFORM_TIER_TEMPORARY);
    counts->exponent = (unsigned int *)platform_cell_cleared(total_max + 1ULL, sizeof(unsigned int),
                                                             EXACT_COUNTS_PLACE, PLATFORM_TIER_TEMPORARY);
    counts->arena = (embed_u32 *)platform_cell_taken(limb_bytes, EXACT_COUNTS_PLACE, PLATFORM_TIER_TEMPORARY);
    counts->product =
        (embed_u32 *)platform_cell_taken(2ULL * limb_bytes, EXACT_COUNTS_PLACE, PLATFORM_TIER_TEMPORARY);
    counts->power = (embed_u32 *)platform_cell_taken(limb_bytes, EXACT_COUNTS_PLACE, PLATFORM_TIER_TEMPORARY);
    counts->histogram = (unsigned int *)platform_cell_cleared(EXACT_COUNTS_SPAN_MAX, sizeof(unsigned int),
                                                              EXACT_COUNTS_PLACE, PLATFORM_TIER_TEMPORARY);
    counts->parts = (unsigned long long *)platform_cell_taken(EXACT_COUNTS_SPAN_MAX * sizeof(unsigned long long),
                                                              EXACT_COUNTS_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((counts->composite == 0) || (counts->exponent == 0) || (counts->arena == 0) || (counts->product == 0) ||
        (counts->power == 0) || (counts->histogram == 0) || (counts->parts == 0))
    {
        exact_counts_release(counts);
        return 0;
    }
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

// The two numbers at the top of the stack multiplied into one, in the place of the lower. 1, or 0 where the product
// passes EXACT_COUNTS_LIMBS_MAX
static int exact_counts_merge(ExactCountsCtx *counts)
{
    const unsigned int low = counts->depth - 2u;
    const unsigned int high = counts->depth - 1u;
    const unsigned long long limbs = counts->count[low] + counts->count[high];
    if (limbs > EXACT_COUNTS_LIMBS_MAX)
    {
        return 0;
    }
    limbs_ladder_product(counts->product, &counts->arena[counts->offset[low]], counts->count[low],
                         &counts->arena[counts->offset[high]], counts->count[high]);
    const unsigned long long used = limbs_used(counts->product, limbs);
    memor.cpy(&(MemoriaCfg){
        .dst = &counts->arena[counts->offset[low]], .src = counts->product, .bytes = used * sizeof(embed_u32)});
    counts->count[low] = used;
    counts->level[low] += 1u;
    counts->arena_used = counts->offset[low] + used;
    counts->depth -= 1u;
    return 1;
}

// One leaf onto the tree. Two numbers of one level multiply into one of the next. Thus the stack holds one number a
// level, and the product of L leaves takes log2 L of them. 1, or 0 where a product does not fit
static int exact_counts_push(ExactCountsCtx *counts, unsigned long long leaf)
{
    if ((counts->depth >= EXACT_COUNTS_LEVELS) || ((counts->arena_used + 2ULL) > EXACT_COUNTS_LIMBS_MAX))
    {
        return 0;
    }
    counts->offset[counts->depth] = counts->arena_used;
    counts->arena[counts->arena_used] = (embed_u32)(leaf & 0xFFFFFFFFULL);
    counts->arena[counts->arena_used + 1ULL] = (embed_u32)(leaf >> 32u);
    counts->count[counts->depth] = limbs_used(&counts->arena[counts->arena_used], 2ULL);
    counts->arena_used += counts->count[counts->depth];
    counts->level[counts->depth] = 0u;
    counts->depth += 1u;
    while ((counts->depth >= 2u) && (counts->level[counts->depth - 1u] == counts->level[counts->depth - 2u]))
    {
        if (!exact_counts_merge(counts))
        {
            return 0;
        }
    }
    return 1;
}

// The product of the primes up to `total` whose exponent holds bit `bit`, as the one number left on the stack. 1, or 0
// where a product does not fit
static int exact_counts_bit_product(ExactCountsCtx *counts, unsigned long long total, unsigned int bit)
{
    counts->depth = 0u;
    counts->arena_used = 0ULL;
    unsigned long long leaf = 1ULL;
    for (unsigned long long p = 2ULL; p <= total; p += 1ULL)
    {
        if ((counts->composite[p] != 0u) || (((counts->exponent[p] >> bit) & 1u) == 0u))
        {
            continue;
        }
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
    if (!exact_counts_push(counts, leaf))
    {
        return 0;
    }
    while (counts->depth >= 2u)
    {
        if (!exact_counts_merge(counts))
        {
            return 0;
        }
    }
    return 1;
}

// The power times `factor` of `factor_count` limbs, back into the power. 1, or 0 where it passes EXACT_COUNTS_LIMBS_MAX
static int exact_counts_power_times(ExactCountsCtx *counts, const embed_u32 *factor, unsigned long long factor_count)
{
    const unsigned long long limbs = counts->power_count + factor_count;
    if (limbs > EXACT_COUNTS_LIMBS_MAX)
    {
        return 0;
    }
    limbs_ladder_product(counts->product, counts->power, counts->power_count, factor, factor_count);
    counts->power_count = limbs_used(counts->product, limbs);
    memor.cpy(
        &(MemoriaCfg){.dst = counts->power, .src = counts->product, .bytes = counts->power_count * sizeof(embed_u32)});
    return 1;
}

// ceil(log2(M)) for M, the product of each prime p up to `total` raised to exponent[p], whose exponents fit `top`
// bits. Each exponent goes in binary, M = prod over bits k of B_k^(2^k), with B_k the product of the primes whose
// exponent holds bit k. The leaves then hold each prime once a set bit of its exponent, not once a unit of it
static int exact_counts_power_bits(ExactCountsCtx *counts, unsigned long long total, unsigned int top,
                                   unsigned long long *bits)
{
    counts->power[0] = 1u;
    counts->power_count = 1ULL;
    for (unsigned int bit = top; bit > 0u; bit -= 1u)
    {
        if (!exact_counts_power_times(counts, counts->power, counts->power_count) ||
            !exact_counts_bit_product(counts, total, bit - 1u) ||
            !exact_counts_power_times(counts, counts->arena, counts->count[0]))
        {
            return 0;
        }
    }
    // ceil(log2(M)) is the bit length of M - 1, and M is 1 or more: a group of one value costs 0 bits
    const embed_u32 one[1] = {1u};
    (void)limbs_deduct(counts->power, counts->power_count, one, 1ULL);
    const unsigned long long used = limbs_used(counts->power, counts->power_count);
    *bits =
        (used == 0ULL) ? 0ULL : ((used * 32ULL) - (unsigned long long)limb_leading_zeros(counts->power[used - 1ULL]));
    return 1;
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
    unsigned int top = 0u;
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
        // the exponent is at most that of total!, under the total, which EXACT_COUNTS_SIEVE_MAX keeps under 2^32
        counts->exponent[p] = (unsigned int)exponent;
        while ((top < 32u) && ((exponent >> top) != 0ULL))
        {
            top += 1u;
        }
    }
    return exact_counts_power_bits(counts, total, top, bits);
}

int exact_counts_laplace_bits(ExactCountsCtx *counts, const unsigned long long *decisions,
                              const unsigned long long *ones, unsigned long long contexts, unsigned long long *bits)
{
    // M = prod over i of i^m[i]. m[i] counts the contexts with n + 1 >= i, less those with k >= i or n - k >= i. One
    // difference array holds the sums of m. Thus a slice of many contexts costs one pass
    unsigned long long total = 1ULL;
    for (unsigned long long c = 0ULL; c < contexts; c += 1ULL)
    {
        if (ones[c] > decisions[c])
        {
            return 0;
        }
        total = ((decisions[c] + 1ULL) > total) ? (decisions[c] + 1ULL) : total;
    }
    if (total > counts->total_max)
    {
        return 0;
    }
    if (counts->multiplicity == 0)
    {
        counts->multiplicity = (long long *)platform_cell_taken((counts->total_max + 2ULL) * sizeof(long long),
                                                                EXACT_COUNTS_PLACE, PLATFORM_TIER_TEMPORARY);
        if (counts->multiplicity == 0)
        {
            return 0;
        }
    }
    long long *const m = counts->multiplicity;
    for (unsigned long long i = 0ULL; i <= (total + 1ULL); i += 1ULL)
    {
        m[i] = 0LL;
    }
    for (unsigned long long c = 0ULL; c < contexts; c += 1ULL)
    {
        if (decisions[c] == 0ULL)
        {
            continue;
        }
        m[decisions[c] + 2ULL] -= 1LL;
        m[ones[c] + 1ULL] += 1LL;
        m[decisions[c] - ones[c] + 1ULL] += 1LL;
        m[1] -= 1LL;
    }
    for (unsigned long long i = 1ULL; i <= total; i += 1ULL)
    {
        m[i] += m[i - 1ULL];
    }
    // The exponent of p sums m over the multiples of each power of p. Each context's factor is a whole number, and so
    // no exponent of their product is below 0
    unsigned int top = 0u;
    for (unsigned long long p = 2ULL; p <= total; p += 1ULL)
    {
        if (counts->composite[p] != 0u)
        {
            continue;
        }
        long long exponent = 0LL;
        for (unsigned long long power = p;; power *= p)
        {
            for (unsigned long long multiple = power; multiple <= total; multiple += power)
            {
                exponent += m[multiple];
            }
            if (power > (total / p))
            {
                break;
            }
        }
        if ((exponent < 0LL) || (exponent > 0xFFFFFFFFLL))
        {
            return 0;
        }
        counts->exponent[p] = (unsigned int)exponent;
        while ((top < 32u) && ((exponent >> top) != 0LL))
        {
            top += 1u;
        }
    }
    return exact_counts_power_bits(counts, total, top, bits);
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
