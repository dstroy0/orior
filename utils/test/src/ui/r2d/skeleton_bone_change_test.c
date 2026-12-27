// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bone_change_test.c: the check of the edits of bones and of attachments, with no editor. Each check puts the
// run of an edit into the text and reads the text after it
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_attachment_change.h"
#include "../../../../../ui/r2d/skeleton/skeleton_bone_change.h"
#include "../cli/cli_check.h"
#include "skeleton_lines_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static const char s_text[] =
    "skeleton o\nfps 10\nimages art\nbone root\nbone root.arm x 10 length 8\nbone root.arm.hand x 8 length 4\nbone "
    "root.leg y 6\n"
    "slot root.arm.body attachment box\nskin default\nattachment root.arm.body.box region path box width 4 height 4\n"
    "end\nskin red\nend\n";

static Reddo2dPose s_pose;

// The text with the run `run` in it has the line `line`. The cell of the run goes back
static int run_gives(R2dSkeletonRun *run, const char *line)
{
    unsigned long long length = 0ULL;
    const int pieced = run->pieces.count != 0ULL;
    static char s_put[4096];
    VerbaLinea put = mmgr_line_over(s_put, EMBED_SIZEOF(s_put));
    if (pieced && (run->line != 0u))
    {
        lines_pieces_put(run, s_text, &put);
    }
    const int held = (mmgr_line_finish(&put) != EMBED_FALSE) &&
                     (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_put, .cap = put.at, .other = line,
                                 .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line,
                                                         .cap = PATH_MAX_LEN)) != EMBED_NULL);
    EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = run);
    char *const made = (!pieced && (run->line != 0u) && (run->cell != EMBED_NULL))
                           ? EMBED_CALL(r2d_skeleton_run.spliced, R2dSkeletonRunCfg, .run = run, .owner = g_view_owner,
                                        .length_out = &length)
                           : EMBED_NULL;
    // a text of this check is far inside a size
    const embed_word line_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = line, .cap = PATH_MAX_LEN);
    const int found =
        (made != EMBED_NULL) && (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = made, .cap = (embed_word)length,
                                            .other = line, .other_len = line_length) != EMBED_NULL);
    if (made != EMBED_NULL)
    {
        g_platform_guard->buf_release(made, g_view_owner);
    }
    if (run->cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(run->cell, g_view_owner);
    }
    run->cell = EMBED_NULL;
    run->line = 0u;
    return found || held;
}

// the setup pose of the sample
static void posed(const Reddo2dSkeleton *skeleton)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .pose = &s_pose, .skeleton_read = skeleton);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
}

static void bones_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    R2dSkeletonRun run = {.text = s_text, .length = EMBED_SIZEOF(s_text) - 1u, .owner = g_view_owner};
    posed(skeleton);
    EMBED_CALL(r2d_skeleton_bone_change.made, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .run = &run,
               .pose = &s_pose, .bone = 0u, .x = 3.0f, .y = 5.0f);
    cli_check(run_gives(&run, " x 3 y 5"), "a new bone stands at its press");
    EMBED_CALL(r2d_skeleton_bone_change.grown, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .run = &run,
               .pose = &s_pose, .bone = 1u);
    cli_check(run_gives(&run, " x 8"), "a new bone stands at the tip of its parent");

    run.key = s_text;
    run.lines = text_lines;
    unsigned int rode[REDDO2D_SLOTS] = {0u};
    const unsigned long long slots[1] = {1ULL};
    char name[REDDO2D_CHAIN_BYTES];
    const R2dSkeletonBoneChangeCfg boned = {.skeleton_read = skeleton,
                                            .run = &run,
                                            .bone = 0u,
                                            .slot = 0u,
                                            .slot_picks_read = slots,
                                            .name_out = name,
                                            .rode_out = rode};
    cli_check(r2d_skeleton_bone_change.boned(&boned) && run_gives(&run, "slot root.body.body attachment box\n") &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "root.body", .cap = REDDO2D_CHAIN_BYTES),
              "a slot takes the chain of a new bone with its name");
    cli_check(rode[0] == 1u, "the slot keeps the bone that it had");
    cli_check(r2d_skeleton_bone_change.slotted(&boned) && run_gives(&run, "bone root.body x 0 y 0\n"),
              "the new bone comes after the bones of its parent");

    const float from[2] = {18.0f, 0.0f};
    const unsigned long long arm[REDDO2D_POSE_BONE_WORDS] = {2ULL};
    unsigned int touched[REDDO2D_BONES] = {0u};
    EMBED_CALL(r2d_skeleton_bone_change.stretched, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .run = &run,
               .pose = &s_pose, .bone = 1u, .from_read = from, .x = 21.0f, .y = 0.0f, .picks_read = arm,
               .touched_out = touched);
    cli_check(run_gives(&run, "bone root.arm x 10 length 11\n") && (touched[1] != 0u) && (touched[3] == 0u),
              "the way of the tip goes onto the length of the bone");

    char names[REDDO2D_BONES][REDDO2D_CHAIN_BYTES];
    const unsigned long long both[REDDO2D_POSE_BONE_WORDS] = {6ULL};
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_bone_change.moving, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .bone = 1u,
                   .parent = 3u, .picks_read = both, .names_out = names);
    cli_check((count == 1u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = names[0], .other = "root.arm",
                                          .cap = REDDO2D_CHAIN_BYTES),
              "a bone under a bone that moves goes with it");
    cli_check(EMBED_CALL(r2d_skeleton_bone_change.moving, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton,
                         .bone = 1u, .parent = 2u, .picks_read = arm, .names_out = names) == 0u,
              "a bone does not go under its own child bone");
    posed(skeleton);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = names[0], .src = "root.arm", .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(r2d_skeleton_bone_change.ordered, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .run = &run,
               .pose = &s_pose, .parent_name = "root.leg", .count = 1u, .names_out = names);
    cli_check(
        run_gives(&run, "bone root.leg y 6\nbone root.arm x 10 length 8\n") &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = names[0], .other = "root.arm", .cap = REDDO2D_CHAIN_BYTES),
        "a bone goes after its new parent in the text, and keeps its chain");
    EMBED_CALL(r2d_skeleton_bone_change.parented, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .run = &run,
               .pose = &s_pose, .parent_name = "root.leg", .count = 1u, .names_out = names);
    cli_check(run_gives(&run, "bone root.leg.arm x 10 length 8 y -6\n") &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = names[0], .other = "root.leg.arm",
                             .cap = REDDO2D_CHAIN_BYTES),
              "a bone keeps its place in the world under its new parent, and gives its new chain");
    EMBED_CALL(r2d_skeleton_bone_change.parented, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .run = &run,
               .pose = &s_pose, .parent_name = "root.tail", .count = 1u, .names_out = names);
    cli_check((run.line == 0u) && (run.cell == EMBED_NULL), "a parent that the text does not have changes nothing");

    posed(skeleton);
    unsigned long long made[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    EMBED_CALL(r2d_skeleton_bone_change.split, R2dSkeletonBoneChangeCfg, .skeleton_read = skeleton, .run = &run,
               .pose = &s_pose, .bone = 1u, .count = 2u, .picks_read = arm, .picks_out = made);
    cli_check(run_gives(&run, "bone root.arm x 10 length 4\n") && (made[0] != 0ULL),
              "a split gives each bone its share of the length");
}

static void attachments_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    R2dSkeletonRun run = {.text = s_text, .length = EMBED_SIZEOF(s_text) - 1u, .owner = g_view_owner};
    run.key = s_text;
    run.lines = text_lines;
    posed(skeleton);
    const float size[2] = {4.0f, 4.0f};
    EMBED_CALL(r2d_skeleton_attachment_change.meshed, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
               .run = &run, .line = 10u, .pose_read = &s_pose, .size_read = size);
    cli_check(run_gives(&run, "attachment root.arm.body.box mesh"), "a region becomes a mesh");
    EMBED_CALL(r2d_skeleton_attachment_change.meshed, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
               .run = &run, .line = 3u, .pose_read = &s_pose, .size_read = size);
    cli_check((run.line == 0u) && (run.cell == EMBED_NULL), "a line with no attachment changes nothing");
    EMBED_CALL(r2d_skeleton_attachment_change.parented, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
               .run = &run, .line = 10u, .skin = 1u, .target = REDDO2D_NONE);
    cli_check(run_gives(&run, "skin red\nattachment root.arm.body.placeholder region"),
              "an attachment goes into the active skin for a new placeholder");
    EMBED_CALL(r2d_skeleton_attachment_change.parented, R2dSkeletonAttachmentChangeCfg, .skeleton_read = skeleton,
               .run = &run, .line = 10u, .skin = REDDO2D_NONE, .target = REDDO2D_NONE);
    cli_check((run.line == 0u) && (run.cell == EMBED_NULL), "with no active skin, an attachment stays");
}

// the sample read, and `use` called with its skeleton
static void sample_used(void (*use)(const Reddo2dSkeleton *skeleton, void *context))
{
    int used = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = use, .context = &used, .owner = g_view_owner);
    cli_check(used, "the text reads");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    sample_used(bones_used);
    sample_used(attachments_used);
    return cli_on_check();
}
