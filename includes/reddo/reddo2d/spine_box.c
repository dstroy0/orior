// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_box.c: the place and the size of the head of an import, where the file of Spine does not give them. The text of
// the import reads back as a skeleton, and its setup pose goes into the world with the default skin. The box of that
// pose is the head that a later version of Spine gives. The tables, the pose and the places of a mesh take one cell of
// the temporary tier, and it goes back before the call returns
#include "../../arith/arith.h"
#include "pose.h"
#include "spine_internal.h"

// The parts of a unit that the head keeps. Spine gives its head to two decimals up to version 4.2. The matrices of the
// pose are floats, and the round drops the small error of their turns
#define SPINE_BOX_PARTS 100.0

// a side of the box put on `out` with the parts that the head keeps
static void spine_box_side_put(VerbaLinea *out, double side)
{
    spine_number_put(out, arith_round(side * SPINE_BOX_PARTS) / SPINE_BOX_PARTS);
}

// The box of the setup pose of `skeleton` put on `out` as `x`, `y` and `size`. `pose` takes the pose, and `places` has
// room for `room` numbers
static void spine_box_put(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose, float *places, unsigned int room,
                          VerbaLinea *out)
{
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = pose, .skin = REDDO2D_NONE);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
    if (!EMBED_CALL(reddo2d_pose.boxed, Reddo2dPoseCfg, .pose_read = pose, .positions_out = places, .room = room,
                    .box_out = box))
    {
        mmgr_line_put(out, "size 1 1\n");
        return;
    }
    // a double holds each float as it is
    const double left = (double)box[0];
    const double top = (double)box[1];
    mmgr_line_put(out, "x");
    spine_box_side_put(out, left);
    mmgr_line_put(out, "\ny");
    spine_box_side_put(out, top);
    mmgr_line_put(out, "\nsize");
    spine_box_side_put(out, (double)box[2] - left);
    spine_box_side_put(out, (double)box[3] - top);
    mmgr_line_ch(out, '\n');
}

unsigned int reddo2d_spine_boxed(const Reddo2dSpineCfg *args)
{
    *args->line_out = 0u;
    const char *const text = platform_text_bytes(args->text_out);
    if (text == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // the text of an import is REDDO2D_FILE_BYTES at most, which an unsigned int holds
    const unsigned int length = (unsigned int)platform_text_size(args->text_out);
    Reddo2dSkeletonCounts counts;
    const unsigned int counted =
        EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    const unsigned long long tables = EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts);
    // The counts are inside their bounds, as the count checks, and the bytes of the cell fit a size. Each vertex of a
    // mesh has two numbers of the table at least. Thus the places of one mesh fit the count of the numbers
    char *const cell = g_platform_guard->temporary_buf_alloc(
        (size_t)tables + sizeof(Reddo2dPose) + ((size_t)counts.numbers * sizeof(float)), args->owner);
    if (cell == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dSkeleton skeleton;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
    const unsigned int answer = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                                           .skeleton = &skeleton, .owner = args->owner, .line_out = args->line_out);
    if (answer == REDDO2D_READ)
    {
        // the tables end at the alignment of a double, which is that of a pose, and a pose ends at that of a float
        Reddo2dPose *const pose = (Reddo2dPose *)(void *)(cell + tables);
        float *const places = (float *)(void *)(cell + tables + sizeof(Reddo2dPose));
        spine_box_put(&skeleton, pose, places, counts.numbers, &args->text_out->line);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
