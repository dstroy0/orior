// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_internal.h: the whole root that the motion and the ragdoll share. The root of the double is the first guess,
// and one correction down and one up make it exact. Thus each target gives the same root
#ifndef PHYSICS_INTERNAL_H
#define PHYSICS_INTERNAL_H
#include "../arith/arith.h"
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

#endif
