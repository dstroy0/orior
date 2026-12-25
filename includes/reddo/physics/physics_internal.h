// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_internal.h: the integer math that the motion, the ragdoll and the body share. The whole root is
// arith_root_whole. The inverse takes the quotient of the doubles as its first guess, and one correction down and one
// up make it exact.
//
// The sine is a series in 2.30. A wide product takes 128 bits, and the unit of a line keeps the bits
// of a short line. Three cross products find whether a way lies inside a turn. Each value is whole, and thus each
// target gives the same
#ifndef PHYSICS_INTERNAL_H
#define PHYSICS_INTERNAL_H
#include "../../base/arith/arith.h"
#include "physics.h"

// the most of a value of 32 bits with a sign
#define PHYSICS_WORD_MOST 2147483647LL
// one in 8.24 times one in 16.16, the numerator of an inverse
#define PHYSICS_INVERSE_NUMERATOR (1LL << (PHYSICS_INVERSE_SHIFT + 16))
// 2^48 / (2 pi) in 2.30, the whole turns of an angle in 2.30, over 2^48
#define PHYSICS_TURNS_OF_FINE 41722LL
// 2 pi in 2.30
#define PHYSICS_TURN_FINE 6746518852LL
// the low 32 bits of a word of 64 bits
#define PHYSICS_LOW_MASK 0xffffffffULL

// The inverse of `value` in 16.16, in 8.24, rounded down. The quotient of the doubles is the first guess. One
// correction down and one up make it exact. A value at or below 0 gives 0. A value below 1/128
// gives the most of 32 bits. A value must stay below 2 to the power 62
static inline embed_i32 physics_inverse(embed_i64 value)
{
    const embed_i64 some = (embed_i64)(value > 0);
    const embed_u64 divisor = (embed_u64)((value * some) + (1 - some));
    const embed_u64 numerator = (embed_u64)PHYSICS_INVERSE_NUMERATOR;
    // a quotient of 2^40 by a divisor of at least 1 fits 41 bits, and the double holds it within 1
    embed_u64 inverse = (embed_u64)((double)numerator / (double)divisor);
    // an inverse near 2^40 / divisor times the divisor stays near 2^40 plus the divisor, below 2 to the power 63
    inverse -= (embed_u64)((inverse * divisor) > numerator);
    inverse += (embed_u64)(((inverse + 1ULL) * divisor) <= numerator);
    const embed_u64 most = (embed_u64)PHYSICS_WORD_MOST;
    // the inverse is kept inside the most of 32 bits with a sign, and so the cast keeps it
    return (embed_i32)(((inverse < most) ? inverse : most) * (embed_u64)some);
}

// The sine of `angle` radians in 2.30, in 2.30. The angle first goes near the inside of pi either way by the nearest
// whole turns. The turns come from a product with the inverse of a turn, and so they can be one off near a half turn.
// The angle then stays inside 3 pi / 2, and a side past pi / 2 folds back by the mirror of the sine. The series of the
// sine to the power 11 then gives it within 61 parts of 2^30, and the most is near a quarter turn. An angle must stay
// inside 2 to the power 47
static inline embed_i64 physics_sine_fine(embed_i64 angle)
{
    // an angle below 2^47 times the inverse of a turn below 2^16 fits 63 bits
    const embed_i64 scaled = (angle * PHYSICS_TURNS_OF_FINE) + (1LL << 47);
    const embed_i64 below = (embed_i64)(scaled < 0);
    // a floor of the quotient: a value below 0 takes the divisor less 1 off first
    const embed_i64 turns = (scaled - (below * ((1LL << 48) - 1LL))) / (1LL << 48);
    // the whole turns fit 15 bits, and times 2 pi they fit 48 bits
    const embed_i64 inside = angle - (turns * PHYSICS_TURN_FINE);
    const embed_i64 high = PHYSICS_PI_FINE - inside;
    const embed_i64 low = -PHYSICS_PI_FINE - inside;
    const embed_i64 x = (inside > PHYSICS_HALF_PI_FINE) ? high : ((inside < -PHYSICS_HALF_PI_FINE) ? low : inside);
    const embed_i64 fine = 1LL << PHYSICS_FINE_SHIFT;
    // x is inside pi / 2 and a little more, below 2^31, and its square fits 62 bits
    const embed_i64 square = (x * x) / fine;
    // each term stays between 0 and 1 in 2.30, and the square below 2.5, and so each product fits 62 bits
    embed_i64 term = fine - (square / 110);
    term = fine - (((square * term) / fine) / 72);
    term = fine - (((square * term) / fine) / 42);
    term = fine - (((square * term) / fine) / 20);
    term = fine - (((square * term) / fine) / 6);
    return (x * term) / fine;
}

// the sine of `angle` radians in 16.16, in 2.30. An angle must stay inside 2 to the power 33
static inline embed_i64 physics_sine(embed_i64 angle)
{
    // an angle below 2^33 in 2.30 fits 47 bits
    return physics_sine_fine(angle * (1LL << (PHYSICS_FINE_SHIFT - 16)));
}

// the cosine of `angle` radians in 16.16, in 2.30: the sine a quarter turn on, the quarter in 2.30
static inline embed_i64 physics_cosine(embed_i64 angle)
{
    // an angle below 2^33 in 2.30 fits 47 bits, and a quarter turn more stays inside 2^47
    return physics_sine_fine((angle * (1LL << (PHYSICS_FINE_SHIFT - 16))) + PHYSICS_HALF_PI_FINE);
}

// 1 where the compiler has a whole number of 128 bits, else 0
#ifdef __SIZEOF_INT128__
#define PHYSICS_HAS_WIDE 1
#else
#define PHYSICS_HAS_WIDE 0
#endif

// The product of `one` and `other` over 2 to the power `shift`, toward 0. The product takes 128 bits in four parts, and
// thus no product of two values wraps. `shift` is from 1 to 63, and the answer must fit 63 bits. It is the form for a
// compiler with no whole number of 128 bits, and the reference that the check holds physics_scaled to
static inline embed_i64 physics_scaled_parts(embed_i64 one, embed_i64 other, unsigned int shift)
{
    const embed_u64 negative = (embed_u64)((one < 0) != (other < 0));
    // a magnitude of a value of 64 bits fits a word without a sign
    const embed_u64 left = (one < 0) ? (0ULL - (embed_u64)one) : (embed_u64)one;
    const embed_u64 right = (other < 0) ? (0ULL - (embed_u64)other) : (embed_u64)other;
    const embed_u64 low_part = (left & PHYSICS_LOW_MASK) * (right & PHYSICS_LOW_MASK);
    // a product of two values of 32 bits plus a value of 32 bits fits 64 bits
    const embed_u64 first = ((left >> 32u) * (right & PHYSICS_LOW_MASK)) + (low_part >> 32u);
    const embed_u64 second = ((left & PHYSICS_LOW_MASK) * (right >> 32u)) + (first & PHYSICS_LOW_MASK);
    const embed_u64 high = ((left >> 32u) * (right >> 32u)) + (first >> 32u) + (second >> 32u);
    const embed_u64 low = (second << 32u) | (low_part & PHYSICS_LOW_MASK);
    const embed_u64 whole = (high << (64u - shift)) | (low >> shift);
    // the two forms of a word hold the same bits, and the sign goes back by the complement
    return (embed_i64)((whole ^ (0ULL - negative)) + negative);
}

// the product of physics_scaled_parts in the fastest form that the compiler has. Each form gives the same values
static inline embed_i64 physics_scaled(embed_i64 one, embed_i64 other, unsigned int shift)
{
#if PHYSICS_HAS_WIDE
    __extension__ typedef __int128 PhysicsWide;
    const PhysicsWide product = (PhysicsWide)one * other;
    // a shift goes down, and a product below 0 thus takes the bits below the shift with it to go toward 0. The answer
    // fits 63 bits
    const PhysicsWide below = (product < 0) ? (((PhysicsWide)1 << shift) - 1) : 0;
    return (embed_i64)((product + below) >> shift);
#else
    return physics_scaled_parts(one, other, shift);
#endif
}

// The length in 16.16 of the line `across`, `down` in 16.16, and its unit in 2.30 into `unit`. The line first grows to
// the most bits that its squares allow, and thus a short line keeps the bits of its unit. Each side is inside 2^31. A
// line of no length gives 0 and a unit of 0
static inline embed_i64 physics_unit(embed_i64 across, embed_i64 down, embed_i64 *unit)
{
    const embed_i64 side_x = (across < 0) ? -across : across;
    const embed_i64 side_y = (down < 0) ? -down : down;
    const embed_i64 most = (side_x > side_y) ? side_x : side_y;
    unsigned int up = 0u;
    // a side that grows is below 2^30, and thus its product with 2^16 more fits 47 bits
    for (unsigned int part = 16u; part != 0u; part /= 2u)
    {
        up += ((most * (1LL << (up + part))) < (1LL << 30u)) ? part : 0u;
    }
    const embed_i64 wide_x = across * (1LL << up);
    const embed_i64 wide_y = down * (1LL << up);
    // each square is at most 2^62, their sum fits a word without a sign, and its root fits 32 bits
    const embed_u64 squares = (embed_u64)(wide_x * wide_x) + (embed_u64)(wide_y * wide_y);
    const embed_i64 length = (embed_i64)arith_root_whole(squares);
    const embed_i64 divisor = length + (embed_i64)(length == 0);
    unit[0] = (wide_x * (1LL << PHYSICS_FINE_SHIFT)) / divisor;
    unit[1] = (wide_y * (1LL << PHYSICS_FINE_SHIFT)) / divisor;
    return length / (1LL << up);
}

// 1 where the way `x`, `y` lies inside the clockwise turn on the screen from the way `from_x`, `from_y` to the way
// `to_x`, `to_y`, else 0. A way along one of the two is not inside. Two that go the same way have a whole turn between
// them. Each side is inside 2^31, and no way has a length of 0
static inline unsigned int physics_between(embed_i64 from_x, embed_i64 from_y, embed_i64 to_x, embed_i64 to_y,
                                           embed_i64 x, embed_i64 y)
{
    // each product is below 2^62, and each sum of two fits 63 bits
    const embed_i64 turn = (from_x * to_y) - (from_y * to_x);
    const embed_i64 past = (from_x * y) - (from_y * x);
    const embed_i64 left = (x * to_y) - (y * to_x);
    if ((turn == 0) && (((from_x * to_x) + (from_y * to_y)) > 0))
    {
        return (unsigned int)((past != 0) || (((from_x * x) + (from_y * y)) < 0));
    }
    // a turn past a half one leaves out the turn from the end back to the start
    return (turn >= 0) ? (unsigned int)((past > 0) && (left > 0)) : (unsigned int)((past > 0) || (left > 0));
}

#endif
