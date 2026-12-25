// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_glide.c: the speed of a pan, and the glide after its release (skeleton_glide.h)
#include "skeleton_glide.h"

#include "../../../includes/base/arith/arith.h"

// the milliseconds of the pan that its speed comes from
#define GLIDE_SPAN 40.0f
// the milliseconds that a pan can rest before its release and still glide
#define GLIDE_RESTS 50ULL
// the pixels of each millisecond that a pan must have for a glide
#define GLIDE_LEAST 0.4f
// the milliseconds that halve the speed of a glide, and the way that a speed of 1 goes in all, HALF / ln 2
#define GLIDE_HALF 50.0f
#define GLIDE_REACH (GLIDE_HALF * 1.4426950f)
// the milliseconds from a step to the next
#define GLIDE_STEP_MS 16ULL

void r2d_skeleton_glide_moved(const R2dSkeletonGlideCfg *args)
{
    R2dSkeletonGlide *const glide = args->glide;
    const int goes_on = (glide->last_ms != 0ULL) && (glide->begun_ms == 0ULL) && (glide->at == args->at) &&
                        (glide->zoom == args->zoom) && (args->now_ms >= glide->last_ms);
    if (!goes_on)
    {
        *glide = (R2dSkeletonGlide){.at = args->at,
                                    .zoom = args->zoom,
                                    .place = {args->x, args->y},
                                    .last_ms = args->now_ms,
                                    .stands = {args->x, args->y}};
        return;
    }
    glide->stands[0] = args->x;
    glide->stands[1] = args->y;
    // the speed of a move inside the same millisecond comes with the next one
    if (args->now_ms == glide->last_ms)
    {
        return;
    }
    // the time between two moves is short, and a float holds it whole
    const float passed = (float)(args->now_ms - glide->last_ms);
    const float share = arith_min_f32(passed / GLIDE_SPAN, 1.0f);
    const float place[2] = {args->x, args->y};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float speed = (place[axis] - glide->place[axis]) / passed;
        glide->speed[axis] += (speed - glide->speed[axis]) * share;
        glide->place[axis] = place[axis];
    }
    glide->last_ms = args->now_ms;
}

int r2d_skeleton_glide_begun(const R2dSkeletonGlideCfg *args)
{
    R2dSkeletonGlide *const glide = args->glide;
    const float across = glide->speed[0] * glide->zoom;
    const float down = glide->speed[1] * glide->zoom;
    const int fast = ((across * across) + (down * down)) >= (GLIDE_LEAST * GLIDE_LEAST);
    const int moves = (glide->last_ms != 0ULL) && ((args->now_ms - glide->last_ms) <= GLIDE_RESTS);
    if (!fast || !moves)
    {
        r2d_skeleton_glide_ended(args);
        return 0;
    }
    glide->begun_ms = args->now_ms;
    glide->due_ms = args->now_ms + GLIDE_STEP_MS;
    return 1;
}

int r2d_skeleton_glide_stepped(const R2dSkeletonGlideCfg *args)
{
    R2dSkeletonGlide *const glide = args->glide;
    if ((glide->begun_ms == 0ULL) || (args->now_ms < glide->due_ms))
    {
        return 0;
    }
    const unsigned long long since = args->now_ms - glide->begun_ms;
    // a step past the end of the glide takes the place of its end, and the time is then short
    const float passed = (float)((since < R2D_SKELETON_GLIDE_MS) ? since : R2D_SKELETON_GLIDE_MS);
    const float reach = GLIDE_REACH * (1.0f - arith_pow_f32(2.0f, -passed / GLIDE_HALF));
    args->place_out[0] = glide->stands[0] + (glide->speed[0] * reach);
    args->place_out[1] = glide->stands[1] + (glide->speed[1] * reach);
    glide->due_ms = args->now_ms + GLIDE_STEP_MS;
    if (since >= R2D_SKELETON_GLIDE_MS)
    {
        r2d_skeleton_glide_ended(args);
    }
    return 1;
}

unsigned long long r2d_skeleton_glide_deadline(const R2dSkeletonGlideCfg *args)
{
    return (args->glide_read->begun_ms != 0ULL) ? args->glide_read->due_ms : 0ULL;
}

void r2d_skeleton_glide_ended(const R2dSkeletonGlideCfg *args)
{
    *args->glide = (R2dSkeletonGlide){.last_ms = 0ULL};
}
