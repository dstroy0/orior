// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_bone.c: the changes of the bones, their tools and their numbers
#include "skeleton_move.h"

int skeleton_move_bone_length_stepped(const SkeletonMoveCfg *args)
{
    return skeleton_act_bone_length_stepped(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .steps = args->steps});
}

unsigned long long skeleton_move_bone_hovered(const SkeletonMoveCfg *args)
{
    const int hidden = !skeleton_read_option_on(&(SkeletonReadCfg){
        .state = args->state, .kind = R2D_SKELETON_OPTION_BONES, .column = R2D_SKELETON_OPTION_SHOW});
    const R2dSkeletonEditorCfg *const pointer =
        hidden ? skeleton_read_bone_pointer(&(SkeletonReadCfg){.state = args->state}) : EMBED_NULL;
    return (pointer != EMBED_NULL)
               ? skeleton_move_press_called(&(SkeletonMoveCfg){.state = args->state, .args = pointer})
               : 0ULL;
}

void skeleton_move_bones_cleared_called(const SkeletonMoveCfg *args)
{
    skeleton_step_bones_cleared_called(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .args = args->args});
}

int skeleton_move_value_dragged_called(const SkeletonMoveCfg *args)
{
    if (args->owns->values->held == 0u)
    {
        return 0;
    }
    const unsigned int at = args->owns->values->held - 1u;
    const float share = ((args->args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? VALUES_FINE : 1.0f;
    // up on the screen is a smaller y, and it makes the value greater
    const float steps = arith_round_f32((args->owns->values->from - args->args->y) / VALUES_PIXELS) * share;
    if (steps == args->owns->values->steps)
    {
        return 0;
    }
    // the drag shows its value in place of the open field
    skeleton_move_field_closed_called(&(SkeletonMoveCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
    args->owns->values->steps = steps;
    const int changed = skeleton_step_values_put(&(SkeletonStepCfg){
        .state = args->state,
        .owns = args->owns,
        .at = at,
        .act = '+',
        .operand = steps * EMBED_CALL(r2d_skeleton_value_field.step, R2dSkeletonValueFieldCfg, .at = at),
        .base = args->owns->values->base,
        .drag = args->owns->values->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN,
        .continues = args->owns->values->moved});
    args->owns->values->moved = 1;
    args->owns->values->written = args->owns->values->written || changed;
    return changed;
}

int skeleton_move_value_turned_called(const SkeletonMoveCfg *args)
{
    skeleton_move_field_closed_called(&(SkeletonMoveCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
    // the wheel up turns a count of rows below 0, and it makes the value greater
    const float steps = (args->args->rows < 0) ? 1.0f : -1.0f;
    return (args->args->rows != 0) &&
           skeleton_step_value_stepped(&(SkeletonStepCfg){.state = args->state,
                                                          .owns = args->owns,
                                                          .at = args->args->at,
                                                          .steps = steps,
                                                          .fine = (args->args->keep & REDDO2D_EDIT_ANGLE) != 0u});
}

int skeleton_move_value_keyed_called(const SkeletonMoveCfg *args)
{
    const unsigned int tool = args->state->tools->tool;
    if ((tool >= REDDO2D_TOOLS) || !args->owns->values->present)
    {
        return 0;
    }
    const R2dSkeletonValueArrow arrow =
        EMBED_CALL(r2d_skeleton_value_field.arrow, R2dSkeletonValueFieldCfg, .name = args->args->name, .tool = tool);
    return arrow.found ? (skeleton_step_value_stepped(&(SkeletonStepCfg){.state = args->state,
                                                                         .owns = args->owns,
                                                                         .at = arrow.at,
                                                                         .steps = arrow.steps,
                                                                         .fine = arrow.fine})
                              ? 2
                              : 1)
                       : 0;
}
