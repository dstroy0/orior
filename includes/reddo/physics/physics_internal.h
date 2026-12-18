// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_internal.h: the integer math that the motion, the ragdoll and the body share. The whole root takes the root
// of the double as its first guess, and one correction down and one up make it exact. The inverse takes the quotient
// of the doubles and corrects it the same way. The sine is a series in 2.30. Thus each target gives the same values
#ifndef PHYSICS_INTERNAL_H
#define PHYSICS_INTERNAL_H
#include "../../arith/arith.h"
#include "physics.h"

// The whole root of `square`, the largest value whose square is at most `square`. A square below 2 to the power 62
// converts to a double whose root is within 1 of the whole root
static inline embed_u64 physics_root(embed_u64 square)
{
    embed_u64 root = (embed_u64)arith_root((double)square);
    root -= (embed_u64)((root * root) > square);
    root += (embed_u64)(((root + 1ULL) * (root + 1ULL)) <= square);
    return root;
}

// the most of a value of 32 bits with a sign
#define PHYSICS_WORD_MOST 2147483647LL
// one in 8.24 times one in 16.16, the numerator of an inverse
#define PHYSICS_INVERSE_NUMERATOR (1LL << (PHYSICS_INVERSE_SHIFT + 16))
// 2^48 / (2 pi) in 2.30, the whole turns of an angle in 2.30, over 2^48
#define PHYSICS_TURNS_OF_FINE 41722LL
// 2 pi in 2.30
#define PHYSICS_TURN_FINE 6746518852LL

// The inverse of `value` in 16.16, in 8.24, rounded down. The quotient of the doubles is the first guess. One
// correction down and one up make it exact, as physics_root does. A value at or below 0 gives 0. A value below 1/128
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
// sine to the power 11 then gives it within 1 of 2.30. An angle must stay inside 2 to the power 47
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

#endif
