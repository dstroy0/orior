// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_keys.c: the changes of the keys of the Dopesheet and the Graph
#include "skeleton_move.h"

int skeleton_move_graph_curved_called(const SkeletonMoveCfg *args)
{
    skeleton_edit_curve_released(
        &(SkeletonEditCfg){.state = args->state, .own_curve_drag = args->own_curve_drag, .own_graph = args->own_graph});
    return skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}) &&
           EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg,
                      .take = skeleton_work_keys_take(
                          &(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take}),
                      .curve = args->args->curve) &&
           skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                         .own_key_picks = args->own_key_picks,
                                                         .own_keys_take = args->own_keys_take,
                                                         .write = REDDO2D_DOPESHEET_MOVED,
                                                         .shift = 0.0,
                                                         .drag = VIEW_DRAG_NONE});
}

int skeleton_move_graph_shaped_called(const SkeletonMoveCfg *args)
{
    skeleton_edit_curve_released(
        &(SkeletonEditCfg){.state = args->state, .own_curve_drag = args->own_curve_drag, .own_graph = args->own_graph});
    return skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}) &&
           EMBED_CALL(r2d_skeleton_take.shaped, R2dSkeletonTakeCfg,
                      .take = skeleton_work_keys_take(
                          &(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take}),
                      .preset = args->args->preset, .owner = g_skeleton_owner) &&
           skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                         .own_key_picks = args->own_key_picks,
                                                         .own_keys_take = args->own_keys_take,
                                                         .write = REDDO2D_DOPESHEET_MOVED,
                                                         .shift = 0.0,
                                                         .drag = VIEW_DRAG_NONE});
}

void skeleton_move_span_found(const SkeletonMoveCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (skeleton_move_play_new_found(&(SkeletonMoveCfg){.state = args->state, .own_play = args->own_play}))
    {
        return;
    }
    // a text that the bake refuses keeps the active animation for the next text that bakes
    if ((args->own_play->span.frames == 0u) || (editor->head.refusal_length != 0u))
    {
        return;
    }
    char name[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = args->own_play->span.name, .cap = REDDO2D_CHAIN_BYTES);
    unsigned int ordinal = 0u;
    const unsigned int row =
        SKELETON_READ_FOUND(r2d_skeleton_tree_find.animation, .name = name, .ordinal_out = &ordinal);
    skeleton_act_play_span_read(&(SkeletonActCfg){.state = args->state,
                                                  .own_play = args->own_play,
                                                  .at = (row < args->state->tree->rows) ? ordinal : REDDO2D_NONE});
    const int kept =
        (args->own_play->span.frames != 0u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->own_play->span.name,
                                                          .other = name, .cap = REDDO2D_CHAIN_BYTES);
    args->own_play->span = kept ? args->own_play->span : (R2dSheetSpan){0};
    args->own_play->playing = kept ? args->own_play->playing : 0;
    args->own_play->loop_ends[0] = kept ? args->own_play->loop_ends[0] : REDDO2D_NONE;
    args->own_play->loop_ends[1] = kept ? args->own_play->loop_ends[1] : REDDO2D_NONE;
    args->own_play->at = kept ? args->own_play->at : 0u;
    args->own_playback->part = kept ? args->own_playback->part : 0.0f;
}

int skeleton_move_key_shown_called(const SkeletonMoveCfg *args)
{
    (void)args->args;
    return skeleton_step_key_shown(&(SkeletonStepCfg){.state = args->state,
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
                                                      .own_pose_shown = args->own_pose_shown,
                                                      .own_sequence = args->own_sequence,
                                                      .own_sheet_drag = args->own_sheet_drag,
                                                      .own_slot = args->own_slot,
                                                      .own_viewport = args->own_viewport,
                                                      .own_visible = args->own_visible,
                                                      .drag = VIEW_DRAG_NONE});
}

int skeleton_move_sheet_framed_called(const SkeletonMoveCfg *args)
{
    return skeleton_step_sheet_framed_called(&(SkeletonStepCfg){
        .state = args->state, .own_play = args->own_play, .own_playback = args->own_playback, .args = args->args});
}

void skeleton_move_sheet_scrolled_called(const SkeletonMoveCfg *args)
{
    const unsigned int last = (args->own_dopesheet->sheet_rows != 0u) ? (args->own_dopesheet->sheet_rows - 1u) : 0u;
    args->own_dopesheet->sheet_first = (args->args->at < last) ? args->args->at : last;
}

int skeleton_move_sheet_panned_called(const SkeletonMoveCfg *args)
{
    if (!args->own_dopesheet->sheet_hold)
    {
        return 0;
    }
    const float from = args->own_dopesheet->sheet_held[0] -
                       ((args->args->x - args->own_dopesheet->sheet_pressed[0]) * args->own_dopesheet->sheet_held[1]);
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    read.view = (R2dSkeletonSheetView){.from = from, .across = args->own_dopesheet->sheet_held[1]};
    args->own_dopesheet->sheet_view[0] = r2d_skeleton_sheet_view.shown(&read).from;
    // a move of the pointer is a few hundred rows at most, far inside an int
    const int rows = (int)arith_round_f32(args->args->y - args->own_dopesheet->sheet_pressed[1]);
    const long long first = (long long)args->own_dopesheet->sheet_first_held - (long long)rows;
    // the first row lies between 0 and the last row, inside an unsigned int
    skeleton_move_sheet_scrolled_called(
        &(SkeletonMoveCfg){.state = args->state,
                           .own_dopesheet = args->own_dopesheet,
                           .args = &(R2dSkeletonEditorCfg){.at = (first < 0LL) ? 0u : (unsigned int)first}});
    return 1;
}

int skeleton_move_animation_dotted_called(const SkeletonMoveCfg *args)
{
    if ((args->args->at >= args->state->tree->rows) ||
        (args->state->tree->tree[args->args->at].kind != REDDO2D_TREE_ANIMATION))
    {
        return 0;
    }
    if (!skeleton_read_animation_shown(&(SkeletonReadCfg){.state = args->state, .row = args->args->at}))
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->animated,
                     &(R2dSkeletonEditorCfg){.at = args->args->at});
        return 1;
    }
    // with no active animation, the viewport shows the setup pose and the Dopesheet has no row
    args->own_play->span = (R2dSheetSpan){0};
    args->own_play->loop_ends[0] = REDDO2D_NONE;
    args->own_play->loop_ends[1] = REDDO2D_NONE;
    job_ring_run(args->state->jobs->ring, args->state->jobs->changes_cleared, NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, NULL);
    skeleton_move_position_put(&(SkeletonMoveCfg){
        .state = args->state, .own_play = args->own_play, .own_playback = args->own_playback, .at = 0u, .part = 0u});
    return 1;
}
