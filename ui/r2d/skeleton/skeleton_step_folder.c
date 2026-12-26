// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_folder.c: the changes of the folders, the files and the parents, and Find and replace
#include "skeleton_step.h"

unsigned int skeleton_step_parent_bone_put_called(const SkeletonStepCfg *args)
{
    if (!skeleton_read_bone_parents(&(SkeletonReadCfg){.state = args->state}) ||
        (args->args->at >= args->state->tree->rows) ||
        (args->state->tree->tree[args->args->at].kind != REDDO2D_TREE_BONE))
    {
        return 0u;
    }
    BoneParentRead names = {.lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state}),
                            .parent = args->state->tree->tree[args->args->at].bone};
    (*args->own_parent_count) = 0u;
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_bone_parent_names_read_used,
                                      &(SkeletonCallCfg){.state = args->state,
                                                         .own_parent_count = &(*args->own_parent_count),
                                                         .own_parent_names = args->own_parent_names},
                                      &names},
        .run = &names.run});
    unsigned int moved = 0u;
    for (unsigned int at = 0u; at < (*args->own_parent_count); at += 1u)
    {
        BoneParentRead read = {.at = at, .run = {.drag = (moved != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN}};
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read.name, .src = names.name, .cap = REDDO2D_CHAIN_BYTES);
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_bone_parent_moved_used,
                                          &(SkeletonCallCfg){.state = args->state,
                                                             .own_parent_names = args->own_parent_names,
                                                             .own_physics = args->own_physics},
                                          &read},
            .run = &read.run});
        moved += (skeleton_read_run_put(
                      &(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run}) != 0u)
                     ? 1u
                     : 0u;
    }
    if (moved == 0u)
    {
        return 0u;
    }
    args->own_picked->parenting = 0;
    BoneParentRead picks = {.lead = REDDO2D_NONE};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->args->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_bone_parent_picks_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, &picks},
                           .run = &picks.run});
    skeleton_step_bone_row_picked(
        &(SkeletonStepCfg){.state = args->state, .key = args->args->key, .line = picks.run.line});
    skeleton_act_picks_put(&(SkeletonActCfg){
        .state = args->state, .own_picks = args->own_picks, .picks = picks.picks, .line_u64 = picks.run.line});
    return picks.run.line;
}

unsigned int skeleton_step_parent_slots_put_called(const SkeletonStepCfg *args)
{
    if (!skeleton_read_slot_parents(&(SkeletonReadCfg){.state = args->state}) ||
        (args->args->at >= args->own_tree->rows) || (args->own_tree->tree[args->args->at].kind != REDDO2D_TREE_BONE))
    {
        return 0u;
    }
    SlotParentRead read = {.bone = args->own_tree->tree[args->args->at].bone,
                           .slot = args->own_picked->slot_picked,
                           .options = REDDO2D_COMPENSATE_IMAGES};
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count});
    unsigned int line = 0u;
    if ((nodes != NULL) && EMBED_CALL(r2d_skeleton_bone_change.slots_picked, R2dSkeletonBoneChangeCfg,
                                      .nodes_read = nodes, .count = count, .picks_out = read.picks))
    {
        read.run.drag = VIEW_DRAG_BEGUN;
        skeleton_text_used(
            &(SkeletonTextCfg){.key = args->args->key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_call_slot_parent_moved_used,
                                                             &(SkeletonCallCfg){.state = args->state}, &read},
                               .run = &read.run});
        line =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    }
    if (line != 0u)
    {
        read.run = (R2dSkeletonRun){.drag = VIEW_DRAG_MOVED};
        read.line = line;
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_slot_parent_placed_used,
                                          &(SkeletonCallCfg){.state = args->state,
                                                             .own_bone_set = args->own_bone_set,
                                                             .own_physics = args->own_physics,
                                                             .own_slot_vertices = args->own_slot_vertices},
                                          &read},
            .run = &read.run});
        const unsigned int placed =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
        line = (placed != 0u) ? placed : line;
        args->own_picked->parenting = 0;
        skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->args->key, .line_u64 = line});
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
        job_ring_run(
            args->state->jobs->ring, args->state->jobs->tree_picked,
            &(R2dSkeletonEditorCfg){
                .at = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                    .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_SLOT), .line_u64 = line})});
        if (count > 1u)
        {
            // the slots keep their places in the table, and thus their nodes
            const unsigned long long none[R2D_SKELETON_PICK_WORDS] = {0ULL};
            skeleton_act_picks_put(
                &(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks, .picks = none, .line_u64 = line});
            skeleton_step_nodes_put(&(SkeletonStepCfg){.state = args->state,
                                                       .own_constraint_picks = args->own_constraint_picks,
                                                       .own_picks = args->own_picks,
                                                       .own_tree = args->own_tree,
                                                       .nodes = nodes,
                                                       .count = count,
                                                       .on = 1});
        }
    }
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    return line;
}

unsigned int skeleton_step_parent_grown_called(const SkeletonStepCfg *args)
{
    if (!skeleton_read_new_offered(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0u;
    }
    BoneParentRead read = {.lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state})};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key,
        .use = skeleton_text_use,
        .context =
            &(SkeletonTextUse){skeleton_call_bone_parent_grown_used,
                               &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics}, &read},
        .run = &read.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if (line != 0u)
    {
        skeleton_step_bones_cleared_called(&(SkeletonStepCfg){.state = args->state,
                                                              .own_picks = args->own_picks,
                                                              .own_shape = args->own_shape,
                                                              .own_tree = args->own_tree,
                                                              .args = &(R2dSkeletonEditorCfg){.key = NULL}});
        skeleton_step_bone_row_picked(&(SkeletonStepCfg){.state = args->state, .key = args->args->key, .line = line});
    }
    return line;
}

int skeleton_step_files_path_put(const SkeletonStepCfg *args)
{
    const int answer = skeleton_act_files_path_put(
        &(SkeletonActCfg){.state = args->state, .key = args->key, .kind = args->kind, .path = args->path});
    return answer;
}

int skeleton_step_files_browsed_called(const SkeletonStepCfg *args)
{
    const char *const chosen =
        EMBED_CALL(r2d_skeleton_exporter.text, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORTER_MEDIA);
    if ((chosen == NULL) || (chosen[0] == '\0'))
    {
        return 0;
    }
    char folder[PATH_MAX_LEN];
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder(&(SkeletonReadCfg){.state = args->state, .folder = folder});
    const int named = EMBED_CALL(r2d_skeleton_media.relative, R2dSkeletonMediaCfg, .folder = folder, .path = chosen,
                                 .path_out = path);
    EMBED_CALL(r2d_skeleton_exporter.typed, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORTER_MEDIA, .text = "",
               .length = 0u);
    return named &&
           skeleton_step_files_path_put(&(SkeletonStepCfg){
               .state = args->state, .key = args->args->key, .kind = (*args->state->files_browsing), .path = path});
}

int skeleton_step_folder_written(const SkeletonStepCfg *args)
{
    unsigned int *const nodes =
        (args->read_folder_read->nodes == NULL)
            ? skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){.state = args->state,
                                                                .own_picks = args->own_picks,
                                                                .own_tree = args->own_tree,
                                                                .count_out = &args->read_folder_read->count})
            : NULL;
    args->read_folder_read->nodes = (nodes != NULL) ? nodes : args->read_folder_read->nodes;
    if ((args->read_folder_read->nodes == NULL) || (args->read_folder_read->count == 0u))
    {
        if (nodes != NULL)
        {
            g_platform_guard->buf_release(nodes, g_skeleton_owner);
        }
        return 0;
    }
    args->read_folder_read->lead =
        (args->read_folder_read->lead != 0u) ? args->read_folder_read->lead : args->read_folder_read->nodes[0];
    args->read_folder_read->plain = args->own_tree->skin_plain;
    const int animated = (REDDO2D_SKELETON_KIND(args->read_folder_read->lead) == REDDO2D_SKELETON_ANIMATION) &&
                         (args->own_play->span.frames != 0u);
    args->read_folder_read->followed = animated ? args->own_play->span.name : NULL;
    const unsigned long long line = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                          .use = r2d_skeleton_folder.moved,
                                          .context = args->read_folder_read,
                                          .run = &args->read_folder_read->run});
    const int written = skeleton_read_run_put(&(SkeletonReadCfg){
                            .state = args->state, .key = args->key, .run = &args->read_folder_read->run}) != 0u;
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    if (!written)
    {
        return 0;
    }
    if (args->read_folder_read->followed_out[0] != '\0')
    {
        // the active animation keeps its frames under its new name
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->own_play->span.name,
                   .src = args->read_folder_read->followed_out, .cap = REDDO2D_CHAIN_BYTES);
    }
    // a bone is no record of a folder, and the names of the picks come from their places
    unsigned int none = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u);
    R2dSkeletonTreeEditRead names = {.nodes = &none, .count = 1u};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_step_tree_names_read_used,
                                      &(SkeletonStepCfg){.state = args->state,
                                                         .own_constraint_picks = args->own_constraint_picks,
                                                         .own_picked = args->own_picked,
                                                         .own_play = args->own_play},
                                      &names},
        .run = &names.run});
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = (line != 0ULL) ? line : 1ULL});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    return 1;
}

void skeleton_step_folder_path_picked(const SkeletonStepCfg *args)
{
    char name[REDDO2D_CHAIN_BYTES];
    const size_t length = EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = args->path, .cap = sizeof(name));
    name[(length != 0u) ? (length - 1u) : 0u] = '\0';
    const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.foldered, .kind = args->records, .name = name);
    skeleton_step_tree_deselected_called(&(SkeletonStepCfg){.state = args->state,
                                                            .own_picked = args->own_picked,
                                                            .own_picks = args->own_picks,
                                                            .own_shape = args->own_shape,
                                                            .own_tree = args->own_tree,
                                                            .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked, &(R2dSkeletonEditorCfg){.at = row});
}

int skeleton_step_folder_dragged(const SkeletonStepCfg *args)
{
    if ((args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP) || (args->count == 0u))
    {
        return 0;
    }
    const int folder = args->from[0] != '\0';
    R2dSkeletonFolderRead read = {.run = {.drag = args->moved ? VIEW_DRAG_MOVED : VIEW_DRAG_NONE},
                                  .nodes = args->nodes,
                                  .count = args->count,
                                  .lead = args->nodes[0],
                                  .from = folder ? args->from : NULL,
                                  .strip =
                                      EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = args->from),
                                  .to = args->to_read};
    const int written =
        skeleton_step_folder_written(&(SkeletonStepCfg){.state = args->state,
                                                        .own_constraint_picks = args->own_constraint_picks,
                                                        .own_picked = args->own_picked,
                                                        .own_picks = args->own_picks,
                                                        .own_play = args->own_play,
                                                        .own_tree = args->own_tree,
                                                        .key = args->key,
                                                        .read_folder_read = &read});
    if (folder && (written || args->moved))
    {
        const int slots = REDDO2D_SKELETON_KIND(args->nodes[0]) == REDDO2D_SKELETON_SLOT;
        skeleton_step_folder_path_picked(
            &(SkeletonStepCfg){.state = args->state,
                               .own_picked = args->own_picked,
                               .own_picks = args->own_picks,
                               .own_shape = args->own_shape,
                               .own_tree = args->own_tree,
                               .records = slots ? REDDO2D_TREE_DRAWN : REDDO2D_TREE_CONSTRAINT,
                               .path = written ? read.path_out : args->from});
    }
    return written;
}

int skeleton_step_folder_renamed(const SkeletonStepCfg *args)
{
    if (!EMBED_CALL(r2d_skeleton_folder.named, R2dSkeletonFolderCfg, .name = args->state->tree_edit->typed))
    {
        return 0;
    }
    char from[REDDO2D_CHAIN_BYTES];
    char to[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder_path(
        &(SkeletonReadCfg){.state = args->state, .row = args->own_picked->folder_row, .path_out = from});
    VerbaLinea line = mmgr_line_over(to, sizeof(to));
    mmgr_line_put(&line, args->state->tree_edit->typed);
    mmgr_line_ch(&line, '/');
    (void)mmgr_line_finish(&line);
    const unsigned int records = args->own_tree->tree[args->own_picked->folder_row].records;
    R2dSkeletonFolderRead read = {
        .from = from,
        .to = to,
        // a path under REDDO2D_CHAIN_BYTES fits an unsigned int
        .strip = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = from, .cap = REDDO2D_CHAIN_BYTES)};
    if (!skeleton_step_folder_written(&(SkeletonStepCfg){.state = args->state,
                                                         .own_constraint_picks = args->own_constraint_picks,
                                                         .own_picked = args->own_picked,
                                                         .own_picks = args->own_picks,
                                                         .own_play = args->own_play,
                                                         .own_tree = args->own_tree,
                                                         .key = args->key,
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
                                                        .path = to});
    return 1;
}

unsigned int skeleton_step_folder_skins_copied(const SkeletonStepCfg *args)
{
    char from[REDDO2D_CHAIN_BYTES];
    char to[REDDO2D_CHAIN_BYTES] = "";
    skeleton_read_folder_path(
        &(SkeletonReadCfg){.state = args->state, .row = args->own_picked->folder_row, .path_out = from});
    R2dSkeletonFolderCfg vacant = {.kind = REDDO2D_SKELETON_SKIN, .path = from, .path_out = to};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_folder_vacant_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, &vacant}});
    unsigned int count = 0u;
    unsigned int *const nodes =
        (to[0] != '\0')
            ? skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
                  .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count})
            : NULL;
    char (*const names)[REDDO2D_CHAIN_BYTES] =
        (nodes != NULL)
            ? g_platform_guard->temporary_buf_alloc(((size_t)count + 1u) * REDDO2D_CHAIN_BYTES, g_skeleton_owner)
            : NULL;
    // each copy moves the places of the skins, and the names stay
    for (unsigned int at = 0u; (names != NULL) && (at < count); at += 1u)
    {
        const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.noded, .node = nodes[at]);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = names[at],
                   .src = (row < args->own_tree->rows) ? args->own_tree->tree[row].name : "",
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    const size_t strip = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = from, .cap = REDDO2D_CHAIN_BYTES);
    unsigned int copies = 0u;
    for (unsigned int at = 0u; (names != NULL) && (at < count); at += 1u)
    {
        R2dSkeletonSkinCopy copy = {.skin = names[at], .options = args->own_picked->duplicate_options};
        copy.run.drag = (copies == 0u) ? VIEW_DRAG_BEGUN : VIEW_DRAG_MOVED;
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->key, .use = r2d_skeleton_skin_copy.made, .context = &copy, .run = &copy.run});
        const unsigned int line =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &copy.run});
        if (line == 0u)
        {
            continue;
        }
        copies += 1u;
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
        char given[REDDO2D_CHAIN_BYTES];
        VerbaLinea whole = mmgr_line_over(given, sizeof(given));
        mmgr_line_put(&whole, to);
        mmgr_line_put(&whole, names[at] + strip);
        (void)mmgr_line_finish(&whole);
        const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){
            .state = args->state,
            .row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_SKIN), .line_u64 = line})});
        R2dSkeletonFolderRead read = {
            .run = {.drag = VIEW_DRAG_MOVED}, .nodes = &node, .count = 1u, .lead = node, .to = to, .given = given};
        (void)skeleton_step_folder_written(&(SkeletonStepCfg){.state = args->state,
                                                              .own_constraint_picks = args->own_constraint_picks,
                                                              .own_picked = args->own_picked,
                                                              .own_picks = args->own_picks,
                                                              .own_play = args->own_play,
                                                              .own_tree = args->own_tree,
                                                              .key = args->key,
                                                              .read_folder_read = &read});
    }
    if (names != NULL)
    {
        g_platform_guard->buf_release(names, g_skeleton_owner);
    }
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    if (copies == 0u)
    {
        return 0u;
    }
    skeleton_step_folder_path_picked(&(SkeletonStepCfg){.state = args->state,
                                                        .own_picked = args->own_picked,
                                                        .own_picks = args->own_picks,
                                                        .own_shape = args->own_shape,
                                                        .own_tree = args->own_tree,
                                                        .records = REDDO2D_TREE_SKIN,
                                                        .path = to});
    // a folder has no line, and the first record in it has one
    unsigned int row = args->own_picked->folder_row;
    while ((row < args->own_tree->rows) && (args->own_tree->tree[row].line == 0u))
    {
        row += 1u;
    }
    return (row < args->own_tree->rows) ? args->own_tree->tree[row].line : 1u;
}

void skeleton_step_folder_record_taken(const SkeletonStepCfg *args)
{
    if (!skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state}) ||
        (args->own_tree->tree[args->own_picked->folder_row].records != args->kind) || (args->line == 0u))
    {
        return;
    }
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder_path(
        &(SkeletonReadCfg){.state = args->state, .row = args->own_picked->folder_row, .path_out = path});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){
        .state = args->state,
        .row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
            .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(args->kind), .line_u64 = args->line})});
    R2dSkeletonFolderRead read = {
        .run = {.drag = VIEW_DRAG_MOVED}, .nodes = &node, .count = 1u, .lead = node, .to = path};
    (void)skeleton_step_folder_written(&(SkeletonStepCfg){.state = args->state,
                                                          .own_constraint_picks = args->own_constraint_picks,
                                                          .own_picked = args->own_picked,
                                                          .own_picks = args->own_picks,
                                                          .own_play = args->own_play,
                                                          .own_tree = args->own_tree,
                                                          .key = args->key,
                                                          .read_folder_read = &read});
}

void skeleton_step_files_lit_called(const SkeletonStepCfg *args)
{
    const unsigned int kind =
        skeleton_read_files_row_kind(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    if ((kind == REDDO2D_MEDIA_KINDS) || (skeleton_read_files_row_kind(&(SkeletonReadCfg){
                                              .state = args->state, .row = args->own_picked->file_row}) != kind))
    {
        // a file of the other node, or the first file, is the selection alone
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                     &(R2dSkeletonEditorCfg){.at = args->args->at});
        return;
    }
    if (!args->args->every)
    {
        const int goes = args->own_tree->tree[args->args->at].media_lit != 0u;
        skeleton_edit_files_row_lit(
            &(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree, .row = args->args->at, .on = !goes});
        unsigned int lead = goes ? 0u : args->args->at;
        while ((lead < args->own_tree->rows) && (args->own_tree->tree[lead].media_lit == 0u))
        {
            lead += 1u;
        }
        args->own_picked->file_row = skeleton_read_tree_row_kept(&(SkeletonReadCfg){.state = args->state, .row = lead});
        args->own_picked->parenting = 0;
        return;
    }
    if (!args->args->adds)
    {
        skeleton_edit_files_alone(
            &(SkeletonEditCfg){.state = args->state, .own_tree = args->own_tree, .row = args->own_picked->file_row});
    }
    // the range goes over the rows as they stand on show
    const unsigned int from =
        skeleton_read_fold_place(&(SkeletonReadCfg){.state = args->state, .row = args->own_picked->file_row});
    const unsigned int to = skeleton_read_fold_place(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const unsigned int last = (from < to) ? to : from;
    for (unsigned int at = (from < to) ? from : to; (at <= last) && (at < args->own_tree->seen); at += 1u)
    {
        if (skeleton_read_files_row_kind(
                &(SkeletonReadCfg){.state = args->state, .row = args->own_tree->tree_seen[at]}) == kind)
        {
            skeleton_edit_files_row_lit(&(SkeletonEditCfg){
                .state = args->state, .own_tree = args->own_tree, .row = args->own_tree->tree_seen[at], .on = 1});
        }
    }
    args->own_picked->parenting = 0;
}

void skeleton_step_files_selected(const SkeletonStepCfg *args)
{
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                 &(R2dSkeletonEditorCfg){.at = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                                             .state = args->state,
                                             .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT),
                                             .line_u64 = args->line})});
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){.state = args->state,
                                                          .own_picks = args->own_picks,
                                                          .own_shape = args->own_shape,
                                                          .own_tree = args->own_tree,
                                                          .args = &(R2dSkeletonEditorCfg){.key = NULL}});
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        (void)skeleton_act_bones_picked_called(&(SkeletonActCfg){
            .state = args->state,
            .own_picks = args->own_picks,
            .args = &(R2dSkeletonEditorCfg){.line = (unsigned long long)args->line + args->count - at - 1u}});
    }
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->line});
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = args->state,
                          .own_ghosts = args->own_ghosts,
                          .own_physics = args->own_physics,
                          .own_shape = args->own_shape,
                          .own_wires = args->own_wires,
                          .args = &(R2dSkeletonEditorCfg){.key = args->key, .line = args->line}});
}

unsigned int skeleton_step_files_skinned(const SkeletonStepCfg *args)
{
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    ParentRead read = {.run = {.drag = VIEW_DRAG_MOVED},
                       .line = args->line,
                       .row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.identified, .id = args->target)};
    if (read.row >= args->state->tree->rows)
    {
        return args->line;
    }
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_parent_made_used, &(SkeletonCallCfg){.state = args->state}, &read},
        .run = &read.run});
    const unsigned int moved =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run});
    return (moved != 0u) ? moved : args->line;
}

unsigned int skeleton_step_files_images_dropped(const SkeletonStepCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->own_tree->rows; at += 1u)
    {
        count += args->own_tree->tree[at].media_lit;
    }
    const int skinned = (args->row != REDDO2D_NONE) &&
                        skeleton_read_files_row_skinned(&(SkeletonReadCfg){.state = args->state, .row = args->row});
    // a placeholder has one attachment for each skin, and it takes the first image
    count = skinned ? 1u : count;
    if (!skeleton_read_image_parents(&(SkeletonReadCfg){.state = args->state}) || (count == 0u) ||
        (skinned && !skeleton_read_skinned(&(SkeletonReadCfg){.state = args->state})))
    {
        return 0u;
    }
    const char **const words = g_platform_guard->temporary_buf_alloc((size_t)count * sizeof(char *), g_skeleton_owner);
    if (words == NULL)
    {
        return 0u;
    }
    unsigned int put = 0u;
    for (unsigned int at = 0u; put < count; at += 1u)
    {
        words[put] = args->own_tree->tree[at].name;
        put += args->own_tree->tree[at].media_lit;
    }
    FilesDrop drop = {.change = {.run = {.drag = skinned ? VIEW_DRAG_BEGUN : VIEW_DRAG_NONE},
                                 .words = words,
                                 .count = count,
                                 .slot = REDDO2D_NONE,
                                 .bone = REDDO2D_NONE,
                                 .attachment = REDDO2D_NONE},
                      .row = args->row,
                      .x = args->x,
                      .y = args->y};
    const unsigned long long target = skinned ? args->own_tree->tree[args->row].id : 0ULL;
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context =
            &(SkeletonTextUse){skeleton_call_files_images_made_used,
                               &(SkeletonCallCfg){.state = args->state, .own_physics = args->own_physics}, &drop},
        .run = &drop.change.run});
    unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &drop.change.run});
    g_platform_guard->buf_release(words, g_skeleton_owner);
    if (line == 0u)
    {
        return 0u;
    }
    line = skinned ? skeleton_step_files_skinned(
                         &(SkeletonStepCfg){.state = args->state, .key = args->key, .line = line, .target = target})
                   : line;
    skeleton_step_files_selected(&(SkeletonStepCfg){.state = args->state,
                                                    .own_ghosts = args->own_ghosts,
                                                    .own_physics = args->own_physics,
                                                    .own_picks = args->own_picks,
                                                    .own_shape = args->own_shape,
                                                    .own_tree = args->own_tree,
                                                    .own_wires = args->own_wires,
                                                    .key = args->key,
                                                    .line = line,
                                                    .count = count});
    return line;
}

unsigned int skeleton_step_files_sound_dropped(const SkeletonStepCfg *args)
{
    if (args->state->tree->tree[args->row].kind != REDDO2D_TREE_EVENT)
    {
        return 0u;
    }
    // a name with a blank stands in quotes
    char word[REDDO2D_CHAIN_BYTES + 3u];
    VerbaLinea named = mmgr_line_over(word, sizeof(word));
    statement_name_put(&named, args->state->tree->tree[args->state->picked->file_row].name);
    (void)mmgr_line_finish(&named);
    const unsigned int line = args->state->tree->tree[args->row].line;
    return skeleton_step_line_word_put(&(SkeletonStepCfg){.state = args->state,
                                                          .own_ghosts = args->own_ghosts,
                                                          .own_physics = args->own_physics,
                                                          .own_shape = args->own_shape,
                                                          .own_wires = args->own_wires,
                                                          .key = args->key,
                                                          .line = line,
                                                          .key_word = "audio",
                                                          .word = word,
                                                          .drag = VIEW_DRAG_NONE})
               ? line
               : 0u;
}

unsigned int skeleton_step_files_dropped_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->args->at >= args->own_tree->rows) || (args->state->picked->file_row >= args->own_tree->rows) ||
        (editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0u;
    }
    if (args->own_tree->tree[args->state->picked->file_row].kind == REDDO2D_TREE_SOUND)
    {
        return skeleton_step_files_sound_dropped(&(SkeletonStepCfg){.state = args->state,
                                                                    .own_ghosts = args->own_ghosts,
                                                                    .own_physics = args->own_physics,
                                                                    .own_shape = args->own_shape,
                                                                    .own_wires = args->own_wires,
                                                                    .key = args->args->key,
                                                                    .row = args->args->at});
    }
    const unsigned int kind = args->own_tree->tree[args->args->at].kind;
    const int takes = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_DRAWN) ||
                      (kind == REDDO2D_TREE_ATTACHMENT) || (kind == REDDO2D_TREE_PLACEHOLDER) ||
                      (kind == REDDO2D_TREE_VACANT);
    return takes ? skeleton_step_files_images_dropped(&(SkeletonStepCfg){.state = args->state,
                                                                         .own_ghosts = args->own_ghosts,
                                                                         .own_physics = args->own_physics,
                                                                         .own_picks = args->own_picks,
                                                                         .own_shape = args->own_shape,
                                                                         .own_tree = args->own_tree,
                                                                         .own_wires = args->own_wires,
                                                                         .key = args->args->key,
                                                                         .row = args->args->at,
                                                                         .x = 0.0f,
                                                                         .y = 0.0f})
                 : 0u;
}

void skeleton_step_replace_found(const SkeletonStepCfg *args)
{
    if (!args->own_replace->open)
    {
        return;
    }
    if (args->fresh)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_replace->off, .val = 0,
                   .bytes = sizeof(args->own_replace->off));
        args->own_replace->matches.first = 0u;
        args->own_replace->refused = 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count});
    R2dSkeletonReplaceRead read = skeleton_work_replace_read_begun(&(SkeletonWorkCfg){
        .state = args->state, .own_replace = args->own_replace, .nodes = nodes, .count = count, .puts = 0});
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->state->editor->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_replace_read_used, &(SkeletonCallCfg){.state = args->state}, &read},
        .run = &read.run});
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    args->own_replace->aged = 0;
}

void skeleton_step_replace_followed(const SkeletonStepCfg *args)
{
    if (args->own_replace->open && args->own_replace->aged)
    {
        skeleton_call_replace_missing_found(&(SkeletonCallCfg){.state = args->state, .own_replace = args->own_replace});
        skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state,
                                                       .own_picks = args->own_picks,
                                                       .own_replace = args->own_replace,
                                                       .own_tree = args->own_tree,
                                                       .fresh = 1});
    }
}

void skeleton_step_replace_typed(const SkeletonStepCfg *args)
{
    if (!args->own_replace->open || !skeleton_read_replace_fielded(&(SkeletonReadCfg){.state = args->state}))
    {
        return;
    }
    const int finds = args->state->field->field == R2D_SKELETON_FIELD_FIND;
    char *const text = finds ? args->own_replace->settings.find : args->own_replace->settings.with;
    // the text of a field is shorter than its room
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = args->state->field->field_text,
               .bytes = args->state->field->field_length);
    text[args->state->field->field_length] = '\0';
    args->own_replace->refused = 0;
    skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state,
                                                   .own_picks = args->own_picks,
                                                   .own_replace = args->own_replace,
                                                   .own_tree = args->own_tree,
                                                   .fresh = finds});
}

void skeleton_step_replace_checked_called(const SkeletonStepCfg *args)
{
    if (args->args->every)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_replace->off, .val = (args->args->on != 0) ? 0 : 0xff,
                   .bytes = sizeof(args->own_replace->off));
    }
    else if (args->args->at < args->own_replace->matches.count)
    {
        args->own_replace->off[args->args->at / 64u] ^= 1ULL << (args->args->at % 64u);
    }
    args->own_replace->refused = 0;
    skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state,
                                                   .own_picks = args->own_picks,
                                                   .own_replace = args->own_replace,
                                                   .own_tree = args->own_tree,
                                                   .fresh = 0});
}

unsigned int skeleton_step_replace_selected_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const unsigned int lead =
        skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state,
                                                        .own_constraint_picks = args->own_constraint_picks,
                                                        .own_picks = args->own_picks,
                                                        .own_tree = args->own_tree});
    if (!args->state->replace->open)
    {
        return 0u;
    }
    unsigned int *const nodes = g_platform_guard->temporary_buf_alloc(
        ((size_t)args->state->replace->matches.count + 1u) * sizeof(unsigned int), g_skeleton_owner);
    if (nodes == NULL)
    {
        return 0u;
    }
    const unsigned int count =
        r2d_skeleton_replace_nodes(&args->state->replace->matches, args->state->replace->off, nodes);
    unsigned int line = 0u;
    if (count != 0u)
    {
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
                                                         .next = skeleton_edit_rows_first_held(&(SkeletonEditCfg){
                                                             .state = args->state, .own_picks = args->own_picks}),
                                                         .lead = lead});
    }
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return line;
}

int skeleton_step_replace_put_called(const SkeletonStepCfg *args)
{
    if (!args->own_replace->open)
    {
        return 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
        .state = args->state, .own_picks = args->own_picks, .own_tree = args->own_tree, .count_out = &count});
    R2dSkeletonReplaceRead read = skeleton_work_replace_read_begun(&(SkeletonWorkCfg){
        .state = args->state, .own_replace = args->own_replace, .nodes = nodes, .count = count, .puts = 1});
    // a new name changes the identity of its row, and each row keeps its state at its place
    (*args->own_rows_staying) = args->own_tree->rows;
    const int changed = skeleton_step_run_stayed(
        &(SkeletonStepCfg){.state = args->state,
                           .own_ghosts = args->own_ghosts,
                           .own_physics = args->own_physics,
                           .own_shape = args->own_shape,
                           .own_wires = args->own_wires,
                           .key = args->args->key,
                           .run = &read.run,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_replace_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, &read}});
    (*args->own_rows_staying) = 0u;
    if (nodes != NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    // names that the judge let go can still not read together, and then each arrow has the color of an error
    args->own_replace->refused = !changed && (read.run.text != NULL);
    skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state,
                                                   .own_picks = args->own_picks,
                                                   .own_replace = args->own_replace,
                                                   .own_tree = args->own_tree,
                                                   .fresh = changed});
    return changed;
}
