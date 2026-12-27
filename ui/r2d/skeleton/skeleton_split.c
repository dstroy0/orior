// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_split.c: the number of bones that the pane of Split shows and takes
#include "skeleton_split.h"

#include "../../../includes/base/arith/arith.h"

// the least length that has a hundredth after the round
#define SPLIT_LENGTH 0.005f

int r2d_skeleton_split_picked(const R2dSkeletonSplitCfg *args)
{
    int long_enough = 0;
    for (unsigned int at = 0u; (args->lead != REDDO2D_NONE) && (at < args->facts); at += 1u)
    {
        const int picked =
            (args->picks_read != EMBED_NULL) && (((args->picks_read[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
        const int takes = (at == args->lead) || picked;
        // a truth is 1 or 0
        args->picks_out[at / 64u] |= (unsigned long long)takes << (at % 64u);
        long_enough = long_enough || (takes && (args->facts_read[at].length >= SPLIT_LENGTH));
    }
    return long_enough;
}

unsigned int r2d_skeleton_split_count(const R2dSkeletonSplitCfg *args)
{
    return (args->pane->count < args->pane->most) ? args->pane->count : args->pane->most;
}

float r2d_skeleton_split_share(const R2dSkeletonSplitCfg *args)
{
    const unsigned int most = args->pane->most;
    const unsigned int count = r2d_skeleton_split_count(args);
    const int slides = (most > R2D_SKELETON_SPLIT_LEAST) && (count >= R2D_SKELETON_SPLIT_LEAST);
    // the numbers are REDDO2D_SPLITS at most
    return slides ? ((float)(count - R2D_SKELETON_SPLIT_LEAST) / (float)(most - R2D_SKELETON_SPLIT_LEAST)) : 0.0f;
}

unsigned int r2d_skeleton_split_at(const R2dSkeletonSplitCfg *args)
{
    const unsigned int most = args->pane->most;
    const unsigned int span = (most > R2D_SKELETON_SPLIT_LEAST) ? (most - R2D_SKELETON_SPLIT_LEAST) : 0u;
    // the share goes from 0 to 1, and the number is REDDO2D_SPLITS at most
    return R2D_SKELETON_SPLIT_LEAST +
           (unsigned int)arith_round_f32(arith_clamp_f32(args->share, 0.0f, 1.0f) * (float)span);
}

unsigned int r2d_skeleton_split_kept(const R2dSkeletonSplitCfg *args)
{
    const unsigned int most =
        (args->pane->most > R2D_SKELETON_SPLIT_LEAST) ? args->pane->most : R2D_SKELETON_SPLIT_LEAST;
    // the number is `most` at most, inside an unsigned int
    const unsigned int count = (args->asked < (unsigned long long)most) ? (unsigned int)args->asked : most;
    return (count > R2D_SKELETON_SPLIT_LEAST) ? count : R2D_SKELETON_SPLIT_LEAST;
}

unsigned int r2d_skeleton_split_stepped(const R2dSkeletonSplitCfg *args)
{
    const unsigned int count = r2d_skeleton_split_count(args);
    const unsigned int less = (count > R2D_SKELETON_SPLIT_LEAST) ? (count - 1u) : R2D_SKELETON_SPLIT_LEAST;
    const unsigned int more = (count < args->pane->most) ? (count + 1u) : count;
    return args->up ? more : less;
}
