// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_choose_test.c: the check of the press that gives a constraint its target or a bone, with no editor. Each
// check makes the run of one press and compares the bytes of the run
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_choose.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a run of this check at most
#define SAID_BYTES 512u

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] = "skeleton o\nfps 10\nbone root\nbone root.arm x 4 length 6\nbone root.arm.hand x 6\n"
                             "bone root.goal x 9\nslot root.line\nik root.reach bones root.arm target root.goal\n"
                             "transform root.follow bones root.arm target root.goal\n";

static Reddo2dPose s_pose;
static R2dSkeletonChooseList s_list;
// the bytes of the run of the last press, with a 0 at their end
static char s_made[SAID_BYTES];

static void choose_used(const Reddo2dSkeleton *skeleton, void *context)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .pose = &s_pose, .skeleton_read = skeleton);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    ((R2dSkeletonChooseRead *)context)->pose = &s_pose;
    r2d_skeleton_choose_made(skeleton, context);
}

// the press `read` made, with its bytes in `s_made`. The answer is the line that the cursor takes, 0 for no change
static unsigned int pressed(R2dSkeletonChooseRead *read)
{
    R2dSkeletonRunUse used = {.use = choose_used, .context = read, .run = &read->run, .owner = g_view_owner};
    read->list = &s_list;
    r2d_skeleton_run_used(&(EachTextLengthCfg){.text = s_text, .length = EMBED_SIZEOF(s_text) - 1u, .context = &used});
    s_made[0] = '\0';
    if (!used.read || (read->run.cell == EMBED_NULL))
    {
        return 0u;
    }
    const embed_word bytes = (read->run.bytes < SAID_BYTES) ? read->run.bytes : (SAID_BYTES - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_made, .src = read->run.cell, .bytes = bytes);
    s_made[bytes] = '\0';
    g_platform_guard->buf_release(read->run.cell, g_view_owner);
    return read->run.line;
}

// 1 where the bytes of the last press have `said`
static int made_has(const char *said)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = said, .cap = SAID_BYTES);
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_made, .cap = SAID_BYTES, .other = said,
                      .other_len = length) != 0;
}

// the list with the one bone `name`
static void listed(const char *name)
{
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_list.names[0], .src = name, .cap = REDDO2D_CHAIN_BYTES);
    s_list.count = 1u;
}

static void new_checked(void)
{
    listed("root.arm");
    R2dSkeletonChooseRead read = {
        .mode = R2D_SKELETON_CHOOSE_NEW, .kind = REDDO2D_CONSTRAINT_TRANSFORM, .line = 6u, .placed = 1};
    cli_check((pressed(&read) != 0u) && made_has("transform transform ") && made_has("bones root.arm target root.goal"),
              "a press on a bone makes the constraint with that target");
    read = (R2dSkeletonChooseRead){
        .mode = R2D_SKELETON_CHOOSE_NEW, .kind = REDDO2D_CONSTRAINT_IK, .placed = 1, .x = 20.0f, .y = 0.0f};
    cli_check((pressed(&read) != 0u) && read.grows && made_has("bone root."),
              "a press in empty space makes a bone for the target");
    // the transform constraint puts the bone at the place 9 of its target, and the bone has the length 6
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_NEW, .kind = REDDO2D_CONSTRAINT_IK, .line = 4u};
    cli_check((pressed(&read) != 0u) && read.grows && (read.x == 15.0f) && (read.y == 0.0f),
              "a press on the bone of an ik makes a bone at its tip");
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_NEW, .kind = REDDO2D_CONSTRAINT_PHYSICS};
    cli_check((pressed(&read) != 0u) && made_has("physics physics bone root.arm"),
              "a physics constraint takes no target");
    listed("root.lost");
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_NEW, .kind = REDDO2D_CONSTRAINT_PHYSICS};
    cli_check(pressed(&read) == 0u, "a lost bone makes no constraint");
}

static void pencils_checked(void)
{
    R2dSkeletonChooseRead read = {.mode = R2D_SKELETON_CHOOSE_TARGET, .constraint = 1u, .line = 3u};
    cli_check((pressed(&read) == 9u) && made_has("bones root.arm target root\n"), "a pencil changes the target");
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_CHILD, .constraint = 0u, .line = 5u};
    cli_check((pressed(&read) == 8u) && made_has("root.arm.hand target root.goal"), "an ik takes its child");
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_CLEARED, .constraint = 0u};
    cli_check((pressed(&read) == 8u) && made_has("bones root.arm target root.goal\n"), "an ik loses its child");
    listed("root.arm");
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_BONES, .constraint = 1u, .line = 5u};
    cli_check((pressed(&read) == 9u) && (s_list.count == 2u) && made_has("root.arm.hand"),
              "a press puts a bone at the end of the list");
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_BONES, .constraint = 1u, .line = 4u};
    cli_check((pressed(&read) == 9u) && (s_list.count == 1u) && !made_has("root.arm root.arm.hand"),
              "a second press takes the bone out");
    read = (R2dSkeletonChooseRead){.mode = R2D_SKELETON_CHOOSE_TARGET, .constraint = 9u, .line = 3u};
    cli_check(pressed(&read) == 0u, "a lost constraint takes no press");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    new_checked();
    pencils_checked();
    return cli_on_check();
}
