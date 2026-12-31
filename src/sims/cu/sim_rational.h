// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Exact rationals on the exact integer, for the sims that carry values no word fits. Each value stays in lowest terms.
// A word gcd keeps it there while both parts fit below 2^62. Wider, the gcd of the exact integer and exact division
// keep it there. An operation that outgrows the width of the exact integer marks the run, and the sim reports it as a
// failed check.
#ifndef SIM_RATIONAL_H
#define SIM_RATIONAL_H

#include "sim.h"

#define SIM_RATIONAL_SMALL_MAX (1ULL << 62)

// the denominator is always positive
typedef struct
{
    OriorExactInteger numerator;
    OriorExactInteger denominator;
} SimRational;

// one flag for the whole program: every file that includes this marks and reads the same one
inline int g_sim_rational_wide = 0;

static inline void sim_rational_status_check(int ok)
{
    if (ok == 0)
    {
        g_sim_rational_wide = 1;
    }
}

static inline long long sim_rational_gcd(long long left, long long right)
{
    long long first = (left < 0LL) ? -left : left;
    long long second = (right < 0LL) ? -right : right;
    while (second != 0LL)
    {
        const long long rest = first % second;
        first = second;
        second = rest;
    }
    return first;
}

// the value as a signed word, when its magnitude is below 2^62
static inline int sim_rational_small(const OriorExactInteger *value, long long *small)
{
    for (unsigned int limb = 2u; limb < ORIOR_EXACT_LIMBS; limb += 1u)
    {
        if (value->limb[limb] != 0u)
        {
            return 0;
        }
    }
    const unsigned long long magnitude =
        ((unsigned long long)value->limb[1] << 32u) | (unsigned long long)value->limb[0];
    if (magnitude >= SIM_RATIONAL_SMALL_MAX)
    {
        return 0;
    }
    // below 2^62. The magnitude fits the signed word with either sign
    *small = (value->sign < 0) ? -(long long)magnitude : (long long)magnitude;
    return 1;
}

static inline void sim_rational_settle(SimRational *value)
{
    long long numerator = 0LL;
    long long denominator = 0LL;
    if ((sim_rational_small(&value->numerator, &numerator) == 0) ||
        (sim_rational_small(&value->denominator, &denominator) == 0) || (denominator <= 0LL))
    {
        // a gcd or a division that fails leaves the value as it was, exact and not in lowest terms, and marks the run
        OriorExactInteger common;
        OriorExactInteger one;
        const int found = (orior_exact_gcd(&value->numerator, &value->denominator, &common) == ORIOR_EXACT_OK);
        sim_rational_status_check(found);
        sim_exact_unsigned(&one, 1ULL);
        if ((found != 0) && (orior_exact_compare(&common, &one) > 0))
        {
            OriorExactInteger top;
            OriorExactInteger bottom;
            const int divided = (orior_exact_divide_exact(&value->numerator, &common, &top) == ORIOR_EXACT_OK) &&
                                (orior_exact_divide_exact(&value->denominator, &common, &bottom) == ORIOR_EXACT_OK);
            sim_rational_status_check(divided);
            if (divided != 0)
            {
                value->numerator = top;
                value->denominator = bottom;
            }
        }
        return;
    }
    const long long common = sim_rational_gcd(numerator, denominator);
    if (common > 1LL)
    {
        sim_exact_signed(&value->numerator, numerator / common);
        sim_exact_signed(&value->denominator, denominator / common);
    }
}

static inline SimRational sim_rational(long long numerator, long long denominator)
{
    SimRational value;
    if (denominator == 0LL)
    {
        g_sim_rational_wide = 1;
        denominator = 1LL;
        numerator = 0LL;
    }
    const long long sign = (denominator < 0LL) ? -1LL : 1LL;
    sim_exact_signed(&value.numerator, sign * numerator);
    sim_exact_signed(&value.denominator, sign * denominator);
    sim_rational_settle(&value);
    return value;
}

static inline SimRational sim_rational_sum(const SimRational &left, const SimRational &right)
{
    SimRational value;
    OriorExactInteger left_scaled;
    OriorExactInteger right_scaled;
    sim_rational_status_check(sim_exact_product(&left.numerator, &right.denominator, &left_scaled) &&
                              sim_exact_product(&right.numerator, &left.denominator, &right_scaled) &&
                              sim_exact_sum(&left_scaled, &right_scaled, &value.numerator) &&
                              sim_exact_product(&left.denominator, &right.denominator, &value.denominator));
    sim_rational_settle(&value);
    return value;
}

static inline SimRational sim_rational_negative(SimRational value)
{
    value.numerator.sign = -value.numerator.sign;
    return value;
}

static inline SimRational sim_rational_difference(const SimRational &left, const SimRational &right)
{
    return sim_rational_sum(left, sim_rational_negative(right));
}

static inline SimRational sim_rational_product(const SimRational &left, const SimRational &right)
{
    SimRational value;
    sim_rational_status_check(sim_exact_product(&left.numerator, &right.numerator, &value.numerator) &&
                              sim_exact_product(&left.denominator, &right.denominator, &value.denominator));
    sim_rational_settle(&value);
    return value;
}

static inline SimRational sim_rational_reciprocal(const SimRational &value)
{
    if (value.numerator.sign == 0)
    {
        g_sim_rational_wide = 1;
        return sim_rational(0LL, 1LL);
    }
    SimRational turned;
    turned.numerator = value.denominator;
    turned.denominator = value.numerator;
    if (turned.denominator.sign < 0)
    {
        turned.denominator.sign = 1;
        turned.numerator.sign = -turned.numerator.sign;
    }
    return turned;
}

// the denominator is positive. The numerator carries the sign
static inline int sim_rational_sign(const SimRational &value)
{
    return (value.numerator.sign > 0) ? 1 : ((value.numerator.sign < 0) ? -1 : 0);
}

static inline SimRational sim_rational_absolute(SimRational value)
{
    if (value.numerator.sign < 0)
    {
        value.numerator.sign = 1;
    }
    return value;
}

static inline int sim_rational_equal(const SimRational &left, const SimRational &right)
{
    OriorExactInteger left_cross;
    OriorExactInteger right_cross;
    const int ok = sim_exact_product(&left.numerator, &right.denominator, &left_cross) &&
                   sim_exact_product(&right.numerator, &left.denominator, &right_cross);
    sim_rational_status_check(ok);
    return ok && (orior_exact_compare(&left_cross, &right_cross) == 0);
}

// a reduced fraction when it fits a word; wider, the exact value truncated to 12 places
static inline void sim_rational_print(VerbaLinea *line, const SimRational &value)
{
    long long numerator = 0LL;
    long long denominator = 1LL;
    if ((sim_rational_small(&value.numerator, &numerator) == 0) ||
        (sim_rational_small(&value.denominator, &denominator) == 0))
    {
        sim_ratio_print(line, &value.numerator, &value.denominator, 12u);
        return;
    }
    const long long common = sim_rational_gcd(numerator, denominator);
    if (common > 1LL)
    {
        numerator /= common;
        denominator /= common;
    }
    mmgr_line_decimal_signed(line, numerator);
    if (denominator != 1LL)
    {
        mmgr_line_ch(line, '/');
        // the denominator stays positive
        mmgr_line_decimal(line, (unsigned long long)denominator, 1u);
    }
}

// the number of bits in the magnitude: 0 for 0
static inline unsigned long long sim_exact_bits(const OriorExactInteger *value)
{
    for (unsigned int limb = ORIOR_EXACT_LIMBS; limb > 0u; limb -= 1u)
    {
        unsigned int word = value->limb[limb - 1u];
        if (word != 0u)
        {
            unsigned long long bits = 32ULL * (limb - 1u);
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

// `base^power` exactly, by squares again and again
static inline int sim_exact_power(unsigned long long base, unsigned long long power, OriorExactInteger *result)
{
    OriorExactInteger square;
    OriorExactInteger next;
    sim_exact_unsigned(result, 1ULL);
    sim_exact_unsigned(&square, base);
    while (power != 0ULL)
    {
        if ((power & 1ULL) != 0ULL)
        {
            if (sim_exact_product(result, &square, &next) == 0)
            {
                return 0;
            }
            *result = next;
        }
        power >>= 1u;
        if (power != 0ULL)
        {
            if (sim_exact_product(&square, &square, &next) == 0)
            {
                return 0;
            }
            square = next;
        }
    }
    return 1;
}

#endif
