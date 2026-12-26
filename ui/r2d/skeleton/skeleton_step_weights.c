// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_weights.c: the changes of the weights
#include "skeleton_step.h"

int skeleton_step_weights_written(const SkeletonStepCfg *args)
{
    if (args->own_weights->mesh)
    {
        const Reddo2dEditCfg none = {.owner = g_skeleton_owner};
        const unsigned int line = skeleton_act_mesh_line_changed(
            &(SkeletonActCfg){.state = args->state,
                              .own_mesh_made = args->own_mesh_made,
                              .own_mesh_text = args->own_mesh_text,
                              .own_physics = args->own_physics,
                              .own_weights_kept = args->own_weights_kept,
                              .own_weights_made = args->own_weights_made,
                              .own_weights_other = args->own_weights_other,
                              .key = args->key,
                              .line = args->own_weights->line,
                              .changed_out = skeleton_act_weights_mesh_changed_used,
                              .call = &(SkeletonActCfg){.state = args->state,
                                                        .own_mesh_made = args->own_mesh_made,
                                                        .own_weights_copied_names = args->own_weights_copied_names,
                                                        .own_weights_made = args->own_weights_made,
                                                        .own_weights_other = args->own_weights_other,
                                                        .own_weights_set_made = args->own_weights_set_made,
                                                        .own_weights_welds = &(*args->own_weights_welds)},
                              .args_read = &none,
                              .drag = args->drag});
        args->own_weights->line = (line != 0u) ? line : args->own_weights->line;
        return line != 0u;
    }
    R2dSkeletonVertexRead read = {.called = skeleton_act_weights_vertices_changed_used,
                                  .call = &(SkeletonActCfg){.state = args->state,
                                                            .own_mesh_made = args->own_mesh_made,
                                                            .own_paths_sources = args->own_paths_sources,
                                                            .own_physics = args->own_physics,
                                                            .own_weights_copied_names = args->own_weights_copied_names,
                                                            .own_weights_made = args->own_weights_made,
                                                            .own_weights_other = args->own_weights_other,
                                                            .own_weights_set = args->own_weights_set,
                                                            .own_weights_set_made = args->own_weights_set_made,
                                                            .own_weights_welds = &(*args->own_weights_welds)}};
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
    read.run.drag = args->drag;
    return skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run}) != 0u;
}

void skeleton_step_weights_settled(const SkeletonStepCfg *args)
{
    if ((*args->state->weights_leads) && (args->own_weights->line != 0u))
    {
        args->own_picks->pick_cursor = (unsigned long long)args->own_weights->line - 1ULL;
    }
    const int leads =
        (*args->state->weights_leads) || skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    const unsigned long long line =
        leads ? (args->own_picks->pick_cursor + 1ULL) : (unsigned long long)args->own_weights->line;
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state,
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
                                                      .own_weights_table = args->own_weights_table});
}

int skeleton_step_weights_others_put(const SkeletonStepCfg *args)
{
    const unsigned int shape = args->own_shape->shape;
    const unsigned int first = args->own_weights->first;
    const unsigned long long picks = args->own_weights->picks;
    const unsigned int named = args->own_weights_table->bones;
    const unsigned int count = args->own_weights_others->count;
    const unsigned int action = args->state->weights_work->action;
    // Remove, Auto and Swap work on the selected bones of the list, and the other actions do not
    const int picking = (action == R2D_SKELETON_WEIGHTS_REMOVE) || (action == R2D_SKELETON_WEIGHTS_AUTO) ||
                        (action == R2D_SKELETON_WEIGHTS_SWAP);
    unsigned int slots[R2D_SKELETON_WEIGHTS_MESHES];
    int written = args->changed_i32;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_weights_other_names, .src = args->own_weights_names,
               .bytes = (size_t)REDDO2D_BOUND_BONES * REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slots, .src = args->own_weights_others->slot, .bytes = sizeof(slots));
    for (unsigned int other = 0u; other < count; other += 1u)
    {
        args->own_shape->shape = slots[other] + 1u;
        skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state,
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
                                                          .own_weights_table = args->own_weights_table});
        const unsigned long long own =
            EMBED_CALL(r2d_skeleton_weight_list.named, R2dSkeletonWeightListCfg, .names = args->own_weights_names,
                       .count = args->own_weights_table->bones, .other_names = args->own_weights_other_names,
                       .others = named, .picks = picks);
        // No selected bone means each bone, and an attachment that has none of the selected ones stays. The attachment
        // that gives the weights of Weld stays too
        const int gives = (action == R2D_SKELETON_WEIGHTS_WELD) && (slots[other] == args->state->weights_work->slot);
        if (args->own_weights->ready && !gives && (!picking || (picks == 0ULL) || (own != 0ULL)))
        {
            args->own_weights->picks = own;
            written |= skeleton_step_weights_written(
                &(SkeletonStepCfg){.state = args->state,
                                   .own_mesh_made = args->own_mesh_made,
                                   .own_mesh_text = args->own_mesh_text,
                                   .own_paths_sources = args->own_paths_sources,
                                   .own_physics = args->own_physics,
                                   .own_weights = args->own_weights,
                                   .own_weights_copied_names = args->own_weights_copied_names,
                                   .own_weights_kept = args->own_weights_kept,
                                   .own_weights_made = args->own_weights_made,
                                   .own_weights_other = args->own_weights_other,
                                   .own_weights_set = args->own_weights_set,
                                   .own_weights_set_made = args->own_weights_set_made,
                                   .own_weights_welds = args->own_weights_welds,
                                   .key = args->key,
                                   .drag = written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
        }
    }
    args->own_shape->shape = shape;
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state,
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
                                                      .own_weights_table = args->own_weights_table});
    args->own_weights->picks = picks;
    args->own_weights->first = first;
    return written;
}

int skeleton_step_weights_put(const SkeletonStepCfg *args)
{
    // Edit Mesh holds the vertices of the mesh, and the weights wait for its end
    if ((args->own_shape->shape == 0u) || (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) != 0u))
    {
        return 0;
    }
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state,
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
                                                      .own_weights_table = args->own_weights_table});
    if (!args->own_weights->ready)
    {
        return 0;
    }
    (*args->own_weights_work) = *args->work;
    // The selected vertices belong to the lead, and an action with them changes it alone. So do a new order of the list
    // and a paste of weights
    const int every = (args->own_weights_others->count != 0u) &&
                      (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == NULL) &&
                      (args->work->action != R2D_SKELETON_WEIGHTS_ORDER) &&
                      (args->work->action != R2D_SKELETON_WEIGHTS_PASTE);
    skeleton_work_weights_lead_read(
        &(SkeletonWorkCfg){.state = args->state, .own_weights_leads = &(*args->own_weights_leads)});
    int changed =
        skeleton_step_weights_written(&(SkeletonStepCfg){.state = args->state,
                                                         .own_mesh_made = args->own_mesh_made,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_paths_sources = args->own_paths_sources,
                                                         .own_physics = args->own_physics,
                                                         .own_weights = args->own_weights,
                                                         .own_weights_copied_names = args->own_weights_copied_names,
                                                         .own_weights_kept = args->own_weights_kept,
                                                         .own_weights_made = args->own_weights_made,
                                                         .own_weights_other = args->own_weights_other,
                                                         .own_weights_set = args->own_weights_set,
                                                         .own_weights_set_made = args->own_weights_set_made,
                                                         .own_weights_welds = args->own_weights_welds,
                                                         .key = args->key,
                                                         .drag = every ? VIEW_DRAG_BEGUN : VIEW_DRAG_NONE});
    if (every)
    {
        changed = skeleton_step_weights_others_put(
            &(SkeletonStepCfg){.state = args->state,
                               .own_mesh_made = args->own_mesh_made,
                               .own_mesh_text = args->own_mesh_text,
                               .own_paths_sources = args->own_paths_sources,
                               .own_physics = args->own_physics,
                               .own_shape = args->own_shape,
                               .own_weights = args->own_weights,
                               .own_weights_copied_names = args->own_weights_copied_names,
                               .own_weights_kept = args->own_weights_kept,
                               .own_weights_lines = args->own_weights_lines,
                               .own_weights_locks = args->own_weights_locks,
                               .own_weights_made = args->own_weights_made,
                               .own_weights_names = args->own_weights_names,
                               .own_weights_other = args->own_weights_other,
                               .own_weights_other_names = args->own_weights_other_names,
                               .own_weights_others = args->own_weights_others,
                               .own_weights_set = args->own_weights_set,
                               .own_weights_set_made = args->own_weights_set_made,
                               .own_weights_table = args->own_weights_table,
                               .own_weights_welds = args->own_weights_welds,
                               .key = args->key,
                               .changed_i32 = changed});
    }
    if (changed)
    {
        skeleton_step_weights_settled(&(SkeletonStepCfg){.state = args->state,
                                                         .own_mesh_made = args->own_mesh_made,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_physics = args->own_physics,
                                                         .own_picks = args->own_picks,
                                                         .own_weights = args->own_weights,
                                                         .own_weights_lines = args->own_weights_lines,
                                                         .own_weights_locks = args->own_weights_locks,
                                                         .own_weights_names = args->own_weights_names,
                                                         .own_weights_others = args->own_weights_others,
                                                         .own_weights_set = args->own_weights_set,
                                                         .own_weights_set_made = args->own_weights_set_made,
                                                         .own_weights_table = args->own_weights_table,
                                                         .key = args->key});
    }
    return changed;
}

int skeleton_step_weights_others_stroked(const SkeletonStepCfg *args)
{
    const unsigned int shape = args->own_shape->shape;
    int changed = 0;
    for (unsigned int other = 0u; other < args->state->weights_others->count; other += 1u)
    {
        if (skeleton_read_weights_other_picks(&(SkeletonReadCfg){.state = args->state, .other = other}) == 0ULL)
        {
            continue;
        }
        args->own_shape->shape = args->state->weights_others->slot[other] + 1u;
        R2dSkeletonVertexRead read = {.called = skeleton_call_weights_line_read_used,
                                      .call = &(SkeletonCallCfg){.state = args->state,
                                                                 .own_physics = args->own_physics,
                                                                 .own_weights = args->own_weights}};
        skeleton_act_vertices_each(
            &(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
        args->own_weights_stroked->made = &args->state->weights_others->cell[other];
        const int written = (args->own_weights->line != 0u) &&
                            skeleton_step_weights_written(&(SkeletonStepCfg){
                                .state = args->state,
                                .own_mesh_made = args->own_mesh_made,
                                .own_mesh_text = args->own_mesh_text,
                                .own_paths_sources = args->own_paths_sources,
                                .own_physics = args->own_physics,
                                .own_weights = args->own_weights,
                                .own_weights_copied_names = args->own_weights_copied_names,
                                .own_weights_kept = args->own_weights_kept,
                                .own_weights_made = args->own_weights_made,
                                .own_weights_other = args->own_weights_other,
                                .own_weights_set = args->own_weights_set,
                                .own_weights_set_made = args->own_weights_set_made,
                                .own_weights_welds = args->own_weights_welds,
                                .key = args->key,
                                .drag = args->own_weights_tool->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
        args->own_weights_tool->written |= written;
        changed |= written;
    }
    args->own_shape->shape = shape;
    R2dSkeletonVertexRead lead = {.called = skeleton_call_weights_line_read_used,
                                  .call = &(SkeletonCallCfg){.state = args->state,
                                                             .own_physics = args->own_physics,
                                                             .own_weights = args->own_weights}};
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &lead});
    return changed;
}

int skeleton_step_weights_stroke_put(const SkeletonStepCfg *args)
{
    (*args->own_weights_work) = (R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_STROKE};
    args->own_weights_stroked->made = args->state->weights_table;
    if (!args->own_weights_tool->written)
    {
        skeleton_work_weights_lead_read(
            &(SkeletonWorkCfg){.state = args->state, .own_weights_leads = &(*args->own_weights_leads)});
    }
    int changed = skeleton_step_weights_written(
        &(SkeletonStepCfg){.state = args->state,
                           .own_mesh_made = args->own_mesh_made,
                           .own_mesh_text = args->own_mesh_text,
                           .own_paths_sources = args->own_paths_sources,
                           .own_physics = args->own_physics,
                           .own_weights = args->own_weights,
                           .own_weights_copied_names = args->own_weights_copied_names,
                           .own_weights_kept = args->own_weights_kept,
                           .own_weights_made = args->own_weights_made,
                           .own_weights_other = args->own_weights_other,
                           .own_weights_set = args->own_weights_set,
                           .own_weights_set_made = args->own_weights_set_made,
                           .own_weights_welds = args->own_weights_welds,
                           .key = args->key,
                           .drag = args->own_weights_tool->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
    args->own_weights_tool->written |= changed;
    if ((skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == NULL) &&
        (args->state->weights_others->count != 0u))
    {
        changed |= skeleton_step_weights_others_stroked(
            &(SkeletonStepCfg){.state = args->state,
                               .own_mesh_made = args->own_mesh_made,
                               .own_mesh_text = args->own_mesh_text,
                               .own_paths_sources = args->own_paths_sources,
                               .own_physics = args->own_physics,
                               .own_shape = args->own_shape,
                               .own_weights = args->own_weights,
                               .own_weights_copied_names = args->own_weights_copied_names,
                               .own_weights_kept = args->own_weights_kept,
                               .own_weights_made = args->own_weights_made,
                               .own_weights_other = args->own_weights_other,
                               .own_weights_set = args->own_weights_set,
                               .own_weights_set_made = args->own_weights_set_made,
                               .own_weights_stroked = args->own_weights_stroked,
                               .own_weights_tool = args->own_weights_tool,
                               .own_weights_welds = args->own_weights_welds,
                               .key = args->key});
    }
    DocumentMarks marks;
    args->own_weights->serial = document_marks(args->key, &marks) ? marks.serial : args->own_weights->serial;
    return changed;
}

void skeleton_step_weights_stroke_ended(const SkeletonStepCfg *args)
{
    if (args->own_weights_tool->written)
    {
        skeleton_step_weights_settled(&(SkeletonStepCfg){.state = args->state,
                                                         .own_mesh_made = args->own_mesh_made,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_physics = args->own_physics,
                                                         .own_picks = args->own_picks,
                                                         .own_weights = args->own_weights,
                                                         .own_weights_lines = args->own_weights_lines,
                                                         .own_weights_locks = args->own_weights_locks,
                                                         .own_weights_names = args->own_weights_names,
                                                         .own_weights_others = args->own_weights_others,
                                                         .own_weights_set = args->own_weights_set,
                                                         .own_weights_set_made = args->own_weights_set_made,
                                                         .own_weights_table = args->own_weights_table,
                                                         .key = args->key});
    }
    args->own_weights_tool->written = 0;
    args->own_weights_tool->stroke = WEIGHTS_STROKE_NONE;
}

void skeleton_step_weights_tooled(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    SkeletonWeightsTool *const tool = args->own_weights_tool;
    if (args->from_u32 == args->to_u32)
    {
        return;
    }
    tool->stroke = WEIGHTS_STROKE_NONE;
    if ((args->from_u32 == R2D_SKELETON_TOOL_WEIGHTS) && args->own_weights->ready && (args->own_shape->shape != 0u))
    {
        tool->kept = 1;
        tool->kept_shape = args->own_shape->shape;
        tool->kept_picks = args->own_weights->picks;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = tool->kept_item, .src = args->own_weights->item,
                   .cap = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tool->kept_vertices, .src = args->own_shape->vertex_picks,
                   .bytes = sizeof(tool->kept_vertices));
    }
    if (args->to_u32 != R2D_SKELETON_TOOL_WEIGHTS)
    {
        return;
    }
    // the tool takes its bones and its settings from the pane
    skeleton_call_pane_opened(
        &(SkeletonCallCfg){.state = args->state, .own_panes = args->own_panes, .pane = R2D_SKELETON_PANE_WEIGHTS});
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state,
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
                                                      .own_weights_table = args->own_weights_table});
    const unsigned long long line =
        (tool->kept && !args->own_weights->ready)
            ? skeleton_work_slot_line(&(SkeletonWorkCfg){.state = args->state, .slot = tool->kept_shape - 1u})
            : 0ULL;
    if (line == 0ULL)
    {
        return;
    }
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){.state = args->state,
                                                          .own_picks = args->own_picks,
                                                          .own_shape = args->own_shape,
                                                          .own_tree = args->own_tree,
                                                          .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = args->state,
                          .own_ghosts = args->own_ghosts,
                          .own_physics = args->own_physics,
                          .own_shape = args->own_shape,
                          .own_wires = args->own_wires,
                          .args = &(R2dSkeletonEditorCfg){.key = editor->key, .line = line}});
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = editor->key, .line_u64 = line});
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state,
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
                                                      .own_weights_table = args->own_weights_table});
    if (args->own_weights->ready && (args->own_shape->shape == tool->kept_shape) &&
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
            .state = args->state, .one_read = tool->kept_item, .other_read = args->own_weights->item}))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_shape->vertex_picks, .src = tool->kept_vertices,
                   .bytes = sizeof(tool->kept_vertices));
        args->own_weights->picks = tool->kept_picks;
        skeleton_call_order_followed(
            &(SkeletonCallCfg){.state = args->state, .own_transforms_order = args->own_transforms_order});
    }
}

unsigned int skeleton_step_weights_stroked_called(const SkeletonStepCfg *args)
{
    SkeletonWeightsTool *const tool = args->own_weights_tool;
    const float across = args->args->x - tool->press[0];
    const float down = args->args->y - tool->press[1];
    const float near = tool->press[2] * 0.5f;
    const int still =
        (tool->stroke == WEIGHTS_STROKE_PRESSED) && (((across * across) + (down * down)) <= (near * near));
    if ((tool->stroke == WEIGHTS_STROKE_NONE) || still)
    {
        return R2D_SKELETON_WEIGHTS_STAYS;
    }
    const int weighs = skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state});
    const int direct = tool->brush == R2D_SKELETON_WEIGHTS_DIRECT;
    // Direct with no selected vertex draws a box, and so does each mode with Ctrl
    if ((tool->stroke == WEIGHTS_STROKE_PRESSED) &&
        (tool->adds || !weighs ||
         (direct && (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == NULL))))
    {
        tool->stroke = WEIGHTS_STROKE_NONE;
        skeleton_step_bones_boxed_called(&(SkeletonStepCfg){
            .state = args->state,
            .own_picks = args->own_picks,
            .args = &(R2dSkeletonEditorCfg){
                .x = tool->press[0], .y = tool->press[1], .adds = tool->adds, .flips = tool->adds && tool->flips}});
        return R2D_SKELETON_WEIGHTS_BOXES;
    }
    tool->stroke = WEIGHTS_STROKE_MOVED;
    if (!weighs || (args->own_weights->picks == 0ULL))
    {
        return R2D_SKELETON_WEIGHTS_STAYS;
    }
    if (direct)
    {
        // while Shift is down, the same way of the pointer gives a smaller part of the weight
        const float share = ((args->args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? VALUES_FINE : 1.0f;
        tool->risen += share * ((tool->last[1] - args->args->y) / (tool->press[2] * WEIGHTS_RISE));
        tool->last[0] = args->args->x;
        tool->last[1] = args->args->y;
        skeleton_work_weights_stroke_reset(
            &(SkeletonWorkCfg){.state = args->state, .own_weights_table = args->own_weights_table});
        EMBED_CALL(reddo2d_weights.moved, Reddo2dWeightsCfg, .weights = args->own_weights_table,
                   .bone_picks = args->own_weights->picks,
                   .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
                   .shares_read =
                       skeleton_call_soft_shares(&(SkeletonCallCfg){.state = args->state, .own_soft = args->own_soft}),
                   .value = tool->risen);
    }
    else
    {
        skeleton_call_weights_brushed(&(SkeletonCallCfg){.state = args->state,
                                                         .own_soft = args->own_soft,
                                                         .own_weights_table = args->own_weights_table,
                                                         .own_weights_tool = args->own_weights_tool,
                                                         .x = args->args->x,
                                                         .y = args->args->y});
    }
    return skeleton_step_weights_stroke_put(
               &(SkeletonStepCfg){.state = args->state,
                                  .own_mesh_made = args->own_mesh_made,
                                  .own_mesh_text = args->own_mesh_text,
                                  .own_paths_sources = args->own_paths_sources,
                                  .own_physics = args->own_physics,
                                  .own_shape = args->own_shape,
                                  .own_weights = args->own_weights,
                                  .own_weights_copied_names = args->own_weights_copied_names,
                                  .own_weights_kept = args->own_weights_kept,
                                  .own_weights_leads = args->own_weights_leads,
                                  .own_weights_made = args->own_weights_made,
                                  .own_weights_other = args->own_weights_other,
                                  .own_weights_set = args->own_weights_set,
                                  .own_weights_set_made = args->own_weights_set_made,
                                  .own_weights_stroked = args->own_weights_stroked,
                                  .own_weights_tool = args->own_weights_tool,
                                  .own_weights_welds = args->own_weights_welds,
                                  .own_weights_work = args->own_weights_work,
                                  .key = args->args->key})
               ? R2D_SKELETON_WEIGHTS_WRITES
               : R2D_SKELETON_WEIGHTS_STAYS;
}

int skeleton_step_weights_copied_called(const SkeletonStepCfg *args)
{
    if (!args->state->weights->ready || (args->state->weights_table->bones == 0u))
    {
        return 0;
    }
    if (!skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state}) ||
        (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == NULL))
    {
        return skeleton_call_weights_bones_copied(
            &(SkeletonCallCfg){.state = args->state,
                               .own_toast = args->own_toast,
                               .own_weights_copied = args->own_weights_copied,
                               .own_weights_copied_names = args->own_weights_copied_names,
                               .own_weights_copies = &(*args->own_weights_copies),
                               .own_weights_names = args->own_weights_names,
                               .every = args->args->every});
    }
    (*args->own_weights_copies) = WEIGHTS_COPY_VERTICES;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_weights_copied, .src = args->state->weights_table,
               .bytes = sizeof(Reddo2dEditWeights));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_weights_copied_picks, .src = args->state->shape->vertex_picks,
               .bytes = REDDO2D_EDIT_VERTEX_WORDS * sizeof(unsigned long long));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_weights_copied_names, .src = args->own_weights_names,
               .bytes = (size_t)REDDO2D_BOUND_BONES * REDDO2D_CHAIN_BYTES);
    skeleton_call_order_followed(
        &(SkeletonCallCfg){.state = args->state, .own_transforms_order = args->own_transforms_order});
    skeleton_call_toasted(&(SkeletonCallCfg){
        .state = args->state,
        .own_toast = args->own_toast,
        .toast = &(R2dSkeletonToast){
            .action = "Copy", .things = {"Vertices", NULL}, .counts = {args->own_transforms_order->count, 0u}}});
    return 1;
}

int skeleton_step_weights_pasted_called(const SkeletonStepCfg *args)
{
    if (args->own_weights->ready && ((*args->state->weights_copies) == WEIGHTS_COPY_BONES))
    {
        const int bound = skeleton_step_weights_put(
            &(SkeletonStepCfg){.state = args->state,
                               .own_mesh_made = args->own_mesh_made,
                               .own_mesh_text = args->own_mesh_text,
                               .own_paths_sources = args->own_paths_sources,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_shape = args->own_shape,
                               .own_weights = args->own_weights,
                               .own_weights_copied_names = args->own_weights_copied_names,
                               .own_weights_kept = args->own_weights_kept,
                               .own_weights_leads = args->own_weights_leads,
                               .own_weights_lines = args->own_weights_lines,
                               .own_weights_locks = args->own_weights_locks,
                               .own_weights_made = args->own_weights_made,
                               .own_weights_names = args->own_weights_names,
                               .own_weights_other = args->own_weights_other,
                               .own_weights_other_names = args->own_weights_other_names,
                               .own_weights_others = args->own_weights_others,
                               .own_weights_set = args->own_weights_set,
                               .own_weights_set_made = args->own_weights_set_made,
                               .own_weights_table = args->own_weights_table,
                               .own_weights_welds = args->own_weights_welds,
                               .own_weights_work = args->own_weights_work,
                               .key = args->args->key,
                               .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BONES_PASTE}});
        const unsigned int bones = bound ? args->state->weights_copied->bones : 0u;
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .own_toast = args->own_toast,
            .toast = &(R2dSkeletonToast){.action = "Paste", .things = {"Bones", NULL}, .counts = {bones, 0u}}});
        return bound ? 2 : 1;
    }
    if (!skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state}) ||
        (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == NULL) ||
        ((*args->state->weights_copies) == WEIGHTS_COPY_NONE))
    {
        return 0;
    }
    skeleton_call_order_followed(
        &(SkeletonCallCfg){.state = args->state, .own_transforms_order = args->own_transforms_order});
    const unsigned int vertices = args->own_transforms_order->count;
    const int pasted = skeleton_step_weights_put(
        &(SkeletonStepCfg){.state = args->state,
                           .own_mesh_made = args->own_mesh_made,
                           .own_mesh_text = args->own_mesh_text,
                           .own_paths_sources = args->own_paths_sources,
                           .own_physics = args->own_physics,
                           .own_picks = args->own_picks,
                           .own_shape = args->own_shape,
                           .own_weights = args->own_weights,
                           .own_weights_copied_names = args->own_weights_copied_names,
                           .own_weights_kept = args->own_weights_kept,
                           .own_weights_leads = args->own_weights_leads,
                           .own_weights_lines = args->own_weights_lines,
                           .own_weights_locks = args->own_weights_locks,
                           .own_weights_made = args->own_weights_made,
                           .own_weights_names = args->own_weights_names,
                           .own_weights_other = args->own_weights_other,
                           .own_weights_other_names = args->own_weights_other_names,
                           .own_weights_others = args->own_weights_others,
                           .own_weights_set = args->own_weights_set,
                           .own_weights_set_made = args->own_weights_set_made,
                           .own_weights_table = args->own_weights_table,
                           .own_weights_welds = args->own_weights_welds,
                           .own_weights_work = args->own_weights_work,
                           .key = args->args->key,
                           .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_PASTE}});
    skeleton_call_toasted(&(SkeletonCallCfg){.state = args->state,
                                             .own_toast = args->own_toast,
                                             .toast = &(R2dSkeletonToast){.action = "Paste",
                                                                          .things = {"Vertices", NULL},
                                                                          .counts = {pasted ? vertices : 0u, 0u}}});
    return pasted ? 2 : 1;
}

int skeleton_step_weights_slider_set(const SkeletonStepCfg *args)
{
    if (!args->own_weights->ready || (args->own_weights->picks == 0ULL) ||
        (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == NULL))
    {
        return 0;
    }
    skeleton_work_weights_stroke_reset(
        &(SkeletonWorkCfg){.state = args->state, .own_weights_table = args->own_weights_table});
    EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = args->own_weights_table,
               .bone_picks = args->own_weights->picks,
               .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
               .shares_read =
                   skeleton_call_soft_shares(&(SkeletonCallCfg){.state = args->state, .own_soft = args->own_soft}),
               .value = args->share);
    return skeleton_step_weights_stroke_put(
        &(SkeletonStepCfg){.state = args->state,
                           .own_mesh_made = args->own_mesh_made,
                           .own_mesh_text = args->own_mesh_text,
                           .own_paths_sources = args->own_paths_sources,
                           .own_physics = args->own_physics,
                           .own_shape = args->own_shape,
                           .own_weights = args->own_weights,
                           .own_weights_copied_names = args->own_weights_copied_names,
                           .own_weights_kept = args->own_weights_kept,
                           .own_weights_leads = args->own_weights_leads,
                           .own_weights_made = args->own_weights_made,
                           .own_weights_other = args->own_weights_other,
                           .own_weights_set = args->own_weights_set,
                           .own_weights_set_made = args->own_weights_set_made,
                           .own_weights_stroked = args->own_weights_stroked,
                           .own_weights_tool = args->own_weights_tool,
                           .own_weights_welds = args->own_weights_welds,
                           .own_weights_work = args->own_weights_work,
                           .key = args->key});
}

void skeleton_step_weights_tool_shown(const SkeletonStepCfg *args)
{
    const SkeletonWeightsTool *const tool = args->state->weights_tool;
    const int weighs = skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state});
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_weights_bone_at, .val = 0, .bytes = REDDO2D_BONES);
    R2dSkeletonWeightsMesh *const lead = &args->own_weights_meshes[0];
    lead->table = args->table;
    lead->slot = args->state->shape->shape - 1u;
    for (unsigned int bone = 0u; weighs && (bone < args->state->weights_table->bones); bone += 1u)
    {
        const int common = ((args->state->weights_others->common >> bone) & 1ULL) != 0ULL;
        // the list has REDDO2D_BOUND_BONES bones at most, and a byte holds their count
        lead->place[bone] = common ? (unsigned char)(bone + 1u) : 0u;
        args->own_weights_bone_at[args->state->weights_table->bone[bone] % REDDO2D_BONES] = lead->place[bone];
    }
    for (unsigned int other = 0u; weighs && (other < args->state->weights_others->count); other += 1u)
    {
        R2dSkeletonWeightsMesh *const mesh = &args->own_weights_meshes[1u + other];
        mesh->table = &args->state->weights_others->cell[other];
        mesh->slot = args->state->weights_others->slot[other];
        EMBED_CALL(r2d_skeleton_weight_list.shared, R2dSkeletonWeightListCfg, .count = mesh->table->bones,
                   .places_read = args->state->weights_others->place[other],
                   .common = args->state->weights_others->common, .places_out = mesh->place);
    }
    args->shown_out_out->mesh = args->own_weights_meshes;
    args->shown_out_out->meshes = weighs ? (1u + args->state->weights_others->count) : 0u;
    args->shown_out_out->brush = skeleton_read_weights_brush(&(SkeletonReadCfg){
        .state = args->state, .flips = tool->alt || ((tool->stroke == WEIGHTS_STROKE_MOVED) && tool->flips)});
    // the slider of the limit is from 1 to 7
    args->shown_out_out->limit = (unsigned int)args->state->weights->sliders[R2D_SKELETON_WEIGHTS_LIMIT];
    args->shown_out_out->checks = tool->checks;
    args->shown_out_out->radius = skeleton_read_weights_radius(&(SkeletonReadCfg){.state = args->state});
    args->shown_out_out->picks = args->state->weights->picks;
    args->shown_out_out->stroke = tool->stroke;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->shown_out_out->press, .src = tool->press,
               .bytes = sizeof(args->shown_out_out->press));
    args->shown_out_out->table = weighs ? args->table : NULL;
    args->shown_out_out->bone_at = weighs ? args->own_weights_bone_at : NULL;
    const R2dSkeletonEditorCfg *const pointer = skeleton_read_bone_pointer(&(SkeletonReadCfg){.state = args->state});
    const int strokes = tool->stroke == WEIGHTS_STROKE_MOVED;
    args->shown_out_out->pointing = strokes || (pointer != NULL);
    args->shown_out_out->pointer[0] = strokes ? tool->last[0] : ((pointer != NULL) ? pointer->x : 0.0f);
    args->shown_out_out->pointer[1] = strokes ? tool->last[1] : ((pointer != NULL) ? pointer->y : 0.0f);
}

int skeleton_step_weights_bind_turned(const SkeletonStepCfg *args)
{
    SkeletonWeights *const weights = args->own_weights;
    if (weights->mode != R2D_SKELETON_WEIGHTS_IDLE)
    {
        const int binds = weights->mode == R2D_SKELETON_WEIGHTS_BONES;
        weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
        return binds && skeleton_step_weights_put(
                            &(SkeletonStepCfg){.state = args->state,
                                               .own_mesh_made = args->own_mesh_made,
                                               .own_mesh_text = args->own_mesh_text,
                                               .own_paths_sources = args->own_paths_sources,
                                               .own_physics = args->own_physics,
                                               .own_picks = args->own_picks,
                                               .own_shape = args->own_shape,
                                               .own_weights = args->own_weights,
                                               .own_weights_copied_names = args->own_weights_copied_names,
                                               .own_weights_kept = args->own_weights_kept,
                                               .own_weights_leads = args->own_weights_leads,
                                               .own_weights_lines = args->own_weights_lines,
                                               .own_weights_locks = args->own_weights_locks,
                                               .own_weights_made = args->own_weights_made,
                                               .own_weights_names = args->own_weights_names,
                                               .own_weights_other = args->own_weights_other,
                                               .own_weights_other_names = args->own_weights_other_names,
                                               .own_weights_others = args->own_weights_others,
                                               .own_weights_set = args->own_weights_set,
                                               .own_weights_set_made = args->own_weights_set_made,
                                               .own_weights_table = args->own_weights_table,
                                               .own_weights_welds = args->own_weights_welds,
                                               .own_weights_work = args->own_weights_work,
                                               .key = args->key,
                                               .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BIND}});
    }
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state,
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
                                                      .own_weights_table = args->own_weights_table});
    const int bones =
        skeleton_work_weights_bones_held(&(SkeletonWorkCfg){.state = args->state, .own_weights = args->own_weights});
    if (weights->ready)
    {
        // the selection is the attachment, and each bone comes from a press
        EMBED_CALL(memor.set, MemoriaCfg, .dst = weights->bound, .val = 0, .bytes = sizeof(weights->bound));
    }
    weights->mode =
        weights->ready ? R2D_SKELETON_WEIGHTS_BONES : (bones ? R2D_SKELETON_WEIGHTS_MESH : R2D_SKELETON_WEIGHTS_IDLE);
    return 0;
}

void skeleton_step_weights_released(const SkeletonStepCfg *args)
{
    if (args->own_weights->slider != 0u)
    {
        skeleton_step_weights_stroke_ended(&(SkeletonStepCfg){.state = args->state,
                                                              .own_mesh_made = args->own_mesh_made,
                                                              .own_mesh_text = args->own_mesh_text,
                                                              .own_physics = args->own_physics,
                                                              .own_picks = args->own_picks,
                                                              .own_weights = args->own_weights,
                                                              .own_weights_lines = args->own_weights_lines,
                                                              .own_weights_locks = args->own_weights_locks,
                                                              .own_weights_names = args->own_weights_names,
                                                              .own_weights_others = args->own_weights_others,
                                                              .own_weights_set = args->own_weights_set,
                                                              .own_weights_set_made = args->own_weights_set_made,
                                                              .own_weights_table = args->own_weights_table,
                                                              .own_weights_tool = args->own_weights_tool,
                                                              .key = args->state->editor->key});
    }
    args->own_weights->slider = 0u;
}

int skeleton_step_weights_acted_called(const SkeletonStepCfg *args)
{
    SkeletonWeights *const weights = args->own_weights;
    if (args->args->at == R2D_SKELETON_WEIGHTS_BIND)
    {
        weights->options = R2D_SKELETON_WEIGHTS_NONE;
        return skeleton_step_weights_bind_turned(
            &(SkeletonStepCfg){.state = args->state,
                               .own_mesh_made = args->own_mesh_made,
                               .own_mesh_text = args->own_mesh_text,
                               .own_paths_sources = args->own_paths_sources,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_shape = args->own_shape,
                               .own_weights = args->own_weights,
                               .own_weights_copied_names = args->own_weights_copied_names,
                               .own_weights_kept = args->own_weights_kept,
                               .own_weights_leads = args->own_weights_leads,
                               .own_weights_lines = args->own_weights_lines,
                               .own_weights_locks = args->own_weights_locks,
                               .own_weights_made = args->own_weights_made,
                               .own_weights_names = args->own_weights_names,
                               .own_weights_other = args->own_weights_other,
                               .own_weights_other_names = args->own_weights_other_names,
                               .own_weights_others = args->own_weights_others,
                               .own_weights_set = args->own_weights_set,
                               .own_weights_set_made = args->own_weights_set_made,
                               .own_weights_table = args->own_weights_table,
                               .own_weights_welds = args->own_weights_welds,
                               .own_weights_work = args->own_weights_work,
                               .key = args->args->key});
    }
    weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
    if ((args->args->at == R2D_SKELETON_WEIGHTS_PRUNE) || (args->args->at == R2D_SKELETON_WEIGHTS_WELD))
    {
        // the two show their options first, and a second press hides them
        weights->options = (weights->options == args->args->at) ? R2D_SKELETON_WEIGHTS_NONE : args->args->at;
        return 0;
    }
    weights->options = R2D_SKELETON_WEIGHTS_NONE;
    if (args->args->at >= R2D_SKELETON_WEIGHTS_ACTIONS)
    {
        return 0;
    }
    const int changed =
        skeleton_step_weights_put(&(SkeletonStepCfg){.state = args->state,
                                                     .own_mesh_made = args->own_mesh_made,
                                                     .own_mesh_text = args->own_mesh_text,
                                                     .own_paths_sources = args->own_paths_sources,
                                                     .own_physics = args->own_physics,
                                                     .own_picks = args->own_picks,
                                                     .own_shape = args->own_shape,
                                                     .own_weights = args->own_weights,
                                                     .own_weights_copied_names = args->own_weights_copied_names,
                                                     .own_weights_kept = args->own_weights_kept,
                                                     .own_weights_leads = args->own_weights_leads,
                                                     .own_weights_lines = args->own_weights_lines,
                                                     .own_weights_locks = args->own_weights_locks,
                                                     .own_weights_made = args->own_weights_made,
                                                     .own_weights_names = args->own_weights_names,
                                                     .own_weights_other = args->own_weights_other,
                                                     .own_weights_other_names = args->own_weights_other_names,
                                                     .own_weights_others = args->own_weights_others,
                                                     .own_weights_set = args->own_weights_set,
                                                     .own_weights_set_made = args->own_weights_set_made,
                                                     .own_weights_table = args->own_weights_table,
                                                     .own_weights_welds = args->own_weights_welds,
                                                     .own_weights_work = args->own_weights_work,
                                                     .key = args->args->key,
                                                     .work = &(R2dSkeletonWeightsWork){.action = args->args->at}});
    if (changed && (args->args->at == R2D_SKELETON_WEIGHTS_REMOVE))
    {
        weights->picks = 0ULL;
    }
    return changed;
}

int skeleton_step_weights_opted_called(const SkeletonStepCfg *args)
{
    SkeletonWeights *const weights = args->own_weights;
    if (weights->options == R2D_SKELETON_WEIGHTS_WELD)
    {
        const int ends = (weights->mode == R2D_SKELETON_WEIGHTS_WELDING) && (weights->weld == args->args->at);
        weights->weld = args->args->at;
        weights->mode = ends ? R2D_SKELETON_WEIGHTS_IDLE : R2D_SKELETON_WEIGHTS_WELDING;
        return 0;
    }
    const int prunes = (weights->options == R2D_SKELETON_WEIGHTS_PRUNE) && (args->args->at == 0u);
    weights->options = R2D_SKELETON_WEIGHTS_NONE;
    return prunes && skeleton_step_weights_put(
                         &(SkeletonStepCfg){.state = args->state,
                                            .own_mesh_made = args->own_mesh_made,
                                            .own_mesh_text = args->own_mesh_text,
                                            .own_paths_sources = args->own_paths_sources,
                                            .own_physics = args->own_physics,
                                            .own_picks = args->own_picks,
                                            .own_shape = args->own_shape,
                                            .own_weights = args->own_weights,
                                            .own_weights_copied_names = args->own_weights_copied_names,
                                            .own_weights_kept = args->own_weights_kept,
                                            .own_weights_leads = args->own_weights_leads,
                                            .own_weights_lines = args->own_weights_lines,
                                            .own_weights_locks = args->own_weights_locks,
                                            .own_weights_made = args->own_weights_made,
                                            .own_weights_names = args->own_weights_names,
                                            .own_weights_other = args->own_weights_other,
                                            .own_weights_other_names = args->own_weights_other_names,
                                            .own_weights_others = args->own_weights_others,
                                            .own_weights_set = args->own_weights_set,
                                            .own_weights_set_made = args->own_weights_set_made,
                                            .own_weights_table = args->own_weights_table,
                                            .own_weights_welds = args->own_weights_welds,
                                            .own_weights_work = args->own_weights_work,
                                            .key = args->args->key,
                                            .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_PRUNE}});
}

int skeleton_step_weights_slid_called(const SkeletonStepCfg *args)
{
    if (args->args->at >= R2D_SKELETON_WEIGHTS_SLIDERS)
    {
        return 0;
    }
    const float share = arith_clamp_f32(args->args->place, 0.0f, 1.0f);
    if (args->own_weights->slider == 0u)
    {
        skeleton_work_weights_stroke_begun(&(SkeletonWorkCfg){.state = args->state,
                                                              .own_weights_other = args->own_weights_other,
                                                              .own_weights_tool = args->own_weights_tool});
    }
    args->own_weights->slider = args->args->at + 1u;
    args->own_weights->sliders[args->args->at] =
        skeleton_read_weights_counts(&(SkeletonReadCfg){.state = args->state, .at = args->args->at})
            ? arith_round_f32(1.0f + (share * (WEIGHTS_BONES_MOST - 1.0f)))
            : share;
    return (args->args->at == R2D_SKELETON_WEIGHTS_WEIGHT) &&
           skeleton_step_weights_slider_set(
               &(SkeletonStepCfg){.state = args->state,
                                  .own_mesh_made = args->own_mesh_made,
                                  .own_mesh_text = args->own_mesh_text,
                                  .own_paths_sources = args->own_paths_sources,
                                  .own_physics = args->own_physics,
                                  .own_shape = args->own_shape,
                                  .own_soft = args->own_soft,
                                  .own_weights = args->own_weights,
                                  .own_weights_copied_names = args->own_weights_copied_names,
                                  .own_weights_kept = args->own_weights_kept,
                                  .own_weights_leads = args->own_weights_leads,
                                  .own_weights_made = args->own_weights_made,
                                  .own_weights_other = args->own_weights_other,
                                  .own_weights_set = args->own_weights_set,
                                  .own_weights_set_made = args->own_weights_set_made,
                                  .own_weights_stroked = args->own_weights_stroked,
                                  .own_weights_table = args->own_weights_table,
                                  .own_weights_tool = args->own_weights_tool,
                                  .own_weights_welds = args->own_weights_welds,
                                  .own_weights_work = args->own_weights_work,
                                  .key = args->args->key,
                                  .share = share});
}

int skeleton_step_weights_ordered_called(const SkeletonStepCfg *args)
{
    const unsigned int bones = args->own_weights_table->bones;
    // the bones of the drag give no place for the drop
    if ((args->args->at >= bones) || (args->args->handle >= bones) || (args->args->at == args->args->handle) ||
        (((args->own_weights->picks >> args->args->handle) & 1ULL) != 0ULL))
    {
        return 0;
    }
    unsigned int moves = 0u;
    unsigned int before = (args->args->at < args->args->handle) ? 1u : 0u;
    for (unsigned int bone = 0u; bone < bones; bone += 1u)
    {
        const int moving = ((args->own_weights->picks >> bone) & 1ULL) != 0ULL;
        moves += moving ? 1u : 0u;
        before += (!moving && (bone < args->args->handle)) ? 1u : 0u;
    }
    const int changed = skeleton_step_weights_put(&(SkeletonStepCfg){
        .state = args->state,
        .own_mesh_made = args->own_mesh_made,
        .own_mesh_text = args->own_mesh_text,
        .own_paths_sources = args->own_paths_sources,
        .own_physics = args->own_physics,
        .own_picks = args->own_picks,
        .own_shape = args->own_shape,
        .own_weights = args->own_weights,
        .own_weights_copied_names = args->own_weights_copied_names,
        .own_weights_kept = args->own_weights_kept,
        .own_weights_leads = args->own_weights_leads,
        .own_weights_lines = args->own_weights_lines,
        .own_weights_locks = args->own_weights_locks,
        .own_weights_made = args->own_weights_made,
        .own_weights_names = args->own_weights_names,
        .own_weights_other = args->own_weights_other,
        .own_weights_other_names = args->own_weights_other_names,
        .own_weights_others = args->own_weights_others,
        .own_weights_set = args->own_weights_set,
        .own_weights_set_made = args->own_weights_set_made,
        .own_weights_table = args->own_weights_table,
        .own_weights_welds = args->own_weights_welds,
        .own_weights_work = args->own_weights_work,
        .key = args->args->key,
        .work = &(R2dSkeletonWeightsWork){
            .action = R2D_SKELETON_WEIGHTS_ORDER, .from = args->args->at, .to = args->args->handle}});
    // The bones that moved are the picks, side by side. The drop takes a bone that stays, and thus they are at most 63
    args->own_weights->picks = changed ? (((1ULL << moves) - 1ULL) << before) : args->own_weights->picks;
    return changed;
}

int skeleton_step_weights_pressed_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    SkeletonWeights *const weights = args->own_weights;
    if (args->args->line == 0ULL)
    {
        return 0;
    }
    if (weights->mode == R2D_SKELETON_WEIGHTS_BONES)
    {
        for (unsigned int bone = 0u; bone < editor->head.bones; bone += 1u)
        {
            const int own = (unsigned long long)editor->head.bone_lines[bone] == args->args->line;
            weights->bound[bone / 64u] ^= (own ? 1ULL : 0ULL) << (bone % 64u);
        }
        return 0;
    }
    const unsigned int slot =
        skeleton_work_weights_line_slot(&(SkeletonWorkCfg){.state = args->state, .line_u64 = args->args->line});
    if (slot == REDDO2D_NONE)
    {
        return 0;
    }
    const int welds = weights->mode == R2D_SKELETON_WEIGHTS_WELDING;
    weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
    weights->options = R2D_SKELETON_WEIGHTS_NONE;
    if (welds)
    {
        // an attachment gives itself no weights
        (*args->own_weights_welds) = 0u;
        const int welded = ((slot + 1u) != args->own_shape->shape) &&
                           skeleton_step_weights_put(&(SkeletonStepCfg){
                               .state = args->state,
                               .own_mesh_made = args->own_mesh_made,
                               .own_mesh_text = args->own_mesh_text,
                               .own_paths_sources = args->own_paths_sources,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_shape = args->own_shape,
                               .own_weights = args->own_weights,
                               .own_weights_copied_names = args->own_weights_copied_names,
                               .own_weights_kept = args->own_weights_kept,
                               .own_weights_leads = args->own_weights_leads,
                               .own_weights_lines = args->own_weights_lines,
                               .own_weights_locks = args->own_weights_locks,
                               .own_weights_made = args->own_weights_made,
                               .own_weights_names = args->own_weights_names,
                               .own_weights_other = args->own_weights_other,
                               .own_weights_other_names = args->own_weights_other_names,
                               .own_weights_others = args->own_weights_others,
                               .own_weights_set = args->own_weights_set,
                               .own_weights_set_made = args->own_weights_set_made,
                               .own_weights_table = args->own_weights_table,
                               .own_weights_welds = args->own_weights_welds,
                               .own_weights_work = args->own_weights_work,
                               .key = args->args->key,
                               .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_WELD, .slot = slot}});
        // with no overlap or no common bones the count is 0
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .own_toast = args->own_toast,
            .toast = &(R2dSkeletonToast){
                .action = "Weld", .things = {"Vertices", NULL}, .counts = {(*args->own_weights_welds), 0u}}});
        return welded;
    }
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = args->state,
                          .own_ghosts = args->own_ghosts,
                          .own_physics = args->own_physics,
                          .own_shape = args->own_shape,
                          .own_wires = args->own_wires,
                          .args = &(R2dSkeletonEditorCfg){.key = args->args->key, .line = args->args->line}});
    return skeleton_step_weights_put(
        &(SkeletonStepCfg){.state = args->state,
                           .own_mesh_made = args->own_mesh_made,
                           .own_mesh_text = args->own_mesh_text,
                           .own_paths_sources = args->own_paths_sources,
                           .own_physics = args->own_physics,
                           .own_picks = args->own_picks,
                           .own_shape = args->own_shape,
                           .own_weights = args->own_weights,
                           .own_weights_copied_names = args->own_weights_copied_names,
                           .own_weights_kept = args->own_weights_kept,
                           .own_weights_leads = args->own_weights_leads,
                           .own_weights_lines = args->own_weights_lines,
                           .own_weights_locks = args->own_weights_locks,
                           .own_weights_made = args->own_weights_made,
                           .own_weights_names = args->own_weights_names,
                           .own_weights_other = args->own_weights_other,
                           .own_weights_other_names = args->own_weights_other_names,
                           .own_weights_others = args->own_weights_others,
                           .own_weights_set = args->own_weights_set,
                           .own_weights_set_made = args->own_weights_set_made,
                           .own_weights_table = args->own_weights_table,
                           .own_weights_welds = args->own_weights_welds,
                           .own_weights_work = args->own_weights_work,
                           .key = args->args->key,
                           .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BIND}});
}

R2dSkeletonWeightsShown skeleton_step_weights_shown(const SkeletonStepCfg *args)
{
    const SkeletonWeights *const weights = args->own_weights;
    const unsigned int bones = args->state->panes->pane[R2D_SKELETON_PANE_WEIGHTS].open
                                   ? skeleton_read_weights_listed(&(SkeletonReadCfg){.state = args->state})
                                   : 0u;
    const unsigned int most = (bones > R2D_SKELETON_WEIGHTS_ROWS) ? (bones - R2D_SKELETON_WEIGHTS_ROWS) : 0u;
    const unsigned int first = (weights->first < most) ? weights->first : most;
    const unsigned int left = bones - first;
    const unsigned int rows = (left < R2D_SKELETON_WEIGHTS_ROWS) ? left : R2D_SKELETON_WEIGHTS_ROWS;
    const Reddo2dEditWeights *const table = skeleton_work_weights_previewed(&(SkeletonWorkCfg){
        .state = args->state, .own_weights = args->own_weights, .own_weights_made = args->own_weights_made});
    unsigned int at = 0u;
    for (unsigned int bone = 0u; bone < args->state->weights_table->bones; bone += 1u)
    {
        if (((args->state->weights_others->common >> bone) & 1ULL) == 0ULL)
        {
            continue;
        }
        if ((at >= first) && (at < (first + rows)))
        {
            args->own_weights_rows[at - first] =
                EMBED_CALL(r2d_skeleton_weight_list.row, R2dSkeletonWeightListCfg, .weights_read = table, .bone = bone,
                           .names = args->own_weights_names, .lines_read = args->state->weights_lines,
                           .picks = weights->picks, .locked = args->state->weights_table->locked,
                           .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}));
        }
        at += 1u;
    }
    R2dSkeletonWeightsShown shown = {.mode = weights->mode,
                                     .ready = weights->ready,
                                     .bones = bones,
                                     .first = first,
                                     .rows = rows,
                                     .row = args->own_weights_rows,
                                     .options = weights->options,
                                     .weld = weights->weld,
                                     .slider = weights->slider,
                                     .pruned = weights->pruned};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.sliders, .src = weights->sliders, .bytes = sizeof(shown.sliders));
    shown.sliders[R2D_SKELETON_WEIGHTS_WEIGHT] =
        skeleton_call_weights_slider_weight(&(SkeletonCallCfg){.state = args->state});
    skeleton_step_weights_tool_shown(&(SkeletonStepCfg){.state = args->state,
                                                        .own_weights_bone_at = args->own_weights_bone_at,
                                                        .own_weights_meshes = args->own_weights_meshes,
                                                        .table = table,
                                                        .shown_out_out = &shown});
    return shown;
}
