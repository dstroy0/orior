// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_weights.c: the changes of the weights
#include "skeleton_step.h"

int skeleton_step_weights_written(const SkeletonStepCfg *args)
{
    if (args->owns->weights->mesh)
    {
        const Reddo2dEditCfg none = {.owner = g_skeleton_owner};
        const unsigned int line = skeleton_act_mesh_line_changed(
            &(SkeletonActCfg){.state = args->state,
                              .owns = args->owns,
                              .key = args->key,
                              .line = args->owns->weights->line,
                              .changed_out = skeleton_act_weights_mesh_changed_used,
                              .call = &(SkeletonActCfg){.state = args->state, .owns = args->owns},
                              .args_read = &none,
                              .drag = args->drag});
        args->owns->weights->line = (line != 0u) ? line : args->owns->weights->line;
        return line != 0u;
    }
    R2dSkeletonVertexRead read = {.called = skeleton_act_weights_vertices_changed_used,
                                  .call = &(SkeletonActCfg){.state = args->state, .owns = args->owns}};
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
    read.run.drag = args->drag;
    return skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run}) != 0u;
}

void skeleton_step_weights_settled(const SkeletonStepCfg *args)
{
    if ((*args->state->weights_leads) && (args->owns->weights->line != 0u))
    {
        args->owns->picks->pick_cursor = (unsigned long long)args->owns->weights->line - 1ULL;
    }
    const int leads =
        (*args->state->weights_leads) || skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    const unsigned long long line =
        leads ? (args->owns->picks->pick_cursor + 1ULL) : (unsigned long long)args->owns->weights->line;
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
}

int skeleton_step_weights_others_put(const SkeletonStepCfg *args)
{
    const unsigned int shape = args->owns->shape->shape;
    const unsigned int first = args->owns->weights->first;
    const unsigned long long picks = args->owns->weights->picks;
    const unsigned int named = args->owns->weights_table->bones;
    const unsigned int count = args->owns->weights_others->count;
    const unsigned int action = args->state->weights_work->action;
    // Remove, Auto and Swap work on the selected bones of the list, and the other actions do not
    const int picking = (action == R2D_SKELETON_WEIGHTS_REMOVE) || (action == R2D_SKELETON_WEIGHTS_AUTO) ||
                        (action == R2D_SKELETON_WEIGHTS_SWAP);
    // the read of each attachment takes it as the lead, with its own selected vertices
    const int vertexed = skeleton_read_weights_vertexed(&(SkeletonReadCfg){.state = args->state});
    unsigned long long vertices[REDDO2D_EDIT_VERTEX_WORDS];
    int waits[R2D_SKELETON_WEIGHTS_MESHES];
    for (unsigned int other = 0u; other < count; other += 1u)
    {
        waits[other] = skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = other});
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = vertices, .src = args->owns->shape->vertex_picks,
               .bytes = EMBED_SIZEOF(vertices));
    unsigned int slots[R2D_SKELETON_WEIGHTS_MESHES];
    int written = args->changed_i32;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->weights_other_names, .src = args->owns->weights_names,
               .bytes = (embed_word)REDDO2D_BOUND_BONES * REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slots, .src = args->owns->weights_others->slot,
               .bytes = EMBED_SIZEOF(slots));
    for (unsigned int other = 0u; other < count; other += 1u)
    {
        if (waits[other])
        {
            continue;
        }
        const unsigned long long *const own_vertices =
            vertexed ? skeleton_work_weights_vertices(
                           &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .slot = slots[other]})
                     : EMBED_NULL;
        if (own_vertices != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->shape->vertex_picks, .src = own_vertices,
                       .bytes = EMBED_SIZEOF(vertices));
        }
        args->owns->shape->shape = slots[other] + 1u;
        skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
        const unsigned long long own =
            EMBED_CALL(r2d_skeleton_weight_list.named, R2dSkeletonWeightListCfg, .names = args->owns->weights_names,
                       .count = args->owns->weights_table->bones, .other_names = args->owns->weights_other_names,
                       .others = named, .picks = picks);
        // No selected bone means each bone, and an attachment that has none of the selected ones stays. The attachment
        // that gives the weights of Weld stays too
        const int gives = (action == R2D_SKELETON_WEIGHTS_WELD) && (slots[other] == args->state->weights_work->slot);
        if (args->owns->weights->ready && !gives && (!picking || (picks == 0ULL) || (own != 0ULL)))
        {
            args->owns->weights->picks = own;
            written |=
                skeleton_step_weights_written(&(SkeletonStepCfg){.state = args->state,
                                                                 .owns = args->owns,
                                                                 .key = args->key,
                                                                 .drag = written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
        }
    }
    args->owns->shape->shape = shape;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->shape->vertex_picks, .src = vertices,
               .bytes = EMBED_SIZEOF(vertices));
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    args->owns->weights->picks = picks;
    args->owns->weights->first = first;
    return written;
}

int skeleton_step_weights_put(const SkeletonStepCfg *args)
{
    // Edit Mesh holds the vertices of the mesh, and the weights wait for its end
    if ((args->owns->shape->shape == 0u) ||
        (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) != 0u))
    {
        return 0;
    }
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    if (!args->owns->weights->ready)
    {
        return 0;
    }
    (*args->owns->weights_work) = *args->work;
    // a new order of the list and a paste of weights change the lead alone
    const int every = (args->owns->weights_others->count != 0u) && (args->work->action != R2D_SKELETON_WEIGHTS_ORDER) &&
                      (args->work->action != R2D_SKELETON_WEIGHTS_PASTE);
    skeleton_work_weights_lead_read(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    // with selected vertices on other attachments alone, the lead stays as it is
    int changed =
        !(every && skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = REDDO2D_NONE})) &&
        skeleton_step_weights_written(&(SkeletonStepCfg){.state = args->state,
                                                         .owns = args->owns,
                                                         .key = args->key,
                                                         .drag = every ? R2D_TEXT_BEGUN : R2D_TEXT_ALONE});
    if (every)
    {
        changed = skeleton_step_weights_others_put(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key, .changed_i32 = changed});
    }
    if (changed)
    {
        skeleton_step_weights_settled(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key});
    }
    return changed;
}

int skeleton_step_weights_others_stroked(const SkeletonStepCfg *args)
{
    const unsigned int shape = args->owns->shape->shape;
    int changed = 0;
    for (unsigned int other = 0u; other < args->state->weights_others->count; other += 1u)
    {
        if ((skeleton_read_weights_other_picks(&(SkeletonReadCfg){.state = args->state, .other = other}) == 0ULL) ||
            skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = other}))
        {
            continue;
        }
        args->owns->shape->shape = args->state->weights_others->slot[other] + 1u;
        R2dSkeletonVertexRead read = {.called = skeleton_call_weights_line_read_used,
                                      .call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns}};
        skeleton_act_vertices_each(
            &(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &read});
        args->owns->weights_stroked->made = &args->state->weights_others->cell[other];
        const int written = (args->owns->weights->line != 0u) &&
                            skeleton_step_weights_written(&(SkeletonStepCfg){
                                .state = args->state,
                                .owns = args->owns,
                                .key = args->key,
                                .drag = args->owns->weights_tool->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
        args->owns->weights_tool->written |= written;
        changed |= written;
    }
    args->owns->shape->shape = shape;
    R2dSkeletonVertexRead lead = {.called = skeleton_call_weights_line_read_used,
                                  .call = &(SkeletonCallCfg){.state = args->state, .owns = args->owns}};
    skeleton_act_vertices_each(&(SkeletonActCfg){.state = args->state, .key = args->key, .read_vertex_read = &lead});
    return changed;
}

int skeleton_step_weights_stroke_put(const SkeletonStepCfg *args)
{
    (*args->owns->weights_work) = (R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_STROKE};
    args->owns->weights_stroked->made = args->state->weights_table;
    if (!args->owns->weights_tool->written)
    {
        skeleton_work_weights_lead_read(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    int changed = !skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = REDDO2D_NONE}) &&
                  skeleton_step_weights_written(
                      &(SkeletonStepCfg){.state = args->state,
                                         .owns = args->owns,
                                         .key = args->key,
                                         .drag = args->owns->weights_tool->written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
    args->owns->weights_tool->written |= changed;
    if (args->state->weights_others->count != 0u)
    {
        changed |= skeleton_step_weights_others_stroked(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key});
    }
    R2dTextMarks marks;
    args->owns->weights->serial = r2d_text_marks(args->key, &marks) ? marks.serial : args->owns->weights->serial;
    return changed;
}

void skeleton_step_weights_stroke_ended(const SkeletonStepCfg *args)
{
    if (args->owns->weights_tool->written)
    {
        skeleton_step_weights_settled(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key});
    }
    args->owns->weights_tool->written = 0;
    args->owns->weights_tool->stroke = WEIGHTS_STROKE_NONE;
}

void skeleton_step_weights_tooled(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    SkeletonWeightsTool *const tool = args->owns->weights_tool;
    if (args->from_u32 == args->to_u32)
    {
        return;
    }
    tool->stroke = WEIGHTS_STROKE_NONE;
    if ((args->from_u32 == R2D_SKELETON_TOOL_WEIGHTS) && args->owns->weights->ready && (args->owns->shape->shape != 0u))
    {
        tool->kept = 1;
        tool->kept_shape = args->owns->shape->shape;
        tool->kept_picks = args->owns->weights->picks;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = tool->kept_item, .src = args->owns->weights->item,
                   .cap = REDDO2D_CHAIN_BYTES);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tool->kept_vertices, .src = args->owns->shape->vertex_picks,
                   .bytes = EMBED_SIZEOF(tool->kept_vertices));
    }
    if (args->to_u32 != R2D_SKELETON_TOOL_WEIGHTS)
    {
        return;
    }
    // the tool takes its bones and its settings from the pane
    skeleton_call_pane_opened(
        &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .pane = R2D_SKELETON_PANE_WEIGHTS});
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    const unsigned long long line =
        (tool->kept && !args->owns->weights->ready)
            ? skeleton_work_slot_line(&(SkeletonWorkCfg){.state = args->state, .slot = tool->kept_shape - 1u})
            : 0ULL;
    if (line == 0ULL)
    {
        return;
    }
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
    skeleton_act_vertices_shaped_called(&(SkeletonActCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = editor->key, .line = line}});
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = editor->key, .line_u64 = line});
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    if (args->owns->weights->ready && (args->owns->shape->shape == tool->kept_shape) &&
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
            .state = args->state, .one_read = tool->kept_item, .other_read = args->owns->weights->item}))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->shape->vertex_picks, .src = tool->kept_vertices,
                   .bytes = EMBED_SIZEOF(tool->kept_vertices));
        args->owns->weights->picks = tool->kept_picks;
        skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    }
}

unsigned int skeleton_step_weights_stroked_called(const SkeletonStepCfg *args)
{
    SkeletonWeightsTool *const tool = args->owns->weights_tool;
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
         (direct && !skeleton_read_weights_vertexed(&(SkeletonReadCfg){.state = args->state}))))
    {
        tool->stroke = WEIGHTS_STROKE_NONE;
        skeleton_step_bones_boxed_called(&(SkeletonStepCfg){
            .state = args->state,
            .owns = args->owns,
            .args = &(R2dSkeletonEditorCfg){
                .x = tool->press[0], .y = tool->press[1], .adds = tool->adds, .flips = tool->adds && tool->flips}});
        return R2D_SKELETON_WEIGHTS_BOXES;
    }
    tool->stroke = WEIGHTS_STROKE_MOVED;
    if (!weighs || (args->owns->weights->picks == 0ULL))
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
        skeleton_work_weights_stroke_reset(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
        skeleton_call_weights_others_moved(
            &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .x = tool->risen});
        // a lead with no selected vertex stays while another attachment has one
        if (!skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = REDDO2D_NONE}))
        {
            EMBED_CALL(reddo2d_weights.moved, Reddo2dWeightsCfg, .weights = args->owns->weights_table,
                       .bone_picks = args->owns->weights->picks,
                       .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
                       .shares_read =
                           skeleton_call_soft_shares(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}),
                       .value = tool->risen);
        }
    }
    else
    {
        skeleton_call_weights_brushed(
            &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .x = args->args->x, .y = args->args->y});
    }
    return skeleton_step_weights_stroke_put(
               &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key})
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
        (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == EMBED_NULL))
    {
        return skeleton_call_weights_bones_copied(
            &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .every = args->args->every});
    }
    (*args->owns->weights_copies) = WEIGHTS_COPY_VERTICES;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->weights_copied, .src = args->state->weights_table,
               .bytes = EMBED_SIZEOF(Reddo2dEditWeights));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->weights_copied_picks, .src = args->state->shape->vertex_picks,
               .bytes = REDDO2D_EDIT_VERTEX_WORDS * EMBED_SIZEOF(unsigned long long));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->weights_copied_names, .src = args->owns->weights_names,
               .bytes = (embed_word)REDDO2D_BOUND_BONES * REDDO2D_CHAIN_BYTES);
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    skeleton_call_toasted(
        &(SkeletonCallCfg){.state = args->state,
                           .owns = args->owns,
                           .toast = &(R2dSkeletonToast){.action = "Copy",
                                                        .things = {"Vertices", EMBED_NULL},
                                                        .counts = {args->owns->transforms_order->count, 0u}}});
    return 1;
}

int skeleton_step_weights_pasted_called(const SkeletonStepCfg *args)
{
    if (args->owns->weights->ready && ((*args->state->weights_copies) == WEIGHTS_COPY_BONES))
    {
        const int bound = skeleton_step_weights_put(
            &(SkeletonStepCfg){.state = args->state,
                               .owns = args->owns,
                               .key = args->args->key,
                               .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BONES_PASTE}});
        const unsigned int bones = bound ? args->state->weights_copied->bones : 0u;
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .owns = args->owns,
            .toast = &(R2dSkeletonToast){.action = "Paste", .things = {"Bones", EMBED_NULL}, .counts = {bones, 0u}}});
        return bound ? 2 : 1;
    }
    if (!skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state}) ||
        (skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}) == EMBED_NULL) ||
        ((*args->state->weights_copies) == WEIGHTS_COPY_NONE))
    {
        return 0;
    }
    skeleton_call_order_followed(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
    const unsigned int vertices = args->owns->transforms_order->count;
    const int pasted = skeleton_step_weights_put(
        &(SkeletonStepCfg){.state = args->state,
                           .owns = args->owns,
                           .key = args->args->key,
                           .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_PASTE}});
    skeleton_call_toasted(&(SkeletonCallCfg){.state = args->state,
                                             .owns = args->owns,
                                             .toast = &(R2dSkeletonToast){.action = "Paste",
                                                                          .things = {"Vertices", EMBED_NULL},
                                                                          .counts = {pasted ? vertices : 0u, 0u}}});
    return pasted ? 2 : 1;
}

int skeleton_step_weights_slider_set(const SkeletonStepCfg *args)
{
    if (!args->owns->weights->ready || (args->owns->weights->picks == 0ULL) ||
        !skeleton_read_weights_vertexed(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0;
    }
    skeleton_work_weights_stroke_reset(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    skeleton_call_weights_others_moved(
        &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .x = args->share, .every = 1});
    if (!skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = REDDO2D_NONE}))
    {
        EMBED_CALL(reddo2d_weights.set, Reddo2dWeightsCfg, .weights = args->owns->weights_table,
                   .bone_picks = args->owns->weights->picks,
                   .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state}),
                   .shares_read =
                       skeleton_call_soft_shares(&(SkeletonCallCfg){.state = args->state, .owns = args->owns}),
                   .value = args->share);
    }
    return skeleton_step_weights_stroke_put(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key});
}

void skeleton_step_weights_tool_shown(const SkeletonStepCfg *args)
{
    const SkeletonWeightsTool *const tool = args->state->weights_tool;
    const int weighs = skeleton_read_weighing(&(SkeletonReadCfg){.state = args->state});
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->weights_bone_at, .val = 0, .bytes = REDDO2D_BONES);
    R2dSkeletonWeightsMesh *const lead = &args->owns->weights_meshes[0];
    lead->table = args->table;
    lead->slot = args->state->shape->shape - 1u;
    lead->vertex_picks = args->state->shape->vertex_picks;
    for (unsigned int bone = 0u; weighs && (bone < args->state->weights_table->bones); bone += 1u)
    {
        const int common = ((args->state->weights_others->common >> bone) & 1ULL) != 0ULL;
        // the list has REDDO2D_BOUND_BONES bones at most, and a byte holds their count
        lead->place[bone] = common ? (unsigned char)(bone + 1u) : 0u;
        args->owns->weights_bone_at[args->state->weights_table->bone[bone] % REDDO2D_BONES] = lead->place[bone];
    }
    for (unsigned int other = 0u; weighs && (other < args->state->weights_others->count); other += 1u)
    {
        R2dSkeletonWeightsMesh *const mesh = &args->owns->weights_meshes[1u + other];
        mesh->table = &args->state->weights_others->cell[other];
        mesh->slot = args->state->weights_others->slot[other];
        mesh->vertex_picks =
            skeleton_read_weights_other_vertices(&(SkeletonReadCfg){.state = args->state, .other = other});
        EMBED_CALL(r2d_skeleton_weight_list.shared, R2dSkeletonWeightListCfg, .count = mesh->table->bones,
                   .places_read = args->state->weights_others->place[other],
                   .common = args->state->weights_others->common, .places_out = mesh->place);
    }
    args->shown_out_out->mesh = args->owns->weights_meshes;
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
               .bytes = EMBED_SIZEOF(args->shown_out_out->press));
    args->shown_out_out->table = weighs ? args->table : EMBED_NULL;
    args->shown_out_out->bone_at = weighs ? args->owns->weights_bone_at : EMBED_NULL;
    const R2dSkeletonEditorCfg *const pointer = skeleton_read_bone_pointer(&(SkeletonReadCfg){.state = args->state});
    const int strokes = tool->stroke == WEIGHTS_STROKE_MOVED;
    args->shown_out_out->pointing = strokes || (pointer != EMBED_NULL);
    args->shown_out_out->pointer[0] = strokes ? tool->last[0] : ((pointer != EMBED_NULL) ? pointer->x : 0.0f);
    args->shown_out_out->pointer[1] = strokes ? tool->last[1] : ((pointer != EMBED_NULL) ? pointer->y : 0.0f);
}

int skeleton_step_weights_bind_turned(const SkeletonStepCfg *args)
{
    SkeletonWeights *const weights = args->owns->weights;
    if (weights->mode != R2D_SKELETON_WEIGHTS_IDLE)
    {
        const int binds = weights->mode == R2D_SKELETON_WEIGHTS_BONES;
        weights->mode = R2D_SKELETON_WEIGHTS_IDLE;
        return binds && skeleton_step_weights_put(
                            &(SkeletonStepCfg){.state = args->state,
                                               .owns = args->owns,
                                               .key = args->key,
                                               .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BIND}});
    }
    skeleton_act_weights_table_read(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    const int bones = skeleton_work_weights_bones_held(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    if (weights->ready)
    {
        // the selection is the attachment, and each bone comes from a press
        EMBED_CALL(memor.set, MemoriaCfg, .dst = weights->bound, .val = 0, .bytes = EMBED_SIZEOF(weights->bound));
    }
    weights->mode =
        weights->ready ? R2D_SKELETON_WEIGHTS_BONES : (bones ? R2D_SKELETON_WEIGHTS_MESH : R2D_SKELETON_WEIGHTS_IDLE);
    return 0;
}

void skeleton_step_weights_released(const SkeletonStepCfg *args)
{
    if (args->owns->weights->slider != 0u)
    {
        skeleton_step_weights_stroke_ended(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->state->editor->key});
    }
    args->owns->weights->slider = 0u;
}

int skeleton_step_weights_acted_called(const SkeletonStepCfg *args)
{
    SkeletonWeights *const weights = args->owns->weights;
    if (args->args->at == R2D_SKELETON_WEIGHTS_BIND)
    {
        weights->options = R2D_SKELETON_WEIGHTS_NONE;
        return skeleton_step_weights_bind_turned(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key});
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
                                                     .owns = args->owns,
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
    SkeletonWeights *const weights = args->owns->weights;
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
                                            .owns = args->owns,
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
    if (args->owns->weights->slider == 0u)
    {
        skeleton_work_weights_stroke_begun(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    }
    args->owns->weights->slider = args->args->at + 1u;
    args->owns->weights->sliders[args->args->at] =
        skeleton_read_weights_counts(&(SkeletonReadCfg){.state = args->state, .at = args->args->at})
            ? arith_round_f32(1.0f + (share * (WEIGHTS_BONES_MOST - 1.0f)))
            : share;
    return (args->args->at == R2D_SKELETON_WEIGHTS_WEIGHT) &&
           skeleton_step_weights_slider_set(
               &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key, .share = share});
}

int skeleton_step_weights_ordered_called(const SkeletonStepCfg *args)
{
    const unsigned int bones = args->owns->weights_table->bones;
    // the bones of the drag give no place for the drop
    if ((args->args->at >= bones) || (args->args->handle >= bones) || (args->args->at == args->args->handle) ||
        (((args->owns->weights->picks >> args->args->handle) & 1ULL) != 0ULL))
    {
        return 0;
    }
    unsigned int moves = 0u;
    unsigned int before = (args->args->at < args->args->handle) ? 1u : 0u;
    for (unsigned int bone = 0u; bone < bones; bone += 1u)
    {
        const int moving = ((args->owns->weights->picks >> bone) & 1ULL) != 0ULL;
        moves += moving ? 1u : 0u;
        before += (!moving && (bone < args->args->handle)) ? 1u : 0u;
    }
    const int changed = skeleton_step_weights_put(&(SkeletonStepCfg){
        .state = args->state,
        .owns = args->owns,
        .key = args->args->key,
        .work = &(R2dSkeletonWeightsWork){
            .action = R2D_SKELETON_WEIGHTS_ORDER, .from = args->args->at, .to = args->args->handle}});
    // The bones that moved are the picks, side by side. The drop takes a bone that stays, and thus they are at most 63
    args->owns->weights->picks = changed ? (((1ULL << moves) - 1ULL) << before) : args->owns->weights->picks;
    return changed;
}

int skeleton_step_weights_pressed_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    SkeletonWeights *const weights = args->owns->weights;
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
        (*args->owns->weights_welds) = 0u;
        const int welded = ((slot + 1u) != args->owns->shape->shape) &&
                           skeleton_step_weights_put(&(SkeletonStepCfg){
                               .state = args->state,
                               .owns = args->owns,
                               .key = args->args->key,
                               .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_WELD, .slot = slot}});
        // with no overlap or no common bones the count is 0
        skeleton_call_toasted(&(SkeletonCallCfg){
            .state = args->state,
            .owns = args->owns,
            .toast = &(R2dSkeletonToast){
                .action = "Weld", .things = {"Vertices", EMBED_NULL}, .counts = {(*args->owns->weights_welds), 0u}}});
        return welded;
    }
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = args->state,
                          .owns = args->owns,
                          .args = &(R2dSkeletonEditorCfg){.key = args->args->key, .line = args->args->line}});
    return skeleton_step_weights_put(
        &(SkeletonStepCfg){.state = args->state,
                           .owns = args->owns,
                           .key = args->args->key,
                           .work = &(R2dSkeletonWeightsWork){.action = R2D_SKELETON_WEIGHTS_BIND}});
}

// The row `row` of the bone `bone` of the list with the selected vertices of the other attachments. Its weight is that
// of the first selected vertex, and `mixed` is 1 where another one has a different weight
static R2dSkeletonWeightsRow weights_row_merged(const SkeletonStepCfg *args, unsigned int bone,
                                                R2dSkeletonWeightsRow row)
{
    if (skeleton_read_weights_waits(&(SkeletonReadCfg){.state = args->state, .other = REDDO2D_NONE}))
    {
        row.weight = 0.0f;
        row.mixed = 0u;
        row.has = 0u;
        row.weighs = 0u;
    }
    for (unsigned int other = 0u; other < args->state->weights_others->count; other += 1u)
    {
        const unsigned long long *const vertices =
            skeleton_read_weights_other_vertices(&(SkeletonReadCfg){.state = args->state, .other = other});
        const Reddo2dEditWeights *const table = &args->state->weights_others->cell[other];
        for (unsigned int own = 0u; (vertices != EMBED_NULL) && (own < table->bones); own += 1u)
        {
            if (args->state->weights_others->place[other][own] != (bone + 1u))
            {
                continue;
            }
            const Reddo2dWeightsRow made = EMBED_CALL(reddo2d_weights_tool.row, Reddo2dWeightsToolCfg,
                                                      .weights_read = table, .bone = own, .vertex_picks = vertices);
            const int differs = (row.weighs != 0u) && (arith_abs_f32(made.weight - row.weight) > REDDO2D_WEIGHTS_SAME);
            row.mixed |= (differs || (made.mixed != 0u)) ? 1u : 0u;
            row.weight = (row.weighs != 0u) ? row.weight : made.weight;
            row.has |= made.has;
            row.weighs |= made.weighs;
        }
    }
    return row;
}

R2dSkeletonWeightsShown skeleton_step_weights_shown(const SkeletonStepCfg *args)
{
    const SkeletonWeights *const weights = args->owns->weights;
    const unsigned int bones = args->state->panes->pane[R2D_SKELETON_PANE_WEIGHTS].open
                                   ? skeleton_read_weights_listed(&(SkeletonReadCfg){.state = args->state})
                                   : 0u;
    const unsigned int most = (bones > R2D_SKELETON_WEIGHTS_ROWS) ? (bones - R2D_SKELETON_WEIGHTS_ROWS) : 0u;
    const unsigned int first = (weights->first < most) ? weights->first : most;
    const unsigned int left = bones - first;
    const unsigned int rows = (left < R2D_SKELETON_WEIGHTS_ROWS) ? left : R2D_SKELETON_WEIGHTS_ROWS;
    const Reddo2dEditWeights *const table =
        skeleton_work_weights_previewed(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    unsigned int at = 0u;
    for (unsigned int bone = 0u; bone < args->state->weights_table->bones; bone += 1u)
    {
        if (((args->state->weights_others->common >> bone) & 1ULL) == 0ULL)
        {
            continue;
        }
        if ((at >= first) && (at < (first + rows)))
        {
            args->owns->weights_rows[at - first] = weights_row_merged(
                args, bone,
                EMBED_CALL(r2d_skeleton_weight_list.row, R2dSkeletonWeightListCfg, .weights_read = table, .bone = bone,
                           .names = args->owns->weights_names, .lines_read = args->state->weights_lines,
                           .picks = weights->picks, .locked = args->state->weights_table->locked,
                           .vertex_picks = skeleton_read_weights_vertices(&(SkeletonReadCfg){.state = args->state})));
        }
        at += 1u;
    }
    R2dSkeletonWeightsShown shown = {.mode = weights->mode,
                                     .ready = weights->ready,
                                     .bones = bones,
                                     .first = first,
                                     .rows = rows,
                                     .row = args->owns->weights_rows,
                                     .options = weights->options,
                                     .weld = weights->weld,
                                     .slider = weights->slider,
                                     .pruned = weights->pruned};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shown.sliders, .src = weights->sliders,
               .bytes = EMBED_SIZEOF(shown.sliders));
    shown.sliders[R2D_SKELETON_WEIGHTS_WEIGHT] =
        skeleton_call_weights_slider_weight(&(SkeletonCallCfg){.state = args->state});
    skeleton_step_weights_tool_shown(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .table = table, .shown_out_out = &shown});
    return shown;
}
