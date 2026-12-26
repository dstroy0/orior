// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_keys.c: the calls of the view on the keys of the Dopesheet and the Graph
#include "skeleton_call.h"

int skeleton_call_sheet_edged_called(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int box = args->args_read->at / 2u;
    const unsigned int side = args->args_read->at & 1u;
    args->own_box_edge->held = 0;
    // a box of one frame has no width to scale
    if ((box >= editor->sheet_box_count) || !(editor->sheet_boxes[box][2] > editor->sheet_boxes[box][0]) ||
        !skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}))
    {
        return 0;
    }
    const float *const kept = editor->sheet_boxes[box];
    (*args->own_box_edge) = (SheetBoxEdge){1,
                                           args->args_read->at,
                                           (double)kept[(side != 0u) ? 0u : 2u],
                                           (double)kept[(side != 0u) ? 2u : 0u],
                                           args->args_read->place,
                                           1.0,
                                           0};
    return 1;
}

void skeleton_call_camera_placed_called(const SkeletonCallCfg *args)
{
    if (args->args_read->at == R2D_SKELETON_CAMERA_EXPORT)
    {
        EMBED_CALL(r2d_skeleton_export_preview.zoomed, R2dSkeletonExportPreviewCfg, .zoom = args->args_read->zoom,
                   .x = args->args_read->x, .y = args->args_read->y);
        return;
    }
    if (args->args_read->now_ms != 0ULL)
    {
        EMBED_CALL(r2d_skeleton_glide.moved, R2dSkeletonGlideCfg, .glide = args->own_glide, .at = args->args_read->at,
                   .zoom = args->args_read->zoom, .x = args->args_read->x, .y = args->args_read->y,
                   .now_ms = args->args_read->now_ms);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_glide.ended, R2dSkeletonGlideCfg, .glide = args->own_glide);
    }
    skeleton_work_camera_put(&(SkeletonWorkCfg){.state = args->state,
                                                .own_camera = args->own_camera,
                                                .own_outline = args->own_outline,
                                                .at = args->args_read->at,
                                                .zoom = args->args_read->zoom,
                                                .x = args->args_read->x,
                                                .y = args->args_read->y});
}

int skeleton_call_graph_grabbed_called(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dSkeletonCurveDrag *const drag = args->own_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    if (!skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}))
    {
        return 0;
    }
    const R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take});
    drag->count = EMBED_CALL(r2d_skeleton_curve_drag.kept, R2dSkeletonCurveDragCfg, .rows = editor->graph,
                             .rows_count = editor->graph_rows, .keys = editor->graph_keys, .take_read = take,
                             .curves_out = drag->curves);
    skeleton_work_curve_drag_begun(&(SkeletonWorkCfg){
        .state = args->state, .own_curve_drag = args->own_curve_drag, .take = take, .args = args->args_read});
    drag->copies = args->args_read->copies;
    if ((args->args_read->copies != 0) && !EMBED_CALL(r2d_skeleton_take.twinned, R2dSkeletonTakeCfg,
                                                      .take = skeleton_work_keys_take(&(SkeletonWorkCfg){
                                                          .state = args->state, .own_keys_take = args->own_keys_take}),
                                                      .lines_out = args->own_twins))
    {
        return 0;
    }
    skeleton_work_drag_kept(&(SkeletonWorkCfg){
        .state = args->state, .own_keys_take = args->own_keys_take, .own_offset_kept = args->own_offset_kept});
    drag->carries = 0;
    drag->offsets = 0;
    EMBED_CALL(r2d_skeleton_curve_drag.anchored, R2dSkeletonCurveDragCfg, .rows = editor->graph,
               .rows_count = editor->graph_rows, .keys = editor->graph_keys, .key_count = editor->graph_key_count,
               .at = args->args_read->at, .take_read = take,
               .twins_read = (args->args_read->copies != 0) ? args->own_twins : NULL, .drag_out = drag);
    drag->held = drag->count != 0u;
    return drag->held;
}

int skeleton_call_graph_edged_called(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    R2dSkeletonCurveDrag *const drag = args->own_curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    // the box of the selected keys of the curves on show, from its first frame to its last
    float ends[2] = {0.0f, 0.0f};
    const int boxed = EMBED_CALL(r2d_skeleton_plot.ends, R2dSkeletonPlotCfg, .rows = editor->graph,
                                 .rows_count = editor->graph_rows, .keys = editor->graph_keys, .box_out = ends);
    if ((args->args_read->at > 1u) || !boxed ||
        !skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}))
    {
        return 0;
    }
    skeleton_work_curve_drag_begun(&(SkeletonWorkCfg){
        .state = args->state,
        .own_curve_drag = args->own_curve_drag,
        .take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .own_keys_take = args->own_keys_take}),
        .args = args->args_read});
    drag->shift = 1.0;
    drag->ends[0] = ends[0];
    drag->ends[1] = ends[1];
    drag->edge = args->args_read->at;
    drag->held = 1;
    return 1;
}

unsigned int skeleton_call_animation_row_led(const SkeletonCallCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int row = skeleton_call_tree_row_one(args);
    return ((row < editor->rows) && (editor->tree[row].kind == REDDO2D_TREE_ANIMATION)) ? row : editor->rows;
}

int skeleton_call_animation_led(const SkeletonCallCfg *args)
{
    return skeleton_call_animation_row_led(args) < args->state->editor->rows;
}

unsigned int skeleton_call_animation_layered(const SkeletonCallCfg *args)
{
    const unsigned int row = skeleton_call_animation_row_led(args);
    return (row < args->state->editor->rows) ? args->state->editor->tree[row].layered : 0u;
}

void skeleton_call_keys_body_taken(const SkeletonCallCfg *args)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)args->context;
    const SkeletonEditor *const editor = args->state->editor;
    (void)EMBED_CALL(
        r2d_skeleton_take.filled, R2dSkeletonTakeCfg, .take = args->own_keys_take, .skeleton = args->skeleton,
        .animation =
            skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton}),
        .text = text->text,
        // a text past an unsigned int does not read as a args->skeleton
        .length = (text->length < 0xFFFFFFFFULL) ? (unsigned int)text->length : 0u, .lines_read = editor->selection,
        .lines_count = editor->selections, .owner = g_skeleton_owner);
}

void skeleton_call_keys_body_taken_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_keys_body_taken(&own);
}

void skeleton_call_keys_text_taken(const SkeletonCallCfg *args)
{
    // the context of the read is not const, and the use reads the text through it and writes nothing
    (void)EMBED_CALL(
        r2d_skeleton_run.read, R2dSkeletonRunCfg, .text = args->args->text, .length = args->args->length,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_keys_body_taken_used,
                                      &(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take},
                                      (void *)args->args},
        .owner = g_skeleton_owner);
}

void skeleton_call_keys_text_taken_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonCallCfg own = *(const SkeletonCallCfg *)held->call;
    own.args = &text;
    skeleton_call_keys_text_taken(&own);
}

int skeleton_call_keys_whole_taken(const SkeletonCallCfg *args)
{
    args->own_keys_take->count = 0u;
    args->own_keys_take->fps = 0.0;
    if (args->state->editor->span.frames == 0u)
    {
        return 0;
    }
    (void)EMBED_CALL(
        document_key.text_each, DocumentKeyCfg, .key = args->state->editor->key,
        .each = skeleton_call_keys_text_taken_used,
        .context = &(SkeletonTextUse){
            .call = &(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}, .context = NULL});
    return args->own_keys_take->fps > 0.0;
}

int skeleton_call_keys_taken(const SkeletonCallCfg *args)
{
    args->own_keys_take->count = 0u;
    return (args->state->editor->selections != 0u) &&
           skeleton_call_keys_whole_taken(
               &(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}) &&
           (args->own_keys_take->count != 0u);
}

int skeleton_call_sheet_held_called(const SkeletonCallCfg *args)
{
    args->own_sheet_drag->held = 0;
    if (!skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .own_keys_take = args->own_keys_take}))
    {
        return 0;
    }
    (*args->own_sheet_drag) =
        (SheetDrag){.place = args->args_read->place, .held = 1, .copies = args->args_read->copies};
    skeleton_work_drag_kept(&(SkeletonWorkCfg){
        .state = args->state, .own_keys_take = args->own_keys_take, .own_offset_kept = args->own_offset_kept});
    return 1;
}
