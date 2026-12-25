// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Proves the exact integer's division: the long division returns numerator = quotient . divisor + remainder with the
// remainder below the divisor and the signs of truncation, over keyed and edge-shaped limbs at every width; the
// exact division (a multiply by the divisor's inverse and a mask) returns the quotient of every product and errors
// what leaves a remainder; the gcd divides both values and leaves coprime cofactors.

#include "../../../../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../../../../includes/platform/platform.h"

#define DIVIDE_TRIALS 200000u
#define DIVIDE_WIDE_TRIALS 4000u
#define EXACT_TRIALS 20000u
#define GCD_TRIALS 4000u
#define DIVIDE_KEY 0x444956ULL

static int s_checks = 0;
static int s_failed = 0;

static void check(const char *name, int ok)
{
    s_checks += 1;
    if (ok == 0)
    {
        s_failed += 1;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAIL ");
            mmgr_line_put(output_line, name);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ok   ");
        mmgr_line_put(output_line, name);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static unsigned long long divide_mix(unsigned long long value)
{
    value ^= value >> 33u;
    value *= 0xFF51AFD7ED558CCDULL;
    value ^= value >> 33u;
    value *= 0xC4CEB9FE1A85EC53ULL;
    value ^= value >> 33u;
    return value;
}

static unsigned long long s_counter = 0ULL;

static unsigned int divide_draw(void)
{
    s_counter += 1ULL;
    // the low word of the mixed counter
    return (unsigned int)divide_mix(DIVIDE_KEY ^ divide_mix(s_counter));
}

// limbs that land on the division's edges more often than chance: zeros, ones, the top bit alone, all ones
static unsigned int divide_edge_limb(void)
{
    static const unsigned int shaped[6] = {0u, 1u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu, 0xFFFFFFFEu};
    const unsigned int pick = divide_draw() % 8u;
    return (pick < 6u) ? shaped[pick] : divide_draw();
}

static void divide_value(OriorExactInteger *value, unsigned int limbs, int shaped)
{
    orior_exact_zero(value);
    for (unsigned int at = 0u; at < limbs; at++)
    {
        value->limb[at] = (shaped != 0) ? divide_edge_limb() : divide_draw();
    }
    int nonzero = 0;
    for (unsigned int at = 0u; at < ORIOR_EXACT_LIMBS; at++)
    {
        nonzero |= (value->limb[at] != 0u) ? 1 : 0;
    }
    value->sign = (nonzero == 0) ? 0 : (((divide_draw() & 1u) != 0u) ? -1 : 1);
}

static int divide_magnitude_below(const OriorExactInteger *small, const OriorExactInteger *large)
{
    OriorExactInteger left = *small;
    OriorExactInteger right = *large;
    left.sign = (left.sign == 0) ? 0 : 1;
    right.sign = (right.sign == 0) ? 0 : 1;
    return orior_exact_compare(&left, &right) < 0;
}

// numerator = quotient . divisor + remainder, |remainder| < |divisor|, the remainder's sign the numerator's or zero
static int divide_valid(const OriorExactInteger *numerator, const OriorExactInteger *divisor)
{
    OriorExactInteger quotient;
    OriorExactInteger remainder;
    OriorExactInteger product;
    OriorExactInteger rebuilt;
    if (orior_exact_divide(numerator, divisor, &quotient, &remainder) != ORIOR_EXACT_OK)
    {
        return 0;
    }
    if ((orior_exact_multiply(&quotient, divisor, &product) != ORIOR_EXACT_OK) ||
        (orior_exact_add(&product, &remainder, &rebuilt) != ORIOR_EXACT_OK))
    {
        return 0;
    }
    const int signed_right = (remainder.sign == 0) || (remainder.sign == numerator->sign);
    return orior_exact_equal(&rebuilt, numerator) && divide_magnitude_below(&remainder, divisor) && signed_right;
}

static unsigned int divide_width(unsigned int max)
{
    return 1u + (divide_draw() % max);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  exact integer division");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    unsigned int passed_trials = 0u;
    for (unsigned int trial = 0u; trial < DIVIDE_TRIALS; trial++)
    {
        OriorExactInteger numerator;
        OriorExactInteger divisor;
        const unsigned int top = divide_width(8u);
        divide_value(&numerator, top, 1);
        do
        {
            divide_value(&divisor, divide_width(top), 1);
        } while (divisor.sign == 0);
        passed_trials += (unsigned int)divide_valid(&numerator, &divisor);
    }
    check("long division rebuilds its numerator on edge-shaped limbs to 8 wide", passed_trials == DIVIDE_TRIALS);

    passed_trials = 0u;
    for (unsigned int trial = 0u; trial < DIVIDE_WIDE_TRIALS; trial++)
    {
        OriorExactInteger numerator;
        OriorExactInteger divisor;
        // the product check needs quotient . divisor inside the width, which the numerator bounds
        const unsigned int top = divide_width(ORIOR_EXACT_LIMBS - 1u);
        divide_value(&numerator, top, (int)(trial & 1u));
        do
        {
            divide_value(&divisor, divide_width(top), (int)(trial & 1u));
        } while (divisor.sign == 0);
        passed_trials += (unsigned int)divide_valid(&numerator, &divisor);
    }
    check("long division rebuilds its numerator at every width", passed_trials == DIVIDE_WIDE_TRIALS);

    // the add-back case of algorithm D: the estimate from the top limbs is one high
    {
        OriorExactInteger numerator;
        OriorExactInteger divisor;
        orior_exact_zero(&numerator);
        orior_exact_zero(&divisor);
        numerator.limb[0] = 0u;
        numerator.limb[1] = 0u;
        numerator.limb[2] = 0x80000000u;
        numerator.limb[3] = 0x7FFFFFFFu;
        numerator.sign = 1;
        divisor.limb[0] = 1u;
        divisor.limb[1] = 0u;
        divisor.limb[2] = 0x80000000u;
        divisor.sign = 1;
        check("long division is correct where the estimate runs high", divide_valid(&numerator, &divisor));
    }

    {
        OriorExactInteger numerator;
        OriorExactInteger zero;
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        divide_value(&numerator, 4u, 0);
        orior_exact_zero(&zero);
        check("a zero divisor errors",
              (orior_exact_divide(&numerator, &zero, &quotient, &remainder) == ORIOR_EXACT_BY_ZERO) &&
                  (orior_exact_divide_exact(&numerator, &zero, &quotient) == ORIOR_EXACT_BY_ZERO));
    }

    passed_trials = 0u;
    unsigned int error = 0u;
    for (unsigned int trial = 0u; trial < EXACT_TRIALS; trial++)
    {
        OriorExactInteger quotient;
        OriorExactInteger divisor;
        OriorExactInteger product;
        OriorExactInteger found;
        const unsigned int quotient_limbs = divide_width(ORIOR_EXACT_LIMBS / 2u);
        divide_value(&quotient, quotient_limbs, (int)(trial & 1u));
        do
        {
            divide_value(&divisor, divide_width(ORIOR_EXACT_LIMBS / 2u), (int)(trial & 1u));
        } while (divisor.sign == 0);
        // a divisor with twos in it half the time
        if ((trial & 2u) != 0u)
        {
            divisor.limb[0] &= ~0xFFu;
            if ((divisor.limb[0] == 0u) && (divisor.limb[1] == 0u))
            {
                divisor.limb[1] = 1u;
                divisor.sign = (divisor.sign == 0) ? 1 : divisor.sign;
            }
        }
        if (orior_exact_multiply(&quotient, &divisor, &product) != ORIOR_EXACT_OK)
        {
            continue;
        }
        passed_trials += ((orior_exact_divide_exact(&product, &divisor, &found) == ORIOR_EXACT_OK) &&
                          orior_exact_equal(&found, &quotient))
                             ? 1u
                             : 0u;
        // one more than a nonzero product is not a multiple of a divisor above one
        OriorExactInteger one;
        OriorExactInteger off;
        OriorExactInteger magnitude = divisor;
        magnitude.sign = 1;
        orior_exact_zero(&one);
        one.limb[0] = 1u;
        one.sign = 1;
        if ((product.sign != 0) && (orior_exact_compare(&magnitude, &one) > 0) &&
            (orior_exact_add(&product, &one, &off) == ORIOR_EXACT_OK))
        {
            error += (orior_exact_divide_exact(&off, &divisor, &found) == ORIOR_EXACT_NOT_EXACT) ? 1u : 0u;
        }
        else
        {
            error += 1u;
        }
    }
    check("exact division returns the quotient of every product, odd and even divisors", passed_trials == EXACT_TRIALS);
    check("exact division errors on a value that leaves a remainder", error == EXACT_TRIALS);

    passed_trials = 0u;
    for (unsigned int trial = 0u; trial < GCD_TRIALS; trial++)
    {
        OriorExactInteger shared;
        OriorExactInteger first;
        OriorExactInteger second;
        OriorExactInteger left;
        OriorExactInteger right;
        OriorExactInteger common;
        divide_value(&shared, divide_width(ORIOR_EXACT_LIMBS / 4u), 0);
        divide_value(&first, divide_width(ORIOR_EXACT_LIMBS / 4u), (int)(trial & 1u));
        divide_value(&second, divide_width(ORIOR_EXACT_LIMBS / 4u), (int)(trial & 1u));
        if ((shared.sign == 0) || (orior_exact_multiply(&shared, &first, &left) != ORIOR_EXACT_OK) ||
            (orior_exact_multiply(&shared, &second, &right) != ORIOR_EXACT_OK))
        {
            passed_trials += 1u;
            continue;
        }
        orior_exact_gcd(&left, &right, &common);
        OriorExactInteger left_part;
        OriorExactInteger right_part;
        OriorExactInteger again;
        OriorExactInteger one;
        OriorExactInteger quotient;
        OriorExactInteger remainder;
        orior_exact_zero(&one);
        one.limb[0] = 1u;
        one.sign = 1;
        int ok = (common.sign > 0);
        ok = ok && (orior_exact_divide_exact(&left, &common, &left_part) == ORIOR_EXACT_OK);
        ok = ok && (orior_exact_divide_exact(&right, &common, &right_part) == ORIOR_EXACT_OK);
        if (ok && (left_part.sign != 0) && (right_part.sign != 0))
        {
            orior_exact_gcd(&left_part, &right_part, &again);
            ok = orior_exact_equal(&again, &one);
        }
        // the shared factor divides the gcd
        ok = ok && (orior_exact_divide(&common, &shared, &quotient, &remainder) == ORIOR_EXACT_OK) &&
             (remainder.sign == 0);
        passed_trials += ok ? 1u : 0u;
    }
    check("the gcd divides both, contains the shared factor, and leaves coprime cofactors",
          passed_trials == GCD_TRIALS);

    // against Euclid on the long division, which is proved above apart from the gcd
    passed_trials = 0u;
    for (unsigned int trial = 0u; trial < GCD_TRIALS; trial++)
    {
        OriorExactInteger shared;
        OriorExactInteger first;
        OriorExactInteger second;
        OriorExactInteger left;
        OriorExactInteger right;
        OriorExactInteger common;
        divide_value(&shared, divide_width(ORIOR_EXACT_LIMBS / 4u), (int)(trial & 1u));
        divide_value(&first, divide_width(ORIOR_EXACT_LIMBS / 4u), (int)(trial & 1u));
        divide_value(&second, divide_width(ORIOR_EXACT_LIMBS / 4u), 0);
        if ((orior_exact_multiply(&shared, &first, &left) != ORIOR_EXACT_OK) ||
            (orior_exact_multiply(&shared, &second, &right) != ORIOR_EXACT_OK))
        {
            passed_trials += 1u;
            continue;
        }
        OriorExactInteger larger = left;
        OriorExactInteger smaller = right;
        larger.sign = (larger.sign == 0) ? 0 : 1;
        smaller.sign = (smaller.sign == 0) ? 0 : 1;
        while (smaller.sign != 0)
        {
            OriorExactInteger quotient;
            OriorExactInteger remainder;
            (void)orior_exact_divide(&larger, &smaller, &quotient, &remainder);
            larger = smaller;
            smaller = remainder;
        }
        passed_trials +=
            ((orior_exact_gcd(&left, &right, &common) == ORIOR_EXACT_OK) && orior_exact_equal(&common, &larger)) ? 1u
                                                                                                                 : 0u;
    }
    check("the gcd equals Euclid's on the long division", passed_trials == GCD_TRIALS);

    {
        OriorExactInteger zero;
        OriorExactInteger value;
        OriorExactInteger common;
        orior_exact_zero(&zero);
        divide_value(&value, 5u, 0);
        orior_exact_gcd(&zero, &value, &common);
        OriorExactInteger magnitude = value;
        magnitude.sign = (value.sign == 0) ? 0 : 1;
        const int with_zero = orior_exact_equal(&common, &magnitude);
        orior_exact_gcd(&zero, &zero, &common);
        check("gcd(0, x) = |x| and gcd(0, 0) = 0", with_zero && (common.sign == 0));
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  exact divide test: ");
        mmgr_line_decimal_signed(output_line, s_checks);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal_signed(output_line, s_failed);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0) ? 0 : 1;
}
