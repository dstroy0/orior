// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_value_field.h: the numbers of the transform tools in the toolbar, as their fields show and change them. The
// calls hold no state (skeleton_value_field.c)
#ifndef R2D_SKELETON_VALUE_FIELD_H
#define R2D_SKELETON_VALUE_FIELD_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "skeleton_number.h"

// the fields: one for Rotate, then two for each of Translate, Scale and Shear
#define R2D_SKELETON_VALUES 7u
// the axes that the numbers have a row for
#define R2D_SKELETON_VALUE_AXES 3u
_Static_assert((REDDO2D_AXES_LOCAL == 0u) && (REDDO2D_AXES_WORLD + 1u == R2D_SKELETON_VALUE_AXES),
               "skeleton_value_field.h: the numbers have a row for each of the axes");
_Static_assert((REDDO2D_TOOL_ROTATE == 0u) && ((2u * REDDO2D_TOOLS) - 1u == R2D_SKELETON_VALUES),
               "skeleton_value_field.h: Rotate has one field, and each tool after it has two");

// the numbers of the fields in each of the axes, with their texts
typedef struct
{
    float number[R2D_SKELETON_VALUE_AXES][R2D_SKELETON_VALUES];
    char text[R2D_SKELETON_VALUE_AXES][R2D_SKELETON_VALUES][R2D_SKELETON_FIELD_BYTES];
} R2dSkeletonValueNumbers;

// The field that an arrow key changes and its steps, below 0 for a smaller number. `fine` is 1 for the smaller steps of
// Shift, and `found` is 0 for a key that is no arrow
typedef struct
{
    int found;
    unsigned int at;
    float steps;
    int fine;
} R2dSkeletonValueArrow;

typedef struct R2dSkeletonValueFieldCfg R2dSkeletonValueFieldCfg;

// the tool of the field `at`
unsigned int r2d_skeleton_value_field_tool(const R2dSkeletonValueFieldCfg *args);
// which of the two numbers of its tool the field `at` holds, 0 or 1
unsigned int r2d_skeleton_value_field_second(const R2dSkeletonValueFieldCfg *args);
// the step of the field `at`: a tenth for a scale, and 1 for a place and a turn
float r2d_skeleton_value_field_step(const R2dSkeletonValueFieldCfg *args);
// The axes of the number of the field `at` that a change works on, where the toolbar has the axes `axes`. No one edits
// the scale in the world, and thus the change of a scale works on the scale of the bone, as in Spine
unsigned int r2d_skeleton_value_field_axes(const R2dSkeletonValueFieldCfg *args);
// The number `number` of the field `at` as the field shows it. Setup mode turns a rotation into 0 to 360
float r2d_skeleton_value_field_shown(const R2dSkeletonValueFieldCfg *args);
// the numbers of the bone or the attachment of `drag` in `pose` into `numbers_out`, in each of the axes
void r2d_skeleton_value_field_read(const R2dSkeletonValueFieldCfg *args);
// The new values of the thing of `drag` in `pose`, after the act `act` with `operand` or `math` on its number of the
// field `at`, into `values_out`. The answer has the bits of those that change
unsigned int r2d_skeleton_value_field_put(const R2dSkeletonValueFieldCfg *args);

// The field of the tool `tool` that the arrow key `name` changes. Left and Right change the first number of the tool,
// and Up and Down the second. A place grows down the screen, and there Up makes the number smaller
R2dSkeletonValueArrow r2d_skeleton_value_field_arrow(const R2dSkeletonValueFieldCfg *args);

struct R2dSkeletonValueFieldCfg
{
    unsigned int at;
    unsigned int axes;
    int setup;
    float number;
    const Reddo2dPose *pose;
    Reddo2dEditDrag *drag;
    char act;
    float operand;
    const R2dSkeletonMath *math;
    R2dSkeletonValueNumbers *numbers_out;
    Reddo2dPoseValues *values_out;
    const char *name;
    unsigned int tool;
};

typedef struct
{
    unsigned int (*tool)(const R2dSkeletonValueFieldCfg *args);
    unsigned int (*second)(const R2dSkeletonValueFieldCfg *args);
    float (*step)(const R2dSkeletonValueFieldCfg *args);
    unsigned int (*axes)(const R2dSkeletonValueFieldCfg *args);
    float (*shown)(const R2dSkeletonValueFieldCfg *args);
    void (*read)(const R2dSkeletonValueFieldCfg *args);
    unsigned int (*put)(const R2dSkeletonValueFieldCfg *args);
    R2dSkeletonValueArrow (*arrow)(const R2dSkeletonValueFieldCfg *args);
} R2dSkeletonValueFieldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonValueFieldNs, tool, second, step, axes, shown, read, put, arrow);
EMBED_TABLE_STORAGE R2dSkeletonValueFieldNs r2d_skeleton_value_field EMBED_UNUSED = {
    .tool = r2d_skeleton_value_field_tool,
    .second = r2d_skeleton_value_field_second,
    .step = r2d_skeleton_value_field_step,
    .axes = r2d_skeleton_value_field_axes,
    .shown = r2d_skeleton_value_field_shown,
    .read = r2d_skeleton_value_field_read,
    .put = r2d_skeleton_value_field_put,
    .arrow = r2d_skeleton_value_field_arrow,
};

#endif
