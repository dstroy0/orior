// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_edit_view.c: the edits of the view and its fields
#include "skeleton_edit.h"

void skeleton_edit_store_matched(const SkeletonEditCfg *args)
{
    const GraphStore *const store = args->state->graph_store;
    const int same = store->held && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store->animation,
                                               .other = args->state->play->span.name, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(r2d_skeleton_graph_store.matched, R2dSkeletonGraphStoreCfg, .rows = args->own_graph->graph,
               .rows_count = args->own_graph->graph_rows, .curves_read = same ? &store->curves : NULL);
}

void skeleton_edit_field_closed_called(const SkeletonEditCfg *args)
{
    (void)args->args;
    if (args->own_field->field_open && (args->own_field->field == R2D_SKELETON_FIELD_RENAME))
    {
        // a press on an option of the pane keeps the typed name
        args->own_field->field_text[args->own_field->field_length] = '\0';
        skeleton_work_tree_name_typed(&(SkeletonWorkCfg){
            .state = args->state, .own_tree_edit = args->own_tree_edit, .text = args->own_field->field_text});
    }
    const R2dSkeletonFieldCfg read =
        skeleton_read_field_read(&(SkeletonReadCfg){.state = args->state, .field = args->own_field->field});
    if (args->own_field->field_open && (r2d_skeleton_field_rule.owner(&read).owner == R2D_SKELETON_FIELD_OF_EXPORT))
    {
        // a press on Export takes the typed text too
        skeleton_read_field_export_put(&(SkeletonReadCfg){.state = args->state});
    }
    args->own_field->field_open = 0;
}

void skeleton_edit_folds_put(const SkeletonEditCfg *args)
{
    EMBED_CALL(r2d_skeleton_tree_fold.put, R2dSkeletonTreeFoldCfg, .rows_out = args->own_tree->tree,
               .count = args->own_tree->rows, .folds = args->folds,
               .stays = ((*args->state->rows_staying) != 0u) && ((*args->state->rows_staying) == args->own_tree->rows));
    skeleton_edit_fold_seen_listed(&(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree});
}

void skeleton_edit_wires_shown(const SkeletonEditCfg *args)
{
    args->shown_out_out->wires = args->state->wires->wires;
    args->shown_out_out->wire_count = args->state->wires->count;
}

float skeleton_edit_rise_snapped(const SkeletonEditCfg *args)
{
    const int snapping = args->own_graph->graph_snap_off == 0;
    const int keys = args->anchored && (snapping != (args->args->flips != 0));
    float found = 0.0f;
    const int near = keys && EMBED_CALL(r2d_skeleton_plot.near, R2dSkeletonPlotCfg, .rows = args->own_graph->graph,
                                        .rows_count = args->own_graph->graph_rows, .keys = args->own_graph->graph_keys,
                                        .at = args->row, .value = args->start + args->rise, .reach = args->args->snap,
                                        .value_out = &found);
    const int kept = snapping && !near && (args->rise <= args->args->snap) && (args->rise >= -args->args->snap);
    args->own_graph->plot_snapped = near || (kept && args->anchored);
    args->own_graph->plot_snap = near ? found : args->start;
    return near ? (found - args->start) : (kept ? 0.0f : args->rise);
}
