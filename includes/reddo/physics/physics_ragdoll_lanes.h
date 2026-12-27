// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_lanes.h: the vectors of PHYSICS_LANES lanes that the ragdoll step and the reaches share, and the
// math on them. Each lane takes the operators of C that the scalar form takes, in the same order. A compare gives a
// lane of all ones or of 0, and a select takes the bits of one side through it. The whole root takes the root of the
// double in each lane, then one correction down and one up, the value of arith_root_whole
#ifndef PHYSICS_RAGDOLL_LANES_H
#define PHYSICS_RAGDOLL_LANES_H
#include "physics_ragdoll_internal.h"

#if RAGDOLL_VECTOR
#include "memoria_operor/memoria_operor.h"

// eight values of 32 bits with a sign, and eight of 64 bits with a sign and without
typedef embed_i32 RagdollWords EMBED_VECTOR(32);
typedef embed_i64 RagdollWides EMBED_VECTOR(64);
typedef embed_u64 RagdollRoots EMBED_VECTOR(64);
typedef double RagdollDoubles EMBED_VECTOR(64);

// the lanes of the table `table` from the point `at`
static inline RagdollWords lanes_loaded(const embed_i32 *table, unsigned int at)
{
    RagdollWords lanes = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &lanes, .src = &table[at], .bytes = EMBED_SIZEOF(lanes));
    return lanes;
}

// the lanes `lanes` put back in the table `table` from the point `at`
static inline void lanes_stored(embed_i32 *table, unsigned int at, RagdollWords lanes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &table[at], .src = &lanes, .bytes = EMBED_SIZEOF(lanes));
}

// The lanes of the table `table` at the points `points`. Each lane reads its own point, and that read is the step of
// the gather itself
static inline RagdollWords lanes_gathered(const embed_i32 *table, const unsigned char *points)
{
    RagdollWords lanes = {0};
    for (unsigned int lane = 0u; lane < PHYSICS_LANES; lane += 1u)
    {
        lanes[lane] = table[points[lane]];
    }
    return lanes;
}

// each lane of `value` widened to 64 bits
static inline RagdollWides lanes_wide(RagdollWords value)
{
    return __builtin_convertvector(value, RagdollWides);
}

// the share `share` of each lane of `value`, rounded toward 0, as ragdoll_share gives it
static inline RagdollWords lanes_share(RagdollWords value, RagdollWords share)
{
    const RagdollWides product = lanes_wide(value) * lanes_wide(share);
    return __builtin_convertvector(product / (embed_i64)PHYSICS_ONE, RagdollWords);
}

// the value `value` in each lane
static inline RagdollWides lanes_splat(embed_i64 value)
{
    const RagdollWides lanes = {0};
    return lanes + value;
}

// each lane of `one` where the lane of `mask` is all ones, else the lane of `other`
static inline RagdollWides lanes_select(RagdollWides mask, RagdollWides one, RagdollWides other)
{
    return (one & mask) | (other & ~mask);
}

// the whole root of each lane of `square`, each below 2 to the power 62, as arith_root_whole gives it
static inline RagdollRoots lanes_root(RagdollRoots square)
{
    RagdollRoots root = __builtin_convertvector(
        __builtin_elementwise_sqrt(__builtin_convertvector(square, RagdollDoubles)), RagdollRoots);
    // a compare gives all ones in a lane where it holds, and the mask with 1 is then 1
    root -= (RagdollRoots)((root * root) > square) & 1ULL;
    root += (RagdollRoots)(((root + 1ULL) * (root + 1ULL)) <= square) & 1ULL;
    return root;
}

// each lane of `one` where the lane of `mask` is all ones, else the lane of `other`, in lanes of 32 bits
static inline RagdollWords lanes_pick(RagdollWords mask, RagdollWords one, RagdollWords other)
{
    return (one & mask) | (other & ~mask);
}

// the size of each lane of `value`, as ragdoll_size gives it
static inline RagdollWords lanes_size(RagdollWords value)
{
    // a compare gives all ones in a lane where it holds
    return lanes_pick(value < 0, -value, value);
}

// each lane of `value` kept inside the lane of `most` either way, as ragdoll_clamped gives it
static inline RagdollWords lanes_clamped(RagdollWords value, RagdollWords most)
{
    // a compare gives all ones in a lane where it holds
    const RagdollWords low = lanes_pick(value < -most, -most, value);
    return lanes_pick(low > most, most, low);
}

// the whole root of each lane of `square`, each at least 0 and below 2 to the power 62, with a sign
static inline RagdollWides lanes_length(RagdollWides square)
{
    // a lane at least 0 holds its bits without a sign, and a root below 2 to the power 31 holds them with one
    return (RagdollWides)lanes_root((RagdollRoots)square);
}
#endif

#endif
