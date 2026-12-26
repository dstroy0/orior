// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_act_tree.c: the changes of the panes of the tree
#include "skeleton_act.h"

int skeleton_act_files_path_put(const SkeletonActCfg *args)
{
    static const char *const s_words[REDDO2D_MEDIA_KINDS] = {"images", "audio"};
    Position cursor = {0ULL, 0ULL};
    const int held = EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->key, .cursor = &cursor);
    R2dSkeletonChangeHead change = {.key_word = s_words[args->kind % REDDO2D_MEDIA_KINDS], .word = args->path};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key, .use = r2d_skeleton_change.head, .context = &change, .run = &change.run});
    const unsigned int line =
        skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &change.run});
    if (line == 0u)
    {
        return 0;
    }
    if (held)
    {
        // a cursor past the statement moves with its own line
        const int past = (cursor.line + 1ULL) > (unsigned long long)line;
        const long long moved = (long long)cursor.line + (past ? change.moves : 0);
        skeleton_work_cursor_placed(
            &(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = (unsigned long long)moved + 1ULL});
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    return 1;
}

void skeleton_act_tree_edit_shown(const SkeletonActCfg *args)
{
    *args->shown_out_tree_edit_shown = (R2dSkeletonTreeEditShown){
        .action = args->state->tree_edit->action,
        .actions = skeleton_call_tree_actions_offered(&(SkeletonCallCfg){.state = args->state}),
        .offers = r2d_skeleton_tree_edit_rows(args->state->tree_edit->offers),
        .options = r2d_skeleton_tree_edit_rows(args->state->tree_edit->options),
        .name = args->state->tree_edit->name,
        .typed = args->state->tree_edit->typed,
        .note = args->state->tree_edit->note};
    const unsigned int one = skeleton_call_tree_row_one(&(SkeletonCallCfg){.state = args->state});
    const int several = skeleton_read_tree_rows_among(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int row = 0u; row < args->state->tree->rows; row += 1u)
    {
        const int own = (row == one) || (several && (args->state->tree->tree[row].selected != 0u));
        args->shown_out_tree_edit_shown->related |= own ? args->state->tree->tree[row].related : 0u;
    }
}

int skeleton_act_link_lines_written(const SkeletonActCfg *args)
{
    // the cell holds a statement for each skin that the press writes, and one for the record
    args->read_skin_link->room = r2d_skeleton_skin_link_room(args->read_skin_link);
    args->read_skin_link->cell = g_platform_guard->temporary_buf_alloc(
        (size_t)args->read_skin_link->room * R2D_SKELETON_SKIN_LINK_BYTES, g_skeleton_owner);
    if (args->read_skin_link->cell == NULL)
    {
        return 0;
    }
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key,
                     .each = skeleton_call_link_text_read_used,
                     .context = &(SkeletonTextUse){.call = &(SkeletonCallCfg){.state = args->state},
                                                   .context = args->read_skin_link});
    unsigned int drag = args->first;
    int written = 0;
    for (unsigned int at = 0u; at < args->read_skin_link->count; at += 1u)
    {
        const R2dSkeletonSkinLinkLine *const one = &args->read_skin_link->lines[at];
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = one->put,
                                    .length = one->length,
                                    .from = {one->line, 0ULL},
                                    .to = {one->line, one->units},
                                    .drag = drag};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        const int taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &replaced,
                                     .err_msg = &err_msg) != 0;
        written = written || taken;
        // the first write begins the step of undo, and the next joins it
        drag = taken ? VIEW_DRAG_MOVED : drag;
    }
    g_platform_guard->buf_release(args->read_skin_link->cell, g_skeleton_owner);
    return written;
}

int skeleton_act_link_written(const SkeletonActCfg *args)
{
    if (args->state->picked->link_place == REDDO2D_NONE)
    {
        return 0;
    }
    // the skin of the row is under REDDO2D_SKINS, and so the shift stays inside the word
    const unsigned long long row_skin =
        (args->state->picked->link_skin != REDDO2D_NONE) ? (1ULL << (args->state->picked->link_skin & 63u)) : 0ULL;
    R2dSkeletonSkinLink read = {.kind = args->state->picked->link_kind,
                                .place = args->state->picked->link_place,
                                .skin = REDDO2D_NONE,
                                .adds = args->adds,
                                .removes =
                                    args->state->picked->link_every ? args->state->tree->skins_opened : row_skin};
    return skeleton_act_link_lines_written(
        &(SkeletonActCfg){.state = args->state, .key = args->key, .read_skin_link = &read, .first = VIEW_DRAG_BEGUN});
}

int skeleton_act_link_nodes_written(const SkeletonActCfg *args)
{
    const int leads = REDDO2D_SKELETON_KIND(args->one) == REDDO2D_SKELETON_SKIN;
    const unsigned int skin = leads ? args->one : args->other;
    const unsigned int record = leads ? args->other : args->one;
    const int bone = REDDO2D_SKELETON_KIND(record) == REDDO2D_SKELETON_BONE;
    if ((REDDO2D_SKELETON_KIND(skin) != REDDO2D_SKELETON_SKIN) ||
        (!bone && (REDDO2D_SKELETON_KIND(record) != REDDO2D_SKELETON_CONSTRAINT)))
    {
        return 0;
    }
    R2dSkeletonSkinLink read = {.kind = bone ? REDDO2D_TREE_BONE : REDDO2D_TREE_CONSTRAINT,
                                .place = REDDO2D_SKELETON_INDEX(record),
                                .skin = REDDO2D_SKELETON_INDEX(skin),
                                .adds = 1};
    return skeleton_act_link_lines_written(
        &(SkeletonActCfg){.state = args->state, .key = args->key, .read_skin_link = &read, .first = args->first});
}

unsigned int skeleton_act_attachment_parent_put(const SkeletonActCfg *args)
{
    args->read_out->run = (R2dSkeletonRun){.drag = args->joins ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN};
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->key, .use = args->use, .context = args->read_out, .run = &args->read_out->run});
    return skeleton_read_run_put(
        &(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &args->read_out->run});
}

void skeleton_act_picks_emptied(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_picks->bone_picks, .val = 0u,
               .bytes = sizeof(args->own_picks->bone_picks));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->own_picks->slot_picks, .val = 0u,
               .bytes = sizeof(args->own_picks->slot_picks));
    args->own_picks->pick_bones = editor->head.bones;
    args->own_picks->pick_next = 0u;
}

void skeleton_act_picks_put(const SkeletonActCfg *args)
{
    skeleton_act_picks_emptied(&(SkeletonActCfg){.state = args->state, .own_picks = args->own_picks});
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->own_picks->bone_picks, .src = args->picks,
               .bytes = sizeof(args->own_picks->bone_picks));
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    args->own_picks->pick_cursor = args->line_u64 - 1ULL;
    args->own_picks->pick_next = skeleton_read_bone_count(&(SkeletonReadCfg){.state = args->state});
}

unsigned int skeleton_act_resize_answered_called(const SkeletonActCfg *args)
{
    if (skeleton_read_resize_shown(&(SkeletonReadCfg){.state = args->state}) == NULL)
    {
        return 0u;
    }
    const Reddo2dEditCfg change = {.image_width = args->own_picked->resize_size[0],
                                   .image_height = args->own_picked->resize_size[1],
                                   .options = (args->args->at != 0u) ? REDDO2D_MESH_CONTENTS : 0u};
    const unsigned int line =
        skeleton_act_mesh_line_changed(&(SkeletonActCfg){.state = args->state,
                                                         .own_mesh_made = args->own_mesh_made,
                                                         .own_mesh_text = args->own_mesh_text,
                                                         .own_physics = args->own_physics,
                                                         .own_weights_kept = args->own_weights_kept,
                                                         .own_weights_made = args->own_weights_made,
                                                         .own_weights_other = args->own_weights_other,
                                                         .key = args->args->key,
                                                         .line = args->own_picked->resize_line,
                                                         .change_out = reddo2d_edit_mesh.resized,
                                                         .args_read = &change,
                                                         .drag = VIEW_DRAG_NONE});
    args->own_picked->resize_line = 0u;
    if (line != 0u)
    {
        // the rows take their new lines, and the next mesh with a larger image has its question
        job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, NULL);
    }
    return line;
}

void skeleton_act_skin_states(const SkeletonActCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    for (unsigned int row = 0u; row < args->own_tree->rows; row += 1u)
    {
        const unsigned int shown =
            (args->own_tree->tree_places[row] == editor->skin) ? R2D_SKELETON_TREE_DOT_ON : R2D_SKELETON_TREE_DOT_OFF;
        // the skin icon of a bone or a constraint stays
        const unsigned int kept = (args->own_tree->tree[row].dot == R2D_SKELETON_TREE_DOT_SKIN)
                                      ? R2D_SKELETON_TREE_DOT_SKIN
                                      : R2D_SKELETON_TREE_DOT_NONE;
        args->own_tree->tree[row].dot = r2d_skeleton_pins.dotted(&args->own_tree->tree[row]) ? shown : kept;
        if (args->own_tree->tree[row].kind == REDDO2D_TREE_ANIMATION)
        {
            args->own_tree->tree[row].dot =
                skeleton_read_animation_shown(&(SkeletonReadCfg){.state = args->state, .row = row})
                    ? R2D_SKELETON_TREE_DOT_ON
                    : R2D_SKELETON_TREE_DOT_OFF;
        }
    }
}
