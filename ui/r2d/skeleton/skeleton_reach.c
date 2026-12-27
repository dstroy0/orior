// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_reach.c: the bone and the tip of a bone that a place in the viewport reaches
#include "skeleton_reach.h"

#include "../../../includes/base/arith/arith.h"

// 1 where the set `bits` has the bone `at`, 0 where it is EMBED_NULL
static int reach_held(const unsigned long long *bits, unsigned int at)
{
    return (bits != EMBED_NULL) && (((bits[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
}

unsigned int r2d_skeleton_reach_bone(const R2dSkeletonReachCfg *args)
{
    float nearest = args->grip * args->grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &args->bones_read[at];
        // a bone with Select off gives way to what is behind it
        const int selects = (at >= args->facts) || args->facts_read[at].selects;
        // the place of the press along the bone, from 0 at its origin to 1 at its tip
        const float across = bone->x1 - bone->x0;
        const float down = bone->y1 - bone->y0;
        const float along = (across * across) + (down * down);
        const float reach = ((args->x - bone->x0) * across) + ((args->y - bone->y0) * down);
        const float share = arith_clamp_f32(reach / arith_max_f32(along, 1.0f), 0.0f, 1.0f);
        const float off_x = args->x - (bone->x0 + (share * across));
        const float off_y = args->y - (bone->y0 + (share * down));
        const float far = (off_x * off_x) + (off_y * off_y);
        const int nearer = reach_held(args->viewed_read, at) && selects && (far <= nearest);
        nearest = nearer ? far : nearest;
        found = nearer ? at : found;
    }
    return found;
}

unsigned int r2d_skeleton_reach_tip(const R2dSkeletonReachCfg *args)
{
    const float reach = args->grip * args->grip;
    float nearest = reach;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &args->bones_read[at];
        const float across = args->x - bone->x1;
        const float down = args->y - bone->y1;
        const float far = (across * across) + (down * down);
        const float long_x = bone->x1 - bone->x0;
        const float long_y = bone->y1 - bone->y0;
        const int picked = reach_held(args->picks_read, at) || ((unsigned long long)args->lines_read[at] == args->line);
        const int nearer = picked && reach_held(args->viewed_read, at) && (far <= nearest) &&
                           (((long_x * long_x) + (long_y * long_y)) > reach);
        nearest = nearer ? far : nearest;
        found = nearer ? at : found;
    }
    return found;
}
