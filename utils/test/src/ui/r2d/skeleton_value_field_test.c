// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_value_field_test.c: the check of the number fields of the transform tools, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_run.h"
#include "../../../../../ui/r2d/skeleton/skeleton_value_field.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the fields of the toolbar in their order
#define FIELD_ROTATE 0u
#define FIELD_X 1u
#define FIELD_Y 2u
#define FIELD_SCALE_X 3u

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static Reddo2dPose s_pose;

// the fields of the bone `root.arm`, whose parent stands at 10, 0
static void fields_used(const Reddo2dSkeleton *skeleton, void *context)
{
    *(int *)context = 1;
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .pose = &s_pose, .skeleton_read = skeleton);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    Reddo2dEditDrag drag;
    EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = &s_pose, .bone = 1u, .tool = REDDO2D_TOOL_TRANSLATE,
               .axes = REDDO2D_AXES_PARENT, .drag = &drag);
    R2dSkeletonValueNumbers numbers;
    EMBED_CALL(r2d_skeleton_value_field.read, R2dSkeletonValueFieldCfg, .pose = &s_pose, .drag = &drag, .setup = 1,
               .numbers_out = &numbers);
    cli_check((numbers.number[REDDO2D_AXES_PARENT][FIELD_X] == 4.0f) &&
                  (numbers.number[REDDO2D_AXES_WORLD][FIELD_X] == 14.0f) &&
                  (numbers.number[REDDO2D_AXES_LOCAL][FIELD_ROTATE] == 270.0f) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = numbers.text[REDDO2D_AXES_LOCAL][FIELD_SCALE_X],
                             .other = "1.125", .cap = R2D_SKELETON_FIELD_BYTES),
              "the fields have the numbers of the bone in each of the axes, and setup mode turns a rotation up");
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(r2d_skeleton_value_field.put, R2dSkeletonValueFieldCfg, .pose = &s_pose, .drag = &drag,
                   .at = FIELD_X, .axes = REDDO2D_AXES_PARENT, .act = '+', .operand = 3.0f, .values_out = &values);
    cli_check((changed != 0u) && (values.x == 7.0f), "an act goes onto the number of the bone");
    (void)EMBED_CALL(r2d_skeleton_value_field.put, R2dSkeletonValueFieldCfg, .pose = &s_pose, .drag = &drag,
                     .at = FIELD_SCALE_X, .axes = REDDO2D_AXES_WORLD, .act = '*', .operand = 2.0f,
                     .values_out = &values);
    cli_check(values.scale_x == 2.25f, "in the world axes, a scale works on the scale of the bone");
}

static float shown(unsigned int at, float number, int setup)
{
    return EMBED_CALL(r2d_skeleton_value_field.shown, R2dSkeletonValueFieldCfg, .at = at, .number = number,
                      .setup = setup);
}

static void arrows_checked(void)
{
    R2dSkeletonValueFieldCfg key = {.name = "Up", .tool = REDDO2D_TOOL_TRANSLATE};
    R2dSkeletonValueArrow arrow = r2d_skeleton_value_field.arrow(&key);
    cli_check(arrow.found && (arrow.at == FIELD_Y) && (arrow.steps == -1.0f) && !arrow.fine,
              "Up moves a bone up the screen");
    key = (R2dSkeletonValueFieldCfg){.name = "Shift+Left", .tool = REDDO2D_TOOL_SCALE};
    arrow = r2d_skeleton_value_field.arrow(&key);
    cli_check(arrow.found && (arrow.at == FIELD_SCALE_X) && (arrow.steps == -1.0f) && arrow.fine,
              "Shift makes the steps smaller");
    key = (R2dSkeletonValueFieldCfg){.name = "Up", .tool = REDDO2D_TOOL_ROTATE};
    arrow = r2d_skeleton_value_field.arrow(&key);
    cli_check((arrow.at == FIELD_ROTATE) && (arrow.steps == 1.0f), "Rotate has one number for each arrow");
    key.name = "Home";
    cli_check(!r2d_skeleton_value_field.arrow(&key).found, "another key is no arrow");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    static const char s_text[] =
        "skeleton o\nfps 10\nbone root x 10\nbone root.arm x 4 y 2 rotation -90 scaleX 1.125\n";
    const R2dSkeletonValueFieldCfg scale = {.at = FIELD_SCALE_X, .axes = REDDO2D_AXES_WORLD};
    const R2dSkeletonValueFieldCfg down = {.at = FIELD_Y, .axes = REDDO2D_AXES_WORLD};
    cli_check((r2d_skeleton_value_field.tool(&scale) == REDDO2D_TOOL_SCALE) &&
                  (r2d_skeleton_value_field.second(&scale) == 0u) && (r2d_skeleton_value_field.second(&down) == 1u) &&
                  (r2d_skeleton_value_field.step(&scale) == 0.1f) && (r2d_skeleton_value_field.step(&down) == 1.0f),
              "a field has its tool, its place and its step");
    cli_check((r2d_skeleton_value_field.axes(&scale) == REDDO2D_AXES_LOCAL) &&
                  (r2d_skeleton_value_field.axes(&down) == REDDO2D_AXES_WORLD),
              "a scale has no change in the world axes");
    cli_check((shown(FIELD_ROTATE, -30.0f, 1) == 330.0f) && (shown(FIELD_ROTATE, 360.0f, 1) == 0.0f) &&
                  (shown(FIELD_ROTATE, -30.0f, 0) == -30.0f) && (shown(FIELD_X, -30.0f, 1) == -30.0f),
              "setup mode shows a rotation from 0 to 360, and animate mode as it is");
    arrows_checked();
    int read = 0;
    (void)EMBED_CALL(r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                     .use = fields_used, .context = &read, .owner = g_view_owner);
    cli_check(read, "the text of the check reads as a skeleton");
    return cli_on_check();
}
