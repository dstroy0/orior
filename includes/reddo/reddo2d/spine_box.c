// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_box.c: the place and the size of the head of an import, where the file of Spine does not give them. The text of
// the import reads back as a skeleton, and its setup pose goes into the world with the default skin. A skeleton whose
// art is in its other skins alone takes the first of them that gives a box. The box of that pose is the head that a
// later version of Spine gives. The tables, the pose and the places of a mesh take one cell of
// the temporary tier, and it goes back before the call returns
#include "../../base/arith/arith.h"
#include "pose.h"
#include "spine_internal.h"

// The parts of a unit that the head keeps. Spine gives its head to two decimals up to version 4.2. The matrices of the
// pose are floats, and the round drops the small error of their turns
#define SPINE_BOX_PARTS 100.0

// The bound of a number of the head on each side of 0. The read of a skeleton takes a number of 31 bytes at most
// (statement.c). A large number goes out with a sign, its digits, a dot and 12 decimals, and so it has 17 digits at
// most
#define SPINE_BOX_MOST 1.0e17

// the side `side` of the box with the parts that the head keeps
static double spine_box_side(double side)
{
    return arith_round(side * SPINE_BOX_PARTS) / SPINE_BOX_PARTS;
}

// whether the read of a skeleton takes the number `side` of the head. An infinity and a value that is no number fail
static int spine_box_held(double side)
{
    return (side > -SPINE_BOX_MOST) && (side < SPINE_BOX_MOST);
}

// The box of a setup pose as the head has it: its left, its top, its width and its height
typedef struct
{
    double left;
    double top;
    double width;
    double height;
} SpineBox;

// The box of the setup pose of `skeleton` in the skin `skin` into `box_out`. `pose` takes the pose, and `places` has
// room for `room` numbers. A head holds no size of 0, and a side that rounds to 0 thus gives no box. The answer is
// REDDO2D_READ, REDDO2D_NONE for a pose with no box, or REDDO2D_RANGE for a box past SPINE_BOX_MOST
static unsigned int spine_box_read(const Reddo2dSkeleton *skeleton, unsigned int skin, Reddo2dPose *pose, float *places,
                                   unsigned int room, SpineBox *box_out)
{
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = pose, .skin = skin);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
    const int boxed = EMBED_CALL(reddo2d_pose.boxed, Reddo2dPoseCfg, .pose_read = pose, .positions_out = places,
                                 .room = room, .box_out = box);
    // a double holds each float as it is
    const double left = (double)box[0];
    const double top = (double)box[1];
    const double width = spine_box_side((double)box[2] - left);
    const double height = spine_box_side((double)box[3] - top);
    if (!spine_box_held(left) || !spine_box_held(top) || !spine_box_held(width) || !spine_box_held(height))
    {
        return REDDO2D_RANGE;
    }
    *box_out = (SpineBox){spine_box_side(left), spine_box_side(top), width, height};
    return (boxed && (width > 0.0) && (height > 0.0)) ? REDDO2D_READ : REDDO2D_NONE;
}

// The box of the setup pose of `skeleton` put on `out` as `x`, `y` and `size`, from the default skin, else from the
// first skin that gives one. The answer is REDDO2D_READ or REDDO2D_RANGE
static unsigned int spine_box_put(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose, float *places, unsigned int room,
                                  VerbaLinea *out)
{
    SpineBox box = {0.0, 0.0, 0.0, 0.0};
    unsigned int answer = spine_box_read(skeleton, REDDO2D_NONE, pose, places, room, &box);
    for (unsigned int skin = 0u; (answer == REDDO2D_NONE) && (skin < skeleton->count.skins); skin += 1u)
    {
        answer = spine_box_read(skeleton, skin, pose, places, room, &box);
    }
    if (answer == REDDO2D_NONE)
    {
        mmgr_line_put(out, "size 1 1\n");
        return REDDO2D_READ;
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    mmgr_line_put(out, "x");
    spine_number_put(out, box.left);
    mmgr_line_put(out, "\ny");
    spine_number_put(out, box.top);
    mmgr_line_put(out, "\nsize");
    spine_number_put(out, box.width);
    spine_number_put(out, box.height);
    mmgr_line_ch(out, '\n');
    return REDDO2D_READ;
}

unsigned int reddo2d_spine_boxed(const Reddo2dSpineCfg *args)
{
    *args->line_out = 0u;
    const char *const text = platform_text_bytes(args->text_out);
    if (text == EMBED_NULL)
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
    char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)tables + EMBED_SIZEOF(Reddo2dPose) +
                                                                 ((embed_word)counts.numbers * EMBED_SIZEOF(float)),
                                                             args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    Reddo2dSkeleton skeleton;
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
    unsigned int answer = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                                     .skeleton = &skeleton, .owner = args->owner, .line_out = args->line_out);
    if (answer == REDDO2D_READ)
    {
        // the tables end at the alignment of a double, which is that of a pose, and a pose ends at that of a float
        Reddo2dPose *const pose = (Reddo2dPose *)(void *)(cell + tables);
        float *const places = (float *)(void *)(cell + tables + EMBED_SIZEOF(Reddo2dPose));
        answer = spine_box_put(&skeleton, pose, places, counts.numbers, &args->text_out->line);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
