// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_bone.c: the changes of the bones, their tools and their numbers
#include "skeleton_move.h"

int skeleton_move_bone_length_stepped(const SkeletonMoveCfg *args)
{
    return skeleton_act_bone_length_stepped(&(SkeletonActCfg){.state = args->state,
                                                              .own_bone_lengths = args->own_bone_lengths,
                                                              .own_picks = args->own_picks,
                                                              .steps = args->steps});
}

unsigned long long skeleton_move_bone_hovered(const SkeletonMoveCfg *args)
{
    const int hidden = !skeleton_read_option_on(&(SkeletonReadCfg){
        .state = args->state, .kind = R2D_SKELETON_OPTION_BONES, .column = R2D_SKELETON_OPTION_SHOW});
    const R2dSkeletonEditorCfg *const pointer =
        hidden ? skeleton_read_bone_pointer(&(SkeletonReadCfg){.state = args->state}) : NULL;
    return (pointer != NULL) ? skeleton_move_press_called(&(SkeletonMoveCfg){.state = args->state, .args = pointer})
                             : 0ULL;
}

void skeleton_move_bones_cleared_called(const SkeletonMoveCfg *args)
{
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){.state = args->state,
                                                          .own_picks = args->own_picks,
                                                          .own_shape = args->own_shape,
                                                          .own_tree = args->own_tree,
                                                          .args = args->args});
}

int skeleton_move_value_dragged_called(const SkeletonMoveCfg *args)
{
    if (args->own_values->held == 0u)
    {
        return 0;
    }
    const unsigned int at = args->own_values->held - 1u;
    const float share = ((args->args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? VALUES_FINE : 1.0f;
    // up on the screen is a smaller y, and it makes the value greater
    const float steps = arith_round_f32((args->own_values->from - args->args->y) / VALUES_PIXELS) * share;
    if (steps == args->own_values->steps)
    {
        return 0;
    }
    // the drag shows its value in place of the open field
    skeleton_move_field_closed_called(&(SkeletonMoveCfg){.state = args->state,
                                                         .own_field = args->own_field,
                                                         .own_tree_edit = args->own_tree_edit,
                                                         .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    args->own_values->steps = steps;
    const int changed = skeleton_step_values_put(&(SkeletonStepCfg){
        .state = args->state,
        .own_bones = args->own_bones,
        .own_bones_vertices = args->own_bones_vertices,
        .own_changes = args->own_changes,
        .own_compensate = args->own_compensate,
        .own_compensate_made = args->own_compensate_made,
        .own_constraint = args->own_constraint,
        .own_deform = args->own_deform,
        .own_drawn = args->own_drawn,
        .own_event = args->own_event,
        .own_highlight = args->own_highlight,
        .own_inherit = args->own_inherit,
        .own_key_picks = args->own_key_picks,
        .own_keys_take = args->own_keys_take,
        .own_mesh_text = args->own_mesh_text,
        .own_origin = args->own_origin,
        .own_physics = args->own_physics,
        .own_picks = args->own_picks,
        .own_picture = args->own_picture,
        .own_picture_pixels = args->own_picture_pixels,
        .own_region_drag = args->own_region_drag,
        .own_sequence = args->own_sequence,
        .own_shape = args->own_shape,
        .own_sheet_drag = args->own_sheet_drag,
        .own_slot = args->own_slot,
        .own_values = args->own_values,
        .own_values_set = args->own_values_set,
        .own_vertex_drag = args->own_vertex_drag,
        .own_vertex_write = args->own_vertex_write,
        .own_vertices_pressed = args->own_vertices_pressed,
        .own_vertices_taken = args->own_vertices_taken,
        .own_viewport = args->own_viewport,
        .own_visible = args->own_visible,
        .at = at,
        .act = '+',
        .operand = steps * EMBED_CALL(r2d_skeleton_value_field.step, R2dSkeletonValueFieldCfg, .at = at),
        .base = args->own_values->base,
        .drag = args->own_values->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN,
        .continues = args->own_values->moved});
    args->own_values->moved = 1;
    args->own_values->written = args->own_values->written || changed;
    return changed;
}

int skeleton_move_value_turned_called(const SkeletonMoveCfg *args)
{
    skeleton_move_field_closed_called(&(SkeletonMoveCfg){.state = args->state,
                                                         .own_field = args->own_field,
                                                         .own_tree_edit = args->own_tree_edit,
                                                         .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    // the wheel up turns a count of rows below 0, and it makes the value greater
    const float steps = (args->args->rows < 0) ? 1.0f : -1.0f;
    return (args->args->rows != 0) &&
           skeleton_step_value_stepped(&(SkeletonStepCfg){.state = args->state,
                                                          .own_bones = args->own_bones,
                                                          .own_bones_vertices = args->own_bones_vertices,
                                                          .own_changes = args->own_changes,
                                                          .own_compensate = args->own_compensate,
                                                          .own_compensate_made = args->own_compensate_made,
                                                          .own_constraint = args->own_constraint,
                                                          .own_deform = args->own_deform,
                                                          .own_drawn = args->own_drawn,
                                                          .own_event = args->own_event,
                                                          .own_highlight = args->own_highlight,
                                                          .own_inherit = args->own_inherit,
                                                          .own_key_picks = args->own_key_picks,
                                                          .own_keys_take = args->own_keys_take,
                                                          .own_mesh_text = args->own_mesh_text,
                                                          .own_origin = args->own_origin,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_picture = args->own_picture,
                                                          .own_picture_pixels = args->own_picture_pixels,
                                                          .own_region_drag = args->own_region_drag,
                                                          .own_sequence = args->own_sequence,
                                                          .own_shape = args->own_shape,
                                                          .own_sheet_drag = args->own_sheet_drag,
                                                          .own_slot = args->own_slot,
                                                          .own_values = args->own_values,
                                                          .own_values_set = args->own_values_set,
                                                          .own_vertex_drag = args->own_vertex_drag,
                                                          .own_vertex_write = args->own_vertex_write,
                                                          .own_vertices_pressed = args->own_vertices_pressed,
                                                          .own_vertices_taken = args->own_vertices_taken,
                                                          .own_viewport = args->own_viewport,
                                                          .own_visible = args->own_visible,
                                                          .at = args->args->at,
                                                          .steps = steps,
                                                          .fine = (args->args->keep & REDDO2D_EDIT_ANGLE) != 0u});
}

int skeleton_move_value_keyed_called(const SkeletonMoveCfg *args)
{
    const unsigned int tool = args->state->tools->tool;
    if ((tool >= REDDO2D_TOOLS) || !args->own_values->present)
    {
        return 0;
    }
    const R2dSkeletonValueArrow arrow =
        EMBED_CALL(r2d_skeleton_value_field.arrow, R2dSkeletonValueFieldCfg, .name = args->args->name, .tool = tool);
    return arrow.found
               ? (skeleton_step_value_stepped(&(SkeletonStepCfg){.state = args->state,
                                                                 .own_bones = args->own_bones,
                                                                 .own_bones_vertices = args->own_bones_vertices,
                                                                 .own_changes = args->own_changes,
                                                                 .own_compensate = args->own_compensate,
                                                                 .own_compensate_made = args->own_compensate_made,
                                                                 .own_constraint = args->own_constraint,
                                                                 .own_deform = args->own_deform,
                                                                 .own_drawn = args->own_drawn,
                                                                 .own_event = args->own_event,
                                                                 .own_highlight = args->own_highlight,
                                                                 .own_inherit = args->own_inherit,
                                                                 .own_key_picks = args->own_key_picks,
                                                                 .own_keys_take = args->own_keys_take,
                                                                 .own_mesh_text = args->own_mesh_text,
                                                                 .own_origin = args->own_origin,
                                                                 .own_physics = args->own_physics,
                                                                 .own_picks = args->own_picks,
                                                                 .own_picture = args->own_picture,
                                                                 .own_picture_pixels = args->own_picture_pixels,
                                                                 .own_region_drag = args->own_region_drag,
                                                                 .own_sequence = args->own_sequence,
                                                                 .own_shape = args->own_shape,
                                                                 .own_sheet_drag = args->own_sheet_drag,
                                                                 .own_slot = args->own_slot,
                                                                 .own_values = args->own_values,
                                                                 .own_values_set = args->own_values_set,
                                                                 .own_vertex_drag = args->own_vertex_drag,
                                                                 .own_vertex_write = args->own_vertex_write,
                                                                 .own_vertices_pressed = args->own_vertices_pressed,
                                                                 .own_vertices_taken = args->own_vertices_taken,
                                                                 .own_viewport = args->own_viewport,
                                                                 .own_visible = args->own_visible,
                                                                 .at = arrow.at,
                                                                 .steps = arrow.steps,
                                                                 .fine = arrow.fine})
                      ? 2
                      : 1)
               : 0;
}
