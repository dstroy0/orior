// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_rational.c: the operations over a common whole, and the one step to a double
#include "exact_rational.h"
#include "base/arith/arith.h"

#define RATIONAL_LIMB_BITS 32u
// the bits of a quotient that a double takes its 53 from
#define RATIONAL_QUOTIENT_BITS 64u
// the digits of one part of a decimal, and ten to that power
#define RATIONAL_DIGITS 18u
#define RATIONAL_DIGITS_BY 1000000000000000000LL
// the parts of the longest integer: a limb has fewer than ten digits
#define RATIONAL_PARTS ((unsigned int)((ORIOR_EXACT_LIMBS * 10u) / RATIONAL_DIGITS) + 2u)

static int rational_ok(OriorExactStatus status)
{
    return status == ORIOR_EXACT_OK;
}

// a part and a whole in lowest terms, with the sign on the part. 0 where the whole is 0
static int rational_settled(OriorExactInteger part, OriorExactInteger whole, ExactRational *result)
{
    OriorExactInteger common;
    if (whole.sign == 0)
    {
        return 0;
    }
    part.sign = (whole.sign < 0) ? -part.sign : part.sign;
    whole.sign = 1;
    const int ok = rational_ok(orior_exact_gcd(&part, &whole, &common)) &&
                   rational_ok(orior_exact_divide_exact(&part, &common, &part)) &&
                   rational_ok(orior_exact_divide_exact(&whole, &common, &whole));
    if (ok)
    {
        result->part = part;
        result->whole = whole;
    }
    return ok;
}

ExactRational exact_rational(long long part, long long whole)
{
    ExactRational value;
    OriorExactInteger above;
    OriorExactInteger below;
    orior_exact_zero(&value.part);
    orior_exact_from_i64(1LL, &value.whole);
    orior_exact_from_i64((embed_i64)part, &above);
    orior_exact_from_i64((embed_i64)whole, &below);
    (void)rational_settled(above, below, &value);
    return value;
}

int exact_rational_sum(const ExactRational *left, const ExactRational *right, ExactRational *result)
{
    OriorExactInteger one;
    OriorExactInteger other;
    OriorExactInteger whole;
    return rational_ok(orior_exact_multiply(&left->part, &right->whole, &one)) &&
           rational_ok(orior_exact_multiply(&right->part, &left->whole, &other)) &&
           rational_ok(orior_exact_multiply(&left->whole, &right->whole, &whole)) &&
           rational_ok(orior_exact_add(&one, &other, &one)) && rational_settled(one, whole, result);
}

int exact_rational_difference(const ExactRational *left, const ExactRational *right, ExactRational *result)
{
    ExactRational turned = *right;
    turned.part.sign = -turned.part.sign;
    return exact_rational_sum(left, &turned, result);
}

int exact_rational_product(const ExactRational *left, const ExactRational *right, ExactRational *result)
{
    OriorExactInteger part;
    OriorExactInteger whole;
    return rational_ok(orior_exact_multiply(&left->part, &right->part, &part)) &&
           rational_ok(orior_exact_multiply(&left->whole, &right->whole, &whole)) &&
           rational_settled(part, whole, result);
}

int exact_rational_quotient(const ExactRational *left, const ExactRational *right, ExactRational *result)
{
    OriorExactInteger part;
    OriorExactInteger whole;
    return rational_ok(orior_exact_multiply(&left->part, &right->whole, &part)) &&
           rational_ok(orior_exact_multiply(&left->whole, &right->part, &whole)) &&
           rational_settled(part, whole, result);
}

int exact_rational_order(const ExactRational *left, const ExactRational *right)
{
    ExactRational apart;
    // The difference passes the width only past half of it. The order of the doubles then stands for that of the values
    if (exact_rational_difference(left, right, &apart))
    {
        return apart.part.sign;
    }
    const double one = exact_rational_value(left);
    const double other = exact_rational_value(right);
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

unsigned int exact_integer_bits(const OriorExactInteger *value)
{
    unsigned int limb = (unsigned int)ORIOR_EXACT_LIMBS;
    while ((limb > 0u) && (value->limb[limb - 1u] == 0u))
    {
        limb -= 1u;
    }
    unsigned int bits = (limb == 0u) ? 0u : ((limb - 1u) * RATIONAL_LIMB_BITS);
    for (embed_u32 word = (limb == 0u) ? 0u : value->limb[limb - 1u]; word != 0u; word >>= 1u)
    {
        bits += 1u;
    }
    return bits;
}

double exact_ratio_value(const OriorExactInteger *part, const OriorExactInteger *whole)
{
    OriorExactInteger above = *part;
    OriorExactInteger below = *whole;
    OriorExactInteger quotient;
    OriorExactInteger rest;
    if ((part->sign == 0) || (whole->sign == 0))
    {
        return 0.0;
    }
    // A shift of one of the two gives a quotient of 63 bits or 64. A rest then sets the lowest bit, as it says which
    // way the value rounds
    const int shift =
        (int)(RATIONAL_QUOTIENT_BITS - 1u) + (int)exact_integer_bits(whole) - (int)exact_integer_bits(part);
    const int ok = rational_ok((shift >= 0) ? orior_exact_shift_left(&above, (embed_u32)shift)
                                            : orior_exact_shift_left(&below, (embed_u32)-shift)) &&
                   rational_ok(orior_exact_divide(&above, &below, &quotient, &rest));
    if (!ok)
    {
        return 0.0;
    }
    const embed_u64 bits = ((embed_u64)quotient.limb[1] << RATIONAL_LIMB_BITS) | quotient.limb[0];
    // Explicit cast: the bits round to the nearest double
    return arith_ldexp((double)(bits | ((rest.sign != 0) ? 1ULL : 0ULL)), -shift);
}

double exact_rational_value(const ExactRational *value)
{
    OriorExactInteger size = value->part;
    size.sign = (size.sign < 0) ? 1 : size.sign;
    const double ratio = exact_ratio_value(&size, &value->whole);
    return (value->part.sign < 0) ? -ratio : ratio;
}

void exact_integer_put(VerbaLinea *line, const OriorExactInteger *value)
{
    embed_u64 parts[RATIONAL_PARTS];
    unsigned int count = 0u;
    OriorExactInteger left = *value;
    OriorExactInteger by;
    OriorExactInteger rest;
    left.sign = (left.sign < 0) ? 1 : left.sign;
    orior_exact_from_i64(RATIONAL_DIGITS_BY, &by);
    do
    {
        orior_exact_zero(&rest);
        if (!rational_ok(orior_exact_divide(&left, &by, &left, &rest)))
        {
            orior_exact_zero(&left);
        }
        parts[count] = ((embed_u64)rest.limb[1] << RATIONAL_LIMB_BITS) | rest.limb[0];
        count += 1u;
    } while ((left.sign != 0) && (count < RATIONAL_PARTS));
    if (value->sign < 0)
    {
        mmgr_line_ch(line, '-');
    }
    mmgr_line_decimal(line, parts[count - 1u], 1u);
    for (unsigned int at = count - 1u; at > 0u; at -= 1u)
    {
        mmgr_line_decimal(line, parts[at - 1u], RATIONAL_DIGITS);
    }
}

void exact_rational_put(VerbaLinea *line, const ExactRational *value)
{
    OriorExactInteger one;
    orior_exact_from_i64(1LL, &one);
    exact_integer_put(line, &value->part);
    if (!orior_exact_equal(&value->whole, &one))
    {
        mmgr_line_ch(line, '/');
        exact_integer_put(line, &value->whole);
    }
}

void exact_rational_cut_put(VerbaLinea *line, const ExactRational *value, unsigned int places)
{
    OriorExactInteger left = value->part;
    OriorExactInteger whole;
    OriorExactInteger rest;
    OriorExactInteger ten;
    left.sign = (left.sign < 0) ? 1 : left.sign;
    orior_exact_from_i64(10LL, &ten);
    if (!rational_ok(orior_exact_divide(&left, &value->whole, &whole, &rest)))
    {
        return;
    }
    mmgr_line_put(line, (value->part.sign < 0) ? "-" : "");
    exact_integer_put(line, &whole);
    mmgr_line_put(line, (places != 0u) ? "." : "");
    for (unsigned int place = 0u; place < places; place += 1u)
    {
        if (!rational_ok(orior_exact_multiply(&rest, &ten, &left)) ||
            !rational_ok(orior_exact_divide(&left, &value->whole, &whole, &rest)))
        {
            return;
        }
        // Explicit cast of a digit
        mmgr_line_ch(line, (char)('0' + (int)whole.limb[0]));
    }
}
