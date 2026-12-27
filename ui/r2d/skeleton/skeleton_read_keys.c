// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_read_keys.c: what the Dopesheet, the Graph and their keys show
#include "skeleton_read.h"

int skeleton_read_box_edge_held(const SkeletonReadCfg *args)
{
    return args->state->box_edge->held;
}

R2dSkeletonCamera skeleton_read_camera(const SkeletonReadCfg *args)
{
    return (*args->state->camera);
}

int skeleton_read_curve_held(const SkeletonReadCfg *args)
{
    return args->state->curve_drag->held;
}

int skeleton_read_favor_held(const SkeletonReadCfg *args)
{
    return args->state->favor->held;
}

unsigned int skeleton_read_favor_mode(const SkeletonReadCfg *args)
{
    return args->state->favor->mode;
}

float skeleton_read_favor_place(const SkeletonReadCfg *args)
{
    return args->state->favor->based ? args->state->favor->place : 0.0f;
}

int skeleton_read_loop_range(const SkeletonReadCfg *args)
{
    const unsigned int last = (args->state->play->span.frames != 0u) ? (args->state->play->span.frames - 1u) : 0u;
    const unsigned int start = args->state->play->loop_ends[0];
    const unsigned int end = args->state->play->loop_ends[1];
    const int set = (start != REDDO2D_NONE) && (end != REDDO2D_NONE) && (start < end) && (end <= last);
    *args->start_out = set ? start : 0u;
    *args->end_out = set ? end : last;
    return set;
}

unsigned int skeleton_read_filter_mask(const SkeletonReadCfg *args)
{
    // the view at the foot is 0 or 1, and the mask keeps it inside the table
    return R2D_SKELETON_FILTER_ALL & ~args->state->graph->filter_out[args->foot & 1u];
}

R2dSkeletonFilter skeleton_read_filter_read(const SkeletonReadCfg *args)
{
    return (R2dSkeletonFilter){
        .on = args->state->graph->filtering[args->foot & 1u],
        .mask = skeleton_read_filter_mask(&(SkeletonReadCfg){.state = args->state, .foot = args->foot}),
        .tool = args->state->tools->tool};
}

unsigned int skeleton_read_graph_shown_at(const SkeletonReadCfg *args)
{
    unsigned int found = R2D_SKELETON_GRAPH_SHOWN;
    for (unsigned int at = 0u; at < args->state->graph->shown_count; at += 1u)
    {
        const int same = (args->state->graph->shown_curves[at] == args->timeline) &&
                         EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->state->graph->shown_records[at],
                                    .other = args->record, .cap = REDDO2D_CHAIN_BYTES);
        found = same ? at : found;
    }
    return found;
}

int skeleton_read_graph_row_dotted(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_graph_row.dotted, R2dSkeletonGraphRowCfg, .rows = args->state->graph->graph,
                      .count = args->state->graph->graph_rows, .at = args->at);
}

int skeleton_read_key_selected(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->state->key_picks->selection,
                      .count = args->state->key_picks->selections, .bytes = EMBED_SIZEOF(unsigned int),
                      .name = args->line);
}

R2dSkeletonSheetPickCfg skeleton_read_keys_pick_read(const SkeletonReadCfg *args)
{
    return (R2dSkeletonSheetPickCfg){.rows_read = args->state->dopesheet->sheet,
                                     .count = args->state->dopesheet->sheet_rows,
                                     .keys_read = args->state->dopesheet->keys,
                                     .key_count = args->state->dopesheet->key_count,
                                     .at = args->at,
                                     .owner = g_skeleton_owner};
}

int skeleton_read_box_shown(const SkeletonReadCfg *args)
{
    const float across = arith_abs_f32(args->state->picks->bone_box[2] - args->state->picks->bone_box[0]);
    const float down = arith_abs_f32(args->state->picks->bone_box[3] - args->state->picks->bone_box[1]);
    return args->state->picks->bone_boxing && (arith_max_f32(across, down) >= args->state->picks->box_grip);
}

unsigned int skeleton_read_part(const SkeletonReadCfg *args)
{
    const int rests = !args->state->playback->played && (args->state->play->playing == 0);
    // the part is a share of a frame from 0 up to 1
    return rests ? (unsigned int)arith_round_f32(args->state->playback->part * (float)REDDO2D_DOPESHEET_PARTS) : 0u;
}

unsigned int skeleton_read_place(const SkeletonReadCfg *args)
{
    return (args->state->play->at * REDDO2D_DOPESHEET_PARTS) + skeleton_read_part(args);
}

float skeleton_read_frames(const SkeletonReadCfg *args)
{
    // a place on the timeline is a few million parts at most, inside the places of a float
    return (float)skeleton_read_place(args) / (float)REDDO2D_DOPESHEET_PARTS;
}

float skeleton_read_moment(const SkeletonReadCfg *args)
{
    // a frame of an animation is a few thousand at most, far inside the places of a float
    return (float)args->state->play->at + args->state->playback->part;
}

unsigned int skeleton_read_foot(const SkeletonReadCfg *args)
{
    return (args->state->graph->tab == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_GRAPH
                                                                  : R2D_SKELETON_EDITOR_DOPESHEET;
}

R2dSkeletonFootRowCfg skeleton_read_foot_rows(const SkeletonReadCfg *args)
{
    const int graph = skeleton_read_foot(args) == R2D_SKELETON_EDITOR_GRAPH;
    return (R2dSkeletonFootRowCfg){.graph_read = graph ? args->state->graph->graph : EMBED_NULL,
                                   .sheet_read = args->state->dopesheet->sheet,
                                   .count = graph ? args->state->graph->graph_rows : args->state->dopesheet->sheet_rows,
                                   .first =
                                       graph ? args->state->graph->graph_first : args->state->dopesheet->sheet_first,
                                   .graph_keys = args->state->graph->graph_keys,
                                   .sheet_keys = args->state->dopesheet->keys};
}

unsigned int skeleton_read_animation_found(const SkeletonReadCfg *args)
{
    return EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                      .kind = REDDO2D_SKELETON_ANIMATION, .name = args->state->play->span.name);
}

int skeleton_read_mark_held(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->state->dopesheet->marks,
                      .count = args->state->dopesheet->mark_count,
                      .bytes = EMBED_SIZEOF(args->state->dopesheet->marks[0]), .name = args->mark, .wide = 1);
}

unsigned int skeleton_read_sheet_record_found(const SkeletonReadCfg *args)
{
    return (args->name[0] == '\0') ? REDDO2D_NONE
                                   : EMBED_CALL(reddo2d_dopesheet_row.found, Reddo2dDopesheetRowCfg,
                                                .skeleton_read = args->skeleton, .name = args->name);
}

R2dSkeletonSheetViewCfg skeleton_read_sheet_view_read(const SkeletonReadCfg *args)
{
    return (R2dSkeletonSheetViewCfg){
        .view = {.from = args->state->dopesheet->sheet_view[0], .across = args->state->dopesheet->sheet_view[1]},
        .frames = args->state->play->span.frames,
        .most = R2D_SKELETON_FRAMES_MOST};
}

void skeleton_read_sheet_viewed(const SkeletonReadCfg *args)
{
    const R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(args);
    const R2dSkeletonSheetView shown = r2d_skeleton_sheet_view.shown(&read);
    *args->from_out = shown.from;
    *args->across_out = shown.across;
}

R2dSkeletonTimelineShown skeleton_read_timeline_shown(const SkeletonReadCfg *args)
{
    const R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(args);
    return (R2dSkeletonTimelineShown){.hold = args->state->timeline->hold,
                                      .pane = args->state->timeline->pane,
                                      .share = r2d_skeleton_sheet_view.share(&read)};
}

int skeleton_read_animation_shown(const SkeletonReadCfg *args)
{
    return (args->state->tree->tree[args->row].kind == REDDO2D_TREE_ANIMATION) &&
           (args->state->play->span.frames != 0u) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->state->tree->tree[args->row].name,
                      .other = args->state->play->span.name, .cap = REDDO2D_CHAIN_BYTES);
}

int skeleton_read_sync_sheeted(const SkeletonReadCfg *args)
{
    return skeleton_read_synced(args) && (EMBED_CALL(r2d_skeleton_size.value, R2dSkeletonSizeCfg,
                                                     .at = R2D_SKELETON_SIZE_SYNC) == R2D_SKELETON_SYNC_SHEET);
}

int skeleton_read_synced(const SkeletonReadCfg *args)
{
    return skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SYNC});
}
