// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_glide_test.c: the check of Pan momentum. A fast pan glides on in its direction, slower with each step, and
// stops. A slow pan and a pan that rested stay where they are
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_glide.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static R2dSkeletonGlide s_glide;

// a pan of 10 moves, 10 milliseconds apart, each `step` units to the right at the zoom 2. The time of its last move
static unsigned long long panned(float step)
{
    EMBED_CALL(r2d_skeleton_glide.ended, R2dSkeletonGlideCfg, .glide = &s_glide);
    unsigned long long now = 1000ULL;
    float x = 0.0f;
    for (unsigned int move = 0u; move < 10u; move += 1u)
    {
        now += 10ULL;
        x += step;
        EMBED_CALL(r2d_skeleton_glide.moved, R2dSkeletonGlideCfg, .glide = &s_glide, .zoom = 2.0f, .x = x, .y = 5.0f,
                   .now_ms = now);
    }
    return now;
}

static int begun(unsigned long long now)
{
    return EMBED_CALL(r2d_skeleton_glide.begun, R2dSkeletonGlideCfg, .glide = &s_glide, .now_ms = now);
}

static unsigned long long deadline(void)
{
    return EMBED_CALL(r2d_skeleton_glide.deadline, R2dSkeletonGlideCfg, .glide_read = &s_glide);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    cli_check(!begun(5ULL) && (deadline() == 0ULL), "no pan has no glide");
    const unsigned long long slow = panned(1.0f);
    cli_check(!begun(slow) && (deadline() == 0ULL), "a slow pan ends at its release");
    const unsigned long long rested = panned(10.0f);
    cli_check(!begun(rested + 200ULL), "a pan that rested before its release has no glide");
    const unsigned long long now = panned(10.0f);
    cli_check(begun(now) && (deadline() > now), "a fast pan glides after its release");
    float place[2] = {0.0f, 0.0f};
    cli_check(!EMBED_CALL(r2d_skeleton_glide.stepped, R2dSkeletonGlideCfg, .glide = &s_glide, .now_ms = now,
                          .place_out = place),
              "a glide waits for its next step");
    float last = 100.0f;
    float way = 1000.0f;
    int slows = 1;
    unsigned int steps = 0u;
    while ((deadline() != 0ULL) && (steps < 100u))
    {
        const unsigned long long due = deadline();
        const int stepped = EMBED_CALL(r2d_skeleton_glide.stepped, R2dSkeletonGlideCfg, .glide = &s_glide,
                                       .now_ms = due, .place_out = place);
        slows = slows && stepped && (place[0] > last) && ((place[0] - last) < way) && (place[1] == 5.0f);
        way = place[0] - last;
        last = place[0];
        steps += 1u;
    }
    cli_check(slows && (steps > 5u) && (steps < 100u), "each step of a glide is shorter than the one before");
    // a speed of nearly 1 unit each millisecond goes 72 units in all
    cli_check((last > 150.0f) && (last < 175.0f), "the glide goes on by the speed of the pan");
    const unsigned long long twice = panned(10.0f);
    EMBED_CALL(r2d_skeleton_glide.moved, R2dSkeletonGlideCfg, .glide = &s_glide, .zoom = 2.0f, .x = 180.0f, .y = 5.0f,
               .now_ms = twice);
    cli_check(begun(twice) &&
                  EMBED_CALL(r2d_skeleton_glide.stepped, R2dSkeletonGlideCfg, .glide = &s_glide, .now_ms = deadline(),
                             .place_out = place) &&
                  (place[0] > 180.0f),
              "a glide goes on from the last move, also where two moves came in one millisecond");
    (void)begun(panned(10.0f));
    EMBED_CALL(r2d_skeleton_glide.ended, R2dSkeletonGlideCfg, .glide = &s_glide);
    cli_check(deadline() == 0ULL, "a new press ends the glide");
    return cli_on_check();
}
