// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_view.c: the changes of the view and its fields
#include "skeleton_move.h"

unsigned long long skeleton_move_press_called(const SkeletonMoveCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    // with the selection of bones off, a press finds none
    const int takes =
        args->state->viewport->framed &&
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_BONES, .column = R2D_SKELETON_OPTION_SELECT});
    const unsigned int bone =
        EMBED_CALL(r2d_skeleton_reach.bone, R2dSkeletonReachCfg, .bones_read = args->state->viewport->bones,
                   .count = takes ? editor->head.bones : 0u, .viewed_read = args->state->tree->bones_viewed,
                   .facts_read = args->state->bone_keys, .facts = (*args->state->bone_keys_count), .x = args->args->x,
                   .y = args->args->y, .grip = args->args->grip);
    return (bone != REDDO2D_NONE) ? editor->head.bone_lines[bone] : 0ULL;
}

int skeleton_move_clip_cut_called(const SkeletonMoveCfg *args)
{
    (void)args->args;
    return skeleton_call_clip_copied_called(&(SkeletonCallCfg){.state = args->state,
                                                               .own_clipboard = args->own_clipboard,
                                                               .own_keys_take = args->own_keys_take,
                                                               .own_toast = args->own_toast,
                                                               .own_transforms = args->own_transforms,
                                                               .args_read = &(R2dSkeletonEditorCfg){.key = NULL}}) &&
           skeleton_step_sheet_deleted_called(
               &(SkeletonStepCfg){.state = args->state,
                                  .own_dopesheet = args->own_dopesheet,
                                  .own_key_picks = args->own_key_picks,
                                  .own_keys_take = args->own_keys_take,
                                  .own_keys_under = args->own_keys_under,
                                  .own_sheet_drag = args->own_sheet_drag,
                                  .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_EDITOR_SHEET_KEYS}});
}

int skeleton_move_dragged_called(const SkeletonMoveCfg *args)
{
    // a handle under a press keeps the pointer on its line
    R2dSkeletonEditorCfg placed = *args->args;
    skeleton_read_handle_placed(&(SkeletonReadCfg){.state = args->state, .x_out = &placed.x, .y_out = &placed.y});
    return skeleton_step_drag_moved(&(SkeletonStepCfg){.state = args->state,
                                                       .own_adjust_kept = args->own_adjust_kept,
                                                       .own_bone = args->own_bone,
                                                       .own_bone_set = args->own_bone_set,
                                                       .own_bones = args->own_bones,
                                                       .own_changes = args->own_changes,
                                                       .own_compensate = args->own_compensate,
                                                       .own_compensate_made = args->own_compensate_made,
                                                       .own_constraint = args->own_constraint,
                                                       .own_deform = args->own_deform,
                                                       .own_drawn = args->own_drawn,
                                                       .own_event = args->own_event,
                                                       .own_ghosts = args->own_ghosts,
                                                       .own_highlight = args->own_highlight,
                                                       .own_inherit = args->own_inherit,
                                                       .own_key_picks = args->own_key_picks,
                                                       .own_keys_take = args->own_keys_take,
                                                       .own_mesh_made = args->own_mesh_made,
                                                       .own_mesh_text = args->own_mesh_text,
                                                       .own_new = args->own_new,
                                                       .own_origin = args->own_origin,
                                                       .own_physics = args->own_physics,
                                                       .own_picks = args->own_picks,
                                                       .own_picture = args->own_picture,
                                                       .own_picture_pixels = args->own_picture_pixels,
                                                       .own_position = args->own_position,
                                                       .own_region_drag = args->own_region_drag,
                                                       .own_sequence = args->own_sequence,
                                                       .own_shape = args->own_shape,
                                                       .own_sheet_drag = args->own_sheet_drag,
                                                       .own_drag = args->own_drag,
                                                       .own_drag_set = args->own_drag_set,
                                                       .own_mesh_edit = args->own_mesh_edit,
                                                       .own_slot = args->own_slot,
                                                       .own_tree = args->own_tree,
                                                       .own_vertex_drag = args->own_vertex_drag,
                                                       .own_vertex_write = args->own_vertex_write,
                                                       .own_viewport = args->own_viewport,
                                                       .own_visible = args->own_visible,
                                                       .own_weights_kept = args->own_weights_kept,
                                                       .own_weights_made = args->own_weights_made,
                                                       .own_weights_other = args->own_weights_other,
                                                       .own_wires = args->own_wires,
                                                       .args = &placed});
}

int skeleton_move_draw_order_keyed_called(const SkeletonMoveCfg *args)
{
    (void)args->args;
    if (!skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}) || (args->own_drawn->slots == 0u))
    {
        return 0;
    }
    unsigned int order[REDDO2D_SLOTS] = {0u};
    skeleton_read_drawn_order_shown(&(SkeletonReadCfg){.state = args->state, .order = order});
    return skeleton_step_drawn_changed(&(SkeletonStepCfg){.state = args->state,
                                                          .own_changes = args->own_changes,
                                                          .own_constraint = args->own_constraint,
                                                          .own_deform = args->own_deform,
                                                          .own_drawn = args->own_drawn,
                                                          .own_event = args->own_event,
                                                          .own_inherit = args->own_inherit,
                                                          .own_key_picks = args->own_key_picks,
                                                          .own_keys_take = args->own_keys_take,
                                                          .own_physics = args->own_physics,
                                                          .own_picture = args->own_picture,
                                                          .own_sequence = args->own_sequence,
                                                          .own_sheet_drag = args->own_sheet_drag,
                                                          .own_slot = args->own_slot,
                                                          .own_viewport = args->own_viewport,
                                                          .own_visible = args->own_visible,
                                                          .order = order,
                                                          .keys = 1});
}

int skeleton_move_field_put(const SkeletonMoveCfg *args)
{
    const R2dSkeletonFieldCfg read =
        skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = args->own_field->field});
    const R2dSkeletonFieldOwner own = r2d_skeleton_field_rule.owner(&read);
    const char *const text = args->own_field->field_text;
    const unsigned int length = args->own_field->field_length;
    args->own_field->field_open = 0;
    args->own_field->field_text[length] = '\0';
    switch (own.owner)
    {
    case R2D_SKELETON_FIELD_OF_BAR:
        skeleton_step_field_bar_put(&(SkeletonStepCfg){.state = args->state,
                                                       .own_play = args->own_play,
                                                       .own_playback = args->own_playback,
                                                       .field = args->own_field->field});
        return 0;
    case R2D_SKELETON_FIELD_OF_COLOR:
        return skeleton_step_bone_color_typed(&(SkeletonStepCfg){.state = args->state,
                                                                 .own_changes = args->own_changes,
                                                                 .own_constraint = args->own_constraint,
                                                                 .own_deform = args->own_deform,
                                                                 .own_drawn = args->own_drawn,
                                                                 .own_event = args->own_event,
                                                                 .own_ghosts = args->own_ghosts,
                                                                 .own_inherit = args->own_inherit,
                                                                 .own_key_picks = args->own_key_picks,
                                                                 .own_keys_take = args->own_keys_take,
                                                                 .own_physics = args->own_physics,
                                                                 .own_picks = args->own_picks,
                                                                 .own_picture = args->own_picture,
                                                                 .own_sequence = args->own_sequence,
                                                                 .own_shape = args->own_shape,
                                                                 .own_sheet_drag = args->own_sheet_drag,
                                                                 .own_slot = args->own_slot,
                                                                 .own_tint_words = args->own_tint_words,
                                                                 .own_tree = args->own_tree,
                                                                 .own_viewport = args->own_viewport,
                                                                 .own_visible = args->own_visible,
                                                                 .own_wires = args->own_wires,
                                                                 .text = text,
                                                                 .length = length});
    case R2D_SKELETON_FIELD_OF_SPLIT:
        skeleton_work_split_typed(
            &(SkeletonWorkCfg){.state = args->state, .own_split = args->own_split, .text = text, .length = length});
        return 0;
    case R2D_SKELETON_FIELD_OF_RENAME:
        skeleton_work_tree_name_typed(
            &(SkeletonWorkCfg){.state = args->state, .own_tree_edit = args->own_tree_edit, .text = text});
        return 0;
    case R2D_SKELETON_FIELD_OF_SEARCH:
    case R2D_SKELETON_FIELD_OF_REPLACE:
        // each typed character is in the search and in the pane
        return 0;
    case R2D_SKELETON_FIELD_OF_LENGTH:
        return skeleton_step_bone_length_typed(&(SkeletonStepCfg){.state = args->state,
                                                                  .own_bone_lengths = args->own_bone_lengths,
                                                                  .own_picks = args->own_picks,
                                                                  .text = text,
                                                                  .length = length});
    case R2D_SKELETON_FIELD_OF_TINT:
        return skeleton_step_tint_typed(&(SkeletonStepCfg){.state = args->state,
                                                           .own_changes = args->own_changes,
                                                           .own_constraint = args->own_constraint,
                                                           .own_deform = args->own_deform,
                                                           .own_drawn = args->own_drawn,
                                                           .own_event = args->own_event,
                                                           .own_ghosts = args->own_ghosts,
                                                           .own_inherit = args->own_inherit,
                                                           .own_key_picks = args->own_key_picks,
                                                           .own_keys_take = args->own_keys_take,
                                                           .own_physics = args->own_physics,
                                                           .own_picks = args->own_picks,
                                                           .own_picture = args->own_picture,
                                                           .own_sequence = args->own_sequence,
                                                           .own_shape = args->own_shape,
                                                           .own_sheet_drag = args->own_sheet_drag,
                                                           .own_slot = args->own_slot,
                                                           .own_tint = args->own_tint,
                                                           .own_tint_words = args->own_tint_words,
                                                           .own_tree = args->own_tree,
                                                           .own_viewport = args->own_viewport,
                                                           .own_visible = args->own_visible,
                                                           .own_wires = args->own_wires,
                                                           .field = own.at,
                                                           .text = text,
                                                           .length = length});
    case R2D_SKELETON_FIELD_OF_EVENT:
        return skeleton_step_event_typed(&(SkeletonStepCfg){.state = args->state,
                                                            .own_changes = args->own_changes,
                                                            .own_constraint = args->own_constraint,
                                                            .own_deform = args->own_deform,
                                                            .own_drawn = args->own_drawn,
                                                            .own_event = args->own_event,
                                                            .own_ghosts = args->own_ghosts,
                                                            .own_inherit = args->own_inherit,
                                                            .own_key_picks = args->own_key_picks,
                                                            .own_keys_take = args->own_keys_take,
                                                            .own_physics = args->own_physics,
                                                            .own_picture = args->own_picture,
                                                            .own_sequence = args->own_sequence,
                                                            .own_shape = args->own_shape,
                                                            .own_sheet_drag = args->own_sheet_drag,
                                                            .own_slot = args->own_slot,
                                                            .own_viewport = args->own_viewport,
                                                            .own_visible = args->own_visible,
                                                            .own_wires = args->own_wires,
                                                            .field = own.at,
                                                            .text = text,
                                                            .length = length});
    case R2D_SKELETON_FIELD_OF_CONSTRAINT:
        return skeleton_step_constraint_typed(&(SkeletonStepCfg){.state = args->state,
                                                                 .own_changes = args->own_changes,
                                                                 .own_constraint = args->own_constraint,
                                                                 .own_deform = args->own_deform,
                                                                 .own_drawn = args->own_drawn,
                                                                 .own_event = args->own_event,
                                                                 .own_ghosts = args->own_ghosts,
                                                                 .own_inherit = args->own_inherit,
                                                                 .own_key_picks = args->own_key_picks,
                                                                 .own_keys_take = args->own_keys_take,
                                                                 .own_physics = args->own_physics,
                                                                 .own_picture = args->own_picture,
                                                                 .own_sequence = args->own_sequence,
                                                                 .own_shape = args->own_shape,
                                                                 .own_sheet_drag = args->own_sheet_drag,
                                                                 .own_slot = args->own_slot,
                                                                 .own_viewport = args->own_viewport,
                                                                 .own_visible = args->own_visible,
                                                                 .own_wires = args->own_wires,
                                                                 .at = own.at,
                                                                 .text = text,
                                                                 .length = length});
    case R2D_SKELETON_FIELD_OF_EXPORT:
        skeleton_read_field_export_put(&(SkeletonReadCfg){.state = args->state});
        return 0;
    case R2D_SKELETON_FIELD_OF_SLIDER:
        return skeleton_move_slider_typed(&(SkeletonMoveCfg){.state = args->state,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_mesh_made = args->own_mesh_made,
                                                             .own_mesh_text = args->own_mesh_text,
                                                             .own_paths_sources = args->own_paths_sources,
                                                             .own_physics = args->own_physics,
                                                             .own_picks = args->own_picks,
                                                             .own_playback = args->own_playback,
                                                             .own_preview = args->own_preview,
                                                             .own_shape = args->own_shape,
                                                             .own_soft = args->own_soft,
                                                             .own_weights = args->own_weights,
                                                             .own_weights_copied_names = args->own_weights_copied_names,
                                                             .own_weights_kept = args->own_weights_kept,
                                                             .own_weights_leads = args->own_weights_leads,
                                                             .own_weights_lines = args->own_weights_lines,
                                                             .own_weights_locks = args->own_weights_locks,
                                                             .own_weights_made = args->own_weights_made,
                                                             .own_weights_names = args->own_weights_names,
                                                             .own_weights_other = args->own_weights_other,
                                                             .own_weights_others = args->own_weights_others,
                                                             .own_weights_set = args->own_weights_set,
                                                             .own_weights_set_made = args->own_weights_set_made,
                                                             .own_weights_stroked = args->own_weights_stroked,
                                                             .own_weights_table = args->own_weights_table,
                                                             .own_weights_tool = args->own_weights_tool,
                                                             .own_weights_welds = args->own_weights_welds,
                                                             .own_weights_work = args->own_weights_work,
                                                             .at = own.at,
                                                             .text = text,
                                                             .length = length});
    default:
        return skeleton_step_value_typed(&(SkeletonStepCfg){.state = args->state,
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
                                                            .at = own.at,
                                                            .text = text,
                                                            .length = length});
    }
}

int skeleton_move_field_step_put(const SkeletonMoveCfg *args)
{
    const float share = args->step.fine ? (args->step.steps * FIELD_FINE) : args->step.steps;
    switch (args->own.owner)
    {
    case R2D_SKELETON_FIELD_OF_SPLIT:
        skeleton_work_split_stepped(
            &(SkeletonWorkCfg){.state = args->state, .own_split = args->own_split, .up = args->step.steps > 0.0f});
        return 0;
    case R2D_SKELETON_FIELD_OF_TINT:
        return skeleton_step_tint_stepped(&(SkeletonStepCfg){.state = args->state,
                                                             .own_changes = args->own_changes,
                                                             .own_constraint = args->own_constraint,
                                                             .own_deform = args->own_deform,
                                                             .own_drawn = args->own_drawn,
                                                             .own_event = args->own_event,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_inherit = args->own_inherit,
                                                             .own_key_picks = args->own_key_picks,
                                                             .own_keys_take = args->own_keys_take,
                                                             .own_physics = args->own_physics,
                                                             .own_picks = args->own_picks,
                                                             .own_picture = args->own_picture,
                                                             .own_sequence = args->own_sequence,
                                                             .own_shape = args->own_shape,
                                                             .own_sheet_drag = args->own_sheet_drag,
                                                             .own_slot = args->own_slot,
                                                             .own_tint = args->own_tint,
                                                             .own_tint_words = args->own_tint_words,
                                                             .own_tree = args->own_tree,
                                                             .own_viewport = args->own_viewport,
                                                             .own_visible = args->own_visible,
                                                             .own_wires = args->own_wires,
                                                             .field = args->own.at,
                                                             .steps = args->step.steps});
    case R2D_SKELETON_FIELD_OF_EVENT:
        return skeleton_step_event_stepped(&(SkeletonStepCfg){.state = args->state,
                                                              .own_changes = args->own_changes,
                                                              .own_constraint = args->own_constraint,
                                                              .own_deform = args->own_deform,
                                                              .own_drawn = args->own_drawn,
                                                              .own_event = args->own_event,
                                                              .own_ghosts = args->own_ghosts,
                                                              .own_inherit = args->own_inherit,
                                                              .own_key_picks = args->own_key_picks,
                                                              .own_keys_take = args->own_keys_take,
                                                              .own_physics = args->own_physics,
                                                              .own_picture = args->own_picture,
                                                              .own_sequence = args->own_sequence,
                                                              .own_shape = args->own_shape,
                                                              .own_sheet_drag = args->own_sheet_drag,
                                                              .own_slot = args->own_slot,
                                                              .own_viewport = args->own_viewport,
                                                              .own_visible = args->own_visible,
                                                              .own_wires = args->own_wires,
                                                              .field = args->own.at,
                                                              .steps = share});
    case R2D_SKELETON_FIELD_OF_CONSTRAINT:
        return skeleton_step_constraint_stepped(&(SkeletonStepCfg){.state = args->state,
                                                                   .own_changes = args->own_changes,
                                                                   .own_constraint = args->own_constraint,
                                                                   .own_deform = args->own_deform,
                                                                   .own_drawn = args->own_drawn,
                                                                   .own_event = args->own_event,
                                                                   .own_ghosts = args->own_ghosts,
                                                                   .own_inherit = args->own_inherit,
                                                                   .own_key_picks = args->own_key_picks,
                                                                   .own_keys_take = args->own_keys_take,
                                                                   .own_physics = args->own_physics,
                                                                   .own_picture = args->own_picture,
                                                                   .own_sequence = args->own_sequence,
                                                                   .own_shape = args->own_shape,
                                                                   .own_sheet_drag = args->own_sheet_drag,
                                                                   .own_slot = args->own_slot,
                                                                   .own_viewport = args->own_viewport,
                                                                   .own_visible = args->own_visible,
                                                                   .own_wires = args->own_wires,
                                                                   .at = args->own.at,
                                                                   .steps = share});
    case R2D_SKELETON_FIELD_OF_SLIDER:
        return skeleton_move_slider_stepped(
            &(SkeletonMoveCfg){.state = args->state,
                               .own_ghosts = args->own_ghosts,
                               .own_mesh_made = args->own_mesh_made,
                               .own_mesh_text = args->own_mesh_text,
                               .own_paths_sources = args->own_paths_sources,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_playback = args->own_playback,
                               .own_preview = args->own_preview,
                               .own_shape = args->own_shape,
                               .own_soft = args->own_soft,
                               .own_weights = args->own_weights,
                               .own_weights_copied_names = args->own_weights_copied_names,
                               .own_weights_kept = args->own_weights_kept,
                               .own_weights_leads = args->own_weights_leads,
                               .own_weights_lines = args->own_weights_lines,
                               .own_weights_locks = args->own_weights_locks,
                               .own_weights_made = args->own_weights_made,
                               .own_weights_names = args->own_weights_names,
                               .own_weights_other = args->own_weights_other,
                               .own_weights_others = args->own_weights_others,
                               .own_weights_set = args->own_weights_set,
                               .own_weights_set_made = args->own_weights_set_made,
                               .own_weights_stroked = args->own_weights_stroked,
                               .own_weights_table = args->own_weights_table,
                               .own_weights_tool = args->own_weights_tool,
                               .own_weights_welds = args->own_weights_welds,
                               .own_weights_work = args->own_weights_work,
                               .at = args->own.at,
                               .steps = share});
    case R2D_SKELETON_FIELD_OF_LENGTH:
        return skeleton_move_bone_length_stepped(&(SkeletonMoveCfg){.state = args->state,
                                                                    .own_bone_lengths = args->own_bone_lengths,
                                                                    .own_picks = args->own_picks,
                                                                    .steps = share});
    default:
        return skeleton_step_value_stepped(&(SkeletonStepCfg){.state = args->state,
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
                                                              .at = args->own.at,
                                                              .steps = args->step.steps,
                                                              .fine = args->step.fine});
    }
}

int skeleton_move_field_stepped(const SkeletonMoveCfg *args)
{
    const unsigned int field = args->own_field->field;
    R2dSkeletonFieldCfg read = skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = field});
    read.text = args->name;
    const R2dSkeletonFieldStep step = r2d_skeleton_field_rule.stepped(&read);
    if ((step.steps == 0.0f) || !r2d_skeleton_field_rule.steps(&read))
    {
        return 0;
    }
    const int changed =
        skeleton_move_field_step_put(&(SkeletonMoveCfg){.state = args->state,
                                                        .own_bone_lengths = args->own_bone_lengths,
                                                        .own_bones = args->own_bones,
                                                        .own_bones_vertices = args->own_bones_vertices,
                                                        .own_changes = args->own_changes,
                                                        .own_compensate = args->own_compensate,
                                                        .own_compensate_made = args->own_compensate_made,
                                                        .own_constraint = args->own_constraint,
                                                        .own_deform = args->own_deform,
                                                        .own_drawn = args->own_drawn,
                                                        .own_event = args->own_event,
                                                        .own_ghosts = args->own_ghosts,
                                                        .own_highlight = args->own_highlight,
                                                        .own_inherit = args->own_inherit,
                                                        .own_key_picks = args->own_key_picks,
                                                        .own_keys_take = args->own_keys_take,
                                                        .own_mesh_made = args->own_mesh_made,
                                                        .own_mesh_text = args->own_mesh_text,
                                                        .own_origin = args->own_origin,
                                                        .own_paths_sources = args->own_paths_sources,
                                                        .own_physics = args->own_physics,
                                                        .own_picks = args->own_picks,
                                                        .own_picture = args->own_picture,
                                                        .own_picture_pixels = args->own_picture_pixels,
                                                        .own_playback = args->own_playback,
                                                        .own_preview = args->own_preview,
                                                        .own_region_drag = args->own_region_drag,
                                                        .own_sequence = args->own_sequence,
                                                        .own_shape = args->own_shape,
                                                        .own_sheet_drag = args->own_sheet_drag,
                                                        .own_slot = args->own_slot,
                                                        .own_soft = args->own_soft,
                                                        .own_split = args->own_split,
                                                        .own_tint = args->own_tint,
                                                        .own_tint_words = args->own_tint_words,
                                                        .own_tree = args->own_tree,
                                                        .own_values = args->own_values,
                                                        .own_values_set = args->own_values_set,
                                                        .own_vertex_drag = args->own_vertex_drag,
                                                        .own_vertex_write = args->own_vertex_write,
                                                        .own_vertices_pressed = args->own_vertices_pressed,
                                                        .own_vertices_taken = args->own_vertices_taken,
                                                        .own_viewport = args->own_viewport,
                                                        .own_visible = args->own_visible,
                                                        .own_weights = args->own_weights,
                                                        .own_weights_copied_names = args->own_weights_copied_names,
                                                        .own_weights_kept = args->own_weights_kept,
                                                        .own_weights_leads = args->own_weights_leads,
                                                        .own_weights_lines = args->own_weights_lines,
                                                        .own_weights_locks = args->own_weights_locks,
                                                        .own_weights_made = args->own_weights_made,
                                                        .own_weights_names = args->own_weights_names,
                                                        .own_weights_other = args->own_weights_other,
                                                        .own_weights_others = args->own_weights_others,
                                                        .own_weights_set = args->own_weights_set,
                                                        .own_weights_set_made = args->own_weights_set_made,
                                                        .own_weights_stroked = args->own_weights_stroked,
                                                        .own_weights_table = args->own_weights_table,
                                                        .own_weights_tool = args->own_weights_tool,
                                                        .own_weights_welds = args->own_weights_welds,
                                                        .own_weights_work = args->own_weights_work,
                                                        .own_wires = args->own_wires,
                                                        .own = r2d_skeleton_field_rule.owner(&read),
                                                        .step = step});
    skeleton_step_field_value_opened(&(SkeletonStepCfg){.state = args->state,
                                                        .own_bone_length = args->own_bone_length,
                                                        .own_constraint = args->own_constraint,
                                                        .own_event = args->own_event,
                                                        .own_field = args->own_field,
                                                        .own_physics = args->own_physics,
                                                        .own_picks = args->own_picks,
                                                        .own_sequence = args->own_sequence,
                                                        .own_slider_text = args->own_slider_text,
                                                        .own_slot = args->own_slot,
                                                        .own_split_text = args->own_split_text,
                                                        .own_tint = args->own_tint,
                                                        .own_tree = args->own_tree,
                                                        .field = field});
    return changed;
}

int skeleton_move_field_key_called(const SkeletonMoveCfg *args)
{
    if (!args->own_field->field_open)
    {
        return 0;
    }
    const int erases = cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Backspace", .cap = 16ULL});
    const int puts = cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Enter", .cap = 16ULL}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Tab", .cap = 16ULL});
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Escape", .cap = 16ULL}))
    {
        args->own_field->field_open = 0;
    }
    if (erases)
    {
        args->own_field->field_length =
            EMBED_CALL(r2d_skeleton_field_rule.erased, R2dSkeletonFieldCfg, .text = args->own_field->field_text,
                       .kept = args->own_field->field_selected ? 0u : args->own_field->field_length);
        args->own_field->field_selected = 0;
        skeleton_edit_tree_search_typed(&(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree});
        skeleton_step_replace_typed(&(SkeletonStepCfg){.state = args->state,
                                                       .own_picks = args->own_picks,
                                                       .own_replace = args->own_replace,
                                                       .own_tree = args->own_tree});
    }
    const int changed =
        puts
            ? skeleton_move_field_put(&(SkeletonMoveCfg){.state = args->state,
                                                         .own_bone_lengths = args->own_bone_lengths,
                                                         .own_bones = args->own_bones,
                                                         .own_bones_vertices = args->own_bones_vertices,
                                                         .own_changes = args->own_changes,
                                                         .own_compensate = args->own_compensate,
                                                         .own_compensate_made = args->own_compensate_made,
                                                         .own_constraint = args->own_constraint,
                                                         .own_deform = args->own_deform,
                                                         .own_drawn = args->own_drawn,
                                                         .own_event = args->own_event,
                                                         .own_field = args->own_field,
                                                         .own_ghosts = args->own_ghosts,
                                                         .own_highlight = args->own_highlight,
                                                         .own_inherit = args->own_inherit,
                                                         .own_key_picks = args->own_key_picks,
                                                         .own_keys_take = args->own_keys_take,
                                                         .own_mesh_made = args->own_mesh_made,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_origin = args->own_origin,
                                                         .own_paths_sources = args->own_paths_sources,
                                                         .own_physics = args->own_physics,
                                                         .own_picks = args->own_picks,
                                                         .own_picture = args->own_picture,
                                                         .own_picture_pixels = args->own_picture_pixels,
                                                         .own_play = args->own_play,
                                                         .own_playback = args->own_playback,
                                                         .own_preview = args->own_preview,
                                                         .own_region_drag = args->own_region_drag,
                                                         .own_sequence = args->own_sequence,
                                                         .own_shape = args->own_shape,
                                                         .own_sheet_drag = args->own_sheet_drag,
                                                         .own_slot = args->own_slot,
                                                         .own_soft = args->own_soft,
                                                         .own_split = args->own_split,
                                                         .own_tint = args->own_tint,
                                                         .own_tint_words = args->own_tint_words,
                                                         .own_tree = args->own_tree,
                                                         .own_tree_edit = args->own_tree_edit,
                                                         .own_values = args->own_values,
                                                         .own_values_set = args->own_values_set,
                                                         .own_vertex_drag = args->own_vertex_drag,
                                                         .own_vertex_write = args->own_vertex_write,
                                                         .own_vertices_pressed = args->own_vertices_pressed,
                                                         .own_vertices_taken = args->own_vertices_taken,
                                                         .own_viewport = args->own_viewport,
                                                         .own_visible = args->own_visible,
                                                         .own_weights = args->own_weights,
                                                         .own_weights_copied_names = args->own_weights_copied_names,
                                                         .own_weights_kept = args->own_weights_kept,
                                                         .own_weights_leads = args->own_weights_leads,
                                                         .own_weights_lines = args->own_weights_lines,
                                                         .own_weights_locks = args->own_weights_locks,
                                                         .own_weights_made = args->own_weights_made,
                                                         .own_weights_names = args->own_weights_names,
                                                         .own_weights_other = args->own_weights_other,
                                                         .own_weights_others = args->own_weights_others,
                                                         .own_weights_set = args->own_weights_set,
                                                         .own_weights_set_made = args->own_weights_set_made,
                                                         .own_weights_stroked = args->own_weights_stroked,
                                                         .own_weights_table = args->own_weights_table,
                                                         .own_weights_tool = args->own_weights_tool,
                                                         .own_weights_welds = args->own_weights_welds,
                                                         .own_weights_work = args->own_weights_work,
                                                         .own_wires = args->own_wires})
            : skeleton_move_field_stepped(&(SkeletonMoveCfg){.state = args->state,
                                                             .own_bone_length = args->own_bone_length,
                                                             .own_bone_lengths = args->own_bone_lengths,
                                                             .own_bones = args->own_bones,
                                                             .own_bones_vertices = args->own_bones_vertices,
                                                             .own_changes = args->own_changes,
                                                             .own_compensate = args->own_compensate,
                                                             .own_compensate_made = args->own_compensate_made,
                                                             .own_constraint = args->own_constraint,
                                                             .own_deform = args->own_deform,
                                                             .own_drawn = args->own_drawn,
                                                             .own_event = args->own_event,
                                                             .own_field = args->own_field,
                                                             .own_ghosts = args->own_ghosts,
                                                             .own_highlight = args->own_highlight,
                                                             .own_inherit = args->own_inherit,
                                                             .own_key_picks = args->own_key_picks,
                                                             .own_keys_take = args->own_keys_take,
                                                             .own_mesh_made = args->own_mesh_made,
                                                             .own_mesh_text = args->own_mesh_text,
                                                             .own_origin = args->own_origin,
                                                             .own_paths_sources = args->own_paths_sources,
                                                             .own_physics = args->own_physics,
                                                             .own_picks = args->own_picks,
                                                             .own_picture = args->own_picture,
                                                             .own_picture_pixels = args->own_picture_pixels,
                                                             .own_playback = args->own_playback,
                                                             .own_preview = args->own_preview,
                                                             .own_region_drag = args->own_region_drag,
                                                             .own_sequence = args->own_sequence,
                                                             .own_shape = args->own_shape,
                                                             .own_sheet_drag = args->own_sheet_drag,
                                                             .own_slider_text = args->own_slider_text,
                                                             .own_slot = args->own_slot,
                                                             .own_soft = args->own_soft,
                                                             .own_split = args->own_split,
                                                             .own_split_text = args->own_split_text,
                                                             .own_tint = args->own_tint,
                                                             .own_tint_words = args->own_tint_words,
                                                             .own_tree = args->own_tree,
                                                             .own_values = args->own_values,
                                                             .own_values_set = args->own_values_set,
                                                             .own_vertex_drag = args->own_vertex_drag,
                                                             .own_vertex_write = args->own_vertex_write,
                                                             .own_vertices_pressed = args->own_vertices_pressed,
                                                             .own_vertices_taken = args->own_vertices_taken,
                                                             .own_viewport = args->own_viewport,
                                                             .own_visible = args->own_visible,
                                                             .own_weights = args->own_weights,
                                                             .own_weights_copied_names = args->own_weights_copied_names,
                                                             .own_weights_kept = args->own_weights_kept,
                                                             .own_weights_leads = args->own_weights_leads,
                                                             .own_weights_lines = args->own_weights_lines,
                                                             .own_weights_locks = args->own_weights_locks,
                                                             .own_weights_made = args->own_weights_made,
                                                             .own_weights_names = args->own_weights_names,
                                                             .own_weights_other = args->own_weights_other,
                                                             .own_weights_others = args->own_weights_others,
                                                             .own_weights_set = args->own_weights_set,
                                                             .own_weights_set_made = args->own_weights_set_made,
                                                             .own_weights_stroked = args->own_weights_stroked,
                                                             .own_weights_table = args->own_weights_table,
                                                             .own_weights_tool = args->own_weights_tool,
                                                             .own_weights_welds = args->own_weights_welds,
                                                             .own_weights_work = args->own_weights_work,
                                                             .own_wires = args->own_wires,
                                                             .name = args->args->name});
    return changed ? 2 : 1;
}

void skeleton_move_field_closed_called(const SkeletonMoveCfg *args)
{
    skeleton_edit_field_closed_called(&(SkeletonEditCfg){
        .state = args->state, .own_field = args->own_field, .own_tree_edit = args->own_tree_edit, .args = args->args});
}

int skeleton_move_slider_number_put(const SkeletonMoveCfg *args)
{
    const char *const key = args->state->editor->key;
    int changed = 0;
    if (args->pane == R2D_SKELETON_PANE_PREVIEW)
    {
        (void)skeleton_call_preview_valued_called(
            &(SkeletonCallCfg){.state = args->state,
                               .own_preview = args->own_preview,
                               .args_read = &(R2dSkeletonEditorCfg){.at = args->at, .place = args->number}});
        skeleton_work_preview_released(&(SkeletonWorkCfg){.state = args->state, .own_preview = args->own_preview});
    }
    else if (args->pane == R2D_SKELETON_PANE_WEIGHTS)
    {
        const float counted = (args->number - 1.0f) / (WEIGHTS_BONES_MOST - 1.0f);
        const float shared =
            (args->at == R2D_SKELETON_WEIGHTS_SIZE)
                ? skeleton_read_soft_share(&(SkeletonReadCfg){.state = args->state, .radius = args->number})
                : (0.01f * args->number);
        changed = skeleton_step_weights_slid_called(&(SkeletonStepCfg){
            .state = args->state,
            .own_mesh_made = args->own_mesh_made,
            .own_mesh_text = args->own_mesh_text,
            .own_paths_sources = args->own_paths_sources,
            .own_physics = args->own_physics,
            .own_shape = args->own_shape,
            .own_soft = args->own_soft,
            .own_weights = args->own_weights,
            .own_weights_copied_names = args->own_weights_copied_names,
            .own_weights_kept = args->own_weights_kept,
            .own_weights_leads = &(*args->own_weights_leads),
            .own_weights_made = args->own_weights_made,
            .own_weights_other = args->own_weights_other,
            .own_weights_set = args->own_weights_set,
            .own_weights_set_made = args->own_weights_set_made,
            .own_weights_stroked = args->own_weights_stroked,
            .own_weights_table = args->own_weights_table,
            .own_weights_tool = args->own_weights_tool,
            .own_weights_welds = &(*args->own_weights_welds),
            .own_weights_work = args->own_weights_work,
            .args = &(R2dSkeletonEditorCfg){
                .key = key,
                .at = args->at,
                .place = skeleton_read_weights_counts(&(SkeletonReadCfg){.state = args->state, .at = args->at})
                             ? counted
                             : shared}});
        skeleton_step_weights_released(&(SkeletonStepCfg){.state = args->state,
                                                          .own_mesh_made = args->own_mesh_made,
                                                          .own_mesh_text = args->own_mesh_text,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_weights = args->own_weights,
                                                          .own_weights_lines = args->own_weights_lines,
                                                          .own_weights_locks = args->own_weights_locks,
                                                          .own_weights_names = args->own_weights_names,
                                                          .own_weights_others = args->own_weights_others,
                                                          .own_weights_set = args->own_weights_set,
                                                          .own_weights_set_made = args->own_weights_set_made,
                                                          .own_weights_table = args->own_weights_table,
                                                          .own_weights_tool = args->own_weights_tool});
    }
    else if (args->pane == R2D_SKELETON_PANE_MESH_TOOLS)
    {
        skeleton_step_soft_slid_called(&(SkeletonStepCfg){
            .state = args->state,
            .own_soft = args->own_soft,
            .args = &(R2dSkeletonEditorCfg){.at = args->at,
                                            .place = (args->at == R2D_SKELETON_SOFT_SIZE)
                                                         ? skeleton_read_soft_share(&(SkeletonReadCfg){
                                                               .state = args->state, .radius = args->number})
                                                         : (0.01f * args->number)}});
        skeleton_work_soft_released(&(SkeletonWorkCfg){.state = args->state, .own_soft = args->own_soft});
    }
    else if (args->pane == R2D_SKELETON_PANE_PLAYBACK)
    {
        // a number below 0 is 0, and the slider keeps the number inside its ends
        skeleton_call_playback_slid_called(&(SkeletonCallCfg){
            .state = args->state,
            .own_playback = args->own_playback,
            .args_read = &(R2dSkeletonEditorCfg){.at = args->at,
                                                 .to = (unsigned int)arith_round_f32(arith_clamp_f32(
                                                     args->number, 0.0f, (float)R2D_SKELETON_FRAMES_MOST))}});
        changed = skeleton_move_playback_released_called(&(SkeletonMoveCfg){
            .state = args->state, .own_playback = args->own_playback, .args = &(R2dSkeletonEditorCfg){.key = key}});
    }
    else if (args->pane == R2D_SKELETON_PANE_AUDIO)
    {
        // the volume goes from 0 to 100
        const float volume = arith_clamp_f32(args->number, 0.0f, (float)R2D_SKELETON_AUDIO_VOLUME_MOST);
        EMBED_CALL(r2d_skeleton_audio.loudness, R2dSkeletonAudioCfg, .volume = (unsigned int)arith_round_f32(volume),
                   .muted = skeleton_read_audio_shown(&(SkeletonReadCfg){.state = args->state}).muted);
    }
    else if (args->pane == R2D_SKELETON_PANE_EXPORT)
    {
        // a number below 0 is 0, and the panel stops at the last frame
        EMBED_CALL(r2d_skeleton_export_preview.framed, R2dSkeletonExportPreviewCfg,
                   .at = (unsigned int)arith_round_f32(arith_clamp_f32(args->number, 0.0f, (float)(1u << 20u))));
    }
    else
    {
        skeleton_work_ghosts_number_put(&(SkeletonWorkCfg){
            .state = args->state, .own_ghosts = args->own_ghosts, .at = args->at, .number_f32 = args->number});
    }
    return changed;
}

int skeleton_move_slider_typed(const SkeletonMoveCfg *args)
{
    unsigned int place = 0u;
    const unsigned int pane =
        skeleton_call_slider_pane(&(SkeletonCallCfg){.state = args->state, .at = args->at, .place_out = &place});
    char act = '=';
    float operand = 0.0f;
    if ((pane == R2D_SKELETON_PANES) || !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text,
                                                    .length = args->length, .act_out = &act, .number_out = &operand))
    {
        return 0;
    }
    return skeleton_move_slider_number_put(&(SkeletonMoveCfg){
        .state = args->state,
        .own_ghosts = args->own_ghosts,
        .own_mesh_made = args->own_mesh_made,
        .own_mesh_text = args->own_mesh_text,
        .own_paths_sources = args->own_paths_sources,
        .own_physics = args->own_physics,
        .own_picks = args->own_picks,
        .own_playback = args->own_playback,
        .own_preview = args->own_preview,
        .own_shape = args->own_shape,
        .own_soft = args->own_soft,
        .own_weights = args->own_weights,
        .own_weights_copied_names = args->own_weights_copied_names,
        .own_weights_kept = args->own_weights_kept,
        .own_weights_leads = args->own_weights_leads,
        .own_weights_lines = args->own_weights_lines,
        .own_weights_locks = args->own_weights_locks,
        .own_weights_made = args->own_weights_made,
        .own_weights_names = args->own_weights_names,
        .own_weights_other = args->own_weights_other,
        .own_weights_others = args->own_weights_others,
        .own_weights_set = args->own_weights_set,
        .own_weights_set_made = args->own_weights_set_made,
        .own_weights_stroked = args->own_weights_stroked,
        .own_weights_table = args->own_weights_table,
        .own_weights_tool = args->own_weights_tool,
        .own_weights_welds = args->own_weights_welds,
        .own_weights_work = args->own_weights_work,
        .pane = pane,
        .at = place,
        .number = EMBED_CALL(
            r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
            .number = skeleton_read_slider_number(&(SkeletonReadCfg){.state = args->state, .pane = pane, .at = place}),
            .operand = operand)});
}

int skeleton_move_slider_stepped(const SkeletonMoveCfg *args)
{
    unsigned int place = 0u;
    const unsigned int pane =
        skeleton_call_slider_pane(&(SkeletonCallCfg){.state = args->state, .at = args->at, .place_out = &place});
    return (pane != R2D_SKELETON_PANES) &&
           skeleton_move_slider_number_put(&(SkeletonMoveCfg){
               .state = args->state,
               .own_ghosts = args->own_ghosts,
               .own_mesh_made = args->own_mesh_made,
               .own_mesh_text = args->own_mesh_text,
               .own_paths_sources = args->own_paths_sources,
               .own_physics = args->own_physics,
               .own_picks = args->own_picks,
               .own_playback = args->own_playback,
               .own_preview = args->own_preview,
               .own_shape = args->own_shape,
               .own_soft = args->own_soft,
               .own_weights = args->own_weights,
               .own_weights_copied_names = args->own_weights_copied_names,
               .own_weights_kept = args->own_weights_kept,
               .own_weights_leads = args->own_weights_leads,
               .own_weights_lines = args->own_weights_lines,
               .own_weights_locks = args->own_weights_locks,
               .own_weights_made = args->own_weights_made,
               .own_weights_names = args->own_weights_names,
               .own_weights_other = args->own_weights_other,
               .own_weights_others = args->own_weights_others,
               .own_weights_set = args->own_weights_set,
               .own_weights_set_made = args->own_weights_set_made,
               .own_weights_stroked = args->own_weights_stroked,
               .own_weights_table = args->own_weights_table,
               .own_weights_tool = args->own_weights_tool,
               .own_weights_welds = args->own_weights_welds,
               .own_weights_work = args->own_weights_work,
               .pane = pane,
               .at = place,
               .number =
                   skeleton_read_slider_number(&(SkeletonReadCfg){.state = args->state, .pane = pane, .at = place}) +
                   args->steps});
}
