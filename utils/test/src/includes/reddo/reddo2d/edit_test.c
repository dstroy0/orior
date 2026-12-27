// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_test.c: the check of the transform tools of the setup mode. Rotate adds the turn of the pointer round the
// origin, and a whole turn adds 360. Under a parent that reflects, the turn goes the other way.
//
// Translate moves the origin by the move of the pointer, through the matrix of the parent. Scale in the axes Local
// stretches the axis of the bone along the pointer. Scale in the axes World stretches the axis of the world, and the
// values follow. Shear turns the axis of the bone nearer the press.
//
// The statement of a bone takes each new value in the place of its key. A key that it leaves out goes at its end. A
// quoted value loses its quotes, and a value near 0 writes 0. A statement of another kind writes nothing.
//
// The numbers of the toolbar read in the axes Local, Parent and World. A number that goes in reads
// back the same, also under a parent that turns, stretches and reflects.
//
// The Pose tool turns one bone to point at the pointer, and under a parent that reflects the turn goes the other way.
// On a chain, the tip of the last bone reaches a pointer in reach, and a chain points straight at a pointer past it
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The bones of the check. The arm turns down from the root, and the hand lies along it. The flip reflects across, and
// its finger lies along it. The slant turns by 30 degrees
static const char s_arm[] = "skeleton arm\n"
                            "bone root x 10 y 20\n"
                            "bone root.arm x 5 rotation 90 length 10\n"
                            "bone root.arm.hand x 10 length 2\n"
                            "bone root.flip scaleX -1\n"
                            "bone root.flip.finger x 4 length 2\n"
                            "bone root.slant x 4 rotation 30 length 4\n"
                            "slot root.arm.sleeve attachment cuff\n"
                            "skin default\n"
                            "attachment root.arm.sleeve.cuff region x 2 rotation 90 scaleX 2 width 4 height 4\n"
                            "rect -2 -2 4 4 color ff0000ff\n"
                            "end\n"
                            "end\n";

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the bones of the check read, and their setup pose put in the world. 1 where the text reads
static int posed(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_arm, .length = length_of(s_arm),
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    if (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_arm, .length = length_of(s_arm),
                   .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = REDDO2D_NONE);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    return 1;
}

// the place of the bone `name` in the table of the skeleton
static unsigned int bone_of(const char *name)
{
    return REDDO2D_SKELETON_INDEX(
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name));
}

// whether two numbers are within a hundredth of each other
static int near(float one, float other)
{
    return arith_abs_f32(one - other) < 0.01f;
}

// a drag of the bone `name` with `tool` in `axes`, begun at `x`, `y`
static Reddo2dEditDrag begun(const char *name, unsigned int tool, unsigned int axes, float x, float y)
{
    Reddo2dEditDrag drag;
    EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = &s_pose, .bone = bone_of(name), .tool = tool,
               .axes = axes, .x = x, .y = y, .drag = &drag);
    return drag;
}

// the move of `drag` to `x`, `y`, with its values into `values`, and the bits of the values that it changes
static unsigned int moved(Reddo2dEditDrag *drag, float x, float y, Reddo2dPoseValues *values)
{
    return EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = drag, .x = x, .y = y, .grip = 1.0f,
                      .values_out = values);
}

static void rotate_checked(void)
{
    Reddo2dPoseValues values;
    Reddo2dEditDrag drag = begun("root.arm", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_LOCAL, 25.0f, 20.0f);
    cli_check((moved(&drag, 15.0f, 30.0f, &values) == REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION)) &&
                  near(values.rotation, 180.0f),
              "Rotate adds the turn of the pointer round the origin");
    (void)moved(&drag, 5.0f, 20.0f, &values);
    (void)moved(&drag, 15.0f, 10.0f, &values);
    (void)moved(&drag, 25.0f, 20.0f, &values);
    cli_check(near(values.rotation, 450.0f), "a whole turn of the pointer adds 360");
    drag = begun("root.flip.finger", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_LOCAL, 2.0f, 20.0f);
    (void)moved(&drag, 6.0f, 24.0f, &values);
    cli_check(near(values.rotation, 90.0f), "under a parent that reflects, the turn goes the other way");
    drag = begun("root.arm", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_LOCAL, 25.0f, 20.0f);
    // the pointer turns by 26.57 degrees from the 90 of the bone
    (void)EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &drag, .x = 25.0f, .y = 25.0f, .grip = 1.0f,
                     .keep = REDDO2D_EDIT_ANGLE, .values_out = &values);
    cli_check(near(values.rotation, 120.0f), "with Shift, the rotation goes by steps of 15 degrees");
}

static void translate_checked(void)
{
    Reddo2dPoseValues values;
    Reddo2dEditDrag drag = begun("root.arm", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 15.0f, 20.0f);
    cli_check((moved(&drag, 18.0f, 24.0f, &values) ==
               (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y))) &&
                  near(values.x, 8.0f) && near(values.y, 4.0f) && near(values.rotation, 90.0f),
              "Translate moves the origin by the move of the pointer");
    drag = begun("root.arm.hand", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 15.0f, 30.0f);
    (void)moved(&drag, 18.0f, 30.0f, &values);
    cli_check(near(values.x, 10.0f) && near(values.y, -3.0f), "a move under a turned parent goes through its matrix");
}

static void scale_checked(void)
{
    Reddo2dPoseValues values;
    Reddo2dEditDrag drag = begun("root.arm", REDDO2D_TOOL_SCALE, REDDO2D_AXES_LOCAL, 15.0f, 30.0f);
    cli_check((moved(&drag, 15.0f, 35.0f, &values) ==
               (REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y))) &&
                  near(values.scale_x, 1.5f) && near(values.scale_y, 1.0f),
              "Scale in the axes Local stretches the axis of the bone along the pointer");
    drag = begun("root.arm", REDDO2D_TOOL_SCALE, REDDO2D_AXES_WORLD, 11.0f, 24.0f);
    const unsigned int scales = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y);
    cli_check((moved(&drag, 7.0f, 24.0f, &values) == scales) && near(values.scale_x, 1.0f) &&
                  near(values.scale_y, 2.0f),
              "Scale in the axes World changes the scale of the bone alone");
    // the slant turns by 30 degrees, and thus its axes are not those of the world
    float number[3][2];
    for (unsigned int axes = 0u; axes < 3u; axes += 1u)
    {
        drag = begun("root.slant", REDDO2D_TOOL_SCALE, axes, 16.0f, 27.0f);
        (void)moved(&drag, 19.0f, 33.0f, &values);
        number[axes][0] = values.scale_x;
        number[axes][1] = values.scale_y;
    }
    cli_check(!near(number[0][0], 1.0f) && near(number[1][0], number[0][0]) && near(number[1][1], number[0][1]) &&
                  near(number[2][0], number[0][0]) && near(number[2][1], number[0][1]),
              "Scale goes along the axes of the bone in Local, Parent and World");
}

// whether the ways of X and Y of the bone `name` with `tool` in `axes` are those of the turn `degrees`
static int axes_are(const char *name, unsigned int tool, unsigned int axes, float degrees)
{
    const Reddo2dEditDrag drag = begun(name, tool, axes, 0.0f, 0.0f);
    const float turn = degrees * (float)ARITH_PI / 180.0f;
    float way[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    return EMBED_CALL(reddo2d_edit_bone.axed, Reddo2dEditCfg, .drag_read = &drag, .transform_out = way) &&
           near(way[0], arith_cos_f32(turn)) && near(way[1], arith_sin_f32(turn)) &&
           near(way[2], -arith_sin_f32(turn)) && near(way[3], arith_cos_f32(turn));
}

// the ways of the handles of each tool in each of the axes, on the hand that lies along the arm
static void axed_checked(void)
{
    cli_check(axes_are("root.slant", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 30.0f) &&
                  axes_are("root.slant", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_PARENT, 0.0f) &&
                  axes_are("root.arm.hand", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_PARENT, 90.0f) &&
                  axes_are("root.arm.hand", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_WORLD, 0.0f),
              "Translate counts along the bone, its parent or the world");
    cli_check(axes_are("root.slant", REDDO2D_TOOL_SCALE, REDDO2D_AXES_WORLD, 30.0f) &&
                  axes_are("root.slant", REDDO2D_TOOL_SHEAR, REDDO2D_AXES_PARENT, 30.0f),
              "Scale and Shear count along the bone in each of the axes");
}

static void shear_checked(void)
{
    Reddo2dPoseValues values;
    Reddo2dEditDrag drag = begun("root.arm", REDDO2D_TOOL_SHEAR, REDDO2D_AXES_LOCAL, 15.0f, 30.0f);
    const float turn = 100.0f * (float)(ARITH_PI / 180.0);
    cli_check((moved(&drag, 15.0f + (10.0f * arith_cos_f32(turn)), 20.0f + (10.0f * arith_sin_f32(turn)), &values) ==
               REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X)) &&
                  near(values.shear_x, 10.0f) && near(values.shear_y, 0.0f),
              "Shear turns the axis of the bone nearer the press");
}

// whether the statement `text` with `values` of the bits `changed` writes `expected`
static int written_as(const char *text, const Reddo2dPoseValues *values, unsigned int changed, const char *expected)
{
    char put[256];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    const int written = EMBED_CALL(reddo2d_edit.written, Reddo2dEditCfg, .text = text, .length = length_of(text),
                                   .values_read = values, .changed = changed, .out = &out);
    return written && mmgr_line_ok(&out) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = expected, .cap = EMBED_SIZEOF(put));
}

// the radians of one degree
#define CHECK_RADIANS ((float)(ARITH_PI / 180.0))

static Reddo2dEditChain s_chain;

// a drag of the Pose tool on the `count` bones `names`, the first bone first, moved to `x`, `y`
static void chain_moved(const char *const *names, unsigned int count, float x, float y, Reddo2dPoseValues *values)
{
    unsigned int bones[4];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        bones[at] = bone_of(names[at]);
    }
    EMBED_CALL(reddo2d_edit.chain_begun, Reddo2dEditCfg, .pose_read = &s_pose, .bones = bones, .count = count,
               .chain = &s_chain);
    (void)EMBED_CALL(reddo2d_edit.chain_moved, Reddo2dEditCfg, .chain_read = &s_chain, .x = x, .y = y,
                     .values_out = values);
}

// The Pose tool. The arm starts at 15, 20 and points down, 10 long, and the hand lies along it, 2 long. The finger
// starts at 6, 20 under the flip and points left
static void pose_checked(void)
{
    static const char *const s_arm_only[1] = {"root.arm"};
    static const char *const s_finger[1] = {"root.flip.finger"};
    static const char *const s_arm_hand[2] = {"root.arm", "root.arm.hand"};
    Reddo2dPoseValues values[2];
    chain_moved(s_arm_only, 1u, 25.0f, 20.0f, values);
    cli_check(near(values[0].rotation, 0.0f), "the Pose tool turns one bone to point at the pointer");
    chain_moved(s_finger, 1u, 6.0f, 30.0f, values);
    cli_check(near(values[0].rotation, 90.0f),
              "under a parent that reflects, the turn of the Pose tool goes the other way");
    chain_moved(s_arm_hand, 2u, 21.0f, 26.0f, values);
    // the root has no turn, and so the turn of the arm is its turn in the world
    const float arm = values[0].rotation;
    const float hand = arm + values[1].rotation;
    const float tip_x =
        15.0f + (10.0f * arith_cos_f32(arm * CHECK_RADIANS)) + (2.0f * arith_cos_f32(hand * CHECK_RADIANS));
    const float tip_y =
        20.0f + (10.0f * arith_sin_f32(arm * CHECK_RADIANS)) + (2.0f * arith_sin_f32(hand * CHECK_RADIANS));
    cli_check(near(tip_x, 21.0f) && near(tip_y, 26.0f),
              "on a chain, the tip of the last bone reaches a pointer in reach");
    chain_moved(s_arm_hand, 2u, 115.0f, 20.0f, values);
    cli_check((arith_abs_f32(values[0].rotation) < 0.5f) && (arith_abs_f32(values[1].rotation) < 0.5f),
              "a chain points straight at a pointer past its reach");
}

static void written_checked(void)
{
    const Reddo2dPoseValues values = {
        .x = 5.0f, .rotation = 180.25f, .scale_x = 1.5f, .scale_y = 1.0f, .shear_y = -0.00001f};
    cli_check(written_as("bone root.arm x 5 rotation 90 length 10", &values, REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION),
                         "bone root.arm x 5 rotation 180.25 length 10"),
              "a value takes the place of its key");
    cli_check(written_as("bone root.arm  x 5", &values,
                         REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y),
                         "bone root.arm  x 5 scaleX 1.5 shearY 0"),
              "a key that the statement leaves out goes at its end, and a value near 0 writes 0");
    cli_check(written_as("bone root.arm rotation \"90\"", &values, REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION),
                         "bone root.arm rotation 180.25"),
              "a quoted value loses its quotes");
    char put[64];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    cli_check(!EMBED_CALL(reddo2d_edit.written, Reddo2dEditCfg, .text = "slot root.body", .length = 14u,
                          .values_read = &values, .changed = REDDO2D_EDIT_BIT(REDDO2D_BONE_X), .out = &out),
              "a statement of another kind writes nothing");
}

// 1 where the numbers of `tool` on the bone `name` in `axes` are `one` and `other`
static int numbers_are(const char *name, unsigned int tool, unsigned int axes, float one, float other)
{
    Reddo2dEditDrag drag = begun(name, tool, axes, 0.0f, 0.0f);
    float value[2];
    const unsigned int count = EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = &s_pose, .drag = &drag,
                                          .tool = tool, .axes = axes, .transform_out = value);
    return (count == ((tool == REDDO2D_TOOL_ROTATE) ? 1u : 2u)) && near(value[0], one) && near(value[1], other);
}

// the number `number` put on the bone `name` as the number `at` of `tool` in `axes`, with the new values into `values`
static unsigned int number_put(const char *name, unsigned int tool, unsigned int axes, unsigned int at, float number,
                               Reddo2dPoseValues *values)
{
    Reddo2dEditDrag drag = begun(name, tool, axes, 0.0f, 0.0f);
    return EMBED_CALL(reddo2d_edit_values.put, Reddo2dEditCfg, .pose_read = &s_pose, .drag = &drag, .tool = tool,
                      .axes = axes, .options = at, .x = number, .values_out = values);
}

// 1 where each number of Rotate and Translate goes onto the finger in each of the axes and reads back the same
static int numbers_return(void)
{
    static const float s_numbers[2] = {33.0f, 7.0f};
    const unsigned int finger = bone_of("root.flip.finger");
    int same = 1;
    for (unsigned int each = 0u; each < 9u; each += 1u)
    {
        const unsigned int axes = each % 3u;
        const unsigned int tool = (each < 3u) ? REDDO2D_TOOL_ROTATE : REDDO2D_TOOL_TRANSLATE;
        const unsigned int at = (each < 6u) ? 0u : 1u;
        Reddo2dPoseValues values;
        (void)number_put("root.flip.finger", tool, axes, at, s_numbers[at], &values);
        s_pose.bones[finger].local = values;
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
        Reddo2dEditDrag drag = begun("root.flip.finger", tool, axes, 0.0f, 0.0f);
        float value[2];
        (void)EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = &s_pose, .drag = &drag, .tool = tool,
                         .axes = axes, .transform_out = value);
        same = same && near(value[at], s_numbers[at]);
    }
    return same;
}

static void numbers_checked(void)
{
    cli_check(numbers_are("root.arm", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_LOCAL, 90.0f, 0.0f) &&
                  numbers_are("root.flip.finger", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_PARENT, 0.0f, 0.0f) &&
                  numbers_are("root.flip.finger", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_WORLD, 180.0f, 0.0f),
              "Rotate gives the rotation of the bone, and in the axes World the angle of its axis x");
    cli_check(numbers_are("root.arm", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_PARENT, 5.0f, 0.0f) &&
                  numbers_are("root.arm", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 0.0f, -5.0f) &&
                  numbers_are("root.arm.hand", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_WORLD, 15.0f, 30.0f),
              "Translate gives the place from the parent in either axes, or from the origin of the world");
    cli_check(numbers_are("root.flip", REDDO2D_TOOL_SCALE, REDDO2D_AXES_PARENT, -1.0f, 1.0f) &&
                  numbers_are("root.flip", REDDO2D_TOOL_SCALE, REDDO2D_AXES_WORLD, 1.0f, 1.0f) &&
                  numbers_are("root.arm", REDDO2D_TOOL_SHEAR, REDDO2D_AXES_LOCAL, 0.0f, 0.0f),
              "Scale and Shear give the values of the statement, and Scale in the axes World the lengths of the axes");
    Reddo2dPoseValues values;
    cli_check((number_put("root.arm", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_PARENT, 1u, 3.0f, &values) ==
               REDDO2D_EDIT_BIT(REDDO2D_BONE_Y)) &&
                  near(values.x, 5.0f) && near(values.y, 3.0f),
              "a number in the axes Parent changes its one value");
    (void)number_put("root.arm.hand", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_WORLD, 1u, 35.0f, &values);
    cli_check(near(values.x, 15.0f) && near(values.y, 0.0f), "a number in the axes World goes through the parent");
    (void)number_put("root.flip.finger", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_WORLD, 0u, 270.0f, &values);
    cli_check(near(values.rotation, -90.0f), "a rotation in the axes World goes through a parent that reflects");
    cli_check((number_put("root.arm", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_LOCAL, 0u, 450.0f, &values) ==
               REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION)) &&
                  near(values.rotation, 450.0f),
              "a rotation past a whole turn stays as it is typed");
    cli_check((number_put("root.arm", REDDO2D_TOOL_SCALE, REDDO2D_AXES_LOCAL, 1u, 2.0f, &values) ==
               REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y)) &&
                  near(values.scale_x, 1.0f) && near(values.scale_y, 2.0f),
              "a number of Scale changes its one axis");
    s_pose.bones[bone_of("root.flip")].local.rotation = 25.0f;
    s_pose.bones[bone_of("root.flip")].local.scale_y = 2.0f;
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    cli_check(numbers_are("root.flip.finger", REDDO2D_TOOL_SCALE, REDDO2D_AXES_WORLD, 1.0f, 2.0f),
              "Scale in the axes World holds the scale of the parent");
    cli_check(numbers_return(), "each number reads back the same under a parent that turns, stretches and reflects");
    (void)posed();
}

// A region on the arm, which stands at 15, 20 and turns 90 degrees. The region drags, reads and writes as a bone does
static void region_checked(void)
{
    Reddo2dEditDrag drag;
    cli_check(EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = &s_pose, .attachment = 0u,
                         .tool = REDDO2D_TOOL_TRANSLATE, .axes = REDDO2D_AXES_PARENT, .x = 15.0f, .y = 22.0f,
                         .drag = &drag) &&
                  near(drag.world.x, 15.0f) && near(drag.world.y, 22.0f) && near(drag.world.a, -2.0f) &&
                  near(drag.world.d, -1.0f),
              "a region begins its drag at its place through the bone of its `slot`");
    Reddo2dPoseValues values;
    cli_check(
        (EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &drag, .x = 14.0f, .y = 25.0f, .values_out = &values) ==
         (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y))) &&
            near(values.x, 5.0f) && near(values.y, 1.0f),
        "a drag moves the region along the axes of its bone");
    cli_check(written_as("attachment root.arm.sleeve.cuff region x 2 width 4", &values,
                         REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y),
                         "attachment root.arm.sleeve.cuff region x 5 width 4 y 1"),
              "the statement of the region takes its new place");
    float value[2];
    (void)EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = &s_pose, .drag = &drag,
                     .tool = REDDO2D_TOOL_ROTATE, .axes = REDDO2D_AXES_WORLD, .transform_out = value);
    cli_check(near(value[0], 180.0f), "Rotate gives the angle of the region in the world");
}

// The hand copied onto the root and onto the arm. Local gives the numbers of the hand. World gives those that put the
// arm where the hand is in the world
static void transform_checked(void)
{
    (void)posed();
    const Reddo2dEditDrag hand = begun("root.arm.hand", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 0.0f, 0.0f);
    const Reddo2dEditDrag arm = begun("root.arm", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 0.0f, 0.0f);
    const Reddo2dEditTransform copy = {.local = hand.local, .world = hand.world};
    Reddo2dPoseValues values;
    (void)EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = &arm, .copy_read = &copy,
                     .axes = REDDO2D_AXES_LOCAL, .values_out = &values);
    cli_check(near(values.x, hand.local.x) && near(values.y, hand.local.y) &&
                  near(values.rotation, hand.local.rotation) && near(values.length, arm.local.length),
              "a paste in Local gives the copied values, and the length stays");
    (void)EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = &arm, .copy_read = &copy,
                     .axes = REDDO2D_AXES_WORLD, .values_out = &values);
    const unsigned int own = bone_of("root.arm");
    s_pose.bones[own].local = values;
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const Reddo2dPoseBone *const bone = &s_pose.bones[own];
    cli_check(near(bone->world_x, hand.world.x) && near(bone->world_y, hand.world.y) && near(bone->a, hand.world.a) &&
                  near(bone->b, hand.world.b) && near(bone->c, hand.world.c) && near(bone->d, hand.world.d),
              "a paste in World puts the bone at the copied place in the world");
}

// 1 where the Create tool puts a bone under the bone `name` at `x`, `y` as the text `expected`, at the line `line`
static int made_as(const char *name, float x, float y, const char *expected, unsigned int line)
{
    char put[256];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int places[2] = {0u, 0u};
    unsigned int own = 0u;
    const int made = EMBED_CALL(reddo2d_edit_bone.made, Reddo2dEditCfg, .skeleton_read = &s_skeleton,
                                .pose_read = &s_pose, .bone = bone_of(name), .x = x, .y = y, .text = s_arm,
                                .length = length_of(s_arm), .out = &out, .places_out = places, .lines_out = &own);
    return made && mmgr_line_ok(&out) && (own == line) && (places[0] == line) && (places[1] == line) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put, .other = expected, .cap = EMBED_SIZEOF(put));
}

static void bone_checked(void)
{
    cli_check(posed() && made_as("root.arm", 12.0f, 25.0f, "bone root.arm.bone x 5 y 3\n", 5u),
              "Create puts a bone under its parent, after the bones under the parent");
    Reddo2dPoseValues values;
    const float press[2] = {12.0f, 25.0f};
    const unsigned int hand = bone_of("root.arm.hand");
    const Reddo2dPoseValues before = s_pose.bones[hand].local;
    const unsigned int drawn =
        EMBED_CALL(reddo2d_edit_bone.drawn, Reddo2dEditCfg, .poses = &s_pose, .bone = hand, .values_read = &before,
                   .places_read = press, .x = 22.0f, .y = 25.0f, .grip = 1.0f, .values_out = &values);
    cli_check(((drawn & REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH)) != 0u) && near(values.x, 5.0f) && near(values.y, 3.0f) &&
                  near(values.rotation, -90.0f) && near(values.length, 10.0f),
              "a drag of Create puts the bone at the press, points it at the pointer and gives its length");
    (void)EMBED_CALL(reddo2d_edit_bone.drawn, Reddo2dEditCfg, .poses = &s_pose, .bone = hand, .values_read = &before,
                     .places_read = press, .x = 12.5f, .y = 25.0f, .grip = 1.0f, .values_out = &values);
    cli_check(near(values.rotation, before.rotation) && near(values.length, 0.0f),
              "a press with no drag gives a length of 0 and keeps the rotation");
    unsigned int changed[REDDO2D_BONES];
    const unsigned int arm = bone_of("root.arm");
    const unsigned long long picks[REDDO2D_BONES / 64u] = {1ULL << arm};
    const float tip[2] = {15.0f, 30.0f};
    cli_check(posed() &&
                  EMBED_CALL(reddo2d_edit_bone.stretched, Reddo2dEditCfg, .poses = &s_pose, .bone = arm,
                             .places_read = tip, .x = 17.0f, .y = 33.0f, .vertex_picks = picks,
                             .changed_out = changed) &&
                  near(s_pose.bones[arm].local.length, 13.0f) && near(s_pose.bones[hand].local.x, 10.0f) &&
                  (changed[hand] == 0u),
              "a drag of the tip changes the length along the bone alone");
    (void)posed();
    (void)EMBED_CALL(reddo2d_edit_bone.stretched, Reddo2dEditCfg, .poses = &s_pose, .bone = arm, .places_read = tip,
                     .x = 15.0f, .y = 33.0f, .keep = REDDO2D_EDIT_ALONE, .vertex_picks = picks, .changed_out = changed);
    char put[256];
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    unsigned int places[2] = {0u, 0u};
    cli_check(EMBED_CALL(reddo2d_edit_bone.written, Reddo2dEditCfg, .text = s_arm, .length = length_of(s_arm),
                         .pose_read = &s_pose, .changed_read = changed, .out = &out, .places_out = places) &&
                  mmgr_line_ok(&out) && (places[0] == 3u) && (places[1] == 5u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put,
                             .other = "bone root.arm x 5 rotation 90 length 13\nbone root.arm.hand x 13 length 2\n",
                             .cap = EMBED_SIZEOF(put)),
              "with Alt each child bone goes with the tip, and one run writes the bones");
    (void)posed();
    Reddo2dEditDrag lead = begun("root", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 0.0f, 0.0f);
    Reddo2dEditDrag own = begun("root.arm", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_LOCAL, 0.0f, 0.0f);
    (void)moved(&lead, 3.0f, 0.0f, &values);
    (void)EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = &lead, .drag_read = &own, .grip = 1.0f,
                     .values_out = &values);
    cli_check(near(values.x, 5.0f) && near(values.y, 3.0f),
              "in the axes Local each selected bone translates by the same amount along its own axes");
    lead = begun("root", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_WORLD, 0.0f, 0.0f);
    own = begun("root.arm.hand", REDDO2D_TOOL_TRANSLATE, REDDO2D_AXES_WORLD, 0.0f, 0.0f);
    (void)moved(&lead, 3.0f, 0.0f, &values);
    (void)EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = &lead, .drag_read = &own, .grip = 1.0f,
                     .values_out = &values);
    cli_check(near(values.x, 10.0f) && near(values.y, -3.0f),
              "in the axes World each selected bone translates the same way in the world");
    lead = begun("root", REDDO2D_TOOL_SCALE, REDDO2D_AXES_LOCAL, 14.0f, 20.0f);
    own = begun("root.arm", REDDO2D_TOOL_SCALE, REDDO2D_AXES_LOCAL, 14.0f, 20.0f);
    (void)moved(&lead, 18.0f, 20.0f, &values);
    (void)EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = &lead, .drag_read = &own, .grip = 1.0f,
                     .values_out = &values);
    cli_check(near(values.scale_x, 2.0f) && near(values.scale_y, 1.0f),
              "each selected bone takes the same scale along its own axes");
    lead = begun("root.arm", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_LOCAL, 25.0f, 20.0f);
    own = begun("root.arm.hand", REDDO2D_TOOL_ROTATE, REDDO2D_AXES_LOCAL, 25.0f, 20.0f);
    (void)moved(&lead, 25.0f, 30.0f, &values);
    (void)EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = &lead, .drag_read = &own, .grip = 1.0f,
                     .values_out = &values);
    cli_check(near(values.rotation, 45.0f), "each selected bone takes the same turn round its own origin");
}

// one key of several bones in one run, and the checks of Inherit
static void bone_keyed_checked(void)
{
    static const char s_bones[] = "skeleton keys\n"
                                  "bone root icon color x 1\n"
                                  "; between\n"
                                  "bone root.arm transform noScale color ff0000ff\n"
                                  "bone root.leg x 2";
    Reddo2dBone bones[3] = {{.line = 2u}, {.line = 4u}, {.line = 5u}};
    Reddo2dSkeleton skeleton = {.bones = bones};
    skeleton.count.bones = 3u;
    const unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {7ULL};
    const char *words[3] = {"00ff00ff", EMBED_NULL, "00ff00ff"};
    char put[256];
    unsigned int places[2] = {0u, 0u};
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    cli_check(EMBED_CALL(reddo2d_edit_bone.keyed, Reddo2dEditCfg, .skeleton_read = &skeleton, .text = s_bones,
                         .length = length_of(s_bones), .vertex_picks = picks, .key_word = "color", .words_read = words,
                         .out = &out, .places_out = places) &&
                  mmgr_line_ok(&out) && (places[0] == 2u) && (places[1] == 0u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put,
                             .other = "bone root icon color x 1 color 00ff00ff\n; between\n"
                                      "bone root.arm transform noScale\nbone root.leg x 2 color 00ff00ff",
                             .cap = EMBED_SIZEOF(put)),
              "one run puts a key in several bones and takes it out of another, and a value is no key");
    const unsigned long long arm[REDDO2D_EDIT_VERTEX_WORDS] = {2ULL};
    words[1] = "onlyTranslation";
    out = mmgr_line_over(put, EMBED_SIZEOF(put));
    cli_check(EMBED_CALL(reddo2d_edit_bone.keyed, Reddo2dEditCfg, .skeleton_read = &skeleton, .text = s_bones,
                         .length = length_of(s_bones), .vertex_picks = arm, .key_word = "inherit", .words_read = words,
                         .out = &out, .places_out = places) &&
                  mmgr_line_ok(&out) && (places[0] == 4u) && (places[1] == 5u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = put,
                             .other = "bone root.arm transform onlyTranslation color ff0000ff\n",
                             .cap = EMBED_SIZEOF(put)),
              "a bone with the older key of its inherit keeps that key");
    const unsigned long long none[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    out = mmgr_line_over(put, EMBED_SIZEOF(put));
    cli_check(!EMBED_CALL(reddo2d_edit_bone.keyed, Reddo2dEditCfg, .skeleton_read = &skeleton, .text = s_bones,
                          .length = length_of(s_bones), .vertex_picks = none, .key_word = "color", .words_read = words,
                          .out = &out, .places_out = places),
              "no bone named is no run");
    static const char *const s_words[5] = {EMBED_NULL, "onlyTranslation", "noRotationOrReflection", "noScale",
                                           "noScaleOrReflection"};
    int same = 1;
    for (unsigned int code = 0u; code < 5u; code += 1u)
    {
        const unsigned int checks = EMBED_CALL(reddo2d_edit_bone.checks, Reddo2dEditCfg, .options = code);
        const char *const word = EMBED_CALL(reddo2d_edit_bone.inherited, Reddo2dEditCfg, .options = checks);
        same = same && ((word == EMBED_NULL) == (s_words[code] == EMBED_NULL)) &&
               ((word == EMBED_NULL) || EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = s_words[code],
                                                   .cap = REDDO2D_CHAIN_BYTES));
    }
    cli_check(same, "each word of inherit has its own checks");
    const char *const alone =
        EMBED_CALL(reddo2d_edit_bone.inherited, Reddo2dEditCfg, .options = REDDO2D_EDIT_REFLECTION);
    cli_check((EMBED_CALL(reddo2d_edit_bone.inherited, Reddo2dEditCfg,
                          .options = REDDO2D_EDIT_ROTATION | REDDO2D_EDIT_SCALE) == EMBED_NULL) &&
                  (alone != EMBED_NULL) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = alone, .other = s_words[1], .cap = REDDO2D_CHAIN_BYTES),
              "rotation with scale brings the reflection, and no rotation takes it away");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(posed(), "the bones of the check read");
    rotate_checked();
    translate_checked();
    scale_checked();
    axed_checked();
    shear_checked();
    numbers_checked();
    written_checked();
    region_checked();
    pose_checked();
    bone_checked();
    bone_keyed_checked();
    transform_checked();
    return cli_on_check();
}
