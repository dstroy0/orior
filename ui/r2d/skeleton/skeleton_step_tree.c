// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_tree.c: the changes of the panes of the tree
#include "skeleton_step.h"

void skeleton_step_picked_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    // animate mode makes no bone
    const int refused = (args->args->tool == R2D_SKELETON_TOOL_CREATE) && (editor->mode == R2D_SKELETON_EDITOR_ANIMATE);
    const unsigned int tool = refused ? args->owns->tools->tool : args->args->tool;
    const unsigned int before = args->owns->tools->tool;
    args->owns->tools->tool_last = (tool != before) ? before : args->owns->tools->tool_last;
    args->owns->tools->tool = tool;
    args->owns->tools->axes = args->args->axes;
    skeleton_step_weights_tooled(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .from_u32 = before, .to_u32 = tool});
}

unsigned int *skeleton_step_tree_nodes_taken(const SkeletonStepCfg *args)
{
    *args->count_out = 0u;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_followed, EMBED_NULL);
    skeleton_step_picks_states(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_constraint_picks_states(&(SkeletonEditCfg){.state = args->state});
    unsigned int *const nodes = g_platform_guard->temporary_buf_alloc(
        ((embed_word)args->owns->tree->rows + 1u) * EMBED_SIZEOF(unsigned int), g_skeleton_owner);
    if (nodes == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const int several = skeleton_read_tree_rows_among(&(SkeletonReadCfg){.state = args->state});
    unsigned int count = 0u;
    for (unsigned int row = 0u; several && (row < args->owns->tree->rows); row += 1u)
    {
        nodes[count] = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row});
        count += ((args->owns->tree->tree[row].selected != 0u) && (nodes[count] != REDDO2D_NONE)) ? 1u : 0u;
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
    nodes.nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &nodes.count});
    if ((nodes.nodes != EMBED_NULL) && (args->state->row_sets->node != REDDO2D_NONE))
    {
        nodes.nodes[0] = args->state->row_sets->node;
        nodes.count = 1u;
    }
    skeleton_text_used(&(SkeletonTextCfg){.key = args->state->editor->key,
                                          .use = skeleton_text_use,
                                          .context = &(SkeletonTextUse){args->used, args->used_call, &nodes}});
    if (nodes.nodes != EMBED_NULL)
    {
        g_platform_guard->buf_release(nodes.nodes, g_skeleton_owner);
    }
}

int skeleton_step_row_sets_moved(const SkeletonStepCfg *args)
{
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &count});
    if (nodes == EMBED_NULL)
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
                                                  .count = count, .bytes = EMBED_SIZEOF(unsigned int), .name = cursor);
    int moved = 0;
    if ((count != 0u) || ((drawn | cleared) != 0u))
    {
        // the cell of the nodes has room for each row and one more, and no node has the kind 0 of this word
        nodes[count] = drawn | cleared;
        unsigned char digest[BLAKE3_BYTES];
        blake3(nodes, ((embed_word)count + 1u) * EMBED_SIZEOF(unsigned int), digest);
        moved = EMBED_CALL(memor.cmp, MemoriaCfg, .src = digest, .other = args->owns->row_sets->seen,
                           .bytes = EMBED_SIZEOF(digest)) != 0;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->row_sets->seen, .src = digest,
                   .bytes = EMBED_SIZEOF(digest));
    }
    const int passed = !moved && (cursor != REDDO2D_NONE) && (cursor != args->owns->row_sets->cursor);
    const unsigned int node = passed ? (among ? REDDO2D_NONE : cursor) : args->owns->row_sets->node;
    const int other = !moved && (node != args->owns->row_sets->node);
    args->owns->row_sets->node = moved ? REDDO2D_NONE : node;
    args->owns->row_sets->cursor = (cursor != REDDO2D_NONE) ? cursor : args->owns->row_sets->cursor;
    moved = moved || other;
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return moved;
}

int skeleton_step_tree_edit_begun(const SkeletonStepCfg *args)
{
    skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    // Rename asks for a folder once, and not for each of its records
    if (skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state}) &&
        (args->action == R2D_SKELETON_TREE_RENAME) && (args->at != 0u))
    {
        return 0;
    }
    args->owns->tree_edit->at = args->at;
    R2dSkeletonTreeEditRead read =
        skeleton_work_tree_edit_read_begun(&(SkeletonWorkCfg){.state = args->state, .action_u32 = args->action});
    read.nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &read.count});
    if (read.nodes == EMBED_NULL)
    {
        return 0;
    }
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key, .use = r2d_skeleton_tree_edit_opened, .context = &read, .run = &read.run, .lined = 1});
    g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    if (skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state}))
    {
        // a folder shows its path. The folders of the skins take a copy with no option (folder_skins_copied)
        const R2dSkeletonTreeRow *const folder = &args->owns->tree->tree[args->state->picked->folder_row];
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read.title, .src = folder->name, .cap = REDDO2D_CHAIN_BYTES);
        const int skins = (args->action == R2D_SKELETON_TREE_DUPLICATE) && (folder->records == REDDO2D_TREE_SKIN);
        read.ready = read.ready || skins;
        read.offers = (skins || (args->action == R2D_SKELETON_TREE_RENAME)) ? 0u : read.offers;
        read.note[0] = skins ? '\0' : read.note[0];
    }
    args->owns->tree_edit->action = read.ready ? args->action : R2D_SKELETON_TREE_NONE;
    if (read.ready)
    {
        args->owns->tree_edit->offers = read.offers;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->tree_edit->name, .src = read.title,
                   .bytes = EMBED_SIZEOF(args->owns->tree_edit->name));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->tree_edit->note, .src = read.note,
                   .bytes = EMBED_SIZEOF(args->owns->tree_edit->note));
    }
    if (read.ready && (args->action == R2D_SKELETON_TREE_RENAME))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->owns->tree_edit->typed, .src = args->owns->tree_edit->name,
                   .bytes = EMBED_SIZEOF(args->owns->tree_edit->typed));
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = args->state,
                               .owns = args->owns,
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
    if ((action == R2D_SKELETON_TREE_DUPLICATE) && (args->owns->picked->skin_row != REDDO2D_NONE))
    {
        skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        return skeleton_edit_duplicate_opened_called(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .args = args->args});
    }
    args->owns->picked->duplicate_open = 0;
    return skeleton_step_tree_edit_begun(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .key = args->args->key, .action = action, .at = 0u});
}

void skeleton_step_tree_turned_called(const SkeletonStepCfg *args)
{
    if ((args->owns->tree_edit->action == R2D_SKELETON_TREE_NONE) || (args->args->at >= R2D_SKELETON_TREE_OPTIONS))
    {
        return;
    }
    args->owns->tree_edit->options ^= r2d_skeleton_tree_edit_option(args->args->at) & args->owns->tree_edit->offers;
    R2dSkeletonTreeEditRead read = skeleton_work_tree_edit_read_begun(
        &(SkeletonWorkCfg){.state = args->state, .action_u32 = args->owns->tree_edit->action});
    read.nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &read.count});
    if (read.nodes != EMBED_NULL)
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = args->args->key, .use = r2d_skeleton_tree_edit_offered, .context = &read});
        args->owns->tree_edit->offers = read.offers;
        g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    }
    if (args->owns->tree_edit->action == R2D_SKELETON_TREE_RENAME)
    {
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = args->state,
                               .owns = args->owns,
                               .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_RENAME}});
    }
}

void skeleton_step_tree_names_read(const SkeletonStepCfg *args)
{
    const R2dSkeletonTreeEditRead *const read = (const R2dSkeletonTreeEditRead *)args->context;
    if (args->owns->picked->event_picked < args->skeleton->count.events)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->picked->event_name,
                   .src = args->skeleton->events[args->owns->picked->event_picked].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    if (args->owns->picked->constraint_picked < args->skeleton->count.constraints)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->picked->constraint_name,
                   .src = args->skeleton->constraints[args->owns->picked->constraint_picked].name,
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    for (unsigned int at = 0u; at < args->skeleton->count.constraints; at += 1u)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->constraint_picks->names[at],
                   .src = args->skeleton->constraints[at].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    const unsigned int skin = (args->owns->picked->skin_row < args->state->tree->rows)
                                  ? args->state->tree->tree_places[args->owns->picked->skin_row]
                                  : REDDO2D_NONE;
    if (skin < args->skeleton->count.skins)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->picked->skin_picked,
                   .src = args->skeleton->skins[skin].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    // the active animation keeps its frames under its new name
    if ((REDDO2D_SKELETON_KIND(read->nodes[0]) == REDDO2D_SKELETON_ANIMATION) &&
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
            .state = args->state, .one_read = args->owns->play->span.name, .other_read = args->state->tree_edit->name}))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->play->span.name,
                   .src = args->state->tree_edit->typed, .cap = REDDO2D_CHAIN_BYTES);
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
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){.state = args->state,
                                                          .one_read = args->owns->play->span.name,
                                                          .other_read = args->state->tree_edit->name}) &&
        (args->owns->play->span.frames != 0u))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->play->span.name,
                   .src = args->read_tree_edit_read->names[0], .cap = REDDO2D_CHAIN_BYTES);
    }
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                          .use = r2d_skeleton_tree_edit_copied,
                                          .context = args->read_tree_edit_read,
                                          .run = &args->read_tree_edit_read->run,
                                          .lined = 1});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    const unsigned int row = SKELETON_READ_FOUND(
        r2d_skeleton_tree_find.noded,
        .node = (args->read_tree_edit_read->kind != 0u)
                    ? REDDO2D_SKELETON_PLACE(args->read_tree_edit_read->kind, args->read_tree_edit_read->place)
                    : REDDO2D_NONE);
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked, &(R2dSkeletonEditorCfg){.at = row});
    const unsigned int line = (row < args->owns->tree->rows) ? args->owns->tree->tree[row].line : 1u;
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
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
            &(SkeletonActCfg){.state = args->state, .owns = args->owns, .picks = none, .line_u64 = line});
        skeleton_step_nodes_put(&(SkeletonStepCfg){.state = args->state,
                                                   .owns = args->owns,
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
                                              .run = &args->read_tree_edit_read->run,
                                              .lined = 1});
    }
    skeleton_step_tree_deselected_called(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->read_tree_edit_read->run.line});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    return args->read_tree_edit_read->run.line;
}

unsigned int skeleton_step_tree_names_followed(const SkeletonStepCfg *args)
{
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_step_tree_names_read_used,
                                                         &(SkeletonStepCfg){.state = args->state, .owns = args->owns},
                                                         args->read_tree_edit_read},
                           .run = &args->read_tree_edit_read->run,
                           .lined = 1});
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){
        .state = args->state, .key = args->key, .line_u64 = (args->line_u64 != 0ULL) ? args->line_u64 : 1ULL});
    // a new name changes the identity of its row, and each row keeps its state at its place
    (*args->owns->rows_staying) = args->state->tree->rows;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    (*args->owns->rows_staying) = 0u;
    // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
    return (args->line_u64 != 0ULL) ? (unsigned int)args->line_u64 : 1u;
}

void skeleton_step_tree_rename_next(const SkeletonStepCfg *args)
{
    if (!args->done)
    {
        skeleton_step_field_opened_called(
            &(SkeletonStepCfg){.state = args->state,
                               .owns = args->owns,
                               .args = &(R2dSkeletonEditorCfg){.at = R2D_SKELETON_FIELD_RENAME}});
        return;
    }
    (void)skeleton_step_tree_edit_begun(&(SkeletonStepCfg){.state = args->state,
                                                           .owns = args->owns,
                                                           .key = args->key,
                                                           .action = R2D_SKELETON_TREE_RENAME,
                                                           .at = args->owns->tree_edit->at + 1u});
}

int skeleton_step_tree_foldered_called(const SkeletonStepCfg *args)
{
    if (!skeleton_call_folder_offered(&(SkeletonCallCfg){.state = args->state}))
    {
        return 0;
    }
    const unsigned int row = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = args->state});
    const unsigned int kind = args->owns->tree->tree[row].kind;
    // the folders of the slots stand under Draw Order, and with the setting on under the bones too
    const int slotted =
        (kind == REDDO2D_TREE_SLOT) &&
        !skeleton_read_setting_on(&(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SLOT_FOLDERS});
    const unsigned int records = slotted ? REDDO2D_TREE_DRAWN : kind;
    R2dSkeletonFolderRead read = {.lead =
                                      skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row}),
                                  .grows = 1,
                                  .to = ""};
    if (!skeleton_step_folder_written(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .key = args->args->key, .read_folder_read = &read}))
    {
        return 0;
    }
    skeleton_step_folder_path_picked(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .records = records, .path = read.path_out});
    (void)skeleton_step_tree_edit_begun(&(SkeletonStepCfg){.state = args->state,
                                                           .owns = args->owns,
                                                           .key = args->args->key,
                                                           .action = R2D_SKELETON_TREE_RENAME,
                                                           .at = 0u});
    return 1;
}

int skeleton_step_tree_dropped_called(const SkeletonStepCfg *args)
{
    if ((args->args->at >= args->owns->tree->rows) || (args->args->to >= args->owns->tree->rows))
    {
        return 0;
    }
    const R2dSkeletonTreeRow *const from = &args->owns->tree->tree[args->args->at];
    const R2dSkeletonTreeRow *const over = &args->owns->tree->tree[args->args->to];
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
    R2dSkeletonFolderRead read = {.from = folder ? path : EMBED_NULL,
                                  .strip =
                                      EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = from->name),
                                  .to = to};
    if (!skeleton_step_folder_written(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .key = args->args->key, .read_folder_read = &read}))
    {
        return 0;
    }
    if (folder)
    {
        skeleton_step_folder_path_picked(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .records = records, .path = read.path_out});
    }
    return 1;
}

// The attachments that Keep current attachment keeps, each moved into the skin `default` in the step of undo of the
// Delete. `line` is the line of the Delete, 0 for none. The answer is that line, or the line of the first move
static unsigned int step_tree_kept_moved(const SkeletonStepCfg *args, const R2dSkeletonTreeEditRead *read,
                                         const char *key, unsigned int line)
{
    unsigned int first = line;
    int skins = 0;
    for (unsigned int node = 0u; node < read->count; node += skins ? 0u : 1u)
    {
        const int again = skins;
        skins = 0;
        if (read->names[2u * node][0] == '\0')
        {
            continue;
        }
        R2dSkeletonTreeKept kept = {
            .run = {.owner = g_skeleton_owner, .drag = (first != 0u) ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN},
            .slot = read->names[2u * node],
            .name = read->names[(2u * node) + 1u],
            .skin = read->skin};
        skeleton_text_used(&(SkeletonTextCfg){
            .key = key, .use = r2d_skeleton_tree_edit_kept, .context = &kept, .run = &kept.run, .lined = 1});
        const unsigned int moved =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = key, .run = &kept.run});
        first = (first != 0u) ? first : moved;
        // the node goes again after the skin that its first run made, one time
        skins = !again && kept.skins && (moved != 0u);
    }
    return first;
}

unsigned int skeleton_step_tree_put_called(const SkeletonStepCfg *args)
{
    const unsigned int action = args->owns->tree_edit->action;
    // a name that stays is no change
    if ((action == R2D_SKELETON_TREE_RENAME) &&
        skeleton_work_tree_names_equal(&(SkeletonWorkCfg){
            .state = args->state, .one_read = args->owns->tree_edit->typed, .other_read = args->owns->tree_edit->name}))
    {
        skeleton_step_tree_rename_next(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key, .done = 1});
        return 0u;
    }
    const int folder = skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state});
    if (folder && (action == R2D_SKELETON_TREE_RENAME))
    {
        const int renamed = skeleton_step_folder_renamed(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key});
        skeleton_step_tree_rename_next(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key, .done = renamed});
        // the cursor of the text stays on its line, and a line of a text fits an unsigned int
        return renamed ? (unsigned int)skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state}) : 0u;
    }
    const unsigned int records = folder ? args->owns->tree->tree[args->owns->picked->folder_row].records : 0u;
    if (folder && (action == R2D_SKELETON_TREE_DUPLICATE) && (records == REDDO2D_TREE_SKIN))
    {
        const unsigned int copied = skeleton_step_folder_skins_copied(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key});
        skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        return copied;
    }
    char path[REDDO2D_CHAIN_BYTES] = "";
    if (folder)
    {
        skeleton_read_folder_path(
            &(SkeletonReadCfg){.state = args->state, .row = args->owns->picked->folder_row, .path_out = path});
    }
    R2dSkeletonTreeEditRead read =
        skeleton_work_tree_edit_read_begun(&(SkeletonWorkCfg){.state = args->state, .action_u32 = action});
    read.folder = folder ? path : EMBED_NULL;
    read.nodes = (action != R2D_SKELETON_TREE_NONE)
                     ? skeleton_step_tree_nodes_taken(
                           &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &read.count})
                     : EMBED_NULL;
    if (read.nodes == EMBED_NULL)
    {
        return 0u;
    }
    const unsigned long long cursor = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    if (action == R2D_SKELETON_TREE_DUPLICATE)
    {
        read.names = g_platform_guard->temporary_buf_alloc(((embed_word)read.count + 1u) * REDDO2D_CHAIN_BYTES,
                                                           g_skeleton_owner);
    }
    if ((action == R2D_SKELETON_TREE_DELETE) && ((read.options & read.offers & REDDO2D_DELETE_KEEP) != 0u))
    {
        // two rows for each node
        read.names = g_platform_guard->temporary_buf_alloc(((2u * (embed_word)read.count) + 1u) * REDDO2D_CHAIN_BYTES,
                                                           g_skeleton_owner);
    }
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key, .use = r2d_skeleton_tree_edit_put, .context = &read, .run = &read.run, .lined = 1});
    unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    line = ((action == R2D_SKELETON_TREE_DELETE) && (read.names != EMBED_NULL))
               ? step_tree_kept_moved(args, &read, args->args->key, line)
               : line;
    if ((line != 0u) && (read.gone_keys != 0u))
    {
        skeleton_call_toasted(&(SkeletonCallCfg){.state = args->state,
                                                 .owns = args->owns,
                                                 .toast = &(R2dSkeletonToast){.action = "Delete",
                                                                              .things = {"Attachment keys", EMBED_NULL},
                                                                              .counts = {read.gone_keys, 0u}}});
    }
    if (line != 0u)
    {
        line =
            (action == R2D_SKELETON_TREE_DELETE)
                ? skeleton_step_tree_selection_cleared(&(SkeletonStepCfg){
                      .state = args->state, .owns = args->owns, .key = args->args->key, .read_tree_edit_read = &read})
                : ((action == R2D_SKELETON_TREE_RENAME)
                       ? skeleton_step_tree_names_followed(&(SkeletonStepCfg){.state = args->state,
                                                                              .owns = args->owns,
                                                                              .key = args->args->key,
                                                                              .read_tree_edit_read = &read,
                                                                              .line_u64 = cursor})
                       : skeleton_step_tree_copies_selected(&(SkeletonStepCfg){.state = args->state,
                                                                               .owns = args->owns,
                                                                               .key = args->args->key,
                                                                               .read_tree_edit_read = &read}));
    }
    if ((line != 0u) && folder && (action == R2D_SKELETON_TREE_DUPLICATE))
    {
        skeleton_step_folder_path_picked(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .records = records, .path = read.folder_made});
    }
    if (read.names != EMBED_NULL)
    {
        g_platform_guard->buf_release(read.names, g_skeleton_owner);
    }
    g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    if (action == R2D_SKELETON_TREE_RENAME)
    {
        skeleton_step_tree_rename_next(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->args->key, .done = line != 0u});
    }
    else
    {
        skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    }
    return line;
}

int skeleton_step_nodes_written(const SkeletonStepCfg *args)
{
    R2dSkeletonChangeNodes read = {.nodes = EMBED_NULL};
    if (args->lead >= args->owns->tree->rows)
    {
        return 0;
    }
    const unsigned int own = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->lead});
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &read.count});
    if (nodes == EMBED_NULL)
    {
        return 0;
    }
    read.nodes = nodes;
    read.lead = own;
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key, .use = args->use, .context = &read, .run = &read.run, .lined = 1});
    const int written =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run}) != 0u;
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    if (!written)
    {
        return 0;
    }
    // the lines of the selected keys move with the text
    args->owns->key_picks->selections = 0u;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.noded, .node = own);
    if (row < args->owns->tree->rows)
    {
        const int held = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
        skeleton_work_cursor_placed(
            &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->owns->tree->tree[row].line});
        args->owns->picks->pick_cursor =
            held ? ((unsigned long long)args->owns->tree->tree[row].line - 1ULL) : args->owns->picks->pick_cursor;
    }
    return 1;
}

int skeleton_step_tree_skinned_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->args->at >= args->owns->tree->rows) || (args->args->to >= args->owns->tree->rows) ||
        (editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &count});
    unsigned int *const others = g_platform_guard->temporary_buf_alloc(
        ((embed_word)args->owns->tree->rows + 1u) * EMBED_SIZEOF(unsigned int), g_skeleton_owner);
    int written = 0;
    if ((nodes != EMBED_NULL) && (others != EMBED_NULL))
    {
        // a drag of a row that is not in the selection takes that row alone
        const unsigned int own =
            skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
        const int held = EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = nodes, .count = count,
                                    .bytes = EMBED_SIZEOF(unsigned int), .name = own) != 0;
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
                                                .first = written ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN}) ||
                          written;
            }
        }
    }
    if (others != EMBED_NULL)
    {
        g_platform_guard->buf_release(others, g_skeleton_owner);
    }
    if (nodes != EMBED_NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    return written;
}

void skeleton_step_link_picked(const SkeletonStepCfg *args)
{
    const unsigned int kind =
        (args->at < args->owns->tree->rows) ? args->owns->tree->tree[args->at].kind : REDDO2D_TREE_GROUP;
    const int record = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_CONSTRAINT);
    args->owns->picked->link_kind = record ? kind : REDDO2D_TREE_GROUP;
    args->owns->picked->link_place = record ? args->owns->tree->tree_places[args->at] : REDDO2D_NONE;
    args->owns->picked->link_row = record ? args->at : REDDO2D_NONE;
    args->owns->picked->link_skin =
        record ? SKELETON_READ_FOUND(r2d_skeleton_tree_find.skin, .at = args->at) : REDDO2D_NONE;
    args->owns->picked->link_under = args->owns->picked->link_skin != REDDO2D_NONE;
    args->owns->picked->link_every = 0;
    for (unsigned int row = 0u; row < args->owns->tree->rows; row += 1u)
    {
        args->owns->tree->tree[row].picked = 0u;
    }
}

void skeleton_step_link_found(const SkeletonStepCfg *args)
{
    const int same = (args->owns->tree->tree[args->at].kind == args->owns->picked->link_kind) &&
                     (args->owns->tree->tree_places[args->at] == args->owns->picked->link_place);
    // the row under a skin and the row of the record keep apart by the skin above them. A pick by the skin icon takes
    // the record under each skin
    const unsigned int skin = SKELETON_READ_FOUND(r2d_skeleton_tree_find.skin, .at = args->at);
    const int found =
        same && (args->owns->picked->link_every ? (skin != REDDO2D_NONE) : (skin == args->owns->picked->link_skin));
    args->owns->tree->tree[args->at].picked = (found && args->owns->picked->link_every) ? 1u : 0u;
    args->owns->picked->link_row =
        (found && (args->owns->picked->link_row == REDDO2D_NONE)) ? args->at : args->owns->picked->link_row;
}

unsigned int skeleton_step_skin_row_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->args->at >= args->owns->tree->rows) ||
        (args->owns->tree->tree[args->args->at].dot != R2D_SKELETON_TREE_DOT_SKIN))
    {
        return 0u;
    }
    skeleton_step_link_picked(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .at = args->args->at});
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
    args->owns->tree->skins_opened = skins;
    args->owns->picked->link_under = 1;
    args->owns->picked->link_every = 1;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    return (args->owns->picked->link_row < args->owns->tree->rows)
               ? args->owns->tree->tree[args->owns->picked->link_row].line
               : 0u;
}

void skeleton_step_picks_states(const SkeletonStepCfg *args)
{
    const int held = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int row = 0u; row < args->owns->tree->rows; row += 1u)
    {
        unsigned long long bit = 0ULL;
        const unsigned long long *const word =
            held ? skeleton_edit_picks_row(
                       &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = row, .bit = &bit})
                 : EMBED_NULL;
        const int picked = (word != EMBED_NULL) && ((*word & bit) != 0ULL);
        args->owns->tree->tree[row].selected = picked ? 1u : args->owns->tree->tree[row].taken;
    }
}

void skeleton_step_row_put(const SkeletonStepCfg *args)
{
    unsigned long long bit = 0ULL;
    unsigned long long *const word = skeleton_edit_picks_row(
        &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = args->row, .bit = &bit});
    if (word != EMBED_NULL)
    {
        *word = args->on ? (*word | bit) : (*word & ~bit);
        return;
    }
    if (!skeleton_read_row_constrains(&(SkeletonReadCfg){.state = args->state, .row = args->row}))
    {
        args->owns->tree->tree[args->row].taken = args->on ? 1u : 0u;
        return;
    }
    const unsigned int place = args->owns->tree->tree_places[args->row];
    const unsigned long long own = 1ULL << place;
    args->owns->constraint_picks->picks =
        args->on ? (args->owns->constraint_picks->picks | own) : (args->owns->constraint_picks->picks & ~own);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->constraint_picks->names[place],
               .src = args->owns->tree->tree[args->row].name, .cap = REDDO2D_CHAIN_BYTES);
}

void skeleton_step_nodes_put(const SkeletonStepCfg *args)
{
    for (unsigned int row = 0u; row < args->owns->tree->rows; row += 1u)
    {
        const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = row});
        if ((node != REDDO2D_NONE) &&
            EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->nodes, .count = args->count,
                       .bytes = EMBED_SIZEOF(unsigned int), .name = node))
        {
            skeleton_step_row_put(
                &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .row = row, .on = args->on});
        }
    }
    skeleton_edit_picks_first_kept(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
}

void skeleton_step_rows_chosen(const SkeletonStepCfg *args)
{
    if (args->alone)
    {
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
        skeleton_edit_rows_emptied(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        args->owns->constraint_picks->picks = 0ULL;
    }
    const unsigned int sorted = EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = args->nodes_out,
                                           .count = args->count, .owner = g_skeleton_owner);
    skeleton_step_nodes_put(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .nodes = args->nodes_out, .count = sorted, .on = 1});
}

unsigned int skeleton_step_rows_lead_kept(const SkeletonStepCfg *args)
{
    const unsigned int lead = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = args->state});
    if (!skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
        args->owns->picks->pick_cursor = skeleton_read_picks_cursor(&(SkeletonReadCfg){.state = args->state});
    }
    const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = lead});
    if (node == REDDO2D_NONE)
    {
        return args->owns->tree->rows;
    }
    skeleton_step_nodes_put(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .nodes = &node, .count = 1u, .on = 1});
    return lead;
}

unsigned int skeleton_step_rows_led(const SkeletonStepCfg *args)
{
    skeleton_edit_tree_edit_closed(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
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
    args->owns->picks->pick_cursor = (unsigned long long)args->state->tree->tree[args->next].line - 1ULL;
    return args->state->tree->tree[args->next].line;
}

unsigned int skeleton_step_tree_added_called(const SkeletonStepCfg *args)
{
    const unsigned int node =
        skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const unsigned int lead =
        skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    if (node == REDDO2D_NONE)
    {
        return skeleton_step_rows_led(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .next = lead, .lead = lead});
    }
    unsigned long long bit = 0ULL;
    // a bone, an attachment on show and a constraint take the lead as they go in, and a row of another kind does not
    const int leads =
        (skeleton_edit_picks_row(&(SkeletonEditCfg){
             .state = args->state, .owns = args->owns, .row = args->args->at, .bit = &bit}) != EMBED_NULL) ||
        skeleton_read_row_constrains(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const int goes =
        skeleton_edit_row_held(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = args->args->at});
    skeleton_step_nodes_put(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .nodes = &node, .count = 1u, .on = !goes});
    const int stays = !leads && (lead < args->owns->tree->rows) &&
                      skeleton_edit_row_held(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = lead});
    return skeleton_step_rows_led(&(SkeletonStepCfg){
        .state = args->state,
        .owns = args->owns,
        .next =
            stays ? lead
                  : (goes ? skeleton_edit_rows_first_held(&(SkeletonEditCfg){.state = args->state, .owns = args->owns})
                          : args->args->at),
        .lead = lead});
}

unsigned int skeleton_step_tree_ranged_called(const SkeletonStepCfg *args)
{
    const unsigned int lead =
        skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    unsigned int *const nodes =
        (skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = args->args->at}) != REDDO2D_NONE)
            ? g_platform_guard->temporary_buf_alloc(
                  ((embed_word)args->owns->tree->seen + 2u) * EMBED_SIZEOF(unsigned int), g_skeleton_owner)
            : EMBED_NULL;
    if (nodes == EMBED_NULL)
    {
        return skeleton_step_rows_led(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .next = lead, .lead = lead});
    }
    // the lead row begins the range, and the row of the press does where nothing leads
    const unsigned int from = (lead < args->owns->tree->rows) ? lead : args->args->at;
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_tree_fold.ranged, R2dSkeletonTreeFoldCfg, .rows_read = args->owns->tree->tree,
                   .places_read = args->owns->tree->tree_places, .count = args->owns->tree->rows,
                   .seen_read = args->owns->tree->tree_seen, .seen = args->owns->tree->seen, .from = from,
                   .at = args->args->at, .nodes_out = nodes);
    skeleton_step_rows_chosen(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .nodes_out = nodes, .count = count, .alone = !args->args->adds});
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return skeleton_step_rows_led(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .next = from, .lead = lead});
}

unsigned int skeleton_step_tree_gathered_called(const SkeletonStepCfg *args)
{
    if ((args->args->at >= args->owns->tree->rows) ||
        (args->owns->tree->tree[args->args->at].kind != REDDO2D_TREE_FOLDER))
    {
        return 0u;
    }
    unsigned int *const nodes = g_platform_guard->temporary_buf_alloc(
        ((embed_word)args->owns->tree->rows + 1u) * EMBED_SIZEOF(unsigned int), g_skeleton_owner);
    if (nodes == EMBED_NULL)
    {
        return 0u;
    }
    unsigned int first = args->owns->tree->rows;
    const unsigned int count = SKELETON_READ_FOUND(r2d_skeleton_tree_find.gathered, .at = args->args->at,
                                                   .every = args->args->every, .nodes_out = nodes, .first_out = &first);
    unsigned int line = 0u;
    if (count != 0u)
    {
        const unsigned int lead =
            skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
        skeleton_step_rows_chosen(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .nodes_out = nodes, .count = count, .alone = 1});
        line = skeleton_step_rows_led(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .next = first, .lead = lead});
    }
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return line;
}

unsigned int skeleton_step_tree_linked_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &count});
    if (nodes == EMBED_NULL)
    {
        return 0u;
    }
    unsigned int line = 0u;
    // each node has a row at least, and a node goes in once
    const unsigned int room = args->owns->tree->rows;
    unsigned int *const found =
        g_platform_guard->temporary_buf_alloc(((embed_word)room + 1u) * EMBED_SIZEOF(unsigned int), g_skeleton_owner);
    R2dSkeletonTreeRelated use = {
        .from = nodes, .from_count = count, .type = args->args->at, .nodes = found, .room = room};
    if (found != EMBED_NULL)
    {
        skeleton_text_used(
            &(SkeletonTextCfg){.key = editor->key, .use = r2d_skeleton_tree_related.found, .context = &use});
    }
    if (use.count != 0u)
    {
        skeleton_step_rows_chosen(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .nodes_out = found, .count = use.count, .alone = 1});
        // the lead row of the old selection goes out of it
        line = skeleton_step_rows_led(&(SkeletonStepCfg){
            .state = args->state,
            .owns = args->owns,
            .next = skeleton_edit_rows_first_held(&(SkeletonEditCfg){.state = args->state, .owns = args->owns}),
            .lead = args->owns->tree->rows});
    }
    if (found != EMBED_NULL)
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
                 &(R2dSkeletonEditorCfg){.at = args->owns->tree->rows});
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
    args->owns->picked->deselected = 1;
}

void skeleton_step_picks_released(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int boxes = skeleton_read_box_shown(&(SkeletonReadCfg){.state = args->state});
    args->owns->picks->bone_boxing = 0;
    // a press with Ctrl on a thing that did not go far is no box
    if (!boxes)
    {
        return;
    }
    if (skeleton_step_paths_boxed(&(SkeletonStepCfg){.state = args->state,
                                                     .owns = args->owns,
                                                     .box = args->owns->picks->bone_box,
                                                     .adds = args->owns->picks->box_adds}) ||
        skeleton_work_mesh_boxed(&(SkeletonWorkCfg){.state = args->state,
                                                    .owns = args->owns,
                                                    .box = args->owns->picks->bone_box,
                                                    .adds = args->owns->picks->box_adds}))
    {
        return;
    }
    if (!args->owns->picks->box_adds || !skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}))
    {
        skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    }
    args->owns->picks->pick_cursor = skeleton_read_picks_cursor(&(SkeletonReadCfg){.state = args->state});
    const Reddo2dSelectBox box =
        skeleton_work_box(&(SkeletonWorkCfg){.state = args->state, .drag_read = args->owns->picks->bone_box});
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
        *skeleton_edit_picks_word(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = at}) |=
            (unsigned long long)inside << (at % 64u);
        first = (inside && (first == REDDO2D_NONE)) ? at : first;
        const int lit = (unsigned long long)editor->head.bone_lines[at] == (args->owns->picks->pick_cursor + 1ULL);
        const int picked =
            ((*skeleton_edit_picks_word(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .bone = at}) >>
              (at % 64u)) &
             1ULL) != 0ULL;
        stays = stays || (lit && picked);
    }
    skeleton_act_items_boxed(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    unsigned long long line = (first != REDDO2D_NONE) ? (unsigned long long)editor->head.bone_lines[first] : 0ULL;
    for (unsigned int slot = 0u; slot < REDDO2D_SLOTS; slot += 1u)
    {
        const int picked = ((args->owns->picks->slot_picks[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL;
        const unsigned long long own =
            picked ? skeleton_work_slot_line(&(SkeletonWorkCfg){.state = args->state, .slot = slot}) : 0ULL;
        stays = stays || ((own != 0ULL) && (own == (args->owns->picks->pick_cursor + 1ULL)));
        line = (line == 0ULL) ? own : line;
    }
    skeleton_edit_picks_first_kept(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    // the row of the cursor leads the selection, and the Inspector shows its properties
    const unsigned long long lead = stays ? (args->owns->picks->pick_cursor + 1ULL) : line;
    const unsigned int row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
        .state = args->state,
        .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_BONE) | R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT),
        .line_u64 = lead});
    if (row < args->state->tree->rows)
    {
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                     &(R2dSkeletonEditorCfg){.at = row, .adds = args->owns->picks->box_adds});
    }
    if ((line == 0ULL) || stays)
    {
        return;
    }
    // the lines of a skeleton count from 1, and the lines of the view from 0
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = editor->key, .line_u64 = line});
    args->owns->picks->pick_cursor = line - 1ULL;
    skeleton_act_vertices_shaped_called(&(SkeletonActCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = editor->key, .line = line}});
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
        skeleton_edit_rows_emptied(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        skeleton_act_picks_put(
            &(SkeletonActCfg){.state = args->state, .owns = args->owns, .picks = picks, .line_u64 = line});
        // the selection keeps the order of the rows on show
        args->owns->row_sets->chosen =
            args->owns->row_sets->shown[skeleton_read_foot(&(SkeletonReadCfg){.state = args->state})];
    }
    return line;
}

void skeleton_step_skins_changed(const SkeletonStepCfg *args)
{
    args->owns->skins->serial += 1ULL;
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->frame_read, EMBED_NULL);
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
    EMBED_CALL(r2d_skeleton_pins.turned, R2dSkeletonPinsCfg, .pins = &args->owns->skins->pins,
               .rows_read = args->state->tree->tree, .places_read = args->state->tree->tree_places,
               .rows = args->state->tree->rows, .row = args->args->at);
    args->owns->skins->held = 0u;
    skeleton_step_skins_changed(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    return 1;
}

int skeleton_step_lists_moved_called(const SkeletonStepCfg *args)
{
    if ((args->owns->skins->held == 0u) || (args->owns->skins->held > args->owns->skins->pins.count))
    {
        return 0;
    }
    const unsigned int to =
        (args->args->at < args->owns->skins->pins.count) ? args->args->at : (args->owns->skins->pins.count - 1u);
    if (to != (args->owns->skins->held - 1u))
    {
        EMBED_CALL(r2d_skeleton_pins.moved, R2dSkeletonPinsCfg, .pins = &args->owns->skins->pins,
                   .from = args->owns->skins->held - 1u, .to = to);
        args->owns->skins->held = to + 1u;
        skeleton_step_skins_changed(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    }
    return 1;
}
