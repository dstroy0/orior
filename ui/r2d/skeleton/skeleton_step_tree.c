// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_tree.c: the changes of the panes of the tree
#include "skeleton_step.h"

void skeleton_step_picked_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    // animate mode makes no bone
    const int refused = (args->args->tool == R2D_SKELETON_TOOL_CREATE) && (editor->mode == R2D_SKELETON_EDITOR_ANIMATE);
    const unsigned int tool = refused ? args->own_tools->tool : args->args->tool;
    const unsigned int before = args->own_tools->tool;
    args->own_tools->tool_last = (tool != before) ? before : args->own_tools->tool_last;
    args->own_tools->tool = tool;
    args->own_tools->axes = args->args->axes;
    skeleton_step_weights_tooled(&(SkeletonStepCfg){.state = args->state,
                                                    .own_ghosts = args->own_ghosts,
                                                    .own_mesh_made = args->own_mesh_made,
                                                    .own_mesh_text = args->own_mesh_text,
                                                    .own_panes = args->own_panes,
                                                    .own_physics = args->own_physics,
                                                    .own_picks = args->own_picks,
                                                    .own_shape = args->own_shape,
                                                    .own_transforms_order = args->own_transforms_order,
                                                    .own_tree = args->own_tree,
                                                    .own_weights = args->own_weights,
                                                    .own_weights_lines = args->own_weights_lines,
                                                    .own_weights_locks = args->own_weights_locks,
                                                    .own_weights_names = args->own_weights_names,
                                                    .own_weights_others = args->own_weights_others,
                                                    .own_weights_set = args->own_weights_set,
                                                    .own_weights_set_made = args->own_weights_set_made,
                                                    .own_weights_table = args->own_weights_table,
                                                    .own_weights_tool = args->own_weights_tool,
                                                    .own_wires = args->own_wires,
                                                    .from_u32 = before,
                                                    .to_u32 = tool});
}

unsigned int *skeleton_step_tree_nodes_taken(const SkeletonStepCfg *args)
{
    *args->count_out = 0u;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_followed, NULL);
    skeleton_step_picks_states(
        &(SkeletonStepCfg){.state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree});
    skeleton_edit_constraint_picks_states(&(SkeletonEditCfg){.state = args->state});
    unsigned int *const nodes = g_platform_guard->temporary_buf_alloc(
        ((size_t)args->own_tree->rows + 1u) * sizeof(unsigned int), g_skeleton_owner);
    if (nodes == NULL)
    {
        return NULL;
    }
    const int several = skeleton_read_tree_rows_among(&(SkeletonReadCfg){.state = args->state});
    unsigned int count = 0u;
    for (unsigned int row = 0u; several && (row < args->own_tree->rows); row += 1u)
    {
        nodes[count] = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row});
        count += ((args->own_tree->tree[row].selected != 0u) && (nodes[count] != REDDO2D_NONE)) ? 1u : 0u;
    }
    if (count == 0u)
    {
        nodes[0] = skeleton_read_tree_row_node(&(SkeletonReadCfg){
            .state = args->state, .row = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = args->state})});
        count = (nodes[0] != REDDO2D_NONE)
                    ? 1u
                    : skeleton_read_folder_nodes(&(SkeletonReadCfg){.state = args->state, .nodes_out = nodes});
    }
    // a bone under a skin and the bone itself are one node
    *args->count_out = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = nodes, .count = count,
                                  .owner = g_skeleton_owner);
    return nodes;
}

void skeleton_step_row_sets_read(const SkeletonStepCfg *args)
{
    SkeletonRowNodes nodes = {.count = 0u};
    nodes.nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &nodes.count});
    if ((nodes.nodes != NULL) && (args->state->row_sets->node != REDDO2D_NONE))
    {
        nodes.nodes[0] = args->state->row_sets->node;
        nodes.count = 1u;
    }
    skeleton_text_used(&(SkeletonTextCfg){.key = args->state->editor->key, .use = args->use, .context = &nodes});
    if (nodes.nodes != NULL)
    {
        g_platform_guard->buf_release(nodes.nodes, g_skeleton_owner);
    }
}

int skeleton_step_row_sets_moved(const SkeletonStepCfg *args)
{
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count});
    if (nodes == NULL)
    {
        return 0;
    }
    const unsigned int drawn = (args->state->picked->group_picked == REDDO2D_TREE_DRAW_ORDER) ? 1u : 0u;
    const unsigned int cleared = args->state->picked->deselected ? 2u : 0u;
    const unsigned int cursor = skeleton_read_tree_row_node(
        &(SkeletonReadCfg){.state = args->state,
                           .row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                               .state = args->state,
                               .kinds = ROW_SET_KINDS,
                               .line_u64 = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state})})});
    const int among = (count != 0u) && EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = nodes,
                                                  .count = count, .bytes = sizeof(unsigned int), .name = cursor);
    int moved = 0;
    if ((count != 0u) || ((drawn | cleared) != 0u))
    {
        // the cell of the nodes has room for each row and one more, and no node has the kind 0 of this word
        nodes[count] = drawn | cleared;
        unsigned char digest[BLAKE3_BYTES];
        blake3(nodes, ((size_t)count + 1u) * sizeof(unsigned int), digest);
        moved = EMBED_CALL(memor.cmp, MemoriaCfg, .src = digest, .other = args->own_row_sets->seen,
                           .bytes = sizeof(digest)) != 0;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_row_sets->seen, .src = digest, .bytes = sizeof(digest));
    }
    const int passed = !moved && (cursor != REDDO2D_NONE) && (cursor != args->own_row_sets->cursor);
    const unsigned int node = passed ? (among ? REDDO2D_NONE : cursor) : args->own_row_sets->node;
    const int other = !moved && (node != args->own_row_sets->node);
    args->own_row_sets->node = moved ? REDDO2D_NONE : node;
    args->own_row_sets->cursor = (cursor != REDDO2D_NONE) ? cursor : args->own_row_sets->cursor;
    moved = moved || other;
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return moved;
}

int skeleton_step_tree_edit_begun(const SkeletonStepCfg *args)
{
    skeleton_edit_tree_edit_closed(
        &(SkeletonEditCfg){.state = args->state, .own_field = args->own_field, .own_tree_edit = args->own_tree_edit});
    // Rename asks for a folder once, and not for each of its records
    if (skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state}) &&
        (args->action == R2D_SKELETON_TREE_RENAME) && (args->at != 0u))
    {
        return 0;
    }
    args->own_tree_edit->at = args->at;
    R2dSkeletonTreeEditRead read =
        skeleton_work_tree_edit_read_begun(&(SkeletonWorkCfg){.state = args->state, .action_u32 = args->action});
    read.nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &read.count});
    if (read.nodes == NULL)
    {
        return 0;
    }
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key, .use = r2d_skeleton_tree_edit_opened, .context = &read, .run = &read.run});
    g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    if (skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state}))
    {
        // a folder shows its path. The folders of the skins take a copy with no option (folder_skins_copied)
        const R2dSkeletonTreeRow *const folder = &args->own_tree->tree[args->state->picked->folder_row];
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read.title, .src = folder->name, .cap = REDDO2D_CHAIN_BYTES);
        const int skins = (args->action == R2D_SKELETON_TREE_DUPLICATE) && (folder->records == REDDO2D_TREE_SKIN);
        read.ready = read.ready || skins;
        read.offers = (skins || (args->action == R2D_SKELETON_TREE_RENAME)) ? 0u : read.offers;
        read.note[0] = skins ? '\0' : read.note[0];
    }
    args->own_tree_edit->action = read.ready ? args->action : R2D_SKELETON_TREE_NONE;
    if (read.ready)
    {
        args->own_tree_edit->offers = read.offers;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_tree_edit->name, .src = read.title,
                   .bytes = sizeof(args->own_tree_edit->name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_tree_edit->note, .src = read.note,
                   .bytes = sizeof(args->own_tree_edit->note));
    }
    if (read.ready && (args->action == R2D_SKELETON_TREE_RENAME))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_tree_edit->typed, .src = args->own_tree_edit->name,
                   .bytes = sizeof(args->own_tree_edit->typed));
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = args->state,
                               .own_bone_length = args->own_bone_length,
                               .own_constraint = args->own_constraint,
                               .own_event = args->own_event,
                               .own_field = args->own_field,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_sequence = args->own_sequence,
                               .own_slider_text = args->own_slider_text,
                               .own_slot = args->own_slot,
                               .own_split_text = args->own_split_text,
                               .own_tint = args->own_tint,
                               .own_tree = args->own_tree,
                               .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_RENAME}});
    }
    return read.ready;
}

int skeleton_step_tree_opened_called(const SkeletonStepCfg *args)
{
    const unsigned int action = args->args->at;
    if ((action == R2D_SKELETON_TREE_NONE) || (action >= R2D_SKELETON_TREE_ACTIONS))
    {
        return 0;
    }
    // a skin has its own pane of Duplicate
    if ((action == R2D_SKELETON_TREE_DUPLICATE) && (args->own_picked->skin_row != REDDO2D_NONE))
    {
        skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){
            .state = args->state, .own_field = args->own_field, .own_tree_edit = args->own_tree_edit});
        return skeleton_edit_duplicate_opened_called(
            &(SkeletonEditCfg){.state = args->state, .own_picked = args->own_picked, .args = args->args});
    }
    args->own_picked->duplicate_open = 0;
    return skeleton_step_tree_edit_begun(&(SkeletonStepCfg){.state = args->state,
                                                            .own_bone_length = args->own_bone_length,
                                                            .own_constraint = args->own_constraint,
                                                            .own_event = args->own_event,
                                                            .own_field = args->own_field,
                                                            .own_physics = args->own_physics,
                                                            .own_picks = args->own_picks,
                                                            .own_sequence = args->own_sequence,
                                                            .own_slider_text = args->own_slider_text,
                                                            .own_slot = args->own_slot,
                                                            .own_split_text = args->own_split_text,
                                                            .own_tint = args->own_tint,
                                                            .own_tree = args->own_tree,
                                                            .own_tree_edit = args->own_tree_edit,
                                                            .key = args->args->key,
                                                            .action = action,
                                                            .at = 0u});
}

void skeleton_step_tree_turned_called(const SkeletonStepCfg *args)
{
    if ((args->own_tree_edit->action == R2D_SKELETON_TREE_NONE) || (args->args->at >= R2D_SKELETON_TREE_OPTIONS))
    {
        return;
    }
    args->own_tree_edit->options ^= r2d_skeleton_tree_edit_option(args->args->at) & args->own_tree_edit->offers;
    R2dSkeletonTreeEditRead read = skeleton_work_tree_edit_read_begun(
        &(SkeletonWorkCfg){.state = args->state, .action_u32 = args->own_tree_edit->action});
    read.nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &read.count});
    if (read.nodes != NULL)
    {
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key, .use = r2d_skeleton_tree_edit_offered, .context = &read, .run = &read.run});
        args->own_tree_edit->offers = read.offers;
        g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    }
    if (args->own_tree_edit->action == R2D_SKELETON_TREE_RENAME)
    {
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = args->state,
                               .own_bone_length = args->own_bone_length,
                               .own_constraint = args->own_constraint,
                               .own_event = args->own_event,
                               .own_field = args->own_field,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_sequence = args->own_sequence,
                               .own_slider_text = args->own_slider_text,
                               .own_slot = args->own_slot,
                               .own_split_text = args->own_split_text,
                               .own_tint = args->own_tint,
                               .own_tree = args->own_tree,
                               .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_RENAME}});
    }
}

void skeleton_step_tree_names_read(const SkeletonStepCfg *args)
{
    const R2dSkeletonTreeEditRead *const read = (const R2dSkeletonTreeEditRead *)args->context;
    if (args->own_picked->event_picked < args->skeleton->count.events)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_picked->event_name,
                   .src = args->skeleton->events[args->own_picked->event_picked].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    if (args->own_picked->constraint_picked < args->skeleton->count.constraints)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_picked->constraint_name,
                   .src = args->skeleton->constraints[args->own_picked->constraint_picked].name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    for (unsigned int at = 0u; at < args->skeleton->count.constraints; at += 1u)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_constraint_picks->names[at],
                   .src = args->skeleton->constraints[at].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    const unsigned int skin = (args->own_picked->skin_row < args->state->tree->rows)
                                  ? args->state->tree->tree_places[args->own_picked->skin_row]
                                  : REDDO2D_NONE;
    if (skin < args->skeleton->count.skins)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_picked->skin_picked,
                   .src = args->skeleton->skins[skin].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    // the active animation keeps its frames under its new name
    if ((REDDO2D_SKELETON_KIND(read->nodes[0]) == REDDO2D_SKELETON_ANIMATION) &&
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
            .state = args->state, .one_read = args->own_play->span.name, .other_read = args->state->tree_edit->name}))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_play->span.name, .src = args->state->tree_edit->typed,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
}

void skeleton_step_tree_names_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonStepCfg own = *(const SkeletonStepCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_step_tree_names_read(&own);
}

unsigned int skeleton_step_tree_copies_selected(const SkeletonStepCfg *args)
{
    // the copy of the active animation has its frames, and it becomes the active one at the next bake
    if ((args->read_tree_edit_read->count == 1u) &&
        (REDDO2D_SKELETON_KIND(args->read_tree_edit_read->nodes[0]) == REDDO2D_SKELETON_ANIMATION) &&
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
            .state = args->state, .one_read = args->own_play->span.name, .other_read = args->state->tree_edit->name}) &&
        (args->own_play->span.frames != 0u))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_play->span.name,
                   .src = args->read_tree_edit_read->names[0], .cap = REDDO2D_CHAIN_BYTES);
    }
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                          .use = r2d_skeleton_tree_edit_copied,
                                          .context = args->read_tree_edit_read,
                                          .run = &args->read_tree_edit_read->run});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    const unsigned int row = SKELETON_READ_FOUND(
        r2d_skeleton_tree_find.noded,
        .node = (args->read_tree_edit_read->kind != 0u)
                    ? REDDO2D_SKELETON_PLACE(args->read_tree_edit_read->kind, args->read_tree_edit_read->place)
                    : REDDO2D_NONE);
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked, &(R2dSkeletonEditorCfg){.at = row});
    const unsigned int line = (row < args->own_tree->rows) ? args->own_tree->tree[row].line : 1u;
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){.state = args->state,
                                                          .own_picks = args->own_picks,
                                                          .own_shape = args->own_shape,
                                                          .own_tree = args->own_tree,
                                                          .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = line});
    // each copy becomes a part of the selection
    const unsigned int copies =
        EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = args->read_tree_edit_read->nodes,
                   .count = args->read_tree_edit_read->copies, .owner = g_skeleton_owner);
    if ((copies > 1u) || (args->read_tree_edit_read->kind == REDDO2D_SKELETON_BONE) ||
        (args->read_tree_edit_read->kind == REDDO2D_NODE_ATTACHMENT))
    {
        const unsigned long long none[R2D_SKELETON_PICK_WORDS] = {0ULL};
        skeleton_act_picks_put(
            &(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks, .picks = none, .line_u64 = line});
        skeleton_step_nodes_put(&(SkeletonStepCfg){.state = args->state,
                                                   .own_constraint_picks = args->own_constraint_picks,
                                                   .own_picks = args->own_picks,
                                                   .own_tree = args->own_tree,
                                                   .nodes = args->read_tree_edit_read->nodes,
                                                   .count = copies,
                                                   .on = 1});
    }
    return line;
}

unsigned int skeleton_step_tree_selection_cleared(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    args->read_tree_edit_read->run.line = 1u;
    if ((editor->mode == R2D_SKELETON_EDITOR_ANIMATE) && (args->state->play->span.frames != 0u))
    {
        skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                              .use = skeleton_text_use,
                                              .context = &(SkeletonTextUse){skeleton_call_tree_animation_read_used,
                                                                            &(SkeletonCallCfg){.state = args->state},
                                                                            args->read_tree_edit_read},
                                              .run = &args->read_tree_edit_read->run});
    }
    skeleton_step_tree_deselected_called(&(SkeletonStepCfg){.state = args->state,
                                                            .own_picked = args->own_picked,
                                                            .own_picks = args->own_picks,
                                                            .own_shape = args->own_shape,
                                                            .own_tree = args->own_tree,
                                                            .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->read_tree_edit_read->run.line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    return args->read_tree_edit_read->run.line;
}

unsigned int skeleton_step_tree_names_followed(const SkeletonStepCfg *args)
{
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_step_tree_names_read_used,
                                      &(SkeletonStepCfg){.state = args->state,
                                                         .own_constraint_picks = args->own_constraint_picks,
                                                         .own_picked = args->own_picked,
                                                         .own_play = args->own_play},
                                      args->read_tree_edit_read},
        .run = &args->read_tree_edit_read->run});
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){
        .state = args->state, .key = args->key, .line_u64 = (args->line_u64 != 0ULL) ? args->line_u64 : 1ULL});
    // a new name changes the identity of its row, and each row keeps its state at its place
    (*args->own_rows_staying) = args->state->tree->rows;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    (*args->own_rows_staying) = 0u;
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    return (args->line_u64 != 0ULL) ? (unsigned int)args->line_u64 : 1u;
}

void skeleton_step_tree_rename_next(const SkeletonStepCfg *args)
{
    if (!args->done)
    {
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = args->state,
                               .own_bone_length = args->own_bone_length,
                               .own_constraint = args->own_constraint,
                               .own_event = args->own_event,
                               .own_field = args->own_field,
                               .own_physics = args->own_physics,
                               .own_picks = args->own_picks,
                               .own_sequence = args->own_sequence,
                               .own_slider_text = args->own_slider_text,
                               .own_slot = args->own_slot,
                               .own_split_text = args->own_split_text,
                               .own_tint = args->own_tint,
                               .own_tree = args->own_tree,
                               .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_RENAME}});
        return;
    }
    (void)skeleton_step_tree_edit_begun(&(SkeletonStepCfg){.state = args->state,
                                                           .own_bone_length = args->own_bone_length,
                                                           .own_constraint = args->own_constraint,
                                                           .own_event = args->own_event,
                                                           .own_field = args->own_field,
                                                           .own_physics = args->own_physics,
                                                           .own_picks = args->own_picks,
                                                           .own_sequence = args->own_sequence,
                                                           .own_slider_text = args->own_slider_text,
                                                           .own_slot = args->own_slot,
                                                           .own_split_text = args->own_split_text,
                                                           .own_tint = args->own_tint,
                                                           .own_tree = args->own_tree,
                                                           .own_tree_edit = args->own_tree_edit,
                                                           .key = args->key,
                                                           .action = R2D_SKELETON_TREE_RENAME,
                                                           .at = args->own_tree_edit->at + 1u});
}

int skeleton_step_tree_foldered_called(const SkeletonStepCfg *args)
{
    if (!skeleton_call_folder_offered(&(SkeletonCallCfg){.state = args->state}))
    {
        return 0;
    }
    const unsigned int row = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = args->state});
    const unsigned int kind = args->own_tree->tree[row].kind;
    // the folders of the slots stand under Draw Order, and with the setting on under the bones too
    const int slotted =
        (kind == REDDO2D_TREE_SLOT) &&
        !skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS});
    const unsigned int records = slotted ? REDDO2D_TREE_DRAWN : kind;
    R2dSkeletonFolderRead read = {.lead =
                                      skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row}),
                                  .grows = 1,
                                  .to = ""};
    if (!skeleton_step_folder_written(&(SkeletonStepCfg){.state = args->state,
                                                         .own_constraint_picks = args->own_constraint_picks,
                                                         .own_picked = args->own_picked,
                                                         .own_picks = args->own_picks,
                                                         .own_play = args->own_play,
                                                         .own_tree = args->own_tree,
                                                         .key = args->args->key,
                                                         .read_folder_read = &read}))
    {
        return 0;
    }
    skeleton_step_folder_path_picked(&(SkeletonStepCfg){.state = args->state,
                                                        .own_picked = args->own_picked,
                                                        .own_picks = args->own_picks,
                                                        .own_shape = args->own_shape,
                                                        .own_tree = args->own_tree,
                                                        .records = records,
                                                        .path = read.path_out});
    (void)skeleton_step_tree_edit_begun(&(SkeletonStepCfg){.state = args->state,
                                                           .own_bone_length = args->own_bone_length,
                                                           .own_constraint = args->own_constraint,
                                                           .own_event = args->own_event,
                                                           .own_field = args->own_field,
                                                           .own_physics = args->own_physics,
                                                           .own_picks = args->own_picks,
                                                           .own_sequence = args->own_sequence,
                                                           .own_slider_text = args->own_slider_text,
                                                           .own_slot = args->own_slot,
                                                           .own_split_text = args->own_split_text,
                                                           .own_tint = args->own_tint,
                                                           .own_tree = args->own_tree,
                                                           .own_tree_edit = args->own_tree_edit,
                                                           .key = args->args->key,
                                                           .action = R2D_SKELETON_TREE_RENAME,
                                                           .at = 0u});
    return 1;
}

int skeleton_step_tree_dropped_called(const SkeletonStepCfg *args)
{
    if ((args->args->at >= args->own_tree->rows) || (args->args->to >= args->own_tree->rows))
    {
        return 0;
    }
    const R2dSkeletonTreeRow *const from = &args->own_tree->tree[args->args->at];
    const R2dSkeletonTreeRow *const over = &args->own_tree->tree[args->args->to];
    const unsigned int records = (from->kind == REDDO2D_TREE_FOLDER) ? from->records : from->kind;
    if (records != ((over->records != REDDO2D_NONE) ? over->records : over->kind))
    {
        return 0;
    }
    char to[REDDO2D_CHAIN_BYTES] = "";
    if (over->kind == REDDO2D_TREE_FOLDER)
    {
        skeleton_read_folder_path(&(SkeletonReadCfg){.state = args->state, .row = args->args->to, .path_out = to});
    }
    else if (over->kind != REDDO2D_TREE_GROUP)
    {
        // the path with its last slash
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = to, .src = over->name,
                   .cap = EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = over->name) + 1u);
    }
    char path[REDDO2D_CHAIN_BYTES];
    const int folder = from->kind == REDDO2D_TREE_FOLDER;
    skeleton_read_folder_path(&(SkeletonReadCfg){.state = args->state, .row = args->args->at, .path_out = path});
    R2dSkeletonFolderRead read = {.from = folder ? path : NULL,
                                  .strip =
                                      EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = from->name),
                                  .to = to};
    if (!skeleton_step_folder_written(&(SkeletonStepCfg){.state = args->state,
                                                         .own_constraint_picks = args->own_constraint_picks,
                                                         .own_picked = args->own_picked,
                                                         .own_picks = args->own_picks,
                                                         .own_play = args->own_play,
                                                         .own_tree = args->own_tree,
                                                         .key = args->args->key,
                                                         .read_folder_read = &read}))
    {
        return 0;
    }
    if (folder)
    {
        skeleton_step_folder_path_picked(&(SkeletonStepCfg){.state = args->state,
                                                            .own_picked = args->own_picked,
                                                            .own_picks = args->own_picks,
                                                            .own_shape = args->own_shape,
                                                            .own_tree = args->own_tree,
                                                            .records = records,
                                                            .path = read.path_out});
    }
    return 1;
}

unsigned int skeleton_step_tree_put_called(const SkeletonStepCfg *args)
{
    const unsigned int action = args->own_tree_edit->action;
    // a name that stays is no change
    if ((action == R2D_SKELETON_TREE_RENAME) &&
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
            .state = args->state, .one_read = args->own_tree_edit->typed, .other_read = args->own_tree_edit->name}))
    {
        skeleton_step_tree_rename_next(&(SkeletonStepCfg){.state = args->state,
                                                          .own_bone_length = args->own_bone_length,
                                                          .own_constraint = args->own_constraint,
                                                          .own_event = args->own_event,
                                                          .own_field = args->own_field,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_sequence = args->own_sequence,
                                                          .own_slider_text = args->own_slider_text,
                                                          .own_slot = args->own_slot,
                                                          .own_split_text = args->own_split_text,
                                                          .own_tint = args->own_tint,
                                                          .own_tree = args->own_tree,
                                                          .own_tree_edit = args->own_tree_edit,
                                                          .key = args->args->key,
                                                          .done = 1});
        return 0u;
    }
    const int folder = skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state});
    if (folder && (action == R2D_SKELETON_TREE_RENAME))
    {
        const int renamed =
            skeleton_step_folder_renamed(&(SkeletonStepCfg){.state = args->state,
                                                            .own_constraint_picks = args->own_constraint_picks,
                                                            .own_picked = args->own_picked,
                                                            .own_picks = args->own_picks,
                                                            .own_play = args->own_play,
                                                            .own_shape = args->own_shape,
                                                            .own_tree = args->own_tree,
                                                            .key = args->args->key});
        skeleton_step_tree_rename_next(&(SkeletonStepCfg){.state = args->state,
                                                          .own_bone_length = args->own_bone_length,
                                                          .own_constraint = args->own_constraint,
                                                          .own_event = args->own_event,
                                                          .own_field = args->own_field,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_sequence = args->own_sequence,
                                                          .own_slider_text = args->own_slider_text,
                                                          .own_slot = args->own_slot,
                                                          .own_split_text = args->own_split_text,
                                                          .own_tint = args->own_tint,
                                                          .own_tree = args->own_tree,
                                                          .own_tree_edit = args->own_tree_edit,
                                                          .key = args->args->key,
                                                          .done = renamed});
        // the cursor of the text stays on its line, and a line of a text fits an unsigned int
        return renamed ? (unsigned int)skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state}) : 0u;
    }
    const unsigned int records = folder ? args->own_tree->tree[args->own_picked->folder_row].records : 0u;
    if (folder && (action == R2D_SKELETON_TREE_DUPLICATE) && (records == REDDO2D_TREE_SKIN))
    {
        const unsigned int copied =
            skeleton_step_folder_skins_copied(&(SkeletonStepCfg){.state = args->state,
                                                                 .own_constraint_picks = args->own_constraint_picks,
                                                                 .own_picked = args->own_picked,
                                                                 .own_picks = args->own_picks,
                                                                 .own_play = args->own_play,
                                                                 .own_shape = args->own_shape,
                                                                 .own_tree = args->own_tree,
                                                                 .key = args->args->key});
        skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){
            .state = args->state, .own_field = args->own_field, .own_tree_edit = args->own_tree_edit});
        return copied;
    }
    char path[REDDO2D_CHAIN_BYTES] = "";
    if (folder)
    {
        skeleton_read_folder_path(
            &(SkeletonReadCfg){.state = args->state, .row = args->own_picked->folder_row, .path_out = path});
    }
    R2dSkeletonTreeEditRead read =
        skeleton_work_tree_edit_read_begun(&(SkeletonWorkCfg){.state = args->state, .action_u32 = action});
    read.folder = folder ? path : NULL;
    read.nodes = (action != R2D_SKELETON_TREE_NONE)
                     ? skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){.state = args->state,
                                                                         .own_picks = args->own_picks,
                                                                         .own_tree = args->own_tree,
                                                                         .count_out = &read.count})
                     : NULL;
    if (read.nodes == NULL)
    {
        return 0u;
    }
    const unsigned long long cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    if (action == R2D_SKELETON_TREE_DUPLICATE)
    {
        read.names =
            g_platform_guard->temporary_buf_alloc(((size_t)read.count + 1u) * REDDO2D_CHAIN_BYTES, g_skeleton_owner);
    }
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key, .use = r2d_skeleton_tree_edit_put, .context = &read, .run = &read.run});
    unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if ((line != 0u) && (read.gone_keys != 0u))
    {
        skeleton_call_toasted(&(SkeletonCallCfg){.state = args->state,
                                                 .own_toast = args->own_toast,
                                                 .toast = &(R2dSkeletonToast){.action = "Delete",
                                                                              .things = {"Attachment keys", NULL},
                                                                              .counts = {read.gone_keys, 0u}}});
    }
    if (line != 0u)
    {
        line = (action == R2D_SKELETON_TREE_DELETE)
                   ? skeleton_step_tree_selection_cleared(&(SkeletonStepCfg){.state = args->state,
                                                                             .own_picked = args->own_picked,
                                                                             .own_picks = args->own_picks,
                                                                             .own_shape = args->own_shape,
                                                                             .own_tree = args->own_tree,
                                                                             .key = args->args->key,
                                                                             .read_tree_edit_read = &read})
                   : ((action == R2D_SKELETON_TREE_RENAME) ? skeleton_step_tree_names_followed(&(SkeletonStepCfg){
                                                                 .state = args->state,
                                                                 .own_constraint_picks = args->own_constraint_picks,
                                                                 .own_picked = args->own_picked,
                                                                 .own_play = args->own_play,
                                                                 .own_rows_staying = args->own_rows_staying,
                                                                 .key = args->args->key,
                                                                 .read_tree_edit_read = &read,
                                                                 .line_u64 = cursor})
                                                           : skeleton_step_tree_copies_selected(&(SkeletonStepCfg){
                                                                 .state = args->state,
                                                                 .own_constraint_picks = args->own_constraint_picks,
                                                                 .own_picks = args->own_picks,
                                                                 .own_play = args->own_play,
                                                                 .own_shape = args->own_shape,
                                                                 .own_tree = args->own_tree,
                                                                 .key = args->args->key,
                                                                 .read_tree_edit_read = &read}));
    }
    if ((line != 0u) && folder && (action == R2D_SKELETON_TREE_DUPLICATE))
    {
        skeleton_step_folder_path_picked(&(SkeletonStepCfg){.state = args->state,
                                                            .own_picked = args->own_picked,
                                                            .own_picks = args->own_picks,
                                                            .own_shape = args->own_shape,
                                                            .own_tree = args->own_tree,
                                                            .records = records,
                                                            .path = read.folder_made});
    }
    if (read.names != NULL)
    {
        g_platform_guard->buf_release(read.names, g_skeleton_owner);
    }
    g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    if (action == R2D_SKELETON_TREE_RENAME)
    {
        skeleton_step_tree_rename_next(&(SkeletonStepCfg){.state = args->state,
                                                          .own_bone_length = args->own_bone_length,
                                                          .own_constraint = args->own_constraint,
                                                          .own_event = args->own_event,
                                                          .own_field = args->own_field,
                                                          .own_physics = args->own_physics,
                                                          .own_picks = args->own_picks,
                                                          .own_sequence = args->own_sequence,
                                                          .own_slider_text = args->own_slider_text,
                                                          .own_slot = args->own_slot,
                                                          .own_split_text = args->own_split_text,
                                                          .own_tint = args->own_tint,
                                                          .own_tree = args->own_tree,
                                                          .own_tree_edit = args->own_tree_edit,
                                                          .key = args->args->key,
                                                          .done = line != 0u});
    }
    else
    {
        skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){
            .state = args->state, .own_field = args->own_field, .own_tree_edit = args->own_tree_edit});
    }
    return line;
}

int skeleton_step_nodes_written(const SkeletonStepCfg *args)
{
    R2dSkeletonChangeNodes read = {.nodes = NULL};
    if (args->lead >= args->own_tree->rows)
    {
        return 0;
    }
    const unsigned int own = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->lead});
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &read.count});
    if (nodes == NULL)
    {
        return 0;
    }
    read.nodes = nodes;
    read.lead = own;
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = args->use, .context = &read, .run = &read.run});
    const int written =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run}) != 0u;
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    if (!written)
    {
        return 0;
    }
    // the lines of the selected keys move with the text
    args->own_key_picks->selections = 0u;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.noded, .node = own);
    if (row < args->own_tree->rows)
    {
        const int held = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
        skeleton_work_cursor_placed(
            &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->own_tree->tree[row].line});
        args->own_picks->pick_cursor =
            held ? ((unsigned long long)args->own_tree->tree[row].line - 1ULL) : args->own_picks->pick_cursor;
    }
    return 1;
}

int skeleton_step_tree_skinned_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->args->at >= args->own_tree->rows) || (args->args->to >= args->own_tree->rows) ||
        (editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count});
    unsigned int *const others = g_platform_guard->temporary_buf_alloc(
        ((size_t)args->own_tree->rows + 1u) * sizeof(unsigned int), g_skeleton_owner);
    int written = 0;
    if ((nodes != NULL) && (others != NULL))
    {
        // a drag of a row that is not in the selection takes that row alone
        const unsigned int own =
            skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
        const int held = EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = nodes, .count = count,
                                    .bytes = sizeof(unsigned int), .name = own) != 0;
        count = held ? count
                     : skeleton_read_link_row_nodes(
                           &(SkeletonReadCfg){.state = args->state, .row = args->args->at, .nodes_out = nodes});
        const unsigned int targets = skeleton_read_link_row_nodes(
            &(SkeletonReadCfg){.state = args->state, .row = args->args->to, .nodes_out = others});
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            for (unsigned int target = 0u; target < targets; target += 1u)
            {
                written = skeleton_act_link_nodes_written(
                              &(SkeletonActCfg){.state = args->state,
                                                .key = args->args->key,
                                                .one = nodes[at],
                                                .other = others[target],
                                                .first = written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN}) ||
                          written;
            }
        }
    }
    if (others != NULL)
    {
        g_platform_guard->buf_release(others, g_skeleton_owner);
    }
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    return written;
}

void skeleton_step_link_picked(const SkeletonStepCfg *args)
{
    const unsigned int kind =
        (args->at < args->own_tree->rows) ? args->own_tree->tree[args->at].kind : REDDO2D_TREE_GROUP;
    const int record = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_CONSTRAINT);
    args->own_picked->link_kind = record ? kind : REDDO2D_TREE_GROUP;
    args->own_picked->link_place = record ? args->own_tree->tree_places[args->at] : REDDO2D_NONE;
    args->own_picked->link_row = record ? args->at : REDDO2D_NONE;
    args->own_picked->link_skin =
        record ? SKELETON_READ_FOUND(r2d_skeleton_tree_find.skin, .at = args->at) : REDDO2D_NONE;
    args->own_picked->link_under = args->own_picked->link_skin != REDDO2D_NONE;
    args->own_picked->link_every = 0;
    for (unsigned int row = 0u; row < args->own_tree->rows; row += 1u)
    {
        args->own_tree->tree[row].picked = 0u;
    }
}

void skeleton_step_link_found(const SkeletonStepCfg *args)
{
    const int same = (args->own_tree->tree[args->at].kind == args->own_picked->link_kind) &&
                     (args->own_tree->tree_places[args->at] == args->own_picked->link_place);
    // the row under a skin and the row of the record keep apart by the skin above them. A pick by the skin icon takes
    // the record under each skin
    const unsigned int skin = SKELETON_READ_FOUND(r2d_skeleton_tree_find.skin, .at = args->at);
    const int found =
        same && (args->own_picked->link_every ? (skin != REDDO2D_NONE) : (skin == args->own_picked->link_skin));
    args->own_tree->tree[args->at].picked = (found && args->own_picked->link_every) ? 1u : 0u;
    args->own_picked->link_row =
        (found && (args->own_picked->link_row == REDDO2D_NONE)) ? args->at : args->own_picked->link_row;
}

unsigned int skeleton_step_skin_row_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->args->at >= args->own_tree->rows) ||
        (args->own_tree->tree[args->args->at].dot != R2D_SKELETON_TREE_DOT_SKIN))
    {
        return 0u;
    }
    skeleton_step_link_picked(&(SkeletonStepCfg){
        .state = args->state, .own_picked = args->own_picked, .own_tree = args->own_tree, .at = args->args->at});
    unsigned long long skins = 0ULL;
    skeleton_text_used(
        &(SkeletonTextCfg){.key = editor->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_link_skins_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, &skins}});
    if (skins == 0ULL)
    {
        return 0u;
    }
    args->own_tree->skins_opened = skins;
    args->own_picked->link_under = 1;
    args->own_picked->link_every = 1;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    return (args->own_picked->link_row < args->own_tree->rows) ? args->own_tree->tree[args->own_picked->link_row].line
                                                               : 0u;
}

void skeleton_step_picks_states(const SkeletonStepCfg *args)
{
    const int held = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int row = 0u; row < args->own_tree->rows; row += 1u)
    {
        unsigned long long bit = 0ULL;
        const unsigned long long *const word =
            held ? skeleton_edit_picks_row(
                       &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .row = row, .bit = &bit})
                 : NULL;
        const int picked = (word != NULL) && ((*word & bit) != 0ULL);
        args->own_tree->tree[row].selected = picked ? 1u : args->own_tree->tree[row].taken;
    }
}

void skeleton_step_row_put(const SkeletonStepCfg *args)
{
    unsigned long long bit = 0ULL;
    unsigned long long *const word = skeleton_edit_picks_row(
        &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .row = args->row, .bit = &bit});
    if (word != NULL)
    {
        *word = args->on ? (*word | bit) : (*word & ~bit);
        return;
    }
    if (!skeleton_read_row_constrains(&(SkeletonReadCfg){.state = args->state, .row = args->row}))
    {
        args->own_tree->tree[args->row].taken = args->on ? 1u : 0u;
        return;
    }
    const unsigned int place = args->own_tree->tree_places[args->row];
    const unsigned long long own = 1ULL << place;
    args->own_constraint_picks->picks =
        args->on ? (args->own_constraint_picks->picks | own) : (args->own_constraint_picks->picks & ~own);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_constraint_picks->names[place],
               .src = args->own_tree->tree[args->row].name, .cap = REDDO2D_CHAIN_BYTES);
}

void skeleton_step_nodes_put(const SkeletonStepCfg *args)
{
    for (unsigned int row = 0u; row < args->own_tree->rows; row += 1u)
    {
        const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row});
        if ((node != REDDO2D_NONE) && EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->nodes,
                                                 .count = args->count, .bytes = sizeof(unsigned int), .name = node))
        {
            skeleton_step_row_put(&(SkeletonStepCfg){.state = args->state,
                                                     .own_constraint_picks = args->own_constraint_picks,
                                                     .own_picks = args->own_picks,
                                                     .own_tree = args->own_tree,
                                                     .row = row,
                                                     .on = args->on});
        }
    }
    skeleton_edit_picks_first_kept(&(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks});
}

void skeleton_step_rows_chosen(const SkeletonStepCfg *args)
{
    if (args->alone)
    {
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
        skeleton_edit_rows_emptied(&(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree});
        args->own_constraint_picks->picks = 0ULL;
    }
    const unsigned int sorted = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = args->nodes_out,
                                           .count = args->count, .owner = g_skeleton_owner);
    skeleton_step_nodes_put(&(SkeletonStepCfg){.state = args->state,
                                               .own_constraint_picks = args->own_constraint_picks,
                                               .own_picks = args->own_picks,
                                               .own_tree = args->own_tree,
                                               .nodes = args->nodes_out,
                                               .count = sorted,
                                               .on = 1});
}

unsigned int skeleton_step_rows_lead_kept(const SkeletonStepCfg *args)
{
    const unsigned int lead = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = args->state});
    if (!skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
        args->own_picks->pick_cursor = skeleton_read_picks_cursor(&(SkeletonReadCfg){.state = args->state});
    }
    const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = lead});
    if (node == REDDO2D_NONE)
    {
        return args->own_tree->rows;
    }
    skeleton_step_nodes_put(&(SkeletonStepCfg){.state = args->state,
                                               .own_constraint_picks = args->own_constraint_picks,
                                               .own_picks = args->own_picks,
                                               .own_tree = args->own_tree,
                                               .nodes = &node,
                                               .count = 1u,
                                               .on = 1});
    return lead;
}

unsigned int skeleton_step_rows_led(const SkeletonStepCfg *args)
{
    skeleton_edit_tree_edit_closed(
        &(SkeletonEditCfg){.state = args->state, .own_field = args->own_field, .own_tree_edit = args->own_tree_edit});
    if (args->next >= args->state->tree->rows)
    {
        return 0u;
    }
    if (args->next != args->lead)
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                     &(R2dSkeletonEditorCfg){.at = args->next, .adds = 1});
    }
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    args->own_picks->pick_cursor = (unsigned long long)args->state->tree->tree[args->next].line - 1ULL;
    return args->state->tree->tree[args->next].line;
}

unsigned int skeleton_step_tree_added_called(const SkeletonStepCfg *args)
{
    const unsigned int node =
        skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const unsigned int lead =
        skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state,
                                                        .own_constraint_picks = args->own_constraint_picks,
                                                        .own_picks = args->own_picks,
                                                        .own_tree = args->own_tree});
    if (node == REDDO2D_NONE)
    {
        return skeleton_step_rows_led(&(SkeletonStepCfg){.state = args->state,
                                                         .own_field = args->own_field,
                                                         .own_picks = args->own_picks,
                                                         .own_tree_edit = args->own_tree_edit,
                                                         .next = lead,
                                                         .lead = lead});
    }
    unsigned long long bit = 0ULL;
    // a bone, an attachment on show and a constraint take the lead as they go in, and a row of another kind does not
    const int leads =
        (skeleton_edit_picks_row(&(SkeletonEditCfg){
             .state = args->state, .own_picks = args->own_picks, .row = args->args->at, .bit = &bit}) != NULL) ||
        skeleton_read_row_constrains(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const int goes = skeleton_edit_row_held(
        &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .row = args->args->at});
    skeleton_step_nodes_put(&(SkeletonStepCfg){.state = args->state,
                                               .own_constraint_picks = args->own_constraint_picks,
                                               .own_picks = args->own_picks,
                                               .own_tree = args->own_tree,
                                               .nodes = &node,
                                               .count = 1u,
                                               .on = !goes});
    const int stays =
        !leads && (lead < args->own_tree->rows) &&
        skeleton_edit_row_held(&(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .row = lead});
    return skeleton_step_rows_led(
        &(SkeletonStepCfg){.state = args->state,
                           .own_field = args->own_field,
                           .own_picks = args->own_picks,
                           .own_tree_edit = args->own_tree_edit,
                           .next = stays ? lead
                                         : (goes ? skeleton_edit_rows_first_held(&(SkeletonEditCfg){
                                                       .state = args->state, .own_picks = args->own_picks})
                                                 : args->args->at),
                           .lead = lead});
}

unsigned int skeleton_step_tree_ranged_called(const SkeletonStepCfg *args)
{
    const unsigned int lead =
        skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state,
                                                        .own_constraint_picks = args->own_constraint_picks,
                                                        .own_picks = args->own_picks,
                                                        .own_tree = args->own_tree});
    unsigned int *const nodes =
        (skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->args->at}) != REDDO2D_NONE)
            ? g_platform_guard->temporary_buf_alloc(((size_t)args->own_tree->seen + 2u) * sizeof(unsigned int),
                                                    g_skeleton_owner)
            : NULL;
    if (nodes == NULL)
    {
        return skeleton_step_rows_led(&(SkeletonStepCfg){.state = args->state,
                                                         .own_field = args->own_field,
                                                         .own_picks = args->own_picks,
                                                         .own_tree_edit = args->own_tree_edit,
                                                         .next = lead,
                                                         .lead = lead});
    }
    // the lead row begins the range, and the row of the press does where nothing leads
    const unsigned int from = (lead < args->own_tree->rows) ? lead : args->args->at;
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_tree_fold.ranged, R2dSkeletonTreeFoldCfg, .rows_read = args->own_tree->tree,
                   .places_read = args->own_tree->tree_places, .count = args->own_tree->rows,
                   .seen_read = args->own_tree->tree_seen, .seen = args->own_tree->seen, .from = from,
                   .at = args->args->at, .nodes_out = nodes);
    skeleton_step_rows_chosen(&(SkeletonStepCfg){.state = args->state,
                                                 .own_constraint_picks = args->own_constraint_picks,
                                                 .own_picks = args->own_picks,
                                                 .own_tree = args->own_tree,
                                                 .nodes_out = nodes,
                                                 .count = count,
                                                 .alone = !args->args->adds});
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return skeleton_step_rows_led(&(SkeletonStepCfg){.state = args->state,
                                                     .own_field = args->own_field,
                                                     .own_picks = args->own_picks,
                                                     .own_tree_edit = args->own_tree_edit,
                                                     .next = from,
                                                     .lead = lead});
}

unsigned int skeleton_step_tree_gathered_called(const SkeletonStepCfg *args)
{
    if ((args->args->at >= args->own_tree->rows) || (args->own_tree->tree[args->args->at].kind != REDDO2D_TREE_FOLDER))
    {
        return 0u;
    }
    unsigned int *const nodes = g_platform_guard->temporary_buf_alloc(
        ((size_t)args->own_tree->rows + 1u) * sizeof(unsigned int), g_skeleton_owner);
    if (nodes == NULL)
    {
        return 0u;
    }
    unsigned int first = args->own_tree->rows;
    const unsigned int count = SKELETON_READ_FOUND(r2d_skeleton_tree_find.gathered, .at = args->args->at,
                                                   .every = args->args->every, .nodes_out = nodes, .first_out = &first);
    unsigned int line = 0u;
    if (count != 0u)
    {
        const unsigned int lead =
            skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state,
                                                            .own_constraint_picks = args->own_constraint_picks,
                                                            .own_picks = args->own_picks,
                                                            .own_tree = args->own_tree});
        skeleton_step_rows_chosen(&(SkeletonStepCfg){.state = args->state,
                                                     .own_constraint_picks = args->own_constraint_picks,
                                                     .own_picks = args->own_picks,
                                                     .own_tree = args->own_tree,
                                                     .nodes_out = nodes,
                                                     .count = count,
                                                     .alone = 1});
        line = skeleton_step_rows_led(&(SkeletonStepCfg){.state = args->state,
                                                         .own_field = args->own_field,
                                                         .own_picks = args->own_picks,
                                                         .own_tree_edit = args->own_tree_edit,
                                                         .next = first,
                                                         .lead = lead});
    }
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return line;
}

unsigned int skeleton_step_tree_linked_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count});
    if (nodes == NULL)
    {
        return 0u;
    }
    unsigned int line = 0u;
    // each node has a row at least, and a node goes in once
    const unsigned int room = args->own_tree->rows;
    unsigned int *const found =
        g_platform_guard->temporary_buf_alloc(((size_t)room + 1u) * sizeof(unsigned int), g_skeleton_owner);
    R2dSkeletonTreeRelated use = {
        .from = nodes, .from_count = count, .type = args->args->at, .nodes = found, .room = room};
    if (found != NULL)
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = editor->key, .use = r2d_skeleton_tree_related.found, .context = &use});
    }
    if (use.count != 0u)
    {
        skeleton_step_rows_chosen(&(SkeletonStepCfg){.state = args->state,
                                                     .own_constraint_picks = args->own_constraint_picks,
                                                     .own_picks = args->own_picks,
                                                     .own_tree = args->own_tree,
                                                     .nodes_out = found,
                                                     .count = use.count,
                                                     .alone = 1});
        // the lead row of the old selection goes out of it
        line = skeleton_step_rows_led(&(SkeletonStepCfg){.state = args->state,
                                                         .own_field = args->own_field,
                                                         .own_picks = args->own_picks,
                                                         .own_tree_edit = args->own_tree_edit,
                                                         .next = skeleton_edit_rows_first_held(&(SkeletonEditCfg){
                                                             .state = args->state, .own_picks = args->own_picks}),
                                                         .lead = args->own_tree->rows});
    }
    if (found != NULL)
    {
        g_platform_guard->buf_release(found, g_skeleton_owner);
    }
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return line;
}

void skeleton_step_tree_deselected_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                 &(R2dSkeletonEditorCfg){.at = args->own_tree->rows});
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){.state = args->state,
                                                          .own_picks = args->own_picks,
                                                          .own_shape = args->own_shape,
                                                          .own_tree = args->own_tree,
                                                          .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    args->own_picked->deselected = 1;
}

void skeleton_step_picks_released(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int boxes = skeleton_read_box_shown(&(SkeletonReadCfg){.state = args->state});
    args->own_picks->bone_boxing = 0;
    // a press with Ctrl on a thing that did not go far is no box
    if (!boxes)
    {
        return;
    }
    if (skeleton_step_paths_boxed(&(SkeletonStepCfg){.state = args->state,
                                                     .own_picks = args->own_picks,
                                                     .own_shape = args->own_shape,
                                                     .own_soft = args->own_soft,
                                                     .box = args->own_picks->bone_box,
                                                     .adds = args->own_picks->box_adds}) ||
        skeleton_work_mesh_boxed(&(SkeletonWorkCfg){.state = args->state,
                                                    .own_mesh_edit = args->own_mesh_edit,
                                                    .box = args->own_picks->bone_box,
                                                    .adds = args->own_picks->box_adds}))
    {
        return;
    }
    if (!args->own_picks->box_adds || !skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
    }
    args->own_picks->pick_cursor = skeleton_read_picks_cursor(&(SkeletonReadCfg){.state = args->state});
    const Reddo2dSelectBox box =
        skeleton_work_box(&(SkeletonWorkCfg){.state = args->state, .drag_read = args->own_picks->bone_box});
    // the bones on show are those of a frame, and a view with no frame shows none
    const unsigned int bones = args->state->viewport->framed ? editor->head.bones : 0u;
    // with the selection of bones off, a box takes none
    const int takes = skeleton_read_option_on(&(SkeletonReadCfg){
        .state = args->state, .kind = R2D_SKELETON_OPTION_BONES, .column = R2D_SKELETON_OPTION_SELECT});
    // the first bone in the box, and whether the cursor is on a selected bone
    unsigned int first = REDDO2D_NONE;
    int stays = 0;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &args->state->viewport->bones[at];
        const int inside = takes && skeleton_read_bone_viewed(&(SkeletonReadCfg){.state = args->state, .bone = at}) &&
                           skeleton_read_bone_selects(&(SkeletonReadCfg){.state = args->state, .bone = at}) &&
                           (bone->x0 >= box.left) && (bone->x0 <= box.right) && (bone->y0 >= box.top) &&
                           (bone->y0 <= box.bottom);
        *skeleton_edit_picks_word(&(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .bone = at}) |=
            (unsigned long long)inside << (at % 64u);
        first = (inside && (first == REDDO2D_NONE)) ? at : first;
        const int lit = (unsigned long long)editor->head.bone_lines[at] == (args->own_picks->pick_cursor + 1ULL);
        const int picked = ((*skeleton_edit_picks_word(
                                 &(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks, .bone = at}) >>
                             (at % 64u)) &
                            1ULL) != 0ULL;
        stays = stays || (lit && picked);
    }
    skeleton_act_items_boxed(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
    unsigned long long line = (first != REDDO2D_NONE) ? (unsigned long long)editor->head.bone_lines[first] : 0ULL;
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        const int picked = ((args->own_picks->slot_picks[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL;
        const unsigned long long own =
            picked ? skeleton_work_slot_line(&(SkeletonWorkCfg){.state = args->state, .slot = slot}) : 0ULL;
        stays = stays || ((own != 0ULL) && (own == (args->own_picks->pick_cursor + 1ULL)));
        line = (line == 0ULL) ? own : line;
    }
    skeleton_edit_picks_first_kept(&(SkeletonEditCfg){.state = args->state, .own_picks = args->own_picks});
    // the row of the cursor leads the selection, and the Inspector shows its properties
    const unsigned long long lead = stays ? (args->own_picks->pick_cursor + 1ULL) : line;
    const unsigned int row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
        .state = args->state,
        .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT),
        .line_u64 = lead});
    if (row < args->state->tree->rows)
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                     &(R2dSkeletonEditorCfg){.at = row, .adds = args->own_picks->box_adds});
    }
    if ((line == 0ULL) || stays)
    {
        return;
    }
    // the lines of a skeleton count from 1, and the lines of the view from 0
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = editor->key, .line_u64 = line});
    args->own_picks->pick_cursor = line - 1ULL;
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = args->state,
                          .own_ghosts = args->own_ghosts,
                          .own_physics = args->own_physics,
                          .own_shape = args->own_shape,
                          .own_wires = args->own_wires,
                          .args = &(R2dSkeletonEditorCfg){.key = editor->key, .line = line}});
}

unsigned long long skeleton_step_rows_selected_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    unsigned long long picks[R2D_SKELETON_PICK_WORDS] = {0ULL};
    R2dSkeletonFootRowCfg rows = skeleton_read_foot_rows(&(SkeletonReadCfg){.state = args->state});
    rows.bits_out = picks;
    const unsigned long long line = r2d_skeleton_foot_row.picked(&rows);
    if (EMBED_CALL(r2d_skeleton_bits.any, R2dSkeletonBitsCfg, .bits_read = picks, .words = R2D_SKELETON_PICK_WORDS))
    {
        skeleton_edit_rows_emptied(&(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree});
        skeleton_act_picks_put(
            &(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks, .picks = picks, .line_u64 = line});
        // the selection keeps the order of the rows on show
        args->own_row_sets->chosen =
            args->own_row_sets->shown[skeleton_read_foot(&(SkeletonReadCfg){.state = args->state})];
    }
    return line;
}

void skeleton_step_skins_changed(const SkeletonStepCfg *args)
{
    args->own_skins->serial += 1ULL;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, NULL);
}

int skeleton_step_lists_pinned_called(const SkeletonStepCfg *args)
{
    const int folder = (args->args->at < args->state->tree->rows) &&
                       (args->state->tree->tree[args->args->at].kind == REDDO2D_TREE_FOLDER) &&
                       (args->state->tree->tree[args->args->at].records == REDDO2D_TREE_SKIN);
    if (!folder && ((args->args->at >= args->state->tree->rows) ||
                    !r2d_skeleton_pins.dotted(&args->state->tree->tree[args->args->at])))
    {
        return 0;
    }
    EMBED_CALL(r2d_skeleton_pins.turned, R2dSkeletonPinsCfg, .pins = &args->own_skins->pins,
               .rows_read = args->state->tree->tree, .places_read = args->state->tree->tree_places,
               .rows = args->state->tree->rows, .row = args->args->at);
    args->own_skins->held = 0u;
    skeleton_step_skins_changed(&(SkeletonStepCfg){.state = args->state, .own_skins = args->own_skins});
    return 1;
}

int skeleton_step_lists_moved_called(const SkeletonStepCfg *args)
{
    if ((args->own_skins->held == 0u) || (args->own_skins->held > args->own_skins->pins.count))
    {
        return 0;
    }
    const unsigned int to =
        (args->args->at < args->own_skins->pins.count) ? args->args->at : (args->own_skins->pins.count - 1u);
    if (to != (args->own_skins->held - 1u))
    {
        EMBED_CALL(r2d_skeleton_pins.moved, R2dSkeletonPinsCfg, .pins = &args->own_skins->pins,
                   .from = args->own_skins->held - 1u, .to = to);
        args->own_skins->held = to + 1u;
        skeleton_step_skins_changed(&(SkeletonStepCfg){.state = args->state, .own_skins = args->own_skins});
    }
    return 1;
}
