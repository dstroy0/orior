// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_transform_test.c: the check of the maps of a transform constraint, as Spine 4.3 gives them. A map takes a
// property of the target to a property of the bone, with an offset of each, a scale and a bound. The target and the
// bone each go by their parent or by the world. The formulas of its runtimes give each number of
// the check
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The places of the bones of the check: the bone that follows the lead, and one under a bone with a quarter turn
#define CHECK_FOLLOW 2u
#define CHECK_TURNED 4u

// the text of a check with the keys `keys_` of its transform constraint on the bone `bone_`
#define CHECK_TEXT(bone_, keys_)                                                                                       \
    "skeleton mapped\n"                                                                                                \
    "bone root\n"                                                                                                      \
    "bone root.lead x 10 y 5 rotation 30 scaleX 2\n"                                                                   \
    "bone root.follow x 1 y 1\n"                                                                                       \
    "bone root.turn rotation 90\n"                                                                                     \
    "bone root.turn.under x 4\n"                                                                                       \
    "transform map bones " bone_ " target root.lead " keys_ "\n"

// The text `text` read into the skeleton. The answer is the answer of the read
static unsigned int read_of(const char *text)
{
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    const unsigned int counted =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
}

static int near(float value, float other)
{
    return arith_abs_f32(value - other) < 0.001f;
}

// the setup pose of the text `text` in the world. 1 where the text reads
static int posed(const char *text)
{
    const int read = read_of(text) == REDDO2D_READ;
    if (read)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose,
                   .skin = REDDO2D_NONE);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    }
    return read;
}

// the maps that read the target in its parent and move the bone in its parent
static void local_checked(void)
{
    const Reddo2dPoseValues *const follow = &s_pose.bones[CHECK_FOLLOW].applied;
    cli_check(posed(CHECK_TEXT("root.follow", "local true rotate.x \"0 0 100 1\"")) && near(follow->x, 30.0f) &&
                  near(follow->y, 1.0f) && near(follow->rotation, 0.0f) && near(follow->scale_x, 1.0f),
              "a map of the turn to x moves x alone");
    cli_check(posed(CHECK_TEXT("root.follow", "local true rotate.x \"10 5 100 2\"")) && near(follow->x, 45.0f),
              "a map has an offset of each property, and a scale");
    cli_check(
        posed(CHECK_TEXT("root.follow", "local true clamp true rotate.x \"0 0 20 1\"")) && near(follow->x, 20.0f) &&
            posed(CHECK_TEXT("root.follow", "local true clamp true rotate.x \"0 0 -20 1\"")) && near(follow->x, 0.0f) &&
            posed(CHECK_TEXT("root.follow", "local true rotate.x \"0 0 20 1\"")) && near(follow->x, 30.0f),
        "clamp keeps the value between the offset and the bound");
    cli_check(posed(CHECK_TEXT("root.follow", "local true relative true mixY 0.5 rotate.y \"0 0 1 1\"")) &&
                  near(follow->y, 16.0f),
              "with relative the value goes onto that of the bone, by its mix");
    cli_check(posed(CHECK_TEXT("root.follow", "local true scaleX.scaleY \"1 1 5 1\" scaleX.rotate \"0 0 1 10\"")) &&
                  near(follow->scale_y, 2.0f) && near(follow->scale_x, 1.0f) && near(follow->rotation, 20.0f),
              "one property goes to two others");
    cli_check(posed(CHECK_TEXT("root.follow", "local true x 3 x.x \"0 0 1 1\"")) && near(follow->x, 13.0f),
              "the offset of the constraint goes onto the property of the target");
}

// the maps that read the target in the world or move the bone in the world
static void world_checked(void)
{
    const Reddo2dPoseBone *const follow = &s_pose.bones[CHECK_FOLLOW];
    const Reddo2dPoseBone *const under = &s_pose.bones[CHECK_TURNED];
    cli_check(posed(CHECK_TEXT("root.follow", "rotate.x \"-360 0 100 0.1\"")) && near(follow->world_x, 3.0f) &&
                  near(follow->world_y, 1.0f),
              "a turn in the world goes from 0 down to -360");
    cli_check(posed(CHECK_TEXT("root.turn.under", "local true localTarget false x.x \"0 0 1 1\"")) &&
                  near(under->world_x, 10.0f) && near(under->world_y, 4.0f),
              "a target in its parent moves a bone in the world");
    cli_check(posed(CHECK_TEXT("root.turn.under", "local true x.x \"0 0 1 1\"")) && near(under->world_x, 0.0f) &&
                  near(under->world_y, 10.0f),
              "the bone goes by its parent as its target does, where the text does not say");
    cli_check(posed(CHECK_TEXT("root.follow", "mixX 0 mixY 0")) && near(follow->applied.rotation, 30.0f) &&
                  near(follow->applied.scale_x, 2.0f) && near(follow->applied.x, 1.0f),
              "with no map each property goes to itself");
}

static void refusals_checked(void)
{
    cli_check(read_of(CHECK_TEXT("root.follow", "rotate.x \"0 0 1\"")) == REDDO2D_WORD_COUNT, "a map has four numbers");
    cli_check(read_of(CHECK_TEXT("root.follow", "rotate.x \"0 0 1 one\"")) == REDDO2D_NUMBER,
              "each of them is a number");
    cli_check(read_of(CHECK_TEXT("root.follow", "rotate.x \"0 0 1 1\" rotate.x \"0 0 1 1\"")) == REDDO2D_TWICE,
              "a pair of properties has one map");
    cli_check(read_of(CHECK_TEXT("root.follow", "mixX 0 rotate.z \"0 0 1 1\"")) == REDDO2D_UNKNOWN,
              "a map names two properties");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    local_checked();
    world_checked();
    refusals_checked();
    return cli_on_check();
}
