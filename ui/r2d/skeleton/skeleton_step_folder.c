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
    (*args->owns->parent_count) = 0u;
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_bone_parent_names_read_used,
                                      &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &names},
        .run = &names.run,
        .lined = 1});
    unsigned int moved = 0u;
    // the first step puts the statements after the new parent, and the second gives the new chains
    for (unsigned int step = 0u; ((*args->owns->parent_count) != 0u) && (step < 2u); step += 1u)
    {
        BoneParentRead read = {.orders = step == 0u, .run = {.drag = (moved != 0u) ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN}};
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read.name, .src = names.name, .cap = REDDO2D_CHAIN_BYTES);
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_bone_parent_moved_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read},
            .run = &read.run,
            .lined = 1});
        moved += (skeleton_read_run_put(
                      &(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run}) != 0u)
                     ? 1u
                     : 0u;
    }
    if (moved == 0u)
    {
        return 0u;
    }
    args->owns->picked->parenting = 0;
    BoneParentRead picks = {.lead = REDDO2D_NONE};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->args->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_bone_parent_picks_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, &picks},
                           .run = &picks.run,
                           .lined = 1});
    skeleton_step_bone_row_picked(
        &(SkeletonStepCfg){.state = args->state, .key = args->args->key, .line = picks.run.line});
    skeleton_act_picks_put(
        &(SkeletonActCfg){.state = args->state, .owns = args->owns, .picks = picks.picks, .line_u64 = picks.run.line});
    return picks.run.line;
}

unsigned int skeleton_step_parent_slots_put_called(const SkeletonStepCfg *args)
{
    if (!skeleton_read_slot_parents(&(SkeletonReadCfg){.state = args->state}) ||
        (args->args->at >= args->owns->tree->rows) ||
        (args->owns->tree->tree[args->args->at].kind != REDDO2D_TREE_BONE))
    {
        return 0u;
    }
    SlotParentRead read = {.bone = args->owns->tree->tree[args->args->at].bone,
                           .slot = args->owns->picked->slot_picked,
                           .options = REDDO2D_COMPENSATE_IMAGES};
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &count});
    unsigned int line = 0u;
    if ((nodes != EMBED_NULL) && EMBED_CALL(r2d_skeleton_bone_change.slots_picked, R2dSkeletonBoneChangeCfg,
                                            .nodes_read = nodes, .count = count, .picks_out = read.picks))
    {
        read.run.drag = R2D_TEXT_BEGUN;
        skeleton_text_used(
            &(SkeletonTextCfg){.key = args->args->key,
                               .use = skeleton_text_use,
                               .context = &(SkeletonTextUse){skeleton_call_slot_parent_moved_used,
                                                             &(SkeletonCallCfg){.state = args->state}, &read},
                               .run = &read.run,
                               .lined = 1});
        line =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    }
    if (line != 0u)
    {
        read.run = (R2dSkeletonRun){.drag = R2D_TEXT_JOINED};
        read.line = line;
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->args->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_slot_parent_placed_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read},
            .run = &read.run,
            .lined = 1});
        const unsigned int placed =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
        line = (placed != 0u) ? placed : line;
        args->owns->picked->parenting = 0;
        skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->args->key, .line_u64 = line});
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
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
                &(SkeletonActCfg){.state = args->state, .owns = args->owns, .picks = none, .line_u64 = line});
            skeleton_step_nodes_put(
                &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .nodes = nodes, .count = count, .on = 1});
        }
    }
    if (nodes != EMBED_NULL)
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
        .context = &(SkeletonTextUse){skeleton_call_bone_parent_grown_used,
                                      &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read},
        .run = &read.run,
        .setup = 1});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->args->key, .run = &read.run});
    if (line != 0u)
    {
        skeleton_step_bones_cleared_called(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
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
    if ((chosen == EMBED_NULL) || (chosen[0] == '\0'))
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
        (args->read_folder_read->nodes == EMBED_NULL)
            ? skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
                  .state = args->state, .owns = args->owns, .count_out = &args->read_folder_read->count})
            : EMBED_NULL;
    args->read_folder_read->nodes = (nodes != EMBED_NULL) ? nodes : args->read_folder_read->nodes;
    if ((args->read_folder_read->nodes == EMBED_NULL) || (args->read_folder_read->count == 0u))
    {
        if (nodes != EMBED_NULL)
        {
            g_platform_guard->buf_release(nodes, g_skeleton_owner);
        }
        return 0;
    }
    args->read_folder_read->lead =
        (args->read_folder_read->lead != 0u) ? args->read_folder_read->lead : args->read_folder_read->nodes[0];
    args->read_folder_read->plain = args->owns->tree->skin_plain;
    const int animated = (REDDO2D_SKELETON_KIND(args->read_folder_read->lead) == REDDO2D_SKELETON_ANIMATION) &&
                         (args->owns->play->span.frames != 0u);
    args->read_folder_read->followed = animated ? args->owns->play->span.name : EMBED_NULL;
    const unsigned long long line = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                          .use = r2d_skeleton_folder.moved,
                                          .context = args->read_folder_read,
                                          .run = &args->read_folder_read->run,
                                          .lined = 1});
    const int written = skeleton_read_run_put(&(SkeletonReadCfg){
                            .state = args->state, .key = args->key, .run = &args->read_folder_read->run}) != 0u;
    if (nodes != EMBED_NULL)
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
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->play->span.name,
                   .src = args->read_folder_read->followed_out, .cap = REDDO2D_CHAIN_BYTES);
    }
    // a bone is no record of a folder, and the names of the picks come from their places
    unsigned int none = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u);
    R2dSkeletonTreeEditRead names = {.nodes = &none, .count = 1u};
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_step_tree_names_read_used,
                                      &(SkeletonStepCfg){.state = args->state, .owns = args->owns}, &names},
        .run = &names.run,
        .lined = 1});
    skeleton_work_cursor_placed(
        &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = (line != 0ULL) ? line : 1ULL});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    return 1;
}

void skeleton_step_folder_path_picked(const SkeletonStepCfg *args)
{
    char name[REDDO2D_CHAIN_BYTES];
    const embed_word length =
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = args->path, .cap = EMBED_SIZEOF(name));
    name[(length != 0u) ? (length - 1u) : 0u] = '\0';
    const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.foldered, .kind = args->records, .name = name);
    skeleton_step_tree_deselected_called(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked, &(R2dSkeletonEditorCfg){.at = row});
}

int skeleton_step_folder_dragged(const SkeletonStepCfg *args)
{
    if ((args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP) || (args->count == 0u))
    {
        return 0;
    }
    const int folder = args->from[0] != '\0';
    R2dSkeletonFolderRead read = {.run = {.drag = args->moved ? R2D_TEXT_JOINED : R2D_TEXT_ALONE},
                                  .nodes = args->nodes,
                                  .count = args->count,
                                  .lead = args->nodes[0],
                                  .from = folder ? args->from : EMBED_NULL,
                                  .strip =
                                      EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = args->from),
                                  .to = args->to_read};
    const int written = skeleton_step_folder_written(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key, .read_folder_read = &read});
    if (folder && (written || args->moved))
    {
        const int slots = REDDO2D_SKELETON_KIND(args->nodes[0]) == REDDO2D_SKELETON_SLOT;
        skeleton_step_folder_path_picked(
            &(SkeletonStepCfg){.state = args->state,
                               .owns = args->owns,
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
        &(SkeletonReadCfg){.state = args->state, .row = args->owns->picked->folder_row, .path_out = from});
    VerbaLinea line = mmgr_line_over(to, EMBED_SIZEOF(to));
    mmgr_line_put(&line, args->state->tree_edit->typed);
    mmgr_line_ch(&line, '/');
    (void)mmgr_line_finish(&line);
    const unsigned int records = args->owns->tree->tree[args->owns->picked->folder_row].records;
    R2dSkeletonFolderRead read = {
        .from = from,
        .to = to,
        // a path under REDDO2D_CHAIN_BYTES fits an unsigned int
        .strip = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = from, .cap = REDDO2D_CHAIN_BYTES)};
    if (!skeleton_step_folder_written(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key, .read_folder_read = &read}))
    {
        return 0;
    }
    skeleton_step_folder_path_picked(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .records = records, .path = to});
    return 1;
}

unsigned int skeleton_step_folder_skins_copied(const SkeletonStepCfg *args)
{
    char from[REDDO2D_CHAIN_BYTES];
    char to[REDDO2D_CHAIN_BYTES] = "";
    skeleton_read_folder_path(
        &(SkeletonReadCfg){.state = args->state, .row = args->owns->picked->folder_row, .path_out = from});
    R2dSkeletonFolderCfg vacant = {.kind = REDDO2D_SKELETON_SKIN, .path = from, .path_out = to};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_folder_vacant_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, &vacant}});
    unsigned int count = 0u;
    unsigned int *const nodes = (to[0] != '\0') ? skeleton_step_tree_nodes_taken(&(SkeletonStepCfg){
                                                      .state = args->state, .owns = args->owns, .count_out = &count})
                                                : EMBED_NULL;
    char (*const names)[REDDO2D_CHAIN_BYTES] =
        (nodes != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc(((embed_word)count + 1u) * REDDO2D_CHAIN_BYTES, g_skeleton_owner)
            : EMBED_NULL;
    // each copy moves the places of the skins, and the names stay
    for (unsigned int at = 0u; (names != EMBED_NULL) && (at < count); at += 1u)
    {
        const unsigned int row = SKELETON_READ_FOUND(r2d_skeleton_tree_find.noded, .node = nodes[at]);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = names[at],
                   .src = (row < args->owns->tree->rows) ? args->owns->tree->tree[row].name : "",
                   .cap = REDDO2D_CHAIN_BYTES);
    }
    const embed_word strip = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = from, .cap = REDDO2D_CHAIN_BYTES);
    unsigned int copies = 0u;
    for (unsigned int at = 0u; (names != EMBED_NULL) && (at < count); at += 1u)
    {
        R2dSkeletonSkinCopy copy = {.skin = names[at], .options = args->owns->picked->duplicate_options};
        copy.run.drag = (copies == 0u) ? R2D_TEXT_BEGUN : R2D_TEXT_JOINED;
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->key, .use = r2d_skeleton_skin_copy.made, .context = &copy, .run = &copy.run, .lined = 1});
        const unsigned int line =
            skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &copy.run});
        if (line == 0u)
        {
            continue;
        }
        copies += 1u;
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
        char given[REDDO2D_CHAIN_BYTES];
        VerbaLinea whole = mmgr_line_over(given, EMBED_SIZEOF(given));
        mmgr_line_put(&whole, to);
        mmgr_line_put(&whole, names[at] + strip);
        (void)mmgr_line_finish(&whole);
        const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){
            .state = args->state,
            .row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_SKIN), .line_u64 = line})});
        R2dSkeletonFolderRead read = {
            .run = {.drag = R2D_TEXT_JOINED}, .nodes = &node, .count = 1u, .lead = node, .to = to, .given = given};
        (void)skeleton_step_folder_written(
            &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key, .read_folder_read = &read});
    }
    if (names != EMBED_NULL)
    {
        g_platform_guard->buf_release(names, g_skeleton_owner);
    }
    if (nodes != EMBED_NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    if (copies == 0u)
    {
        return 0u;
    }
    skeleton_step_folder_path_picked(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .records = REDDO2D_TREE_SKIN, .path = to});
    // a folder has no line, and the first record in it has one
    unsigned int row = args->owns->picked->folder_row;
    while ((row < args->owns->tree->rows) && (args->owns->tree->tree[row].line == 0u))
    {
        row += 1u;
    }
    return (row < args->owns->tree->rows) ? args->owns->tree->tree[row].line : 1u;
}

void skeleton_step_folder_record_taken(const SkeletonStepCfg *args)
{
    if (!skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state}) ||
        (args->owns->tree->tree[args->owns->picked->folder_row].records != args->kind) || (args->line == 0u))
    {
        return;
    }
    char path[REDDO2D_CHAIN_BYTES];
    skeleton_read_folder_path(
        &(SkeletonReadCfg){.state = args->state, .row = args->owns->picked->folder_row, .path_out = path});
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    const unsigned int node = skeleton_read_tree_row_node(&(SkeletonReadCfg){
        .state = args->state,
        .row = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
            .state = args->state, .kinds = R2D_SKELETON_TREE_KIND(args->kind), .line_u64 = args->line})});
    R2dSkeletonFolderRead read = {
        .run = {.drag = R2D_TEXT_JOINED}, .nodes = &node, .count = 1u, .lead = node, .to = path};
    (void)skeleton_step_folder_written(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key, .read_folder_read = &read});
}

void skeleton_step_files_lit_called(const SkeletonStepCfg *args)
{
    const unsigned int kind =
        skeleton_read_files_row_kind(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    if ((kind == REDDO2D_MEDIA_KINDS) || (skeleton_read_files_row_kind(&(SkeletonReadCfg){
                                              .state = args->state, .row = args->owns->picked->file_row}) != kind))
    {
        // a file of the other node, or the first file, is the selection alone
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                     &(R2dSkeletonEditorCfg){.at = args->args->at});
        return;
    }
    if (!args->args->every)
    {
        const int goes = args->owns->tree->tree[args->args->at].media_lit != 0u;
        skeleton_edit_files_row_lit(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = args->args->at, .on = !goes});
        unsigned int lead = goes ? 0u : args->args->at;
        while ((lead < args->owns->tree->rows) && (args->owns->tree->tree[lead].media_lit == 0u))
        {
            lead += 1u;
        }
        args->owns->picked->file_row =
            skeleton_read_tree_row_kept(&(SkeletonReadCfg){.state = args->state, .row = lead});
        args->owns->picked->parenting = 0;
        return;
    }
    if (!args->args->adds)
    {
        skeleton_edit_files_alone(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .row = args->owns->picked->file_row});
    }
    // the range goes over the rows as they stand on show
    const unsigned int from =
        skeleton_read_fold_place(&(SkeletonReadCfg){.state = args->state, .row = args->owns->picked->file_row});
    const unsigned int to = skeleton_read_fold_place(&(SkeletonReadCfg){.state = args->state, .row = args->args->at});
    const unsigned int last = (from < to) ? to : from;
    for (unsigned int at = (from < to) ? from : to; (at <= last) && (at < args->owns->tree->seen); at += 1u)
    {
        if (skeleton_read_files_row_kind(
                &(SkeletonReadCfg){.state = args->state, .row = args->owns->tree->tree_seen[at]}) == kind)
        {
            skeleton_edit_files_row_lit(&(SkeletonEditCfg){
                .state = args->state, .owns = args->owns, .row = args->owns->tree->tree_seen[at], .on = 1});
        }
    }
    args->owns->picked->parenting = 0;
}

void skeleton_step_files_selected(const SkeletonStepCfg *args)
{
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_picked,
                 &(R2dSkeletonEditorCfg){.at = skeleton_call_tree_row_lined(&(SkeletonCallCfg){
                                             .state = args->state,
                                             .kinds = R2D_SKELETON_TREE_KIND(REDDO2D_TREE_ATTACHMENT),
                                             .line_u64 = args->line})});
    skeleton_step_bones_cleared_called(&(SkeletonStepCfg){
        .state = args->state, .owns = args->owns, .args = &(R2dSkeletonEditorCfg){.key = EMBED_NULL}});
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        (void)skeleton_act_bones_picked_called(&(SkeletonActCfg){
            .state = args->state,
            .owns = args->owns,
            .args = &(R2dSkeletonEditorCfg){.line = (unsigned long long)args->line + args->count - at - 1u}});
    }
    skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = args->line});
    skeleton_act_vertices_shaped_called(
        &(SkeletonActCfg){.state = args->state,
                          .owns = args->owns,
                          .args = &(R2dSkeletonEditorCfg){.key = args->key, .line = args->line}});
}

unsigned int skeleton_step_files_skinned(const SkeletonStepCfg *args)
{
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    ParentRead read = {.run = {.drag = R2D_TEXT_JOINED},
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
        .run = &read.run,
        .lined = 1});
    const unsigned int moved =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &read.run});
    return (moved != 0u) ? moved : args->line;
}

unsigned int skeleton_step_files_images_dropped(const SkeletonStepCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < args->owns->tree->rows; at += 1u)
    {
        count += args->owns->tree->tree[at].media_lit;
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
    const char **const words =
        g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(char *), g_skeleton_owner);
    if (words == EMBED_NULL)
    {
        return 0u;
    }
    unsigned int put = 0u;
    for (unsigned int at = 0u; put < count; at += 1u)
    {
        words[put] = args->owns->tree->tree[at].name;
        put += args->owns->tree->tree[at].media_lit;
    }
    FilesDrop drop = {.change = {.run = {.drag = skinned ? R2D_TEXT_BEGUN : R2D_TEXT_ALONE},
                                 .words = words,
                                 .count = count,
                                 .slot = REDDO2D_NONE,
                                 .bone = REDDO2D_NONE,
                                 .attachment = REDDO2D_NONE},
                      .row = args->row,
                      .x = args->x,
                      .y = args->y};
    const unsigned long long target = skinned ? args->owns->tree->tree[args->row].id : 0ULL;
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_files_images_made_used,
                                      &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &drop},
        .run = &drop.change.run,
        .setup = 1});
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
    skeleton_step_files_selected(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .key = args->key, .line = line, .count = count});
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
    VerbaLinea named = mmgr_line_over(word, EMBED_SIZEOF(word));
    statement_name_put(&named, args->state->tree->tree[args->state->picked->file_row].name);
    (void)mmgr_line_finish(&named);
    const unsigned int line = args->state->tree->tree[args->row].line;
    return skeleton_step_line_word_put(&(SkeletonStepCfg){.state = args->state,
                                                          .owns = args->owns,
                                                          .key = args->key,
                                                          .line = line,
                                                          .key_word = "audio",
                                                          .word = word,
                                                          .drag = R2D_TEXT_ALONE})
               ? line
               : 0u;
}

unsigned int skeleton_step_files_dropped_called(const SkeletonStepCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    if ((args->args->at >= args->owns->tree->rows) || (args->state->picked->file_row >= args->owns->tree->rows) ||
        (editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0u;
    }
    if (args->owns->tree->tree[args->state->picked->file_row].kind == REDDO2D_TREE_SOUND)
    {
        return skeleton_step_files_sound_dropped(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .key = args->args->key, .row = args->args->at});
    }
    const unsigned int kind = args->owns->tree->tree[args->args->at].kind;
    const int takes = (kind == REDDO2D_TREE_BONE) || (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_DRAWN) ||
                      (kind == REDDO2D_TREE_ATTACHMENT) || (kind == REDDO2D_TREE_PLACEHOLDER) ||
                      (kind == REDDO2D_TREE_VACANT);
    return takes ? skeleton_step_files_images_dropped(&(SkeletonStepCfg){.state = args->state,
                                                                         .owns = args->owns,
                                                                         .key = args->args->key,
                                                                         .row = args->args->at,
                                                                         .x = 0.0f,
                                                                         .y = 0.0f})
                 : 0u;
}

void skeleton_step_replace_found(const SkeletonStepCfg *args)
{
    if (!args->owns->replace->open)
    {
        return;
    }
    if (args->fresh)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->replace->off, .val = 0,
                   .bytes = EMBED_SIZEOF(args->owns->replace->off));
        args->owns->replace->matches.first = 0u;
        args->owns->replace->refused = 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &count});
    R2dSkeletonReplaceRead read = skeleton_work_replace_read_begun(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .nodes = nodes, .count = count, .puts = 0});
    skeleton_text_used(&(SkeletonTextCfg){
        .key = args->state->editor->key,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_replace_read_used, &(SkeletonCallCfg){.state = args->state}, &read},
        .run = &read.run,
        .lined = 1});
    if (nodes != EMBED_NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    args->owns->replace->aged = 0;
}

void skeleton_step_replace_followed(const SkeletonStepCfg *args)
{
    if (args->owns->replace->open && args->owns->replace->aged)
    {
        skeleton_call_replace_missing_found(&(SkeletonCallCfg){.state = args->state, .owns = args->owns});
        skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .fresh = 1});
    }
}

void skeleton_step_replace_typed(const SkeletonStepCfg *args)
{
    if (!args->owns->replace->open || !skeleton_read_replace_fielded(&(SkeletonReadCfg){.state = args->state}))
    {
        return;
    }
    const int finds = args->state->field->field == R2D_SKELETON_FIELD_FIND;
    char *const text = finds ? args->owns->replace->settings.find : args->owns->replace->settings.with;
    // the text of a field is shorter than its room
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = args->state->field->field_text,
               .bytes = args->state->field->field_length);
    text[args->state->field->field_length] = '\0';
    args->owns->replace->refused = 0;
    skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .fresh = finds});
}

void skeleton_step_replace_checked_called(const SkeletonStepCfg *args)
{
    if (args->args->every)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->replace->off, .val = (args->args->on != 0) ? 0 : 0xff,
                   .bytes = EMBED_SIZEOF(args->owns->replace->off));
    }
    else if (args->args->at < args->owns->replace->matches.count)
    {
        args->owns->replace->off[args->args->at / 64u] ^= 1ULL << (args->args->at % 64u);
    }
    args->owns->replace->refused = 0;
    skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .fresh = 0});
}

unsigned int skeleton_step_replace_selected_called(const SkeletonStepCfg *args)
{
    (void)args->args;
    const unsigned int lead =
        skeleton_step_rows_lead_kept(&(SkeletonStepCfg){.state = args->state, .owns = args->owns});
    if (!args->state->replace->open)
    {
        return 0u;
    }
    unsigned int *const nodes = g_platform_guard->temporary_buf_alloc(
        ((embed_word)args->state->replace->matches.count + 1u) * EMBED_SIZEOF(unsigned int), g_skeleton_owner);
    if (nodes == EMBED_NULL)
    {
        return 0u;
    }
    const unsigned int count =
        r2d_skeleton_replace_nodes(&args->state->replace->matches, args->state->replace->off, nodes);
    unsigned int line = 0u;
    if (count != 0u)
    {
        skeleton_step_rows_chosen(&(SkeletonStepCfg){
            .state = args->state, .owns = args->owns, .nodes_out = nodes, .count = count, .alone = 1});
        line = skeleton_step_rows_led(&(SkeletonStepCfg){
            .state = args->state,
            .owns = args->owns,
            .next = skeleton_edit_rows_first_held(&(SkeletonEditCfg){.state = args->state, .owns = args->owns}),
            .lead = lead});
    }
    g_platform_guard->buf_release(nodes, g_skeleton_owner);
    return line;
}

int skeleton_step_replace_put_called(const SkeletonStepCfg *args)
{
    if (!args->owns->replace->open)
    {
        return 0;
    }
    unsigned int count = 0u;
    unsigned int *const nodes = skeleton_step_tree_nodes_taken(
        &(SkeletonStepCfg){.state = args->state, .owns = args->owns, .count_out = &count});
    R2dSkeletonReplaceRead read = skeleton_work_replace_read_begun(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .nodes = nodes, .count = count, .puts = 1});
    // a new name changes the identity of its row, and each row keeps its state at its place
    (*args->owns->rows_staying) = args->owns->tree->rows;
    const int changed = skeleton_step_run_stayed(
        &(SkeletonStepCfg){.state = args->state,
                           .owns = args->owns,
                           .key = args->args->key,
                           .run = &read.run,
                           .lined = 1,
                           .use = skeleton_text_use,
                           .context = &(SkeletonTextUse){skeleton_call_replace_read_used,
                                                         &(SkeletonCallCfg){.state = args->state}, &read}});
    (*args->owns->rows_staying) = 0u;
    if (nodes != EMBED_NULL)
    {
        g_platform_guard->buf_release(nodes, g_skeleton_owner);
    }
    // names that the judge let go can still not read together, and then each arrow has the color of an error
    args->owns->replace->refused = !changed && (read.run.lines != EMBED_NULL);
    skeleton_step_replace_found(&(SkeletonStepCfg){.state = args->state, .owns = args->owns, .fresh = changed});
    return changed;
}
