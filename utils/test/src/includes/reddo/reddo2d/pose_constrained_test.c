// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_constrained_test.c: the check of the local values of a bone after its constraints. A pose with those values and
// with no constraint has each bone where the constraints put it. A bone with no constraint keeps its values
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 14u)
// the most difference of a number of a matrix, for places of a few tens
#define CHECK_NEAR 0.01f
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_world;
static Reddo2dPose s_keyed;

// An ik of two bones, a transform constraint with an offset, and bones with a turned scale, a shear and no scale of
// their parent. `plain` and `under` have no constraint of their own
static const char s_rig[] =
    "skeleton rig\n"
    "fps 10\n"
    "bone root rotation 20 scaleX 1.5\n"
    "bone root.upper x 2 rotation 30 length 10\n"
    "bone root.upper.lower x 10 rotation -40 length 10\n"
    "bone root.upper.lower.tip x 10 rotation 15 length 4\n"
    "bone root.goal x 9 y 12 rotation 70 scaleX 2\n"
    "bone root.turned x -4 y 3 rotation 25 scaleX -1 scaleY 0.5 shearX 10 length 6\n"
    "bone root.plain x 3 y -7 rotation 200 shearY 12\n"
    "bone root.upper.free x 1 rotation 5 inherit noScale\n"
    "ik reach bones root.upper root.upper.lower target root.goal\n"
    "transform copy bones root.turned target root.goal rotation 10 x 1 mixRotate 0.5 mixX 0.25 mixScaleX 0.5 "
    "mixShearY 0\n";

// 1 where the text of the check reads into the skeleton
static int skeleton_read(void)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_rig) - 1u);
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_rig, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_rig, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the most difference between the matrices of the bone `bone` in the two poses
static float bone_far(unsigned int bone)
{
    const Reddo2dPoseBone *const one = &s_world.bones[bone];
    const Reddo2dPoseBone *const other = &s_keyed.bones[bone];
    const float apart[6] = {one->a - other->a,
                            one->b - other->b,
                            one->c - other->c,
                            one->d - other->d,
                            one->world_x - other->world_x,
                            one->world_y - other->world_y};
    float far = 0.0f;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        far = arith_max_f32(far, arith_abs_f32(apart[at]));
    }
    return far;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    const int read = skeleton_read();
    cli_check(read, "the skeleton of the check reads");
    if (!read)
    {
        return cli_on_check();
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_world);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_world);
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_keyed);
    unsigned int moved = 0u;
    for (unsigned int bone = 0u; bone < s_skeleton.count.bones; bone += 1u)
    {
        const Reddo2dPoseValues before = s_world.bones[bone].local;
        const Reddo2dPoseBone world = s_world.bones[bone];
        Reddo2dPoseValues *const values = &s_keyed.bones[bone].local;
        EMBED_CALL(reddo2d_pose.constrained, Reddo2dPoseCfg, .pose = &s_world, .bone = bone, .values_out = values);
        const int same = (values->rotation == before.rotation) && (values->x == before.x) && (values->y == before.y) &&
                         (values->scale_x == before.scale_x) && (values->scale_y == before.scale_y) &&
                         (values->shear_x == before.shear_x) && (values->shear_y == before.shear_y);
        moved |= same ? 0u : (1u << bone);
        cli_check((world.a == s_world.bones[bone].a) && (world.world_y == s_world.bones[bone].world_y),
                  "the read leaves the pose as it is");
    }
    // the bones go in the order of their statements: the two of the ik and the one of the transform constraint
    cli_check(moved == ((1u << 1u) | (1u << 2u) | (1u << 5u)), "the bones of the constraints alone get new values");
    for (unsigned int word = 0u; word < REDDO2D_POSE_CONSTRAINT_WORDS; word += 1u)
    {
        s_keyed.constraints_active[word] = 0ULL;
    }
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_keyed);
    float far = 0.0f;
    for (unsigned int bone = 0u; bone < s_skeleton.count.bones; bone += 1u)
    {
        far = arith_max_f32(far, bone_far(bone));
    }
    cli_check(far < CHECK_NEAR, "a pose with those values and no constraint has each bone at its place");
    return cli_on_check();
}
