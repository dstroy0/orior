// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_make_view.c: what the view of the skeleton editor shows, from the records of the state machine
#include "skeleton_make.h"

void skeleton_make_shown(const SkeletonMakeCfg *args, R2dSkeletonEditorShown *shown_out)
{
    skeleton_work_cursor_hold(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .held_i32 = 1});
    skeleton_step_sync_viewed(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    skeleton_act_deform_states(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    // the rows of the draw order go to their places before the slots get their states
    skeleton_step_drawn_states(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    skeleton_act_visible_states(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_event_states(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    skeleton_act_skin_states(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    skeleton_step_picks_states(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_constraint_picks_states(&(SkeletonEditCfg){.state = args->state});
    skeleton_step_ghosts_followed(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    skeleton_move_highlight_followed(&(SkeletonMoveCfg){.state = args->state, .owns = args->owns});
    skeleton_call_metrics_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    skeleton_call_exporter_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int states[REDDO2D_TOOLS];
    skeleton_work_key_states(&(SkeletonWorkCfg){.state = args->state, .states = states});
    unsigned int position_count = 0u;
    const R2dSkeletonPosition *const positions = skeleton_call_positions(
        &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .count_out = &position_count});
    *shown_out = (R2dSkeletonEditorShown){
        .key = editor->key,
        .head = &editor->head,
        .frame = args->state->viewport->posed ? &args->state->viewport->posed_frame : &args->state->viewport->frame,
        .bones = args->state->viewport->bones,
        .tool = args->state->tools->tool,
        .axes = args->state->tools->axes,
        .tree = args->state->tree->tree,
        .rows = args->state->tree->rows,
        .tree_seen = args->state->tree->tree_seen,
        .seen = args->state->tree->seen,
        .tree_filter =
            R2D_SKELETON_TREE_FILTER_ALL & ~skeleton_read_tree_filter_bits(&(SkeletonReadCfg){.state = args->state}),
        .tree_filtering = args->state->tree->tree_filtering,
        .tree_filter_open = args->state->tree->tree_filter_open,
        .search_text = args->state->tree->search_text,
        .search_length = args->state->tree->search_length,
        .search_wrong = args->state->tree->search_wrong,
        .searching = (args->state->tree->search_length != 0ULL) && !args->state->tree->search_wrong,
        .search_filters = args->state->tree->tree_filtering && args->state->tree->search_filters,
        .replace = skeleton_read_replace_shown(&(SkeletonReadCfg){.state = args->state}),
        .weights = skeleton_step_weights_shown(&(SkeletonStepCfg){.state = args->state, .owns = args->owns}),
        .panes = *args->state->panes,
        .soft = skeleton_call_soft_shown(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}),
        .lists = skeleton_read_lists_shown(&(SkeletonReadCfg){.state = args->state}),
        .playback = skeleton_read_playback_shown(&(SkeletonReadCfg){.state = args->state}),
        .ghosts = skeleton_read_ghosts_shown(&(SkeletonReadCfg){.state = args->state}),
        .highlight = skeleton_read_highlight_shown(&(SkeletonReadCfg){.state = args->state}),
        .metrics = skeleton_read_metrics_shown(&(SkeletonReadCfg){.state = args->state}),
        .problems = skeleton_read_problems_shown(&(SkeletonReadCfg){.state = args->state}),
        .exporter = skeleton_read_exporter_shown(&(SkeletonReadCfg){.state = args->state}),
        .outline = skeleton_read_outline_shown(&(SkeletonReadCfg){.state = args->state}),
        .toast = args->state->toast->text,
        .timeline = skeleton_read_timeline_shown(&(SkeletonReadCfg){.state = args->state}),
        .audio = skeleton_read_audio_shown(&(SkeletonReadCfg){.state = args->state}),
        .moment = skeleton_read_moment(&(SkeletonReadCfg){.state = args->state}),
        .part = skeleton_read_part(&(SkeletonReadCfg){.state = args->state}),
        .picture = skeleton_read_picture_frame(&(SkeletonReadCfg){.state = args->state}),
        .picture_row = args->state->picture->row,
        .mode = editor->mode,
        .span = &args->state->play->span,
        .at = args->state->play->at,
        .playing = args->state->play->playing,
        .loop = args->state->play->loop,
        .sheet = args->state->dopesheet->sheet,
        .sheet_rows = args->state->dopesheet->sheet_rows,
        .keys = args->state->dopesheet->keys,
        .key_count = args->state->dopesheet->key_count,
        .frames = args->state->play->span.frames,
        .sheet_first = args->state->dopesheet->sheet_first,
        .boxing = args->state->dopesheet->boxing,
        .box = {args->state->dopesheet->box[0], args->state->dopesheet->box[1], args->state->dopesheet->box[2],
                args->state->dopesheet->box[3]},
        .key_states = {states[0], states[1], states[2], states[3]},
        .auto_key = args->state->tools->auto_key,
        .compensate = skeleton_read_compensating(&(SkeletonReadCfg){.state = args->state}),
        .compensated = skeleton_call_compensated(&(SkeletonCallCfg){.state = args->state}),
        .tab = args->state->graph->tab,
        .graph = args->state->graph->graph,
        .graph_rows = args->state->graph->graph_rows,
        .graph_keys = args->state->graph->graph_keys,
        .graph_key_count = args->state->graph->graph_key_count,
        .graph_points = args->state->graph->graph_points,
        .graph_point_count = args->state->graph->graph_point_count,
        .graph_first = args->state->graph->graph_first,
        .plot = {args->state->graph->plot[0], args->state->graph->plot[1], args->state->graph->plot[2],
                 args->state->graph->plot[3]},
        .graph_auto = args->state->graph->graph_auto,
        .plot_boxing = args->state->graph->plot_boxing,
        .plot_box = {args->state->graph->plot_box[0], args->state->graph->plot_box[1], args->state->graph->plot_box[2],
                     args->state->graph->plot_box[3]},
        .graph_axes = R2D_SKELETON_GRAPH_AXES & ~args->state->graph->graph_axes_off,
        .graph_snapping = !args->state->graph->graph_snap_off,
        .plot_snapped = args->state->graph->plot_snapped,
        .plot_snap = args->state->graph->plot_snap,
        .graph_shape = args->state->graph->graph_shape,
        .graph_stored = skeleton_read_store_points(&(SkeletonReadCfg){.state = args->state}),
        .graph_storing = skeleton_read_store_held(&(SkeletonReadCfg){.state = args->state}),
        .graph_favor_mode = skeleton_read_favor_mode(&(SkeletonReadCfg){.state = args->state}),
        .graph_favor = skeleton_read_favor_place(&(SkeletonReadCfg){.state = args->state}),
        .graph_favoring = skeleton_read_favor_held(&(SkeletonReadCfg){.state = args->state}),
        .locked = args->state->graph->locked[skeleton_read_foot(&(SkeletonReadCfg){.state = args->state})],
        .filter = skeleton_read_filter_mask(&(SkeletonReadCfg){
            .state = args->state, .foot = skeleton_read_foot(&(SkeletonReadCfg){.state = args->state})}),
        .filtering = args->state->graph->filtering[skeleton_read_foot(&(SkeletonReadCfg){.state = args->state})],
        .filter_open = args->state->graph->filter_open,
        .sheet_shift = args->state->dopesheet->sheet_shift,
        .sheet_offset = args->state->dopesheet->sheet_offset,
        .sheet_adjust = args->state->dopesheet->sheet_adjust,
        .sheet_current = args->state->dopesheet->sheet_current,
        .sync_sheeted = skeleton_read_sync_sheeted(&(SkeletonReadCfg){.state = args->state}),
        .view_settings =
            {skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_TOOLBAR}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_ROWS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SYNC}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKIN_NAMES}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_TREE_SKIN}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_VIEWPORT_SKIN}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKELETON_NAMES}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_CONFIRM}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_DOUBLE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SCROLL}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_TOOLTIPS}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SLOT_PATHS}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SHEET_PAUSE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SHEET_FRAME}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SHEET_KEY}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_GRAPH_DRAG}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_GRAPH_FRAME}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_GRAPH_KEY}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_MIDDLE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_ZOOM}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_ANISOTROPIC}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_EDGES}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_MISSING}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_BACKFACE}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_HIGHLIGHT}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_HIGHLIGHT_SMOOTH}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_MOMENTUM}),
             skeleton_read_setting_on(
                 &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SMOOTH_SCROLL}),
             skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_PIXEL_GRID})},
        .bones_shown = args->state->tree->bones_viewed,
        .field_open = args->state->field->field_open,
        .field = args->state->field->field,
        .field_text = args->state->field->field_text,
        .field_length = args->state->field->field_length,
        .field_selected = args->state->field->field_selected,
        .loop_ends = {args->state->play->loop_ends[0], args->state->play->loop_ends[1]},
        .sheet_boxes = &args->state->dopesheet->sheet_boxes[0][0],
        .sheet_box_count = args->state->dopesheet->sheet_box_count,
        // the bones that Bind holds stand lit in place of the selection
        .bone_picks =
            (skeleton_read_weights_bound(&(SkeletonReadCfg){.state = args->state}) != EMBED_NULL)
                ? skeleton_read_weights_bound(&(SkeletonReadCfg){.state = args->state})
                : (skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}) ? args->state->picks->bone_picks
                                                                                      : EMBED_NULL),
        .slot_picks = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state})
                          ? args->state->picks->slot_picks
                          : EMBED_NULL,
        .bone_boxing = skeleton_read_box_shown(&(SkeletonReadCfg){.state = args->state}),
        .bone_box = {args->state->picks->bone_box[0], args->state->picks->bone_box[1], args->state->picks->bone_box[2],
                     args->state->picks->bone_box[3]},
        .outlines = args->state->viewport->outlines,
        .outline_count = args->state->viewport->outline_count,
        .outline_places = args->state->viewport->outline_places,
        .shape_slot = (args->state->shape->shape != 0u) ? (args->state->shape->shape - 1u) : REDDO2D_NONE,
        .shape_type = args->state->shape->shape_type,
        .shape_closed = args->state->shape->shape_closed,
        .shape_constant = args->state->shape->shape_constant,
        .shape_inverse = args->state->shape->shape_inverse,
        .shape_convex = args->state->shape->shape_convex,
        .vertex_picks = args->state->shape->vertex_picks,
        .origin = skeleton_work_origin(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
        .origin_circled = skeleton_read_origin_circled(&(SkeletonReadCfg){.state = args->state}),
        .camera = skeleton_read_camera(&(SkeletonReadCfg){.state = args->state}),
        .handles = skeleton_work_handles(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
        .handle_lit = skeleton_read_handle_lit(&(SkeletonReadCfg){.state = args->state}),
        .bone_tip = skeleton_work_bone_tip(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
        .positions = positions,
        .position_count = position_count,
        .tool_last = args->state->tools->tool_last,
        // Edit Path shows only in setup mode, with a path, a `boundingbox` or a clip as the selection
        .path_editing = (args->state->shape->path_editing && (args->state->shape->shape != 0u) &&
                         (editor->mode == R2D_SKELETON_EDITOR_SETUP))
                            ? 1u
                            : 0u,
        .path_tool = args->state->shape->path_tool,
        .properties = skeleton_call_properties(&(SkeletonCallCfg){.state = args->state}),
        .new_offered = skeleton_read_new_offered(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u,
        .parent_offered = skeleton_read_parent_shown(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u,
        .attachment_parents = skeleton_read_attachment_parents(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u,
        .mesh_offered = skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state}),
        .mesh_wireframe =
            (skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state}) != R2D_SKELETON_MESH_NONE)
                ? args->state->tree->tree[args->state->picked->attachment_row].wireframe
                : 0u,
        .mesh_inherits =
            (skeleton_read_mesh_offered(&(SkeletonReadCfg){.state = args->state}) == R2D_SKELETON_MESH_LINKED)
                ? args->state->tree->tree[args->state->picked->attachment_row].inherits
                : 0u,
        .picked_row = skeleton_read_picked_row(&(SkeletonReadCfg){.state = args->state}),
        .rows_taken = skeleton_read_rows_taken(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u,
        .animation_layered = skeleton_call_animation_layered(&(SkeletonCallCfg){.state = args->state}),
        .exports = skeleton_call_exports(&(SkeletonCallCfg){.state = args->state}),
        .folder_offered = skeleton_call_folder_offered(&(SkeletonCallCfg){.state = args->state}) ? 1u : 0u,
        .skin_adding = args->state->picked->skin_adding ? 1u : 0u,
        .duplicate_open = args->state->picked->duplicate_open,
        .duplicate_offers = skeleton_read_duplicate_offers(&(SkeletonReadCfg){.state = args->state}),
        .duplicate_options = args->state->picked->duplicate_options,
        .duplicate_skin = (args->state->picked->merge_into[0] == '\0')
                              ? args->state->picked->skin_picked
                              : ((args->state->picked->merge_slot != REDDO2D_NONE) ? args->state->picked->merge_name
                                                                                   : args->state->picked->merge_from),
        .duplicate_into = args->state->picked->merge_into,
        .resize_name = skeleton_read_resize_shown(&(SkeletonReadCfg){.state = args->state}),
        .framed = args->state->viewport->framed,
        .pixels = args->state->tools->pixels,
        .options = skeleton_read_options(&(SkeletonReadCfg){.state = args->state}),
        .takes = skeleton_read_kinds_taken(&(SkeletonReadCfg){.state = args->state}),
        .bone_hovered = skeleton_move_bone_hovered(&(SkeletonMoveCfg){.state = args->state}),
        .pasting = skeleton_read_transforms_asking(&(SkeletonReadCfg){.state = args->state}),
        .pointed = skeleton_read_bone_pointing(&(SkeletonReadCfg){.state = args->state}),
        .choosing = skeleton_read_choosing(&(SkeletonReadCfg){.state = args->state}),
        .choosing_kind = skeleton_read_choose_kind(&(SkeletonReadCfg){.state = args->state}),
        .choosing_path = skeleton_read_constraint_path(&(SkeletonReadCfg){.state = args->state}),
        .constraint_kinds = skeleton_edit_choose_offered(&(SkeletonEditCfg){.state = args->state, .owns = args->owns}),
        .parenting =
            skeleton_read_image_parenting(&(SkeletonReadCfg){.state = args->state})
                ? R2D_SKELETON_PARENTING_IMAGE
                : (skeleton_read_parenting(&(SkeletonReadCfg){.state = args->state}) ? R2D_SKELETON_PARENTING_ATTACHMENT
                   : skeleton_read_slot_parenting(&(SkeletonReadCfg){.state = args->state})
                       ? R2D_SKELETON_PARENTING_SLOT
                       : (skeleton_read_bone_parenting(&(SkeletonReadCfg){.state = args->state})
                              ? R2D_SKELETON_PARENTING_BONE
                              : 0u)),
        .bone_parents = skeleton_read_bone_parents(&(SkeletonReadCfg){.state = args->state}) ? 1u : 0u};
    shown_out->tag_count = skeleton_work_tags_read(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .tags_out = &shown_out->tags});
    skeleton_work_bone_keys_shown(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .shown_out = &shown_out->bone});
    skeleton_act_slot_shown(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .shown_out_slot_shown = &shown_out->slot});
    shown_out->tint = skeleton_step_tint_shown(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    skeleton_call_event_shown(
        &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .shown_out_out = &shown_out->event});
    skeleton_call_constraint_shown(
        &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .shown_out = &shown_out->constraint});
    skeleton_act_picker_shown(&(SkeletonActCfg){.state = args->state,
                                                .owns = args->owns,
                                                .bone = &shown_out->bone,
                                                .slot_read = &shown_out->slot,
                                                .shown_out_out = &shown_out->picker});
    skeleton_act_split_shown(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .shown_out_split_shown = &shown_out->split});
    skeleton_act_tree_edit_shown(
        &(SkeletonActCfg){.state = args->state, .shown_out_tree_edit_shown = &shown_out->tree_edit});
    shown_out->bone_look_count =
        skeleton_read_bone_looks(&(SkeletonReadCfg){.state = args->state, .looks_out = &shown_out->bone_looks});
    skeleton_act_preview_shown(&(SkeletonActCfg){.state = args->state, .shown_preview_shown = &shown_out->preview});
    shown_out->vertex_deforms = skeleton_read_deform_marks(&(SkeletonReadCfg){.state = args->state});
    skeleton_edit_paths_new_shown(&(SkeletonEditCfg){.state = args->state, .shown_out_out = shown_out});
    skeleton_step_mesh_shown(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .shown_out = &shown_out->mesh});
    skeleton_edit_wires_shown(&(SkeletonEditCfg){.state = args->state, .shown_out_out = shown_out});
    skeleton_read_sheet_viewed(&(SkeletonReadCfg){
        .state = args->state, .from_out = &shown_out->sheet_from, .across_out = &shown_out->sheet_across});
    skeleton_read_values_shown(&(SkeletonReadCfg){.state = args->state, .texts = shown_out->values});
    skeleton_work_cursor_hold(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .held_i32 = 0});
}
