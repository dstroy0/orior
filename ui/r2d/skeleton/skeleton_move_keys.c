// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_move_keys.c: the changes of the keys of the Dopesheet and the Graph
#include "skeleton_move.h"

int skeleton_move_graph_curved_called(const SkeletonMoveCfg *args)
{
    args->owns->graph->graph_curve =
        (args->args->curve <= REDDO2D_CURVE_BEZIER) ? args->args->curve : args->owns->graph->graph_curve;
    skeleton_edit_curve_released(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    return skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}) &&
           EMBED_CALL(r2d_skeleton_take.curved, R2dSkeletonTakeCfg,
                      .take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
                      .curve = args->args->curve) &&
           skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                         .owns = args->owns,
                                                         .write = REDDO2D_DOPESHEET_MOVED,
                                                         .shift = 0.0,
                                                         .drag = R2D_TEXT_ALONE});
}

int skeleton_move_graph_shaped_called(const SkeletonMoveCfg *args)
{
    // each preset gives a bezier
    args->owns->graph->graph_curve = REDDO2D_CURVE_BEZIER;
    skeleton_edit_curve_released(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    return skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}) &&
           EMBED_CALL(r2d_skeleton_take.shaped, R2dSkeletonTakeCfg,
                      .take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
                      .preset = args->args->preset, .owner = g_skeleton_owner) &&
           skeleton_step_keys_written(&(SkeletonStepCfg){.state = args->state,
                                                         .owns = args->owns,
                                                         .write = REDDO2D_DOPESHEET_MOVED,
                                                         .shift = 0.0,
                                                         .drag = R2D_TEXT_ALONE});
}

void skeleton_move_span_found(const SkeletonMoveCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if (skeleton_move_play_new_found(&(SkeletonMoveCfg){.state = args->state, .owns = args->owns}))
    {
        return;
    }
    // a text that the bake refuses keeps the active animation for the next text that bakes
    if ((args->owns->play->span.frames == 0u) || (editor->head.refusal_length != 0u))
    {
        return;
    }
    char name[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = args->owns->play->span.name,
               .cap = REDDO2D_CHAIN_BYTES);
    unsigned int ordinal = 0u;
    const unsigned int row =
        SKELETON_READ_FOUND(r2d_skeleton_tree_find.animation, .name = name, .ordinal_out = &ordinal);
    skeleton_act_play_span_read(&(SkeletonActCfg){
        .state = args->state, .owns = args->owns, .at = (row < args->state->tree->rows) ? ordinal : REDDO2D_NONE});
    const int kept = (args->owns->play->span.frames != 0u) &&
                     EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->owns->play->span.name, .other = name,
                                .cap = REDDO2D_CHAIN_BYTES);
    args->owns->play->span = kept ? args->owns->play->span : (R2dSheetSpan){0};
    args->owns->play->playing = kept ? args->owns->play->playing : 0;
    args->owns->play->loop_ends[0] = kept ? args->owns->play->loop_ends[0] : REDDO2D_NONE;
    args->owns->play->loop_ends[1] = kept ? args->owns->play->loop_ends[1] : REDDO2D_NONE;
    args->owns->play->at = kept ? args->owns->play->at : 0u;
    args->owns->playback->part = kept ? args->owns->playback->part : 0.0f;
}

int skeleton_move_key_shown_called(const SkeletonMoveCfg *args)
{
    (void)args->args;
    return skeleton_step_key_shown(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .drag = R2D_TEXT_ALONE});
}

int skeleton_move_sheet_framed_called(const SkeletonMoveCfg *args)
{
    return skeleton_step_sheet_framed_called(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .args = args->args});
}

void skeleton_move_sheet_scrolled_called(const SkeletonMoveCfg *args)
{
    const unsigned int last = (args->owns->dopesheet->sheet_rows != 0u) ? (args->owns->dopesheet->sheet_rows - 1u) : 0u;
    args->owns->dopesheet->sheet_first = (args->args->at < last) ? args->args->at : last;
}

int skeleton_move_sheet_panned_called(const SkeletonMoveCfg *args)
{
    if (!args->owns->dopesheet->sheet_hold)
    {
        return 0;
    }
    const float from =
        args->owns->dopesheet->sheet_held[0] -
        ((args->args->x - args->owns->dopesheet->sheet_pressed[0]) * args->owns->dopesheet->sheet_held[1]);
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    read.view = (R2dSkeletonSheetView){.from = from, .across = args->owns->dopesheet->sheet_held[1]};
    args->owns->dopesheet->sheet_view[0] = r2d_skeleton_sheet_view.shown(&read).from;
    // a move of the pointer is a few hundred rows at most, far inside an int
    const int rows = (int)arith_round_f32(args->args->y - args->owns->dopesheet->sheet_pressed[1]);
    const long long first = (long long)args->owns->dopesheet->sheet_first_held - (long long)rows;
    // the first row lies between 0 and the last row, inside an unsigned int
    skeleton_move_sheet_scrolled_called(
        &(SkeletonMoveCfg){.state = args->state,
                           .owns = args->owns,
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
    args->owns->play->span = (R2dSheetSpan){0};
    args->owns->play->loop_ends[0] = REDDO2D_NONE;
    args->owns->play->loop_ends[1] = REDDO2D_NONE;
    job_ring_run(args->state->jobs->ring, args->state->jobs->changes_cleared, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, EMBED_NULL);
    skeleton_move_position_put(&(SkeletonMoveCfg){.state = args->state, .owns = args->owns, .at = 0u, .part = 0u});
    return 1;
}
