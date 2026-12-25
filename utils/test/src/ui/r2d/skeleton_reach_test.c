// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_reach_test.c: the check of the bone and of the tip of a bone that a place in the viewport reaches, with no
// editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_reach.h"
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

// two bones across, one over the other, and a short bone at the right
static const Reddo2dBakeBone s_bones[3] = {
    {0.0f, 0.0f, 100.0f, 0.0f}, {0.0f, 10.0f, 100.0f, 10.0f}, {200.0f, 0.0f, 202.0f, 0.0f}};
static const unsigned int s_lines[3] = {4u, 5u, 6u};
static const R2dSkeletonBoneFact s_facts[3] = {{.selects = 1}, {.selects = 1}, {.selects = 1}};
static const unsigned long long s_viewed[REDDO2D_BONES / 64u] = {7ULL};

static R2dSkeletonReachCfg place_of(float x, float y)
{
    return (R2dSkeletonReachCfg){.bones_read = s_bones,
                                 .count = 3u,
                                 .viewed_read = s_viewed,
                                 .facts_read = s_facts,
                                 .facts = 3u,
                                 .lines_read = s_lines,
                                 .x = x,
                                 .y = y,
                                 .grip = 8.0f};
}

static void bone_checked(void)
{
    R2dSkeletonReachCfg read = place_of(50.0f, 3.0f);
    cli_check(r2d_skeleton_reach.bone(&read) == 0u, "a place takes the nearest bone along its length");
    read = place_of(50.0f, 7.0f);
    cli_check(r2d_skeleton_reach.bone(&read) == 1u, "a place nearer the other bone takes that one");
    read = place_of(50.0f, 40.0f);
    cli_check(r2d_skeleton_reach.bone(&read) == REDDO2D_NONE, "a place past the grip takes no bone");
    static const unsigned long long s_first[REDDO2D_BONES / 64u] = {1ULL};
    read = place_of(50.0f, 7.0f);
    read.viewed_read = s_first;
    cli_check(r2d_skeleton_reach.bone(&read) == 0u, "a hidden bone gives way to the one behind it");
    static const R2dSkeletonBoneFact s_passed[3] = {{.selects = 1}, {.selects = 0}, {.selects = 1}};
    read = place_of(50.0f, 7.0f);
    read.facts_read = s_passed;
    cli_check(r2d_skeleton_reach.bone(&read) == 0u, "a bone with Select off gives way too");
    read.facts = 0u;
    cli_check(r2d_skeleton_reach.bone(&read) == 1u, "a bone with no fact takes a press");
    read.count = 0u;
    cli_check(r2d_skeleton_reach.bone(&read) == REDDO2D_NONE, "no bones give no bone");
}

static void tip_checked(void)
{
    R2dSkeletonReachCfg read = place_of(99.0f, 1.0f);
    cli_check(r2d_skeleton_reach.tip(&read) == REDDO2D_NONE, "a tip outside the selection takes no press");
    read.line = 4ULL;
    cli_check(r2d_skeleton_reach.tip(&read) == 0u, "the bone of the cursor gives its tip");
    static const unsigned long long s_picks[REDDO2D_BONES / 64u] = {6ULL};
    read = place_of(99.0f, 8.0f);
    read.picks_read = s_picks;
    cli_check(r2d_skeleton_reach.tip(&read) == 1u, "a selected bone gives its tip");
    read = place_of(202.0f, 0.0f);
    read.picks_read = s_picks;
    cli_check(r2d_skeleton_reach.tip(&read) == REDDO2D_NONE, "a bone shorter than the grip gives no tip");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    bone_checked();
    tip_checked();
    return cli_on_check();
}
