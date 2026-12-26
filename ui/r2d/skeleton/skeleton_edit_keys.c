// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_keys.c: the edits of the keys of the Dopesheet and the Graph
#include "skeleton_edit.h"

void skeleton_edit_box_kept(const SkeletonEditCfg *args)
{
    const unsigned int count = args->own_dopesheet->sheet_box_count;
    // with Box select pause off, a quick release keeps the box too
    const int still = (args->now_ms >= args->own_dopesheet->box_moved_ms) &&
                      ((args->now_ms - args->own_dopesheet->box_moved_ms) >= SHEET_BOX_PAUSE_MS);
    const int paused = args->own_dopesheet->boxing && args->own_dopesheet->box_moved &&
                       (still || !skeleton_read_setting_on(
                                     &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SHEET_PAUSE}));
    // a box that holds no key, or no room for one more, keeps nothing
    if (!paused || !(args->own_dopesheet->box_ends[1] >= args->own_dopesheet->box_ends[0]) ||
        (count >= R2D_SKELETON_SHEET_BOXES))
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_sheet_view.boxed, R2dSkeletonSheetViewCfg,
               .rows = {args->own_dopesheet->box[1], args->own_dopesheet->box[3]},
               .ends = {args->own_dopesheet->box_ends[0], args->own_dopesheet->box_ends[1]},
               .row_count = args->own_dopesheet->sheet_rows, .box_out = args->own_dopesheet->sheet_boxes[count]);
    args->own_dopesheet->sheet_box_count = count + 1u;
}

void skeleton_edit_box_edge_released(const SkeletonEditCfg *args)
{
    SheetBoxEdge *const edge = args->own_box_edge;
    const double factor = edge->written ? edge->factor : 1.0;
    for (unsigned int at = 0u; at < args->own_dopesheet->sheet_box_count; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_sheet_view.scaled, R2dSkeletonSheetViewCfg, .pivot = edge->pivot, .factor = factor,
                   .box_out = args->own_dopesheet->sheet_boxes[at]);
    }
    *edge = (SheetBoxEdge){0, 0u, 0.0, 0.0, 0.0f, 1.0, 0};
}

void skeleton_edit_curve_released(const SkeletonEditCfg *args)
{
    args->own_curve_drag->held = 0;
    args->own_curve_drag->written = 0;
    args->own_curve_drag->edge = REDDO2D_NONE;
    args->own_graph->plot_boxing = 0;
    args->own_graph->plot_snapped = 0;
}

void skeleton_edit_graph_dot_put(const SkeletonEditCfg *args)
{
    const unsigned int at = skeleton_read_graph_shown_at(&(SkeletonReadCfg){
        .state = args->state, .record = args->row_read->record, .timeline = args->row_read->timeline});
    if (!args->set_i32 && (at != R2D_SKELETON_GRAPH_SHOWN))
    {
        // the last dot takes the place of the cleared one, and the order of the dots means nothing
        args->own_graph->shown_count -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_graph->shown_records[at],
                   .src = args->own_graph->shown_records[args->own_graph->shown_count], .bytes = REDDO2D_CHAIN_BYTES);
        args->own_graph->shown_curves[at] = args->own_graph->shown_curves[args->own_graph->shown_count];
    }
    if (args->set_i32 && (at == R2D_SKELETON_GRAPH_SHOWN) && (args->own_graph->shown_count < R2D_SKELETON_GRAPH_SHOWN))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_graph->shown_records[args->own_graph->shown_count],
                   .src = args->row_read->record, .cap = REDDO2D_CHAIN_BYTES);
        args->own_graph->shown_curves[args->own_graph->shown_count] = args->row_read->timeline;
        args->own_graph->shown_count += 1u;
    }
}

void skeleton_edit_graph_dots_read(const SkeletonEditCfg *args)
{
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < args->own_graph->graph_rows; at += 1u)
    {
        R2dSkeletonGraphRow *const row = &args->own_graph->graph[at];
        record = (row->kind == REDDO2D_DOPESHEET_RECORD) ? at : record;
        // a search gives a place, and the place of no dot is the room of the dots
        row->shown =
            skeleton_read_graph_row_dotted(&(SkeletonReadCfg){.state = args->state, .at = at})
                ? (unsigned int)(skeleton_read_graph_shown_at(&(SkeletonReadCfg){
                                     .state = args->state, .record = row->record, .timeline = row->timeline}) !=
                                 R2D_SKELETON_GRAPH_SHOWN)
                : 0u;
        args->own_graph->graph[record].shown |= row->shown;
        args->own_graph->graph[0].shown |= row->shown;
    }
}

void skeleton_edit_graph_dots_begun(const SkeletonEditCfg *args)
{
    args->own_graph->shown_count = 0u;
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < args->own_graph->graph_rows; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &args->own_graph->graph[at];
        // a row of a record adds 1, and another row adds 0
        record += (unsigned int)(row->kind == REDDO2D_DOPESHEET_RECORD);
        const int set = !args->each || (args->records <= R2D_SKELETON_GRAPH_FEW) || (record == 1u);
        if (skeleton_read_graph_row_dotted(&(SkeletonReadCfg){.state = args->state, .at = at}) && set)
        {
            skeleton_edit_graph_dot_put(
                &(SkeletonEditCfg){.state = args->state, .own_graph = args->own_graph, .row_read = row, .set_i32 = 1});
        }
    }
}

void skeleton_edit_graph_selected(const SkeletonEditCfg *args)
{
    for (unsigned int at = 0u; at < args->own_graph->graph_key_count; at += 1u)
    {
        // a search gives 1 or 0
        args->own_graph->graph_keys[at].selected = (unsigned int)skeleton_read_key_selected(
            &(SkeletonReadCfg){.state = args->state, .line = args->own_graph->graph_keys[at].line});
    }
}

void skeleton_edit_keys_released(const SkeletonEditCfg *args)
{
    skeleton_edit_box_kept(
        &(SkeletonEditCfg){.state = args->state, .own_dopesheet = args->own_dopesheet, .now_ms = args->now_ms});
    skeleton_edit_box_edge_released(&(SkeletonEditCfg){
        .state = args->state, .own_box_edge = args->own_box_edge, .own_dopesheet = args->own_dopesheet});
    args->own_sheet_drag->held = 0;
    args->own_sheet_drag->written = 0;
    args->own_dopesheet->boxing = 0;
    args->own_dopesheet->box_moved = 0;
}

void skeleton_edit_graph_fitted(const SkeletonEditCfg *args)
{
    EMBED_CALL(r2d_skeleton_plot.fitted, R2dSkeletonPlotCfg, .rows = args->own_graph->graph,
               .rows_count = args->own_graph->graph_rows, .keys = args->own_graph->graph_keys,
               .selected = args->selected, .frames = args->state->play->span.frames, .box_out = args->own_graph->plot);
}

void skeleton_edit_graph_rows_panned(const SkeletonEditCfg *args)
{
    // a move of the pointer is a few hundred rows at most, far inside a long long
    const long long steps = -(long long)arith_round_f32(args->place - args->own_graph->rows_pressed);
    const unsigned int asked =
        EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = args->own_graph->graph,
                   .count = args->own_graph->graph_rows, .at = args->own_graph->graph_first_held, .steps = steps);
    // past the last name, the row of the last name stays the first one on show
    args->own_graph->graph_first =
        (asked < args->own_graph->graph_rows)
            ? asked
            : EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = args->own_graph->graph,
                         .count = args->own_graph->graph_rows, .at = asked, .steps = -1LL);
}

void skeleton_edit_sheet_rows_put(const SkeletonEditCfg *args)
{
    EMBED_CALL(r2d_skeleton_sheet_row.made, R2dSkeletonSheetRowCfg, .skeleton_read = args->skeleton,
               .animation = args->animation, .rows_read = args->rows, .count = args->rows_count,
               .rows_out = args->own_dopesheet->sheet);
    EMBED_CALL(r2d_skeleton_sheet_row.keyed, R2dSkeletonSheetRowCfg, .skeleton_read = args->skeleton,
               .keys_read = args->keys_read, .count = args->keys_count, .lines_read = args->state->key_picks->selection,
               .lines = args->state->key_picks->selections, .keys_out = args->own_dopesheet->keys);
    EMBED_CALL(r2d_skeleton_sheet_row.joined, R2dSkeletonSheetRowCfg, .skeleton_read = args->skeleton,
               .rows_read = args->rows, .keys_read = args->keys_read, .count = args->rows_count,
               .keys_out = args->own_dopesheet->keys);
    EMBED_CALL(r2d_skeleton_key_type.mixed, R2dSkeletonKeyTypeCfg, .rows_read = args->own_dopesheet->sheet,
               .rows = args->rows_count, .keys_out = args->own_dopesheet->keys, .keys = args->keys_count,
               .owner = g_skeleton_owner);
    args->own_dopesheet->sheet_rows = args->rows_count;
    args->own_dopesheet->key_count = args->keys_count;
}

void skeleton_edit_sheet_marks_put(const SkeletonEditCfg *args)
{
    args->own_dopesheet->mark_count =
        EMBED_CALL(r2d_skeleton_key_mark.made, R2dSkeletonKeyMarkCfg, .skeleton_read = args->skeleton,
                   .animation = args->animation, .room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                   .marks_out = args->own_dopesheet->marks, .names_out = args->own_dopesheet->names,
                   .names_count_out = &args->own_dopesheet->name_count, .owner = g_skeleton_owner);
}

void skeleton_edit_sheet_target_found(const SkeletonEditCfg *args)
{
    const unsigned long long line = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    const int animated =
        EMBED_CALL(reddo2d_skeleton_line.found, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
                   .kind = REDDO2D_SKELETON_ANIMATION, .line = line) != REDDO2D_NONE;
    const unsigned int statement =
        EMBED_CALL(reddo2d_skeleton_line.record, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton, .line = line);
    const unsigned int kept = skeleton_read_sheet_record_found(&(SkeletonReadCfg){
        .state = args->state, .skeleton = args->skeleton, .name = args->own_dopesheet->sheet_selected});
    skeleton_work_sheet_record_put(
        &(SkeletonWorkCfg){.state = args->state,
                           .skeleton = args->skeleton,
                           .target = (statement != REDDO2D_NONE) ? statement : (animated ? REDDO2D_NONE : kept),
                           .name_out = args->own_dopesheet->sheet_selected});
    (void)skeleton_work_row_set_followed(&(SkeletonWorkCfg){.state = args->state,
                                                            .own_row_sets = args->own_row_sets,
                                                            .skeleton = args->skeleton,
                                                            .foot = R2D_SKELETON_EDITOR_DOPESHEET});
}

void skeleton_edit_sheet_view_put(const SkeletonEditCfg *args)
{
    args->own_dopesheet->sheet_view[0] = args->view.from;
    args->own_dopesheet->sheet_view[1] = args->view.across;
}

void skeleton_edit_sheet_current_kept(const SkeletonEditCfg *args)
{
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    // a frame of an animation is a few thousand at most, far inside the places of a float
    read.column = (float)args->state->play->at;
    // the count of the columns stays, also where it is 0
    args->own_dopesheet->sheet_view[0] = (args->own_dopesheet->sheet_current ? r2d_skeleton_sheet_view.followed(&read)
                                                                             : r2d_skeleton_sheet_view.shown(&read))
                                             .from;
}

void skeleton_edit_timeline_slid_called(const SkeletonEditCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (args->state->play->span.frames == 0u))
    {
        return;
    }
    args->own_timeline->hold = R2D_SKELETON_TIMELINE_SLIDES;
    args->own_timeline->pane = args->args->control;
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    read.share = args->args->place;
    skeleton_edit_sheet_view_put(&(SkeletonEditCfg){
        .state = args->state, .own_dopesheet = args->own_dopesheet, .view = r2d_skeleton_sheet_view.slid(&read)});
}

void skeleton_edit_timeline_fitted_called(const SkeletonEditCfg *args)
{
    (void)args->args;
    const R2dSkeletonSheetRow *const row = &args->own_dopesheet->sheet[0];
    if ((args->own_dopesheet->sheet_rows == 0u) || (row->kind != REDDO2D_DOPESHEET_OVERVIEW) || (row->keys == 0u))
    {
        return;
    }
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    read.keys = &args->own_dopesheet->keys[row->first];
    read.key_count = row->keys;
    skeleton_edit_sheet_view_put(&(SkeletonEditCfg){
        .state = args->state, .own_dopesheet = args->own_dopesheet, .view = r2d_skeleton_sheet_view.fitted(&read)});
}

int skeleton_edit_sheet_stretched_called(const SkeletonEditCfg *args)
{
    if (args->own_dopesheet->sheet_hold)
    {
        R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
        read.view = (R2dSkeletonSheetView){.from = args->own_dopesheet->sheet_held[0],
                                           .across = args->own_dopesheet->sheet_held[1]};
        read.column = args->own_dopesheet->sheet_held[0] +
                      (args->own_dopesheet->sheet_pressed[0] * args->own_dopesheet->sheet_held[1]);
        read.turns = (args->own_dopesheet->sheet_pressed[0] - args->args->x) * R2D_SKELETON_PLOT_STRETCH;
        skeleton_edit_sheet_view_put(&(SkeletonEditCfg){
            .state = args->state, .own_dopesheet = args->own_dopesheet, .view = r2d_skeleton_sheet_view.zoomed(&read)});
    }
    return args->own_dopesheet->sheet_hold;
}
