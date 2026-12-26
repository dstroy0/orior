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
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int last = (editor->span.frames != 0u) ? (editor->span.frames - 1u) : 0u;
    const unsigned int start = editor->loop_ends[0];
    const unsigned int end = editor->loop_ends[1];
    const int set = (start != REDDO2D_NONE) && (end != REDDO2D_NONE) && (start < end) && (end <= last);
    *args->start_out = set ? start : 0u;
    *args->end_out = set ? end : last;
    return set;
}

unsigned int skeleton_read_filter_mask(const SkeletonReadCfg *args)
{
    // the view at the args->foot is 0 or 1, and the mask keeps it inside the table
    return R2D_SKELETON_FILTER_ALL & ~args->state->editor->filter_out[args->foot & 1u];
}

R2dSkeletonFilter skeleton_read_filter_read(const SkeletonReadCfg *args)
{
    return (R2dSkeletonFilter){
        .on = args->state->editor->filtering[args->foot & 1u],
        .mask = skeleton_read_filter_mask(&(SkeletonReadCfg){.state = args->state, .foot = args->foot}),
        .tool = args->state->editor->tool};
}

unsigned int skeleton_read_graph_shown_at(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int found = R2D_SKELETON_GRAPH_SHOWN;
    for (unsigned int at = 0u; at < editor->shown_count; at += 1u)
    {
        const int same = (editor->shown_curves[at] == args->timeline) &&
                         EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->shown_records[at], .other = args->record,
                                    .cap = REDDO2D_CHAIN_BYTES);
        found = same ? at : found;
    }
    return found;
}

int skeleton_read_graph_row_dotted(const SkeletonReadCfg *args)
{
    return EMBED_CALL(r2d_skeleton_graph_row.dotted, R2dSkeletonGraphRowCfg, .rows = args->state->editor->graph,
                      .count = args->state->editor->graph_rows, .at = args->at);
}

int skeleton_read_key_selected(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = editor->selection,
                      .count = editor->selections, .bytes = sizeof(unsigned int), .name = args->line);
}

R2dSkeletonSheetPickCfg skeleton_read_keys_pick_read(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (R2dSkeletonSheetPickCfg){.rows_read = editor->sheet,
                                     .count = editor->sheet_rows,
                                     .keys_read = editor->keys,
                                     .key_count = editor->key_count,
                                     .at = args->at,
                                     .owner = g_skeleton_owner};
}

int skeleton_read_box_shown(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const float across = arith_abs_f32(editor->bone_box[2] - editor->bone_box[0]);
    const float down = arith_abs_f32(editor->bone_box[3] - editor->bone_box[1]);
    return editor->bone_boxing && (arith_max_f32(across, down) >= editor->box_grip);
}

unsigned int skeleton_read_part(const SkeletonReadCfg *args)
{
    const int rests = !args->state->playback->played && (args->state->editor->playing == 0);
    // the part is a share of a frame from 0 up to 1
    return rests ? (unsigned int)arith_round_f32(args->state->playback->part * (float)REDDO2D_DOPESHEET_PARTS) : 0u;
}

unsigned int skeleton_read_place(const SkeletonReadCfg *args)
{
    return (args->state->editor->at * REDDO2D_DOPESHEET_PARTS) + skeleton_read_part(args);
}

float skeleton_read_frames(const SkeletonReadCfg *args)
{
    // a place on the timeline is a few million parts at most, inside the places of a float
    return (float)skeleton_read_place(args) / (float)REDDO2D_DOPESHEET_PARTS;
}

float skeleton_read_moment(const SkeletonReadCfg *args)
{
    // a frame of an animation is a few thousand at most, far inside the places of a float
    return (float)args->state->editor->at + args->state->playback->part;
}

unsigned int skeleton_read_foot(const SkeletonReadCfg *args)
{
    return (args->state->editor->tab == R2D_SKELETON_EDITOR_GRAPH) ? R2D_SKELETON_EDITOR_GRAPH
                                                                   : R2D_SKELETON_EDITOR_DOPESHEET;
}

R2dSkeletonFootRowCfg skeleton_read_foot_rows(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int graph = skeleton_read_foot(args) == R2D_SKELETON_EDITOR_GRAPH;
    return (R2dSkeletonFootRowCfg){.graph_read = graph ? editor->graph : NULL,
                                   .sheet_read = editor->sheet,
                                   .count = graph ? editor->graph_rows : editor->sheet_rows,
                                   .first = graph ? editor->graph_first : editor->sheet_first,
                                   .graph_keys = editor->graph_keys,
                                   .sheet_keys = editor->keys};
}

unsigned int skeleton_read_animation_found(const SkeletonReadCfg *args)
{
    return EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                      .kind = REDDO2D_SKELETON_ANIMATION, .name = args->state->editor->span.name);
}

int skeleton_read_mark_held(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = editor->marks, .count = editor->mark_count,
                      .bytes = sizeof(editor->marks[0]), .name = args->mark, .wide = 1);
}

unsigned int skeleton_read_sheet_record_found(const SkeletonReadCfg *args)
{
    return (args->name[0] == '\0') ? REDDO2D_NONE
                                   : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                                .skeleton_read = args->skeleton, .name = args->name);
}

R2dSkeletonSheetViewCfg skeleton_read_sheet_view_read(const SkeletonReadCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return (R2dSkeletonSheetViewCfg){.view = {.from = editor->sheet_view[0], .across = editor->sheet_view[1]},
                                     .frames = editor->span.frames,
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
    const SkeletonEditor *const editor = args->state->editor;
    return (editor->tree[args->row].kind == REDDO2D_TREE_ANIMATION) && (editor->span.frames != 0u) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->tree[args->row].name, .other = editor->span.name,
                      .cap = REDDO2D_CHAIN_BYTES);
}

int skeleton_read_synced(const SkeletonReadCfg *args)
{
    return skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SYNC});
}
