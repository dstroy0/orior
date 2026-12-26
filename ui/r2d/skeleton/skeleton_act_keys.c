// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act_keys.c: the changes of the keys of the Dopesheet and the Graph
#include "skeleton_act.h"

void skeleton_act_favor_shown_selected(const SkeletonActCfg *args)
{
    args->own_key_picks->selections =
        EMBED_CALL(r2d_skeleton_plot.lines, R2dSkeletonPlotCfg, .rows = args->state->graph->graph,
                   .rows_count = args->state->graph->graph_rows, .keys = args->state->graph->graph_keys,
                   .frame = skeleton_read_frames(&(SkeletonReadCfg){.state = args->state}),
                   .lines_out = args->own_key_picks->selection);
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, NULL);
}

void skeleton_act_keys_lines_chosen(const SkeletonActCfg *args)
{
    args->own_key_picks->selections =
        EMBED_CALL(r2d_skeleton_sheet_pick.chosen, R2dSkeletonSheetPickCfg, .under_read = args->lines,
                   .under = args->under, .picked = args->own_key_picks->selections,
                   .held = skeleton_read_key_selected(&(SkeletonReadCfg){.state = args->state, .line = args->line}),
                   .adds = args->adds != 0, .lines_out = args->own_key_picks->selection);
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, NULL);
}

void skeleton_act_keys_under_chosen(const SkeletonActCfg *args)
{
    R2dSkeletonSheetPickCfg pick =
        skeleton_read_keys_pick_read(&(SkeletonReadCfg){.state = args->state, .at = args->at});
    pick.lines_out = args->own_keys_under;
    const unsigned int under = r2d_skeleton_sheet_pick.under(&pick);
    skeleton_act_keys_lines_chosen(&(SkeletonActCfg){.state = args->state,
                                                     .own_key_picks = args->own_key_picks,
                                                     .line = args->state->dopesheet->keys[args->at].line,
                                                     .lines = args->own_keys_under,
                                                     .under = under,
                                                     .adds = args->adds});
}

void skeleton_act_graph_dotted_called(const SkeletonActCfg *args)
{
    if (args->args->at >= args->own_graph->graph_rows)
    {
        return;
    }
    // A press shows the rows of the dot alone, and a press on the dot of rows that stand alone hides them. With `adds`,
    // the press turns the rows of the dot, and each other dot stays
    const unsigned int end =
        EMBED_CALL(r2d_skeleton_graph_row.reached, R2dSkeletonGraphRowCfg, .rows = args->own_graph->graph,
                   .count = args->own_graph->graph_rows, .at = args->args->at);
    const int set = (args->args->adds != 0) ? (args->own_graph->graph[args->args->at].shown == 0u)
                                            : !EMBED_CALL(r2d_skeleton_graph_row.alone, R2dSkeletonGraphRowCfg,
                                                          .rows = args->own_graph->graph,
                                                          .count = args->own_graph->graph_rows, .at = args->args->at);
    args->own_graph->shown_count = (args->args->adds != 0) ? args->own_graph->shown_count : 0u;
    for (unsigned int at = args->args->at; at < end; at += 1u)
    {
        if (skeleton_read_graph_row_dotted(&(SkeletonReadCfg){.state = args->state, .at = at}))
        {
            skeleton_edit_graph_dot_put(&(SkeletonEditCfg){.state = args->state,
                                                           .own_graph = args->own_graph,
                                                           .row_read = &args->own_graph->graph[at],
                                                           .set_i32 = set});
        }
    }
    skeleton_edit_graph_dots_read(&(SkeletonEditCfg){.state = args->state, .own_graph = args->own_graph});
    if (args->own_graph->graph_auto)
    {
        skeleton_edit_graph_fitted(
            &(SkeletonEditCfg){.state = args->state, .own_graph = args->own_graph, .selected = 0});
    }
    // while Sync is on, the rows of the Dopesheet follow the curves on show
    if (skeleton_read_synced(&(SkeletonReadCfg){.state = args->state}))
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, NULL);
    }
}

int skeleton_act_graph_dragged(const SkeletonActCfg *args)
{
    const float place[2] = {args->args->x, args->args->y};
    if (args->own_graph->plot_hold)
    {
        args->moved_out(&(R2dSkeletonPlotCfg){.box_read = args->own_graph->plot_held,
                                              .box_out = args->own_graph->plot,
                                              .pressed_read = args->own_graph->plot_pressed,
                                              .place_read = place});
    }
    if (args->own_graph->rows_hold)
    {
        skeleton_edit_graph_rows_panned(
            &(SkeletonEditCfg){.state = args->state, .own_graph = args->own_graph, .place = args->args->row_place});
    }
    return args->own_graph->plot_hold || args->own_graph->rows_hold;
}

void skeleton_act_sheet_selected_found(const SkeletonActCfg *args)
{
    args->own_key_picks->selections = EMBED_CALL(
        r2d_skeleton_key_mark.carried, R2dSkeletonKeyMarkCfg, .selected_out = args->own_sheet_selected,
        .count = args->count, .names_read = args->state->dopesheet->names, .names = args->state->dopesheet->name_count,
        .stays = args->names == args->state->dopesheet->name_count, .lines_out = args->own_key_picks->selection,
        .room = R2D_SKELETON_EDITOR_SHEET_KEYS);
    job_ring_run(args->state->jobs->ring, args->state->jobs->selection_sorted, NULL);
}

void skeleton_act_sheet_expanded_called(const SkeletonActCfg *args)
{
    if ((args->args->at >= args->own_dopesheet->sheet_rows) ||
        (args->own_dopesheet->sheet[args->args->at].expands == 0u))
    {
        return;
    }
    const char *const record = args->own_dopesheet->sheet[args->args->at].record;
    unsigned int found = R2D_SKELETON_EDITOR_EXPANDED;
    for (unsigned int at = 0u; at < args->own_dopesheet->expansions; at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->own_dopesheet->expanded[at], .other = record,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    if (found != R2D_SKELETON_EDITOR_EXPANDED)
    {
        // the last name takes the place of the collapsed one, and the order of the names means nothing
        args->own_dopesheet->expansions -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_dopesheet->expanded[found],
                   .src = args->own_dopesheet->expanded[args->own_dopesheet->expansions], .bytes = REDDO2D_CHAIN_BYTES);
    }
    else if (args->own_dopesheet->expansions < R2D_SKELETON_EDITOR_EXPANDED)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_dopesheet->expanded[args->own_dopesheet->expansions],
                   .src = record, .cap = REDDO2D_CHAIN_BYTES);
        args->own_dopesheet->expansions += 1u;
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, NULL);
}

void skeleton_act_sync_found(const SkeletonActCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->state->graph->graph_rows; at += 1u)
    {
        const R2dSkeletonGraphRow *const row = &args->state->graph->graph[at];
        const int shown =
            skeleton_read_graph_row_dotted(&(SkeletonReadCfg){.state = args->state, .at = at}) && (row->shown != 0u);
        args->own_sync_curves[count] =
            SYNC_PAIR(skeleton_work_sync_item(&(SkeletonWorkCfg){
                          .state = args->state, .target = row->target, .attachment = row->attachment}),
                      row->timeline);
        count += shown ? 1u : 0u;
    }
    // a table that no sort put in order keeps no curve, and so the Dopesheet shows no key
    (*args->own_sync_count) = EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = args->own_sync_curves,
                                         .count = count, .bytes = sizeof(unsigned long long),
                                         .order = r2d_skeleton_sorted.name_order, .owner = g_skeleton_owner);
}

int skeleton_act_sync_kept(const SkeletonActCfg *args)
{
    if (!skeleton_read_synced(&(SkeletonReadCfg){.state = args->state}))
    {
        return 1;
    }
    // the keys of the draw order of each `slot` go on one record
    const unsigned int target = (args->key_read->timeline == REDDO2D_TIMELINE_DRAWORDER) ? REDDO2D_DOPESHEET_DRAW_ORDER
                                                                                         : args->key_read->target;
    const unsigned int item = skeleton_work_sync_item(
        &(SkeletonWorkCfg){.state = args->state,
                           .target = target,
                           .attachment = EMBED_CALL(reddo2d_dopesheet_row.attachment, Reddo2dDopesheetRowCfg,
                                                    .skeleton_read = args->skeleton, .key_read = args->key_read)});
    return EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->state->sync_curves,
                      .count = (*args->state->sync_count), .bytes = sizeof(args->state->sync_curves[0]),
                      .name = SYNC_PAIR(item, args->key_read->timeline), .wide = 1);
}
