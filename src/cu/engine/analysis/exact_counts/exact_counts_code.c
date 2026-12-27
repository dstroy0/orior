// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_code.c: the enumerative code of C0 and C13. A group of n symbols with counts c_v codes as its rank. The
// rank orders the n! / prod c_v! arrangements with those counts, in exact integers. It takes exactly the bit length of
// that number less 1.
//
// The rank is the code of each symbol drawn without replacement. Symbol i, with r = n - i symbols left, takes an
// interval of [0, r): [cum, cum + w). Here w is the count of its value left, and cum the count left of the values below
// it. Nested over the n symbols, each arrangement takes an interval of width P = prod c_v! in [0, R), R = n!.
//
// The intervals of the arrangements tile [0, R), each P wide. Thus the start of an arrangement's interval is its rank
// times P, exactly. A tree over the positions builds the start. A segment of positions has its start V, its width P
// and its range R. Two segments join as V = V_left R_right + P_left V_right, P = P_left P_right and R = R_left R_right.
// The decode runs the tree back by division
#include "../../../../../includes/base/exact_types/integers/exact_integer_internal.h"
#include "../../../../../includes/platform/platform.h"
#include "exact_counts.h"

#define EXACT_CODE_PLACE platform_place_g_program_owner

_Static_assert(EMBED_SIZEOF(embed_u32) == EMBED_SIZEOF(unsigned int), "exact_counts: a rank's limb is an unsigned int");

// A number in the arena: its first limb and its used limbs
typedef struct
{
    unsigned long long at;
    unsigned long long used;
} ExactCodeNumber;

struct ExactCodeCtx
{
    unsigned long long symbols_max;
    unsigned long long values_max;
    // the numbers, a stack: a segment's numbers sit above those of the segments that hold it
    embed_u32 *arena;
    unsigned long long capacity;
    unsigned long long top;
    // the counts left of each value, and their Fenwick tree for the count left below a value
    unsigned long long *left;
    unsigned long long *tree;
    unsigned long long values;
    // the interval of each symbol: the count left below its value and its own count left, at its turn
    unsigned long long *cum;
    unsigned long long *width;
    // the factors of a product: the symbols left at each turn, or the counts 1 to c_v of each value
    unsigned long long *factors;
    int failed;
};

static void exact_code_release(ExactCodeCtx *code)
{
    platform_cell_released(code->arena, EXACT_CODE_PLACE);
    platform_cell_released(code->left, EXACT_CODE_PLACE);
    platform_cell_released(code->tree, EXACT_CODE_PLACE);
    platform_cell_released(code->cum, EXACT_CODE_PLACE);
    platform_cell_released(code->width, EXACT_CODE_PLACE);
    platform_cell_released(code->factors, EXACT_CODE_PLACE);
    platform_cell_released(code, EXACT_CODE_PLACE);
}

// the bit length of a value
static unsigned long long exact_code_length(unsigned long long value)
{
    unsigned long long bits = 0ULL;
    while (value != 0ULL)
    {
        bits += 1ULL;
        value >>= 1u;
    }
    return bits;
}

ExactCodeCtx *exact_code_open(unsigned long long symbols_max, unsigned long long values_max)
{
    if ((symbols_max == 0ULL) || (values_max == 0ULL))
    {
        return 0;
    }
    // the command that opens the code closes it before it returns: cells of the temporary tier
    ExactCodeCtx *code = (ExactCodeCtx *)platform_cell_cleared(1ULL, EMBED_SIZEOF(ExactCodeCtx), EXACT_CODE_PLACE,
                                                               PLATFORM_TIER_TEMPORARY);
    if (code == 0)
    {
        return 0;
    }
    code->symbols_max = symbols_max;
    code->values_max = values_max;
    // n! is under n^n: n times the bit length of n bits. The stack holds a segment's three numbers, its two halves'
    // and the products of the join, and each is at max that long
    code->capacity = (12ULL * (((symbols_max * exact_code_length(symbols_max)) / 32ULL) + 2ULL)) + 1024ULL;
    code->arena = (embed_u32 *)platform_cell_taken(code->capacity * EMBED_SIZEOF(embed_u32), EXACT_CODE_PLACE,
                                                   PLATFORM_TIER_TEMPORARY);
    code->left = (unsigned long long *)platform_cell_taken(values_max * EMBED_SIZEOF(unsigned long long),
                                                           EXACT_CODE_PLACE, PLATFORM_TIER_TEMPORARY);
    code->tree = (unsigned long long *)platform_cell_taken((values_max + 1ULL) * EMBED_SIZEOF(unsigned long long),
                                                           EXACT_CODE_PLACE, PLATFORM_TIER_TEMPORARY);
    code->cum = (unsigned long long *)platform_cell_taken(symbols_max * EMBED_SIZEOF(unsigned long long),
                                                          EXACT_CODE_PLACE, PLATFORM_TIER_TEMPORARY);
    code->width = (unsigned long long *)platform_cell_taken(symbols_max * EMBED_SIZEOF(unsigned long long),
                                                            EXACT_CODE_PLACE, PLATFORM_TIER_TEMPORARY);
    code->factors = (unsigned long long *)platform_cell_taken(symbols_max * EMBED_SIZEOF(unsigned long long),
                                                              EXACT_CODE_PLACE, PLATFORM_TIER_TEMPORARY);
    if ((code->arena == 0) || (code->left == 0) || (code->tree == 0) || (code->cum == 0) || (code->width == 0) ||
        (code->factors == 0))
    {
        exact_code_release(code);
        return 0;
    }
    return code;
}

void exact_code_close(ExactCodeCtx *code)
{
    if (code != 0)
    {
        exact_code_release(code);
    }
}

// ---- the counts left, a Fenwick tree over the values ----

static void exact_code_tree_add(ExactCodeCtx *code, unsigned long long value, unsigned long long count, int remove)
{
    for (unsigned long long at = value + 1ULL; at <= code->values; at += at & (~at + 1ULL))
    {
        code->tree[at] = (remove != 0) ? (code->tree[at] - count) : (code->tree[at] + count);
    }
}

// the count left of the values below `value`
static unsigned long long exact_code_below(const ExactCodeCtx *code, unsigned long long value)
{
    unsigned long long sum = 0ULL;
    for (unsigned long long at = value; at > 0ULL; at -= at & (~at + 1ULL))
    {
        sum += code->tree[at];
    }
    return sum;
}

// the value whose interval holds `point`, a count below the total left: the largest value whose count left below it
// is at max `point`
static unsigned long long exact_code_find(const ExactCodeCtx *code, unsigned long long point)
{
    unsigned long long step = 1ULL;
    while ((step << 1u) <= code->values)
    {
        step <<= 1u;
    }
    unsigned long long at = 0ULL;
    for (; step != 0ULL; step >>= 1u)
    {
        if (((at + step) <= code->values) && (code->tree[at + step] <= point))
        {
            at += step;
            point -= code->tree[at];
        }
    }
    return at;
}

static void exact_code_counts_start(ExactCodeCtx *code, const unsigned long long *counts, unsigned long long values)
{
    code->values = values;
    for (unsigned long long at = 0ULL; at <= values; at += 1ULL)
    {
        code->tree[at] = 0ULL;
    }
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        code->left[value] = counts[value];
        exact_code_tree_add(code, value, counts[value], 0);
    }
}

// ---- the numbers of the arena ----

static ExactCodeNumber exact_code_push(ExactCodeCtx *code, unsigned long long value)
{
    ExactCodeNumber number = {code->top, 0ULL};
    if ((code->top + 2ULL) > code->capacity)
    {
        code->failed = 1;
        return number;
    }
    code->arena[code->top] = (embed_u32)(value & 0xFFFFFFFFULL);
    code->arena[code->top + 1ULL] = (embed_u32)(value >> 32u);
    number.used = limbs_used(&code->arena[code->top], 2ULL);
    code->top += 2ULL;
    return number;
}

// the product of two numbers, on top of the stack
static ExactCodeNumber exact_code_product(ExactCodeCtx *code, ExactCodeNumber left, ExactCodeNumber right)
{
    ExactCodeNumber number = {code->top, 0ULL};
    const unsigned long long limbs = left.used + right.used;
    if ((code->failed != 0) || ((code->top + limbs + 1ULL) > code->capacity))
    {
        code->failed = 1;
        return number;
    }
    if ((left.used == 0ULL) || (right.used == 0ULL))
    {
        code->top += 1ULL;
        return number;
    }
    limbs_ladder_product(&code->arena[code->top], &code->arena[left.at], left.used, &code->arena[right.at], right.used);
    number.used = limbs_used(&code->arena[code->top], limbs);
    code->top += limbs + 1ULL;
    return number;
}

// left + right, on top of the stack
static ExactCodeNumber exact_code_sum(ExactCodeCtx *code, ExactCodeNumber left, ExactCodeNumber right)
{
    const unsigned long long limbs = ((left.used > right.used) ? left.used : right.used) + 1ULL;
    ExactCodeNumber number = {code->top, 0ULL};
    if ((code->failed != 0) || ((code->top + limbs) > code->capacity))
    {
        code->failed = 1;
        return number;
    }
    embed_u32 *const into = &code->arena[code->top];
    for (unsigned long long at = 0ULL; at < limbs; at += 1ULL)
    {
        into[at] = (at < left.used) ? code->arena[left.at + at] : 0u;
    }
    (void)limbs_accumulate(into, limbs, &code->arena[right.at], right.used);
    number.used = limbs_used(into, limbs);
    code->top += limbs;
    return number;
}

// `count` numbers moved down to `base`, in order, the stack's top after them. A move runs from the low limb up, and
// each number's place is at or below where it was. Thus the move reads each limb before it writes over it
static void exact_code_settle(ExactCodeCtx *code, unsigned long long base, ExactCodeNumber *numbers, unsigned int count)
{
    unsigned long long at = base;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        for (unsigned long long limb = 0ULL; limb < numbers[index].used; limb += 1ULL)
        {
            code->arena[at + limb] = code->arena[numbers[index].at + limb];
        }
        numbers[index].at = at;
        at += numbers[index].used;
    }
    code->top = at;
}

// prod factors[first .. last), on top of the stack
static ExactCodeNumber exact_code_factors(ExactCodeCtx *code, unsigned long long first, unsigned long long last)
{
    const unsigned long long base = code->top;
    if ((last - first) <= 2ULL)
    {
        ExactCodeNumber number = exact_code_push(code, code->factors[first]);
        if ((last - first) == 2ULL)
        {
            ExactCodeNumber next = exact_code_push(code, code->factors[first + 1ULL]);
            ExactCodeNumber product = exact_code_product(code, number, next);
            exact_code_settle(code, base, &product, 1u);
            return product;
        }
        return number;
    }
    const unsigned long long middle = first + ((last - first) / 2ULL);
    ExactCodeNumber low = exact_code_factors(code, first, middle);
    ExactCodeNumber high = exact_code_factors(code, middle, last);
    ExactCodeNumber product = exact_code_product(code, low, high);
    exact_code_settle(code, base, &product, 1u);
    return product;
}

// ---- the code ----

// The start V, width P and range R of the symbols first .. last, on top of the stack
static void exact_code_segment(ExactCodeCtx *code, unsigned long long first, unsigned long long last,
                               ExactCodeNumber result[3])
{
    const unsigned long long base = code->top;
    if ((last - first) == 1ULL)
    {
        result[0] = exact_code_push(code, code->cum[first]);
        result[1] = exact_code_push(code, code->width[first]);
        result[2] = exact_code_push(code, code->factors[first]);
        return;
    }
    const unsigned long long middle = first + ((last - first) / 2ULL);
    ExactCodeNumber low[3];
    ExactCodeNumber high[3];
    exact_code_segment(code, first, middle, low);
    exact_code_segment(code, middle, last, high);
    ExactCodeNumber shifted = exact_code_product(code, low[0], high[2]);
    ExactCodeNumber scaled = exact_code_product(code, low[1], high[0]);
    ExactCodeNumber joined[3];
    joined[0] = exact_code_sum(code, shifted, scaled);
    joined[1] = exact_code_product(code, low[1], high[1]);
    joined[2] = exact_code_product(code, low[2], high[2]);
    exact_code_settle(code, base, joined, 3u);
    result[0] = joined[0];
    result[1] = joined[1];
    result[2] = joined[2];
}

// the quotient and rest of two numbers, on top of the stack
static void exact_code_divide(ExactCodeCtx *code, ExactCodeNumber top, ExactCodeNumber bottom,
                              ExactCodeNumber *quotient, ExactCodeNumber *rest)
{
    const unsigned long long quotient_limbs = (top.used >= bottom.used) ? ((top.used - bottom.used) + 1ULL) : 1ULL;
    quotient->at = code->top;
    rest->at = code->top + quotient_limbs;
    if ((code->failed != 0) || (bottom.used == 0ULL) ||
        ((code->top + quotient_limbs + bottom.used + 1ULL) > code->capacity))
    {
        code->failed = 1;
        quotient->used = 0ULL;
        rest->used = 0ULL;
        return;
    }
    if (top.used == 0ULL)
    {
        quotient->used = 0ULL;
        rest->used = 0ULL;
        code->top += quotient_limbs + bottom.used;
        return;
    }
    if (limbs_ladder_divide(&code->arena[top.at], top.used, &code->arena[bottom.at], bottom.used,
                            &code->arena[quotient->at], &code->arena[rest->at]) == 0)
    {
        code->failed = 1;
    }
    quotient->used = limbs_used(&code->arena[quotient->at], quotient_limbs);
    rest->used = limbs_used(&code->arena[rest->at], bottom.used);
    code->top += quotient_limbs + bottom.used;
}

// The symbols first .. last decoded from a point of their interval, `point`: their start V and width P, on top of the
// stack. The range of the later half is the product of its symbols left, which the decode knows before it reads them
static void exact_code_unsegment(ExactCodeCtx *code, unsigned long long first, unsigned long long last,
                                 ExactCodeNumber point, unsigned int *symbols, ExactCodeNumber result[2])
{
    const unsigned long long base = code->top;
    if ((last - first) == 1ULL)
    {
        // the point is below the symbols left at this turn, under 2^64
        unsigned long long target = (point.used > 0ULL) ? code->arena[point.at] : 0ULL;
        target |= (point.used > 1ULL) ? ((unsigned long long)code->arena[point.at + 1ULL] << 32u) : 0ULL;
        const unsigned long long value = exact_code_find(code, target);
        symbols[first] = (unsigned int)value;
        const unsigned long long below = exact_code_below(code, value);
        result[0] = exact_code_push(code, below);
        result[1] = exact_code_push(code, code->left[value]);
        code->left[value] -= 1ULL;
        exact_code_tree_add(code, value, 1ULL, 1);
        return;
    }
    const unsigned long long middle = first + ((last - first) / 2ULL);
    ExactCodeNumber range = exact_code_factors(code, middle, last);
    ExactCodeNumber point_low;
    ExactCodeNumber unused;
    exact_code_divide(code, point, range, &point_low, &unused);
    ExactCodeNumber low[2];
    exact_code_unsegment(code, first, middle, point_low, symbols, low);
    // what the later half holds: (point - V_low R_high) / P_low
    ExactCodeNumber shifted = exact_code_product(code, low[0], range);
    ExactCodeNumber remainder = {code->top, point.used};
    if ((code->failed == 0) && ((code->top + point.used) <= code->capacity))
    {
        for (unsigned long long limb = 0ULL; limb < point.used; limb += 1ULL)
        {
            code->arena[code->top + limb] = code->arena[point.at + limb];
        }
        (void)limbs_deduct(&code->arena[code->top], point.used, &code->arena[shifted.at], shifted.used);
        remainder.used = limbs_used(&code->arena[code->top], point.used);
        code->top += point.used;
    }
    else
    {
        code->failed = 1;
    }
    ExactCodeNumber point_high;
    exact_code_divide(code, remainder, low[1], &point_high, &unused);
    ExactCodeNumber high[2];
    exact_code_unsegment(code, middle, last, point_high, symbols, high);
    ExactCodeNumber scaled = exact_code_product(code, low[1], high[0]);
    ExactCodeNumber joined[2];
    joined[0] = exact_code_sum(code, shifted, scaled);
    joined[1] = exact_code_product(code, low[1], high[1]);
    exact_code_settle(code, base, joined, 2u);
    result[0] = joined[0];
    result[1] = joined[1];
}

// the factors of n!: the symbols left at each turn, n - i
static void exact_code_fill_range(ExactCodeCtx *code, unsigned long long n)
{
    for (unsigned long long at = 0ULL; at < n; at += 1ULL)
    {
        code->factors[at] = n - at;
    }
}

// the bit length of a number less 1, its ceil(log2)
static unsigned long long exact_code_bits(ExactCodeCtx *code, ExactCodeNumber number)
{
    if (number.used == 0ULL)
    {
        return 0ULL;
    }
    const embed_u32 one[1] = {1u};
    (void)limbs_deduct(&code->arena[number.at], number.used, one, 1ULL);
    const unsigned long long used = limbs_used(&code->arena[number.at], number.used);
    const unsigned long long bits =
        (used == 0ULL)
            ? 0ULL
            : ((used * 32ULL) - (unsigned long long)limb_leading_zeros(code->arena[number.at + used - 1ULL]));
    (void)limbs_accumulate(&code->arena[number.at], number.used, one, 1ULL);
    return bits;
}

int exact_code_encode(ExactCodeCtx *code, const unsigned int *symbols, unsigned long long n,
                      const unsigned long long *counts, unsigned long long values, unsigned int *rank,
                      unsigned long long *rank_limbs, unsigned long long *bits)
{
    if ((n == 0ULL) || (n > code->symbols_max) || (values == 0ULL) || (values > code->values_max))
    {
        return 0;
    }
    exact_code_counts_start(code, counts, values);
    for (unsigned long long at = 0ULL; at < n; at += 1ULL)
    {
        const unsigned long long value = symbols[at];
        if ((value >= values) || (code->left[value] == 0ULL))
        {
            return 0;
        }
        code->cum[at] = exact_code_below(code, value);
        code->width[at] = code->left[value];
        code->left[value] -= 1ULL;
        exact_code_tree_add(code, value, 1ULL, 1);
    }
    exact_code_fill_range(code, n);
    code->top = 0ULL;
    code->failed = 0;
    ExactCodeNumber whole[3];
    exact_code_segment(code, 0ULL, n, whole);
    // the arrangements M = R / P and the rank V / P, each exact: the intervals tile [0, R), each P wide
    ExactCodeNumber arrangements;
    ExactCodeNumber rest;
    exact_code_divide(code, whole[2], whole[1], &arrangements, &rest);
    if ((code->failed != 0) || (rest.used != 0ULL))
    {
        return 0;
    }
    ExactCodeNumber index;
    exact_code_divide(code, whole[0], whole[1], &index, &rest);
    if ((code->failed != 0) || (rest.used != 0ULL))
    {
        return 0;
    }
    *bits = exact_code_bits(code, arrangements);
    for (unsigned long long limb = 0ULL; limb < index.used; limb += 1ULL)
    {
        rank[limb] = code->arena[index.at + limb];
    }
    *rank_limbs = index.used;
    return 1;
}

int exact_code_decode(ExactCodeCtx *code, const unsigned int *rank, unsigned long long rank_limbs, unsigned long long n,
                      const unsigned long long *counts, unsigned long long values, unsigned int *symbols)
{
    if ((n == 0ULL) || (n > code->symbols_max) || (values == 0ULL) || (values > code->values_max))
    {
        return 0;
    }
    unsigned long long summed = 0ULL;
    unsigned long long filled = 0ULL;
    // P = prod c_v!: the factors 1 to c_v of each value
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        summed += counts[value];
        if (summed > n)
        {
            return 0;
        }
        for (unsigned long long factor = 1ULL; factor <= counts[value]; factor += 1ULL)
        {
            code->factors[filled] = factor;
            filled += 1ULL;
        }
    }
    if (summed != n)
    {
        return 0;
    }
    code->top = 0ULL;
    code->failed = 0;
    ExactCodeNumber width = exact_code_factors(code, 0ULL, n);
    ExactCodeNumber index = {code->top, rank_limbs};
    if ((code->top + rank_limbs + 1ULL) > code->capacity)
    {
        return 0;
    }
    for (unsigned long long limb = 0ULL; limb < rank_limbs; limb += 1ULL)
    {
        code->arena[code->top + limb] = rank[limb];
    }
    index.used = limbs_used(&code->arena[code->top], rank_limbs);
    code->top += rank_limbs;
    ExactCodeNumber point = exact_code_product(code, index, width);
    exact_code_counts_start(code, counts, values);
    exact_code_fill_range(code, n);
    ExactCodeNumber whole[2];
    exact_code_unsegment(code, 0ULL, n, point, symbols, whole);
    return code->failed == 0;
}
