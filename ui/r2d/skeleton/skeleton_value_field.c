// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_value_field.c: the numbers of the transform tools in the toolbar
#include "skeleton_value_field.h"

#include "cellularum_laboro/cellularum_laboro.h"

#include "../../../includes/base/arith/arith.h"

unsigned int r2d_skeleton_value_field_tool(const R2dSkeletonValueFieldCfg *args)
{
    return (args->at + 1u) / 2u;
}

unsigned int r2d_skeleton_value_field_second(const R2dSkeletonValueFieldCfg *args)
{
    return (args->at == 0u) ? 0u : ((args->at + 1u) % 2u);
}

float r2d_skeleton_value_field_step(const R2dSkeletonValueFieldCfg *args)
{
    return (r2d_skeleton_value_field_tool(args) == REDDO2D_TOOL_SCALE) ? 0.1f : 1.0f;
}

unsigned int r2d_skeleton_value_field_axes(const R2dSkeletonValueFieldCfg *args)
{
    const int world = (args->axes == REDDO2D_AXES_WORLD) && (r2d_skeleton_value_field_tool(args) == REDDO2D_TOOL_SCALE);
    return world ? REDDO2D_AXES_LOCAL : args->axes;
}

// the number `number` of the field `at` as the field shows it, in setup mode where `setup` is 1
static float value_shown(unsigned int at, float number, int setup)
{
    if ((at != 0u) || !setup)
    {
        return number;
    }
    // the round of a small number below 0 can give 360 itself, which shows as 0
    const float circled = number - (arith_floor_f32(number / 360.0f) * 360.0f);
    return (circled < 360.0f) ? circled : 0.0f;
}

float r2d_skeleton_value_field_shown(const R2dSkeletonValueFieldCfg *args)
{
    return value_shown(args->at, args->number, args->setup);
}

void r2d_skeleton_value_field_read(const R2dSkeletonValueFieldCfg *args)
{
    R2dSkeletonValueNumbers *const numbers = args->numbers_out;
    for (unsigned int axes = 0u; axes < R2D_SKELETON_VALUE_AXES; axes += 1u)
    {
        for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
        {
            const R2dSkeletonValueFieldCfg field = {.at = at};
            const unsigned int tool = r2d_skeleton_value_field_tool(&field);
            float value[2];
            (void)EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = args->pose, .drag = args->drag,
                             .tool = tool, .axes = axes, .transform_out = value);
            const float number = value_shown(at, value[r2d_skeleton_value_field_second(&field)], args->setup);
            numbers->number[axes][at] = number;
            // a scale has three places after the point at most, and a place and a turn have two
            EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = number,
                       .places = (tool == REDDO2D_TOOL_SCALE) ? 1000.0 : 100.0, .text_out = numbers->text[axes][at]);
        }
    }
}

unsigned int r2d_skeleton_value_field_put(const R2dSkeletonValueFieldCfg *args)
{
    const unsigned int tool = r2d_skeleton_value_field_tool(args);
    const unsigned int second = r2d_skeleton_value_field_second(args);
    float value[2];
    (void)EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = args->pose, .drag = args->drag,
                     .tool = tool, .axes = r2d_skeleton_value_field_axes(args), .transform_out = value);
    const float number =
        EMBED_CALL(r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = args->act,
                   .number = value_shown(args->at, value[second], args->setup), .operand = args->operand,
                   .math = args->math, .length_f32 = args->drag->local.length, .rotation = args->drag->local.rotation);
    return EMBED_CALL(reddo2d_edit_values.put, Reddo2dEditCfg, .pose_read = args->pose, .drag = args->drag,
                      .tool = tool, .axes = args->axes, .options = second,
                      .x = value_shown(args->at, number, args->setup), .values_out = args->values_out);
}

R2dSkeletonValueArrow r2d_skeleton_value_field_arrow(const R2dSkeletonValueFieldCfg *args)
{
    // each arrow key, with 1 for the second number of the tool, its steps, and 1 for the smaller steps of Shift
    static const struct
    {
        const char *name;
        unsigned int second;
        float steps;
        int fine;
    } s_arrows[8] = {{"Up", 1u, 1.0f, 0},          {"Down", 1u, -1.0f, 0},      {"Right", 0u, 1.0f, 0},
                     {"Left", 0u, -1.0f, 0},       {"Shift+Up", 1u, 1.0f, 1},   {"Shift+Down", 1u, -1.0f, 1},
                     {"Shift+Right", 0u, 1.0f, 1}, {"Shift+Left", 0u, -1.0f, 1}};
    R2dSkeletonValueArrow found = {0};
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = s_arrows[each].name, .cap = 16ULL))
        {
            const int down = (args->tool == REDDO2D_TOOL_TRANSLATE) && (s_arrows[each].second != 0u);
            found = (R2dSkeletonValueArrow){
                .found = 1,
                .at = (args->tool == REDDO2D_TOOL_ROTATE) ? 0u : ((2u * args->tool) - 1u + s_arrows[each].second),
                .steps = down ? -s_arrows[each].steps : s_arrows[each].steps,
                .fine = s_arrows[each].fine};
        }
    }
    return found;
}
