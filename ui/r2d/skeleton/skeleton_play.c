// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_play.c: the rules of the play of an animation
#include "skeleton_play.h"

#include "../../../includes/base/arith/arith.h"

unsigned long long r2d_skeleton_play_duration(const R2dSkeletonPlayCfg *args)
{
    const unsigned long long slowed = (args->duration_ms * 100ULL) / (unsigned long long)args->speed;
    return (slowed != 0ULL) ? slowed : 1ULL;
}

R2dSkeletonPlayPlace r2d_skeleton_play_stepped(const R2dSkeletonPlayCfg *args)
{
    const unsigned int low = args->ranged ? args->low : 0u;
    const unsigned int high = args->ranged ? args->high : (args->frames - 1u);
    const int forward = args->way > 0;
    const unsigned int beyond = args->loop ? high : args->most;
    const unsigned int end = forward ? beyond : low;
    const unsigned int round = forward ? low : high;
    const unsigned int back = args->between ? 0u : 1u;
    const int at_end = forward ? (args->at >= end) : ((args->at <= end) && (back != 0u));
    const int outside = args->ranged && ((args->at < low) || (args->at > high));
    const unsigned int next = forward ? (args->at + 1u) : (args->at - back);
    return (R2dSkeletonPlayPlace){.at = (at_end || outside) ? (args->loop ? round : end) : next,
                                  .stops = at_end && !args->loop};
}

float r2d_skeleton_play_part(const R2dSkeletonPlayCfg *args)
{
    const unsigned long long left = (args->due_ms > args->now_ms) ? (args->due_ms - args->now_ms) : 0ULL;
    // the milliseconds of a frame are far inside a float
    const float part = 1.0f - arith_min_f32((float)left / (float)args->whole_ms, 1.0f);
    const int last = args->loop && ((args->at + 1u) >= args->frames);
    const int ends = (args->way > 0) ? last : (args->at == 0u);
    return ends ? 0.0f : (part * (float)args->way);
}

unsigned long long r2d_skeleton_play_due(const R2dSkeletonPlayCfg *args)
{
    const unsigned long long next = args->due_ms + args->whole_ms;
    return (next > args->now_ms) ? next : (args->now_ms + args->whole_ms);
}

unsigned long long r2d_skeleton_play_soonest(const R2dSkeletonPlayCfg *args)
{
    unsigned long long soonest = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned long long own = args->times_read[at];
        soonest = ((own != 0ULL) && ((soonest == 0ULL) || (own < soonest))) ? own : soonest;
    }
    return soonest;
}
