// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act_view.c: the changes of the view and its fields
#include "skeleton_act.h"

int skeleton_act_ordered_put(const SkeletonActCfg *args)
{
    if (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP)
    {
        return 0;
    }
    // each statement keeps its line, and so the cursor of the text goes back to its own
    const unsigned long long line = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key, .use = r2d_skeleton_change.order, .context = args->ordered, .run = &args->ordered->run});
    if (skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &args->ordered->run}) ==
        0u)
    {
        return 0;
    }
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = (line != 0ULL) ? line : 1ULL});
    skeleton_due_put(args->own_due, SKELETON_DUE_TREE_READ);
    return 1;
}

void skeleton_act_field_bar_put(const SkeletonActCfg *args)
{
    if (args->own_play->span.frames == 0u)
    {
        return;
    }
    if (args->field == R2D_SKELETON_FIELD_FRAME)
    {
        char act = '=';
        float typed = 0.0f;
        if (EMBED_CALL(r2d_skeleton_number.read, R2dSkeletonNumberCfg, .text = args->state->field->field_text,
                       .length = args->state->field->field_length, .act_out = &act, .number_out = &typed))
        {
            const float most = arith_min_f32(typed, (float)R2D_SKELETON_FRAMES_MOST);
            // the parts of the last frame of the timeline are far inside an unsigned int
            const unsigned int place = (unsigned int)arith_round_f32(most * (float)REDDO2D_DOPESHEET_PARTS);
            skeleton_act_position_put(&(SkeletonActCfg){.state = args->state,
                                                        .own_due = args->own_due,
                                                        .own_play = args->own_play,
                                                        .own_playback = args->own_playback,
                                                        .at = place / REDDO2D_DOPESHEET_PARTS,
                                                        .part = place % REDDO2D_DOPESHEET_PARTS});
        }
        return;
    }
    const unsigned long long asked = cellul.to_ulong(&(TransfiguroCfg){.src = args->state->field->field_text});
    const unsigned int last = args->own_play->span.frames - 1u;
    // the number is the last frame at most, inside an unsigned int
    const unsigned int frame = (asked < (unsigned long long)last) ? (unsigned int)asked : last;
    args->own_play->loop_ends[args->field - R2D_SKELETON_FIELD_START] =
        (args->state->field->field_length != 0u) ? frame : REDDO2D_NONE;
}

void skeleton_act_hide_turned_called(const SkeletonActCfg *args)
{
    // a `slot` under Draw Order shows the dot of its row in the hierarchy
    const int drawn =
        (args->args->at < args->own_tree->rows) && (args->own_tree->tree[args->args->at].kind == REDDO2D_TREE_DRAWN);
    const unsigned int row =
        drawn ? skeleton_read_tree_row_placed(&(SkeletonReadCfg){.state = args->state,
                                                                 .kind = REDDO2D_TREE_SLOT,
                                                                 .place = args->own_tree->tree_places[args->args->at]})
              : args->args->at;
    if ((row >= args->own_tree->rows) || (args->own_tree->tree[row].viewport == R2D_SKELETON_TREE_DOT_NONE))
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_tree_fold.dotted, R2dSkeletonTreeFoldCfg, .rows_out = args->own_tree->tree,
               .count = args->own_tree->rows, .at = row, .every = args->args->every);
    skeleton_edit_hidden_read(
        &(SkeletonEditCfg){.state = args->state, .own_hidden = args->own_hidden, .own_tree = args->own_tree});
    skeleton_due_put(args->own_due, SKELETON_DUE_FRAME_READ);
}

void skeleton_act_line_chosen(const SkeletonActCfg *args)
{
    skeleton_act_keys_lines_chosen(&(SkeletonActCfg){.state = args->state,
                                                     .own_due = args->own_due,
                                                     .own_key_picks = args->own_key_picks,
                                                     .line = args->line,
                                                     .lines = &args->line,
                                                     .under = 1u,
                                                     .adds = args->adds});
}

int skeleton_act_transform_copied_called(const SkeletonActCfg *args)
{
    skeleton_call_order_followed(
        &(SkeletonCallCfg){.state = args->state, .own_transforms_order = args->own_transforms_order});
    R2dSkeletonVertexRead read = {.called = skeleton_act_transforms_copied_used,
                                  .call = &(SkeletonActCfg){.state = args->state,
                                                            .own_bones = args->own_bones,
                                                            .own_bones_vertices = args->own_bones_vertices,
                                                            .own_physics = args->own_physics,
                                                            .own_transforms = args->own_transforms,
                                                            .own_transforms_alone = args->own_transforms_alone,
                                                            .own_transforms_vertices = args->own_transforms_vertices}};
    skeleton_act_vertices_each(
        &(SkeletonActCfg){.state = args->state, .key = args->args->key, .read_vertex_read = &read});
    if (read.answer != 0u)
    {
        skeleton_call_transforms_toasted(
            &(SkeletonCallCfg){.state = args->state, .own_toast = args->own_toast, .action = "Copy"});
    }
    return read.answer != 0u;
}

void skeleton_act_panes_turned_called(const SkeletonActCfg *args)
{
    if (args->args->at >= R2D_SKELETON_PANES)
    {
        return;
    }
    const int opens = !args->own_panes->pane[args->args->at].open;
    args->own_panes->pane[args->args->at].open = opens;
    args->own_panes->held = 0u;
    if (opens)
    {
        skeleton_call_panes_raised_called(
            &(SkeletonCallCfg){.state = args->state, .own_panes = args->own_panes, .args_read = args->args});
    }
    if (args->args->at == R2D_SKELETON_PANE_PREVIEW)
    {
        skeleton_work_preview_turned(
            &(SkeletonWorkCfg){.state = args->state, .own_preview = args->own_preview, .opens = opens});
    }
    else if (args->args->at == R2D_SKELETON_PANE_WEIGHTS)
    {
        skeleton_act_weights_turned(&(SkeletonActCfg){.state = args->state,
                                                      .own_mesh_made = args->own_mesh_made,
                                                      .own_mesh_text = args->own_mesh_text,
                                                      .own_physics = args->own_physics,
                                                      .own_weights = args->own_weights,
                                                      .own_weights_lines = args->own_weights_lines,
                                                      .own_weights_locks = args->own_weights_locks,
                                                      .own_weights_names = args->own_weights_names,
                                                      .own_weights_others = args->own_weights_others,
                                                      .own_weights_set = args->own_weights_set,
                                                      .own_weights_set_made = args->own_weights_set_made,
                                                      .own_weights_table = args->own_weights_table,
                                                      .opens = opens});
    }
    else if ((args->args->at == R2D_SKELETON_PANE_AUDIO) && opens)
    {
        skeleton_call_event_sounded(&(SkeletonCallCfg){.state = args->state});
    }
}
