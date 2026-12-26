// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_keys.c: the calls of the view on the keys of the Dopesheet and the Graph
#include "skeleton_call.h"
#include "skeleton_held.h"

int skeleton_call_sheet_edged_called(const SkeletonCallCfg *args)
{
    const unsigned int box = args->args_read->at / 2u;
    const unsigned int side = args->args_read->at & 1u;
    args->owns->box_edge->held = 0;
    // a box of one frame has no width to scale
    if ((box >= args->state->dopesheet->sheet_box_count) ||
        !(args->state->dopesheet->sheet_boxes[box][2] > args->state->dopesheet->sheet_boxes[box][0]) ||
        !skeleton_call_keys_held(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        return 0;
    }
    const float *const kept = args->state->dopesheet->sheet_boxes[box];
    (*args->owns->box_edge) = (SheetBoxEdge){1,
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
        EMBED_CALL(r2d_skeleton_glide.moved, R2dSkeletonGlideCfg, .glide = args->owns->glide, .at = args->args_read->at,
                   .zoom = args->args_read->zoom, .x = args->args_read->x, .y = args->args_read->y,
                   .now_ms = args->args_read->now_ms);
    }
    else
    {
        EMBED_CALL(r2d_skeleton_glide.ended, R2dSkeletonGlideCfg, .glide = args->owns->glide);
    }
    skeleton_work_camera_put(&(SkeletonWorkCfg){.state = args->state,
                                                .owns = args->owns,
                                                .at = args->args_read->at,
                                                .zoom = args->args_read->zoom,
                                                .x = args->args_read->x,
                                                .y = args->args_read->y});
}

int skeleton_call_graph_grabbed_called(const SkeletonCallCfg *args)
{
    R2dSkeletonCurveDrag *const drag = args->owns->curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    if (!skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        return 0;
    }
    const R2dSkeletonTake *const take =
        skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    drag->count = EMBED_CALL(r2d_skeleton_curve_drag.kept, R2dSkeletonCurveDragCfg, .rows = args->state->graph->graph,
                             .rows_count = args->state->graph->graph_rows, .keys = args->state->graph->graph_keys,
                             .take_read = take, .curves_out = drag->curves);
    skeleton_work_curve_drag_begun(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .take = take, .args = args->args_read});
    drag->copies = args->args_read->copies;
    if ((args->args_read->copies != 0) &&
        !EMBED_CALL(r2d_skeleton_take.twinned, R2dSkeletonTakeCfg,
                    .take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
                    .lines_out = args->owns->twins))
    {
        return 0;
    }
    skeleton_work_drag_kept(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    drag->carries = 0;
    drag->offsets = 0;
    EMBED_CALL(r2d_skeleton_curve_drag.anchored, R2dSkeletonCurveDragCfg, .rows = args->state->graph->graph,
               .rows_count = args->state->graph->graph_rows, .keys = args->state->graph->graph_keys,
               .key_count = args->state->graph->graph_key_count, .at = args->args_read->at, .take_read = take,
               .twins_read = (args->args_read->copies != 0) ? args->owns->twins : NULL, .drag_out = drag);
    drag->held = drag->count != 0u;
    return drag->held;
}

int skeleton_call_graph_edged_called(const SkeletonCallCfg *args)
{
    R2dSkeletonCurveDrag *const drag = args->owns->curve_drag;
    drag->held = 0;
    drag->handle = REDDO2D_NONE;
    drag->edge = REDDO2D_NONE;
    // the box of the selected keys of the curves on show, from its first frame to its last
    float ends[2] = {0.0f, 0.0f};
    const int boxed = EMBED_CALL(r2d_skeleton_plot.ends, R2dSkeletonPlotCfg, .rows = args->state->graph->graph,
                                 .rows_count = args->state->graph->graph_rows, .keys = args->state->graph->graph_keys,
                                 .box_out = ends);
    if ((args->args_read->at > 1u) || !boxed ||
        !skeleton_call_keys_taken(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}))
    {
        return 0;
    }
    skeleton_work_curve_drag_begun(&(SkeletonWorkCfg){
        .state = args->state,
        .owns = args->owns,
        .take = skeleton_work_keys_take(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}),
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
    const unsigned int row = skeleton_call_tree_row_one(args);
    return ((row < args->state->tree->rows) && (args->state->tree->tree[row].kind == REDDO2D_TREE_ANIMATION))
               ? row
               : args->state->tree->rows;
}

int skeleton_call_animation_led(const SkeletonCallCfg *args)
{
    return skeleton_call_animation_row_led(args) < args->state->tree->rows;
}

unsigned int skeleton_call_animation_layered(const SkeletonCallCfg *args)
{
    const unsigned int row = skeleton_call_animation_row_led(args);
    return (row < args->state->tree->rows) ? args->state->tree->tree[row].layered : 0u;
}

void skeleton_call_keys_body_taken(const SkeletonCallCfg *args)
{
    const EachTextLengthCfg *const text = (const EachTextLengthCfg *)args->context;
    (void)EMBED_CALL(
        r2d_skeleton_take.filled, R2dSkeletonTakeCfg, .take = args->owns->keys_take, .skeleton = args->skeleton,
        .animation =
            skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton}),
        .text = text->text,
        // a text past an unsigned int does not read as a skeleton
        .length = (text->length < 0xFFFFFFFFULL) ? (unsigned int)text->length : 0u,
        .lines_read = args->state->key_picks->selection, .lines_count = args->state->key_picks->selections,
        .owner = g_skeleton_owner);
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
    skeleton_text_read(
        &(SkeletonTextCfg){.key = args->state->editor->key,
                           .text = args->args->text,
                           .length = args->args->length,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_keys_body_taken_used,
                                                         &(SkeletonCallCfg){.state = args->state, .owns = args->owns},
                                                         (void *)args->args}});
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
    args->owns->keys_take->count = 0u;
    args->owns->keys_take->fps = 0.0;
    if (args->state->play->span.frames == 0u)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->state->editor->key,
                     .each = skeleton_call_keys_text_taken_used,
                     .context = &(SkeletonTextUse){.call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns},
                                                   .context = NULL});
    return args->owns->keys_take->fps > 0.0;
}

int skeleton_call_keys_taken(const SkeletonCallCfg *args)
{
    R2dSkeletonTake *const take = args->owns->keys_take;
    take->count = 0u;
    take->fps = 0.0;
    if ((args->state->play->span.frames == 0u) ||
        (EMBED_CALL(r2d_skeleton_held.taken, R2dSkeletonHeldCfg, .key = args->state->editor->key,
                    .animation = args->state->play->span.name, .timelines = 1,
                    .lines_read = args->state->key_picks->selection, .lines_count = args->state->key_picks->selections,
                    .fps_out = &take->fps, .least_out = &take->least, .duration_out = &take->duration) == 0u))
    {
        return 0;
    }
    take->count = EMBED_CALL(r2d_skeleton_held.keys, R2dSkeletonHeldCfg, .entries_out = take->entries,
                             .entries_room = R2D_SKELETON_TAKE_KEYS, .lines_text_out = take->text,
                             .text_room = R2D_SKELETON_TAKE_BYTES, .length_out = &take->length);
    take->body = (Reddo2dDopesheetBody){.line = 0u};
    take->lines = 0u;
    take->wrapped = 0;
    take->held = 1;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = take->carried, .val = 0u, .bytes = sizeof(take->carried));
    return take->count != 0u;
}

int skeleton_call_keys_held(const SkeletonCallCfg *args)
{
    R2dSkeletonTake *const take = args->owns->keys_take;
    take->count = 0u;
    take->fps = 0.0;
    take->wrapped = 0;
    return (args->state->play->span.frames != 0u) &&
           (EMBED_CALL(r2d_skeleton_held.taken, R2dSkeletonHeldCfg, .key = args->state->editor->key,
                       .animation = args->state->play->span.name, .copies = args->copies,
                       .lines_read = args->state->key_picks->selection,
                       .lines_count = args->state->key_picks->selections, .fps_out = &take->fps,
                       .least_out = &take->least) != 0u);
}

int skeleton_call_sheet_held_called(const SkeletonCallCfg *args)
{
    const int copies = args->args_read->copies != 0;
    args->owns->sheet_drag->held = 0;
    if (!skeleton_call_keys_held(&(SkeletonCallCfg){.state = args->state, .owns = args->owns, .copies = copies}))
    {
        return 0;
    }
    (*args->owns->sheet_drag) = (SheetDrag){.place = args->args_read->place, .held = 1, .copies = copies};
    return 1;
}
