// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_play_test.c: the check of the rules of a play, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_play.h"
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

// a step in an animation of 10 frames that goes on up to the frame 50
#define STEPPED(...) EMBED_CALL(r2d_skeleton_play.stepped, R2dSkeletonPlayCfg, .frames = 10u, .most = 50u, __VA_ARGS__)

static void steps_checked(void)
{
    cli_check((STEPPED(.at = 3u, .way = 1).at == 4u) && (STEPPED(.at = 3u, .way = -1).at == 2u),
              "a step goes one frame its way");
    cli_check((STEPPED(.at = 3u, .way = -1, .between = 1).at == 3u) &&
                  (STEPPED(.at = 0u, .way = -1, .between = 1).at == 0u) &&
                  !STEPPED(.at = 0u, .way = -1, .between = 1).stops,
              "a step back from between two frames goes to the frame before it");
    cli_check((STEPPED(.at = 9u, .way = 1, .loop = 1).at == 0u) && (STEPPED(.at = 0u, .way = -1, .loop = 1).at == 9u) &&
                  !STEPPED(.at = 9u, .way = 1, .loop = 1).stops,
              "a loop goes round at its ends");
    cli_check((STEPPED(.at = 9u, .way = 1).at == 10u) && !STEPPED(.at = 9u, .way = 1).stops,
              "a play with no loop goes on past the animation");
    cli_check((STEPPED(.at = 50u, .way = 1).at == 50u) && STEPPED(.at = 50u, .way = 1).stops &&
                  (STEPPED(.at = 0u, .way = -1).at == 0u) && STEPPED(.at = 0u, .way = -1).stops,
              "a play with no loop stops at its last place and at the frame 0");
    cli_check((STEPPED(.at = 6u, .way = 1, .loop = 1, .ranged = 1, .low = 2u, .high = 6u).at == 2u) &&
                  (STEPPED(.at = 2u, .way = -1, .loop = 1, .ranged = 1, .low = 2u, .high = 6u).at == 6u) &&
                  (STEPPED(.at = 8u, .way = 1, .loop = 1, .ranged = 1, .low = 2u, .high = 6u).at == 2u) &&
                  (STEPPED(.at = 0u, .way = 1, .loop = 1, .ranged = 1, .low = 2u, .high = 6u).at == 2u),
              "a step stays inside the loop range, and a frame outside it goes into it");
}

static void times_checked(void)
{
    cli_check(
        (EMBED_CALL(r2d_skeleton_play.duration, R2dSkeletonPlayCfg, .duration_ms = 40ULL, .speed = 200u) == 20ULL) &&
            (EMBED_CALL(r2d_skeleton_play.duration, R2dSkeletonPlayCfg, .duration_ms = 1ULL, .speed = 1000u) == 1ULL),
        "the speed divides the time of a frame, which is 1 at least");
    R2dSkeletonPlayCfg read = {
        .due_ms = 140ULL, .now_ms = 110ULL, .whole_ms = 40ULL, .at = 3u, .way = 1, .frames = 5u, .loop = 1};
    cli_check(r2d_skeleton_play.part(&read) == 0.25f, "a quarter of the time gives a quarter of the frame");
    read.way = -1;
    cli_check(r2d_skeleton_play.part(&read) == -0.25f, "a play backward goes to the frame before");
    read.at = 0u;
    cli_check(r2d_skeleton_play.part(&read) == 0.0f, "no frame comes before the frame 0");
    read.at = 4u;
    read.way = 1;
    cli_check(r2d_skeleton_play.part(&read) == 0.0f, "a loop holds its last frame");
    read.loop = 0;
    read.now_ms = 200ULL;
    cli_check(r2d_skeleton_play.part(&read) == 1.0f, "a time past the next frame gives the whole frame");
    read.now_ms = 150ULL;
    cli_check(r2d_skeleton_play.due(&read) == 180ULL, "the next frame comes one time after the last one");
    read.now_ms = 180ULL;
    cli_check(r2d_skeleton_play.due(&read) == 220ULL, "a late play starts its count again");
    static const unsigned long long s_times[4] = {0ULL, 9ULL, 4ULL, 0ULL};
    cli_check(
        (EMBED_CALL(r2d_skeleton_play.soonest, R2dSkeletonPlayCfg, .times_read = s_times, .count = 4u) == 4ULL) &&
            (EMBED_CALL(r2d_skeleton_play.soonest, R2dSkeletonPlayCfg, .times_read = s_times, .count = 1u) == 0ULL),
        "the soonest time is the least one that is not 0");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    steps_checked();
    times_checked();
    return cli_on_check();
}
