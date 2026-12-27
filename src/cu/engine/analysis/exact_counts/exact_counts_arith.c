// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_arith.c: the arithmetic code of C13 against the counts of C0. A group of n symbols with counts c_v codes
// each symbol drawn without replacement. Symbol i, with r = n - i symbols left, takes the share w / r of the interval.
// Here w is the count of its value left. The product of the shares over the group is prod c_v! / n!. Thus the ideal
// length of the group is the bit length of C0's number, with no model loss.
//
// The interval is a range of 64 bits, at least 2^56 before each step. A step of total T takes floor(range / T) as its
// unit, and it wastes the rest, under T units of 2^56. Thus a step loses under 1.443 T / 2^56 bits, and the coder sums
// T over its steps as the bound of its loss. The code ends on the shortest run of bits inside the last interval. Its
// length is then under the ideal length plus 1 bit plus the loss.
//
// The bytes go out most significant first. A carry out of the low end of the interval runs back through the bytes that
// wait in the cache, as in LZMA's range coder.
#include "../../../../../includes/platform/platform.h"
#include "exact_counts.h"

#define EXACT_ARITH_PLACE platform_place_g_program_owner

// the least range that a step starts from
#define EXACT_ARITH_FLOOR (1ULL << 56)

// the greatest total of one step. A step of this total wastes under 2^-24 of its range
#define EXACT_ARITH_TOTAL_MAX (1ULL << 32)

struct ExactArithCtx
{
    // the counts left of each value, and their sums as a Fenwick tree, 1-indexed
    unsigned long long *left;
    unsigned long long *tree;
    unsigned long long values_max;
    unsigned long long values;
    // the highest power of 2 not past `values`, the first step of a search of the tree
    unsigned long long top;
    // the interval: its low end, the carry above it, and its range
    unsigned long long low;
    unsigned int carry;
    unsigned long long range;
    // the encoder's bytes: the byte that waits for a carry, the 0xFF bytes after it, and whether a byte went out
    unsigned char *out;
    unsigned long long capacity;
    unsigned long long length;
    unsigned int cache;
    unsigned long long pending;
    int started;
    int overflow;
    // the decoder's bytes and its place in the interval
    const unsigned char *in;
    unsigned long long in_bytes;
    unsigned long long in_at;
    unsigned long long value;
    // the sum of the totals of every coded step, which bounds the loss
    unsigned long long totals;
};

ExactArithCtx *exact_arith_open(unsigned long long values_max)
{
    if (values_max == 0ULL)
    {
        return 0;
    }
    // the command that opens the coder closes it before it returns: cells of the temporary tier
    ExactArithCtx *arith = (ExactArithCtx *)platform_cell_cleared(1ULL, EMBED_SIZEOF(ExactArithCtx), EXACT_ARITH_PLACE,
                                                                  PLATFORM_TIER_TEMPORARY);
    if (arith == 0)
    {
        return 0;
    }
    arith->values_max = values_max;
    arith->left = (unsigned long long *)platform_cell_taken(values_max * EMBED_SIZEOF(unsigned long long),
                                                            EXACT_ARITH_PLACE, PLATFORM_TIER_TEMPORARY);
    arith->tree = (unsigned long long *)platform_cell_taken((values_max + 1ULL) * EMBED_SIZEOF(unsigned long long),
                                                            EXACT_ARITH_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((arith->left == 0) || (arith->tree == 0))
    {
        exact_arith_close(arith);
        return 0;
    }
    return arith;
}

void exact_arith_close(ExactArithCtx *arith)
{
    if (arith != 0)
    {
        platform_cell_released(arith->left, EXACT_ARITH_PLACE);
        platform_cell_released(arith->tree, EXACT_ARITH_PLACE);
        platform_cell_released(arith, EXACT_ARITH_PLACE);
    }
}

// ---- the counts left, as a Fenwick tree ----

// the tree of `counts`, `values` of them, built in place in O(values)
static void exact_arith_tree(ExactArithCtx *arith, const unsigned long long *counts, unsigned long long values)
{
    arith->values = values;
    arith->tree[0] = 0ULL;
    for (unsigned long long at = 0ULL; at < values; at += 1ULL)
    {
        arith->left[at] = counts[at];
        arith->tree[at + 1ULL] = counts[at];
    }
    for (unsigned long long at = 1ULL; at <= values; at += 1ULL)
    {
        const unsigned long long parent = at + (at & (0ULL - at));
        if (parent <= values)
        {
            arith->tree[parent] += arith->tree[at];
        }
    }
    arith->top = 1ULL;
    while ((arith->top * 2ULL) <= values)
    {
        arith->top *= 2ULL;
    }
}

// the counts left of the values below `value`
static unsigned long long exact_arith_below(const ExactArithCtx *arith, unsigned long long value)
{
    unsigned long long sum = 0ULL;
    for (unsigned long long at = value; at > 0ULL; at -= at & (0ULL - at))
    {
        sum += arith->tree[at];
    }
    return sum;
}

static void exact_arith_take(ExactArithCtx *arith, unsigned long long value)
{
    arith->left[value] -= 1ULL;
    for (unsigned long long at = value + 1ULL; at <= arith->values; at += at & (0ULL - at))
    {
        arith->tree[at] -= 1ULL;
    }
}

// The value whose share holds `target`: the counts left below it are at max `target`, and with its own past it. Its
// counts below go to `below`
static unsigned long long exact_arith_find(const ExactArithCtx *arith, unsigned long long target,
                                           unsigned long long *below)
{
    unsigned long long at = 0ULL;
    unsigned long long rest = target;
    for (unsigned long long step = arith->top; step > 0ULL; step /= 2ULL)
    {
        if (((at + step) <= arith->values) && (arith->tree[at + step] <= rest))
        {
            at += step;
            rest -= arith->tree[at];
        }
    }
    *below = target - rest;
    return at;
}

// ---- the encoder ----

static void exact_arith_byte(ExactArithCtx *arith, unsigned int byte)
{
    if (arith->length < arith->capacity)
    {
        arith->out[arith->length] = (unsigned char)(byte & 0xFFu);
    }
    else
    {
        arith->overflow = 1;
    }
    arith->length += 1ULL;
}

// The top byte of the low end leaves the interval. It waits in the cache, or among the 0xFF bytes after it, until no
// later carry can reach it. The first cache holds the bits above the first range, which no carry reaches. It never
// goes out
static void exact_arith_shift(ExactArithCtx *arith)
{
    if ((arith->low < 0xFF00000000000000ULL) || (arith->carry != 0u))
    {
        if (arith->started != 0)
        {
            exact_arith_byte(arith, arith->cache + arith->carry);
        }
        for (; arith->pending > 0ULL; arith->pending -= 1ULL)
        {
            exact_arith_byte(arith, 0xFFu + arith->carry);
        }
        arith->cache = (unsigned int)(arith->low >> 56);
        arith->started = 1;
    }
    else
    {
        arith->pending += 1ULL;
    }
    arith->low <<= 8;
    arith->carry = 0u;
}

void exact_arith_encode_start(ExactArithCtx *arith, unsigned char *bytes, unsigned long long capacity)
{
    arith->out = bytes;
    arith->capacity = capacity;
    arith->length = 0ULL;
    arith->low = 0ULL;
    arith->carry = 0u;
    arith->range = ~0ULL;
    arith->cache = 0u;
    arith->pending = 0ULL;
    arith->started = 0;
    arith->overflow = 0;
    arith->totals = 0ULL;
}

// The share [below, below + width) of `total` units. The low end plus the range stays under 2^65, and thus one carry
// at max waits above the low end
static void exact_arith_put(ExactArithCtx *arith, unsigned long long below, unsigned long long width,
                            unsigned long long total)
{
    const unsigned long long unit = arith->range / total;
    const unsigned long long low = arith->low + (unit * below);
    arith->carry |= (low < arith->low) ? 1u : 0u;
    arith->low = low;
    arith->range = unit * width;
    arith->totals += total;
    while (arith->range < EXACT_ARITH_FLOOR)
    {
        exact_arith_shift(arith);
        arith->range <<= 8;
    }
}

int exact_arith_encode_uniform(ExactArithCtx *arith, unsigned long long value, unsigned long long total)
{
    if ((total == 0ULL) || (total > EXACT_ARITH_TOTAL_MAX) || (value >= total))
    {
        return 0;
    }
    exact_arith_put(arith, value, 1ULL, total);
    return 1;
}

int exact_arith_encode_counts(ExactArithCtx *arith, const unsigned long long *counts, unsigned long long values,
                              unsigned long long n)
{
    if ((values == 0ULL) || ((n + values) > EXACT_ARITH_TOTAL_MAX))
    {
        return 0;
    }
    unsigned long long stars = n;
    unsigned long long bars = values - 1ULL;
    // c_v stars for each value, then a bar before the next. Once the stars or the bars run out, each step has one
    // outcome, and it costs nothing
    for (unsigned long long value = 0ULL; (value < values) && (stars > 0ULL) && (bars > 0ULL); value += 1ULL)
    {
        if (counts[value] > stars)
        {
            return 0;
        }
        for (unsigned long long star = 0ULL; star < counts[value]; star += 1ULL)
        {
            exact_arith_put(arith, 0ULL, stars, stars + bars);
            stars -= 1ULL;
        }
        if ((bars > 0ULL) && (stars > 0ULL) && ((value + 1ULL) < values))
        {
            exact_arith_put(arith, stars, bars, stars + bars);
            bars -= 1ULL;
        }
    }
    return 1;
}

int exact_arith_encode_group(ExactArithCtx *arith, const unsigned int *symbols, unsigned long long n,
                             const unsigned long long *counts, unsigned long long values)
{
    if ((values == 0ULL) || (values > arith->values_max) || (n > EXACT_ARITH_TOTAL_MAX))
    {
        return 0;
    }
    exact_arith_tree(arith, counts, values);
    unsigned long long total = n;
    for (unsigned long long at = 0ULL; at < n; at += 1ULL)
    {
        const unsigned long long value = symbols[at];
        if ((value >= values) || (arith->left[value] == 0ULL))
        {
            return 0;
        }
        // a symbol whose value holds every count left has one outcome, and it costs nothing
        if (arith->left[value] != total)
        {
            exact_arith_put(arith, exact_arith_below(arith, value), arith->left[value], total);
        }
        exact_arith_take(arith, value);
        total -= 1ULL;
    }
    return 1;
}

int exact_arith_encode_finish(ExactArithCtx *arith, unsigned long long *bits, unsigned long long *loss_totals)
{
    // the coarsest multiple of 2^k inside the interval: its low k bits are 0, and the decoder reads 0 past the end
    unsigned int k = 63u;
    unsigned long long add = 0ULL;
    for (;; k -= 1u)
    {
        const unsigned long long mask = (1ULL << k) - 1ULL;
        add = ((arith->low & mask) != 0ULL) ? ((mask + 1ULL) - (arith->low & mask)) : 0ULL;
        if ((add < arith->range) || (k == 0u))
        {
            break;
        }
    }
    const unsigned long long low = arith->low + add;
    arith->carry |= (low < arith->low) ? 1u : 0u;
    arith->low = low;
    for (unsigned int shift = 0u; shift < 8u; shift += 1u)
    {
        exact_arith_shift(arith);
    }
    // the last cache and the 0xFF bytes after it; no carry can reach them now
    exact_arith_byte(arith, arith->cache);
    for (; arith->pending > 0ULL; arith->pending -= 1ULL)
    {
        exact_arith_byte(arith, 0xFFu);
    }
    *bits = (8ULL * arith->length) - k;
    *loss_totals = arith->totals;
    return arith->overflow == 0;
}

// ---- the decoder ----

static unsigned int exact_arith_next(ExactArithCtx *arith)
{
    const unsigned int byte = (arith->in_at < arith->in_bytes) ? arith->in[arith->in_at] : 0u;
    arith->in_at += 1ULL;
    return byte;
}

void exact_arith_decode_start(ExactArithCtx *arith, const unsigned char *bytes, unsigned long long bits)
{
    arith->in = bytes;
    arith->in_bytes = (bits + 7ULL) / 8ULL;
    arith->in_at = 0ULL;
    arith->range = ~0ULL;
    arith->value = 0ULL;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        arith->value = (arith->value << 8) | exact_arith_next(arith);
    }
}

// The units of the share that holds the decoder's place, in [0, total). 0 where the place is past every share
static int exact_arith_target(const ExactArithCtx *arith, unsigned long long total, unsigned long long *unit,
                              unsigned long long *target)
{
    *unit = arith->range / total;
    *target = arith->value / *unit;
    return *target < total;
}

static void exact_arith_get(ExactArithCtx *arith, unsigned long long unit, unsigned long long below,
                            unsigned long long width)
{
    arith->value -= unit * below;
    arith->range = unit * width;
    while (arith->range < EXACT_ARITH_FLOOR)
    {
        arith->value = (arith->value << 8) | exact_arith_next(arith);
        arith->range <<= 8;
    }
}

int exact_arith_decode_uniform(ExactArithCtx *arith, unsigned long long total, unsigned long long *value)
{
    unsigned long long unit = 0ULL;
    if ((total == 0ULL) || (total > EXACT_ARITH_TOTAL_MAX) || !exact_arith_target(arith, total, &unit, value))
    {
        return 0;
    }
    exact_arith_get(arith, unit, *value, 1ULL);
    return 1;
}

int exact_arith_decode_counts(ExactArithCtx *arith, unsigned long long values, unsigned long long n,
                              unsigned long long *counts)
{
    if ((values == 0ULL) || ((n + values) > EXACT_ARITH_TOTAL_MAX))
    {
        return 0;
    }
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        counts[value] = 0ULL;
    }
    unsigned long long stars = n;
    unsigned long long bars = values - 1ULL;
    unsigned long long value = 0ULL;
    while ((stars > 0ULL) && (bars > 0ULL))
    {
        unsigned long long unit = 0ULL;
        unsigned long long target = 0ULL;
        if (!exact_arith_target(arith, stars + bars, &unit, &target))
        {
            return 0;
        }
        if (target < stars)
        {
            exact_arith_get(arith, unit, 0ULL, stars);
            counts[value] += 1ULL;
            stars -= 1ULL;
        }
        else
        {
            exact_arith_get(arith, unit, stars, bars);
            value += 1ULL;
            bars -= 1ULL;
        }
    }
    // the bars spent: the stars left are the last value's. The stars spent: every value after holds none
    if (bars == 0ULL)
    {
        counts[values - 1ULL] += stars;
    }
    return 1;
}

int exact_arith_decode_group(ExactArithCtx *arith, unsigned long long n, const unsigned long long *counts,
                             unsigned long long values, unsigned int *symbols)
{
    if ((values == 0ULL) || (values > arith->values_max) || (n > EXACT_ARITH_TOTAL_MAX))
    {
        return 0;
    }
    unsigned long long sum = 0ULL;
    unsigned long long alive = 0ULL;
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        sum += counts[value];
        alive += (counts[value] != 0ULL) ? 1ULL : 0ULL;
    }
    if (sum != n)
    {
        return 0;
    }
    exact_arith_tree(arith, counts, values);
    unsigned long long total = n;
    for (unsigned long long at = 0ULL; at < n; at += 1ULL)
    {
        unsigned long long below = 0ULL;
        unsigned long long value = 0ULL;
        if (alive == 1ULL)
        {
            // one value holds every count left, as the encoder found
            value = exact_arith_find(arith, 0ULL, &below);
        }
        else
        {
            unsigned long long unit = 0ULL;
            unsigned long long target = 0ULL;
            if (!exact_arith_target(arith, total, &unit, &target))
            {
                return 0;
            }
            value = exact_arith_find(arith, target, &below);
            exact_arith_get(arith, unit, below, arith->left[value]);
        }
        symbols[at] = (unsigned int)value;
        exact_arith_take(arith, value);
        alive -= (arith->left[value] == 0ULL) ? 1ULL : 0ULL;
        total -= 1ULL;
    }
    return 1;
}
