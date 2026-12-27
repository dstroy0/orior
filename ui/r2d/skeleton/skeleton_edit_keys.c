// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_keys.c: the edits of the keys of the Dopesheet and the Graph
#include "skeleton_edit.h"
#include "skeleton_held.h"

void skeleton_edit_box_kept(const SkeletonEditCfg *args)
{
    const unsigned int count = args->owns->dopesheet->sheet_box_count;
    // with Box select pause off, a quick release keeps the box too
    const int still = (args->now_ms >= args->owns->dopesheet->box_moved_ms) &&
                      ((args->now_ms - args->owns->dopesheet->box_moved_ms) >= SHEET_BOX_PAUSE_MS);
    const int paused = args->owns->dopesheet->boxing && args->owns->dopesheet->box_moved &&
                       (still || !skeleton_read_setting_on(
                                     &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SHEET_PAUSE}));
    // a box that holds no key, or no room for one more, keeps nothing
    if (!paused || !(args->owns->dopesheet->box_ends[1] >= args->owns->dopesheet->box_ends[0]) ||
        (count >= R2D_SKELETON_SHEET_BOXES))
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_sheet_view.boxed, R2dSkeletonSheetViewCfg,
               .rows = {args->owns->dopesheet->box[1], args->owns->dopesheet->box[3]},
               .ends = {args->owns->dopesheet->box_ends[0], args->owns->dopesheet->box_ends[1]},
               .row_count = args->owns->dopesheet->sheet_rows, .box_out = args->owns->dopesheet->sheet_boxes[count]);
    args->owns->dopesheet->sheet_box_count = count + 1u;
}

void skeleton_edit_box_edge_released(const SkeletonEditCfg *args)
{
    SheetBoxEdge *const edge = args->owns->box_edge;
    const double factor = edge->written ? edge->factor : 1.0;
    for (unsigned int at = 0u; at < args->owns->dopesheet->sheet_box_count; at += 1u)
    {
        EMBED_CALL(r2d_skeleton_sheet_view.scaled, R2dSkeletonSheetViewCfg, .pivot = edge->pivot, .factor = factor,
                   .box_out = args->owns->dopesheet->sheet_boxes[at]);
    }
    *edge = (SheetBoxEdge){0, 0u, 0.0, 0.0, 0.0f, 1.0, 0};
}

void skeleton_edit_curve_released(const SkeletonEditCfg *args)
{
    args->owns->curve_drag->held = 0;
    args->owns->curve_drag->written = 0;
    args->owns->curve_drag->edge = REDDO2D_NONE;
    args->owns->graph->plot_boxing = 0;
    args->owns->graph->plot_snapped = 0;
}

void skeleton_edit_graph_dot_put(const SkeletonEditCfg *args)
{
    const unsigned int at = skeleton_read_graph_shown_at(&(SkeletonReadCfg){
        .state = args->state, .record = args->row_read->record, .timeline = args->row_read->timeline});
    if (!args->set_i32 && (at != R2D_SKELETON_GRAPH_SHOWN))
    {
        // the last dot takes the place of the cleared one, and the order of the dots means nothing
        args->owns->graph->shown_count -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->graph->shown_records[at],
                   .src = args->owns->graph->shown_records[args->owns->graph->shown_count],
                   .bytes = REDDO2D_CHAIN_BYTES);
        args->owns->graph->shown_curves[at] = args->owns->graph->shown_curves[args->owns->graph->shown_count];
    }
    if (args->set_i32 && (at == R2D_SKELETON_GRAPH_SHOWN) &&
        (args->owns->graph->shown_count < R2D_SKELETON_GRAPH_SHOWN))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg,
                   .dst = args->owns->graph->shown_records[args->owns->graph->shown_count],
                   .src = args->row_read->record, .cap = REDDO2D_CHAIN_BYTES);
        args->owns->graph->shown_curves[args->owns->graph->shown_count] = args->row_read->timeline;
        args->owns->graph->shown_count += 1u;
    }
}

void skeleton_edit_graph_dots_read(const SkeletonEditCfg *args)
{
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < args->owns->graph->graph_rows; at += 1u)
    {
        R2dSkeletonGraphRow *const row = &args->owns->graph->graph[at];
        record = (row->kind == REDDO2D_DOPESHEET_RECORD) ? at : record;
        // a search gives a place, and the place of no dot is the room of the dots
        row->shown =
            skeleton_read_graph_row_dotted(&(SkeletonReadCfg){.state = args->state, .at = at})
                ? (unsigned int)(skeleton_read_graph_shown_at(&(SkeletonReadCfg){
                                     .state = args->state, .record = row->record, .timeline = row->timeline}) !=
                                 R2D_SKELETON_GRAPH_SHOWN)
                : 0u;
        args->owns->graph->graph[record].shown |= row->shown;
        args->owns->graph->graph[0].shown |= row->shown;
    }
}

void skeleton_edit_graph_dots_begun(const SkeletonEditCfg *args)
{
    args->owns->graph->shown_count = 0u;
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < args->owns->graph->graph_rows; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &args->owns->graph->graph[at];
        // a row of a record adds 1, and another row adds 0
        record += (unsigned int)(row->kind == REDDO2D_DOPESHEET_RECORD);
        const int set = !args->each || (args->records <= R2D_SKELETON_GRAPH_FEW) || (record == 1u);
        if (skeleton_read_graph_row_dotted(&(SkeletonReadCfg){.state = args->state, .at = at}) && set)
        {
            skeleton_edit_graph_dot_put(
                &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row_read = row, .set_i32 = 1});
        }
    }
}

// The dots of the Graph put to the timelines of the selected keys, while the Graph follows the Dopesheet. Where the
// Graph has no row of such a key, the dots stay
static void graph_sheet_followed(const SkeletonEditCfg *args)
{
    SkeletonGraph *const graph = args->owns->graph;
    if (!skeleton_read_sync_sheeted(&(SkeletonReadCfg){.state = args->state}) ||
        (graph->tab != R2D_SKELETON_EDITOR_DOPESHEET))
    {
        return;
    }
    int begun = 0;
    for (unsigned int at = 0u; at < graph->graph_rows; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &graph->graph[at];
        unsigned int selected = 0u;
        for (unsigned int key = 0u; key < row->keys; key += 1u)
        {
            selected |= graph->graph_keys[row->first_key + key].selected;
        }
        if ((selected == 0u) || !skeleton_read_graph_row_dotted(&(SkeletonReadCfg){.state = args->state, .at = at}))
        {
            continue;
        }
        graph->shown_count = begun ? graph->shown_count : 0u;
        begun = 1;
        skeleton_edit_graph_dot_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row_read = row, .set_i32 = 1});
    }
    if (begun)
    {
        skeleton_edit_graph_dots_read(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        if (graph->graph_auto)
        {
            skeleton_edit_graph_fitted(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .selected = 0});
        }
    }
}

void skeleton_edit_graph_selected(const SkeletonEditCfg *args)
{
    for (unsigned int at = 0u; at < args->owns->graph->graph_key_count; at += 1u)
    {
        // a search gives 1 or 0
        args->owns->graph->graph_keys[at].selected = (unsigned int)skeleton_read_key_selected(
            &(SkeletonReadCfg){.state = args->state, .line = args->owns->graph->graph_keys[at].line});
    }
    graph_sheet_followed(args);
}

void skeleton_edit_keys_released(const SkeletonEditCfg *args)
{
    skeleton_edit_box_kept(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .now_ms = args->now_ms});
    skeleton_edit_box_edge_released(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    r2d_skeleton_held.released();
    args->owns->sheet_drag->held = 0;
    args->owns->sheet_drag->written = 0;
    args->owns->dopesheet->boxing = 0;
    args->owns->dopesheet->box_moved = 0;
}

void skeleton_edit_graph_fitted(const SkeletonEditCfg *args)
{
    EMBED_CALL(r2d_skeleton_plot.fitted, R2dSkeletonPlotCfg, .rows = args->owns->graph->graph,
               .rows_count = args->owns->graph->graph_rows, .keys = args->owns->graph->graph_keys,
               .selected = args->selected, .frames = args->state->play->span.frames,
               .box_out = args->owns->graph->plot);
}

void skeleton_edit_graph_rows_panned(const SkeletonEditCfg *args)
{
    // a move of the pointer is a few hundred rows at most, far inside a long long
    const long long steps = -(long long)arith_round_f32(args->place - args->owns->graph->rows_pressed);
    const unsigned int asked =
        EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = args->owns->graph->graph,
                   .count = args->owns->graph->graph_rows, .at = args->owns->graph->graph_first_held, .steps = steps);
    // past the last name, the row of the last name stays the first one on show
    args->owns->graph->graph_first =
        (asked < args->owns->graph->graph_rows)
            ? asked
            : EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = args->owns->graph->graph,
                         .count = args->owns->graph->graph_rows, .at = asked, .steps = -1LL);
}

void skeleton_edit_sheet_rows_put(const SkeletonEditCfg *args)
{
    EMBED_CALL(r2d_skeleton_sheet_row.made, R2dSkeletonSheetRowCfg, .skeleton_read = args->skeleton,
               .animation = args->animation, .rows_read = args->rows, .count = args->rows_count,
               .rows_out = args->owns->dopesheet->sheet);
    EMBED_CALL(r2d_skeleton_sheet_row.keyed, R2dSkeletonSheetRowCfg, .skeleton_read = args->skeleton,
               .keys_read = args->keys_read, .count = args->keys_count, .lines_read = args->state->key_picks->selection,
               .lines = args->state->key_picks->selections, .keys_out = args->owns->dopesheet->keys);
    EMBED_CALL(r2d_skeleton_sheet_row.joined, R2dSkeletonSheetRowCfg, .skeleton_read = args->skeleton,
               .rows_read = args->rows, .keys_read = args->keys_read, .count = args->rows_count,
               .keys_out = args->owns->dopesheet->keys);
    EMBED_CALL(r2d_skeleton_key_type.mixed, R2dSkeletonKeyTypeCfg, .rows_read = args->owns->dopesheet->sheet,
               .rows = args->rows_count, .keys_out = args->owns->dopesheet->keys, .keys = args->keys_count,
               .owner = g_skeleton_owner);
    args->owns->dopesheet->sheet_rows = args->rows_count;
    args->owns->dopesheet->key_count = args->keys_count;
}

void skeleton_edit_sheet_marks_put(const SkeletonEditCfg *args)
{
    args->owns->dopesheet->mark_count =
        EMBED_CALL(r2d_skeleton_key_mark.made, R2dSkeletonKeyMarkCfg, .skeleton_read = args->skeleton,
                   .animation = args->animation, .room = R2D_SKELETON_EDITOR_SHEET_KEYS,
                   .marks_out = args->owns->dopesheet->marks, .names_out = args->owns->dopesheet->names,
                   .names_count_out = &args->owns->dopesheet->name_count, .owner = g_skeleton_owner);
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
        .state = args->state, .skeleton = args->skeleton, .name = args->owns->dopesheet->sheet_selected});
    skeleton_work_sheet_record_put(
        &(SkeletonWorkCfg){.state = args->state,
                           .skeleton = args->skeleton,
                           .target = (statement != REDDO2D_NONE) ? statement : (animated ? REDDO2D_NONE : kept),
                           .name_out = args->owns->dopesheet->sheet_selected});
    (void)skeleton_work_row_set_followed(&(SkeletonWorkCfg){
        .state = args->state, .owns = args->owns, .skeleton = args->skeleton, .foot = R2D_SKELETON_EDITOR_DOPESHEET});
}

void skeleton_edit_sheet_view_put(const SkeletonEditCfg *args)
{
    args->owns->dopesheet->sheet_view[0] = args->view.from;
    args->owns->dopesheet->sheet_view[1] = args->view.across;
}

void skeleton_edit_sheet_current_kept(const SkeletonEditCfg *args)
{
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    // a frame of an animation is a few thousand at most, far inside the places of a float
    read.column = (float)args->state->play->at;
    // the count of the columns stays, also where it is 0
    args->owns->dopesheet->sheet_view[0] =
        (args->owns->dopesheet->sheet_current ? r2d_skeleton_sheet_view.followed(&read)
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
    args->owns->timeline->hold = R2D_SKELETON_TIMELINE_SLIDES;
    args->owns->timeline->pane = args->args->control;
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    read.share = args->args->place;
    skeleton_edit_sheet_view_put(
        &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .view = r2d_skeleton_sheet_view.slid(&read)});
}

void skeleton_edit_timeline_fitted_called(const SkeletonEditCfg *args)
{
    (void)args->args;
    const R2dSkeletonSheetRow *const row = &args->owns->dopesheet->sheet[0];
    if ((args->owns->dopesheet->sheet_rows == 0u) || (row->kind != REDDO2D_DOPESHEET_OVERVIEW) || (row->keys == 0u))
    {
        return;
    }
    R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
    read.keys = &args->owns->dopesheet->keys[row->first];
    read.key_count = row->keys;
    skeleton_edit_sheet_view_put(
        &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .view = r2d_skeleton_sheet_view.fitted(&read)});
}

int skeleton_edit_sheet_stretched_called(const SkeletonEditCfg *args)
{
    if (args->owns->dopesheet->sheet_hold)
    {
        R2dSkeletonSheetViewCfg read = skeleton_read_sheet_view_read(&(SkeletonReadCfg){.state = args->state});
        read.view = (R2dSkeletonSheetView){.from = args->owns->dopesheet->sheet_held[0],
                                           .across = args->owns->dopesheet->sheet_held[1]};
        read.column = args->owns->dopesheet->sheet_held[0] +
                      (args->owns->dopesheet->sheet_pressed[0] * args->owns->dopesheet->sheet_held[1]);
        read.turns = (args->owns->dopesheet->sheet_pressed[0] - args->args->x) * R2D_SKELETON_PLOT_STRETCH;
        skeleton_edit_sheet_view_put(&(SkeletonEditCfg){
            .state = args->state, .owns = args->owns, .view = r2d_skeleton_sheet_view.zoomed(&read)});
    }
    return args->owns->dopesheet->sheet_hold;
}
