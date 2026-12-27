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
    return skeleton_call_clip_copied_called(&(SkeletonCallCfg){
               .state = args->state, .owns = args->owns, .args_read = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}}) &&
           skeleton_step_sheet_deleted_called(
               &(SkeletonStepCfg){.state = args->state,
                                  .owns = args->owns,
                                  .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_EDITOR_SHEET_KEYS}});
}

int skeleton_move_dragged_called(const SkeletonMoveCfg *args)
{
    // a handle under a press keeps the pointer on its line
    R2dSkeletonEditorCfg placed = *args->args;
    skeleton_read_handle_placed(&(SkeletonReadCfg){.state = args->state, .x_out = &placed.x, .y_out = &placed.y});
    return skeleton_step_drag_moved(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .args = &placed});
}

int skeleton_move_draw_order_keyed_called(const SkeletonMoveCfg *args)
{
    if (!skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state}) || (args->owns->drawn->slots == 0u))
    {
        return 0;
    }
    if (skeleton_read_drawn_foldered(&(SkeletonReadCfg){.state = args->state, .row = args->args->at}))
    {
        return skeleton_step_drawn_folder_keyed(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = args->args->at});
    }
    unsigned int order[REDDO2D_SLOTS] = {0u};
    skeleton_read_drawn_order_shown(&(SkeletonReadCfg){.state = args->state, .order = order});
    return skeleton_step_drawn_changed(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .order = order, .keys = 1});
}

int skeleton_move_field_put(const SkeletonMoveCfg *args)
{
    const R2dSkeletonFieldCfg read =
        skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = args->owns->field->field});
    const R2dSkeletonFieldOwner own = r2d_skeleton_field_rule.owner(&read);
    const char *const text = args->owns->field->field_text;
    const unsigned int length = args->owns->field->field_length;
    args->owns->field->field_open = 0;
    args->owns->field->field_text[length] = '\0';
    switch (own.owner)
    {
    case R2D_SKELETON_FIELD_OF_BAR:
        skeleton_step_field_bar_put(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .field = args->owns->field->field});
        return 0;
    case R2D_SKELETON_FIELD_OF_COLOR:
        return skeleton_step_bone_color_typed(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .text = text, .length = length});
    case R2D_SKELETON_FIELD_OF_SPLIT:
        skeleton_work_split_typed(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .text = text, .length = length});
        return 0;
    case R2D_SKELETON_FIELD_OF_RENAME:
        skeleton_work_tree_name_typed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .text = text});
        return 0;
    case R2D_SKELETON_FIELD_OF_SEARCH:
    case R2D_SKELETON_FIELD_OF_REPLACE:
        // each typed character is in the search and in the pane
        return 0;
    case R2D_SKELETON_FIELD_OF_LENGTH:
        return skeleton_step_bone_length_typed(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .text = text, .length = length});
    case R2D_SKELETON_FIELD_OF_TINT:
        return skeleton_step_tint_typed(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .field = own.at, .text = text, .length = length});
    case R2D_SKELETON_FIELD_OF_EVENT:
        return skeleton_step_event_typed(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .field = own.at, .text = text, .length = length});
    case R2D_SKELETON_FIELD_OF_CONSTRAINT:
        return skeleton_step_constraint_typed(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = own.at, .text = text, .length = length});
    case R2D_SKELETON_FIELD_OF_GRID:
        return skeleton_step_grid_typed(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = own.at, .text = text, .length = length});
    case R2D_SKELETON_FIELD_OF_EXPORT:
        skeleton_read_field_export_put(&(SkeletonReadCfg){.state = args->state});
        return 0;
    case R2D_SKELETON_FIELD_OF_SLIDER:
        return skeleton_move_slider_typed(
            &(SkeletonMoveCfg){.state = args->state, .owns = args->owns, .at = own.at, .text = text, .length = length});
    default:
        return skeleton_step_value_typed(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = own.at, .text = text, .length = length});
    }
}

int skeleton_move_field_step_put(const SkeletonMoveCfg *args)
{
    const float share = args->step.fine ? (args->step.steps * FIELD_FINE) : args->step.steps;
    switch (args->own.owner)
    {
    case R2D_SKELETON_FIELD_OF_SPLIT:
        skeleton_work_split_stepped(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .up = args->step.steps > 0.0f});
        return 0;
    case R2D_SKELETON_FIELD_OF_TINT:
        return skeleton_step_tint_stepped(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .field = args->own.at, .steps = args->step.steps});
    case R2D_SKELETON_FIELD_OF_EVENT:
        return skeleton_step_event_stepped(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .field = args->own.at, .steps = share});
    case R2D_SKELETON_FIELD_OF_CONSTRAINT:
        return skeleton_step_constraint_stepped(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = args->own.at, .steps = share});
    case R2D_SKELETON_FIELD_OF_GRID:
        return skeleton_step_grid_stepped(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = args->own.at, .steps = share});
    case R2D_SKELETON_FIELD_OF_SLIDER:
        return skeleton_move_slider_stepped(
            &(SkeletonMoveCfg){.state = args->state, .owns = args->owns, .at = args->own.at, .steps = share});
    case R2D_SKELETON_FIELD_OF_LENGTH:
        return skeleton_move_bone_length_stepped(
            &(SkeletonMoveCfg){.state = args->state, .owns = args->owns, .steps = share});
    default:
        return skeleton_step_value_stepped(&(SkeletonStepCfg){.state = args->state,
                                                              .owns = args->owns,
                                                              .at = args->own.at,
                                                              .steps = args->step.steps,
                                                              .fine = args->step.fine});
    }
}

int skeleton_move_field_stepped(const SkeletonMoveCfg *args)
{
    const unsigned int field = args->owns->field->field;
    R2dSkeletonFieldCfg read = skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = field});
    read.text = args->name;
    const R2dSkeletonFieldStep step = r2d_skeleton_field_rule.stepped(&read);
    if ((step.steps == 0.0f) || !r2d_skeleton_field_rule.steps(&read))
    {
        return 0;
    }
    const int changed = skeleton_move_field_step_put(&(SkeletonMoveCfg){
        .state = args->state, .owns = args->owns, .own = r2d_skeleton_field_rule.owner(&read), .step = step});
    skeleton_step_field_value_opened(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .field = field});
    return changed;
}

int skeleton_move_field_key_called(const SkeletonMoveCfg *args)
{
    if (!args->owns->field->field_open)
    {
        return 0;
    }
    const int erases = cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Backspace", .cap = 16ULL});
    const int puts = cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Enter", .cap = 16ULL}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Tab", .cap = 16ULL});
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->args->name, .other = "Escape", .cap = 16ULL}))
    {
        args->owns->field->field_open = 0;
    }
    if (erases)
    {
        args->owns->field->field_length =
            EMBED_CALL(r2d_skeleton_field_rule.erased, R2dSkeletonFieldCfg, .text = args->owns->field->field_text,
                       .kept = args->owns->field->field_selected ? 0u : args->owns->field->field_length);
        args->owns->field->field_selected = 0;
        skeleton_edit_tree_search_typed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        skeleton_step_replace_typed(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    }
    const int changed = puts ? skeleton_move_field_put(&(SkeletonMoveCfg){.state = args->state, .owns = args->owns})
                             : skeleton_move_field_stepped(&(SkeletonMoveCfg){
                                   .state = args->state, .owns = args->owns, .name = args->args->name});
    return changed ? 2 : 1;
}

void skeleton_move_field_closed_called(const SkeletonMoveCfg *args)
{
    skeleton_edit_field_closed_called(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .args = args->args});
}

int skeleton_move_slider_number_put(const SkeletonMoveCfg *args)
{
    const char *const key = args->state->editor->key;
    int changed = 0;
    if (args->pane == R2D_SKELETON_PANE_PREVIEW)
    {
        (void)skeleton_call_preview_valued_called(
            &(SkeletonCallCfg){.state = args->state,
                               .owns = args->owns,
                               .args_read = &(R2dSkeletonEditorCfg){.at = args->at, .place = args->number}});
        skeleton_work_preview_released(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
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
            .owns = args->owns,
            .args = &(R2dSkeletonEditorCfg){
                .key = key,
                .at = args->at,
                .place = skeleton_read_weights_counts(&(SkeletonReadCfg){.state = args->state, .at = args->at})
                             ? counted
                             : shared}});
        skeleton_step_weights_released(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    }
    else if (args->pane == R2D_SKELETON_PANE_MESH_TOOLS)
    {
        skeleton_step_soft_slid_called(&(SkeletonStepCfg){
            .state = args->state,
            .owns = args->owns,
            .args = &(R2dSkeletonEditorCfg){.at = args->at,
                                            .place = (args->at == R2D_SKELETON_SOFT_SIZE)
                                                         ? skeleton_read_soft_share(&(SkeletonReadCfg){
                                                               .state = args->state, .radius = args->number})
                                                         : (0.01f * args->number)}});
        skeleton_work_soft_released(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    else if (args->pane == R2D_SKELETON_PANE_PLAYBACK)
    {
        // a number below 0 is 0, and the slider keeps the number inside its ends
        skeleton_call_playback_slid_called(&(SkeletonCallCfg){
            .state = args->state,
            .owns = args->owns,
            .args_read = &(R2dSkeletonEditorCfg){.at = args->at,
                                                 .to = (unsigned int)arith_round_f32(arith_clamp_f32(
                                                     args->number, 0.0f, (float)R2D_SKELETON_FRAMES_MOST))}});
        changed = skeleton_move_playback_released_called(
            &(SkeletonMoveCfg){.state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = key}});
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
        skeleton_work_ghosts_number_put(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .at = args->at, .number_f32 = args->number});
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
    R2dSkeletonMath math;
    if ((pane == R2D_SKELETON_PANES) ||
        !EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->text, .length = args->length,
                    .math_out = &math, .act_out = &act, .number_out = &operand))
    {
        return 0;
    }
    return skeleton_move_slider_number_put(&(SkeletonMoveCfg){
        .state = args->state,
        .owns = args->owns,
        .pane = pane,
        .at = place,
        .number = EMBED_CALL(
            r2d_skeleton_number.acted, R2dSkeletonNumberCfg, .act = act,
            .number = skeleton_read_slider_number(&(SkeletonReadCfg){.state = args->state, .pane = pane, .at = place}),
            .operand = operand, .math = &math)});
}

int skeleton_move_slider_stepped(const SkeletonMoveCfg *args)
{
    unsigned int place = 0u;
    const unsigned int pane =
        skeleton_call_slider_pane(&(SkeletonCallCfg){.state = args->state, .at = args->at, .place_out = &place});
    return (pane != R2D_SKELETON_PANES) &&
           skeleton_move_slider_number_put(&(SkeletonMoveCfg){
               .state = args->state,
               .owns = args->owns,
               .pane = pane,
               .at = place,
               .number =
                   skeleton_read_slider_number(&(SkeletonReadCfg){.state = args->state, .pane = pane, .at = place}) +
                   args->steps});
}
