// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank_mass.h: the masses of the sift and of the graph stage. A mass is a two's complement integer of `limbs` limbs
// of 32 bits, the lowest limb first. A stage takes its count of limbs from the bound program's two range fields: the
// limbs of the wider field, and one limb more. A sum or a product of a stage adds fewer than 32 bits to its widest
// operand, and so no value goes past its limbs. The count has no bound of its own, and a cell at the count holds each
// mass. The shape is that of cycle_record_arithmetic.h, on the host and on the device
#ifndef CASMI_RANK_MASS_H
#define CASMI_RANK_MASS_H

#include "rank_internal.h"

// The least count of limbs of a mass. A mass of 64 bits times a count of 64 bits is 128 bits. A sum of such products
// over the elements of a formula adds fewer than 32 bits, and the sign takes one bit more
#define RANK_MASS_LIMBS_LEAST 5u

// Each count of limbs here has its own kernel of masses. Its loops of limbs unroll, and its masses stay in registers.
// A count past these takes the kernel of a count read at run time. X_(n) names count n
#define RANK_MASS_WIDTHS(X_) X_(5) X_(6) X_(7) X_(8) X_(9) X_(10) X_(11) X_(12) X_(13) X_(14) X_(15) X_(16)
#define RANK_MASS_WIDTH_MOST 16u

// limb `at` of a mass of `limbs` limbs, and the fill of its sign past its top limb
EMBED_HOST_DEVICE static inline unsigned int rank_mass_limb(const unsigned int *value, unsigned int limbs,
                                                            unsigned int at)
{
    const unsigned int fill = ((value[limbs - 1u] >> 31u) != 0u) ? 0xFFFFFFFFu : 0u;
    return (at < limbs) ? value[at] : fill;
}

// a signed 64-bit value as a mass
EMBED_HOST_DEVICE static inline void rank_mass_of(long long value, unsigned int *out, unsigned int limbs)
{
    // Explicit cast reads the two's complement of the value as 64 bits
    const unsigned long long bits = (unsigned long long)value;
    const unsigned int fill = (value < 0LL) ? 0xFFFFFFFFu : 0u;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        out[at] = (at == 0u) ? (unsigned int)(bits & 0xFFFFFFFFULL) : ((at == 1u) ? (unsigned int)(bits >> 32u) : fill);
    }
}

EMBED_HOST_DEVICE static inline void rank_mass_copy(const unsigned int *value, unsigned int *out, unsigned int limbs)
{
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        out[at] = value[at];
    }
}

// left + right into out. Out can be the same as left or as right
EMBED_HOST_DEVICE static inline void rank_mass_sum(const unsigned int *left, const unsigned int *right,
                                                   unsigned int *out, unsigned int limbs)
{
    unsigned long long carry = 0ULL;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        const unsigned long long total = (unsigned long long)left[at] + (unsigned long long)right[at] + carry;
        out[at] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
}

// left - right into out. Out can be the same as left or as right
EMBED_HOST_DEVICE static inline void rank_mass_difference(const unsigned int *left, const unsigned int *right,
                                                          unsigned int *out, unsigned int limbs)
{
    unsigned long long borrow = 0ULL;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        const unsigned long long total =
            (1ULL << 32u) + (unsigned long long)left[at] - (unsigned long long)right[at] - borrow;
        out[at] = (unsigned int)(total & 0xFFFFFFFFULL);
        borrow = (total < (1ULL << 32u)) ? 1ULL : 0ULL;
    }
}

// 0 - value into out. Out can be value
EMBED_HOST_DEVICE static inline void rank_mass_negated(const unsigned int *value, unsigned int *out, unsigned int limbs)
{
    unsigned long long carry = 1ULL;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        const unsigned long long total = (unsigned long long)(~value[at]) + carry;
        out[at] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
}

// value times a signed 64-bit factor into out. Out is not value. The product of the two's complement over the limbs
// is the signed product, because that product goes inside the limbs
EMBED_HOST_DEVICE static inline void rank_mass_times(const unsigned int *value, long long factor, unsigned int *out,
                                                     unsigned int limbs)
{
    // Explicit cast reads the two's complement of the factor as 64 bits
    const unsigned long long bits = (unsigned long long)factor;
    const unsigned long long low = bits & 0xFFFFFFFFULL;
    const unsigned long long high = bits >> 32u;
    // value times the low half, then value times the high half one limb up. Each limb's total is below 2^64
    unsigned long long carry = 0ULL;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        const unsigned long long total = ((unsigned long long)value[at] * low) + carry;
        out[at] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
    carry = 0ULL;
    for (unsigned int at = 1u; at < limbs; at += 1u)
    {
        const unsigned long long total =
            (unsigned long long)out[at] + ((unsigned long long)value[at - 1u] * high) + carry;
        out[at] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
    // the factor's sign: the low 64 bits read the factor as unsigned, and a negative factor took 2^64 too many
    if (factor < 0LL)
    {
        unsigned long long borrow = 0ULL;
        for (unsigned int at = 2u; at < limbs; at += 1u)
        {
            const unsigned long long total =
                (1ULL << 32u) + (unsigned long long)out[at] - (unsigned long long)value[at - 2u] - borrow;
            out[at] = (unsigned int)(total & 0xFFFFFFFFULL);
            borrow = (total < (1ULL << 32u)) ? 1ULL : 0ULL;
        }
    }
}

// -1, 0 or 1 as left is below, equal to or above right, both signed
EMBED_HOST_DEVICE static inline int rank_mass_compare(const unsigned int *left, const unsigned int *right,
                                                      unsigned int limbs)
{
    const unsigned int top = limbs - 1u;
    const int left_negative = (left[top] >> 31u) != 0u;
    const int right_negative = (right[top] >> 31u) != 0u;
    if (left_negative != right_negative)
    {
        return left_negative ? -1 : 1;
    }
    unsigned int at = limbs;
    while (at > 0u)
    {
        at -= 1u;
        if (left[at] != right[at])
        {
            return (left[at] < right[at]) ? -1 : 1;
        }
    }
    return 0;
}

EMBED_HOST_DEVICE static inline int rank_mass_negative(const unsigned int *value, unsigned int limbs)
{
    return (value[limbs - 1u] >> 31u) != 0u;
}

// the larger of two masses into out. Out can be either
EMBED_HOST_DEVICE static inline void rank_mass_larger(const unsigned int *one, const unsigned int *other,
                                                      unsigned int *out, unsigned int limbs)
{
    const unsigned int *const kept = (rank_mass_compare(one, other, limbs) >= 0) ? one : other;
    if (kept != out)
    {
        rank_mass_copy(kept, out, limbs);
    }
}

// the smaller of two masses into out. Out can be either
EMBED_HOST_DEVICE static inline void rank_mass_smaller(const unsigned int *one, const unsigned int *other,
                                                       unsigned int *out, unsigned int limbs)
{
    const unsigned int *const kept = (rank_mass_compare(one, other, limbs) <= 0) ? one : other;
    if (kept != out)
    {
        rank_mass_copy(kept, out, limbs);
    }
}

// A field of a record, two's complement, as a mass. The field is at most 32 bits narrower than the mass
EMBED_HOST_DEVICE static inline void rank_mass_field(const unsigned int *record, unsigned int record_limbs,
                                                     RankField field, unsigned int *out, unsigned int limbs)
{
    const unsigned int top = field.offset + field.bits - 1u;
    const unsigned int fill = (((record[top / 32u] >> (top % 32u)) & 1u) != 0u) ? 0xFFFFFFFFu : 0u;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        const unsigned int bit = field.offset + (32u * at);
        const unsigned int word = bit / 32u;
        const unsigned int shift = bit % 32u;
        unsigned int gathered = (word < record_limbs) ? (record[word] >> shift) : 0u;
        if ((shift != 0u) && ((word + 1u) < record_limbs))
        {
            gathered |= record[word + 1u] << (32u - shift);
        }
        const unsigned int left = ((32u * at) < field.bits) ? (field.bits - (32u * at)) : 0u;
        const unsigned int kept = (left >= 32u) ? 0xFFFFFFFFu : ((1u << left) - 1u);
        out[at] = (gathered & kept) | (fill & ~kept);
    }
}

// 1 where the mass fits a signed 64-bit value, and the value into *out
EMBED_HOST_DEVICE static inline int rank_mass_small(const unsigned int *value, unsigned int limbs, long long *out)
{
    const unsigned int fill = ((value[1] >> 31u) != 0u) ? 0xFFFFFFFFu : 0u;
    int fits = 1;
    for (unsigned int at = 2u; at < limbs; at += 1u)
    {
        fits = fits && (value[at] == fill);
    }
    // Explicit cast reads the two low limbs as the two's complement of a 64-bit value
    *out = (long long)(((unsigned long long)value[1] << 32u) | value[0]);
    return fits;
}

// the count of limbs of a stage's masses: the wider of the two range fields, and one limb more
static inline unsigned int rank_mass_limbs(RankField least, RankField most)
{
    const unsigned int bits = (least.bits > most.bits) ? least.bits : most.bits;
    const unsigned int limbs = ((bits + 31u) / 32u) + 1u;
    return (limbs > RANK_MASS_LIMBS_LEAST) ? limbs : RANK_MASS_LIMBS_LEAST;
}

// value / divisor rounded down, or rounded up where `up` is 1, into out. The divisor is above 0 and below 2^63. The
// division takes the magnitude a bit at a time from the top, and the rest stays below the divisor
EMBED_HOST_DEVICE static inline void rank_mass_quotient(const unsigned int *value, long long divisor, int up,
                                                        unsigned int *out, unsigned int limbs)
{
    const int negative = rank_mass_negative(value, limbs);
    if (negative)
    {
        rank_mass_negated(value, out, limbs);
    }
    else
    {
        rank_mass_copy(value, out, limbs);
    }
    // Explicit cast reads the divisor, above 0, as unsigned
    const unsigned long long bottom = (unsigned long long)divisor;
    unsigned long long rest = 0ULL;
    unsigned int at = limbs;
    while (at > 0u)
    {
        at -= 1u;
        unsigned int limb = 0u;
        for (unsigned int bit = 32u; bit > 0u; bit -= 1u)
        {
            rest = (rest << 1u) | ((out[at] >> (bit - 1u)) & 1u);
            const int taken = rest >= bottom;
            rest -= taken ? bottom : 0ULL;
            limb |= (taken ? 1u : 0u) << (bit - 1u);
        }
        out[at] = limb;
    }
    if (negative)
    {
        rank_mass_negated(out, out, limbs);
    }
    // the quotient rounds toward 0. A rest above 0 moves it down for a negative value, and up for a positive value
    const int step = (rest != 0ULL) && (negative ? !up : up);
    unsigned int one[RANK_MASS_LIMBS_LEAST];
    rank_mass_of(negative ? -1LL : 1LL, one, RANK_MASS_LIMBS_LEAST);
    unsigned long long carry = 0ULL;
    for (unsigned int place = 0u; step && (place < limbs); place += 1u)
    {
        const unsigned int addend = (place < RANK_MASS_LIMBS_LEAST) ? one[place] : one[RANK_MASS_LIMBS_LEAST - 1u];
        const unsigned long long total = (unsigned long long)out[place] + addend + carry;
        out[place] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
}

// An exact integer as a mass. The integer fits the limbs
static inline void rank_mass_exact(const OriorExactInteger *value, unsigned int *out, unsigned int limbs)
{
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        out[at] = (at < ORIOR_EXACT_LIMBS) ? value->limb[at] : 0u;
    }
    if (value->sign < 0)
    {
        rank_mass_negated(out, out, limbs);
    }
}

#endif
