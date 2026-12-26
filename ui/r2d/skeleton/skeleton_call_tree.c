// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_call_tree.c: the calls of the view on the panes of the tree
#include "skeleton_call.h"

unsigned int skeleton_call_tree_row_lined(const SkeletonCallCfg *args)
{
    return SKELETON_READ_FOUND(r2d_skeleton_tree_find.lined, .kinds = args->kinds, .line = args->line_u64);
}

void skeleton_call_choose_skeleton_read(const SkeletonCallCfg *args)
{
    Reddo2dPose *const pose = skeleton_work_pose_made(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = args->skeleton});
    if (pose == NULL)
    {
        return;
    }
    ((R2dSkeletonChooseRead *)args->context)->pose = pose;
    r2d_skeleton_choose_made(args->skeleton, args->context);
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

void skeleton_call_choose_skeleton_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_choose_skeleton_read(&own);
}

int skeleton_call_files_browsing_called(const SkeletonCallCfg *args)
{
    (void)args->args_read;
    const unsigned int kind = skeleton_read_files_kind(&(SkeletonReadCfg){.state = args->state});
    if ((kind == REDDO2D_MEDIA_KINDS) ||
        !EMBED_CALL(r2d_skeleton_exporter.asked, R2dSkeletonExporterCfg, .at = R2D_SKELETON_EXPORTER_MEDIA_FOLDER))
    {
        return 0;
    }
    (*args->owns->files_browsing) = kind;
    return 1;
}

unsigned int skeleton_call_tree_row_one(const SkeletonCallCfg *args)
{
    const unsigned int picked = skeleton_read_picked_row(&(SkeletonReadCfg){.state = args->state});
    if (picked != REDDO2D_NONE)
    {
        return picked;
    }
    const unsigned long long line = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    if ((args->state->picked->attachment_row < args->state->tree->rows) &&
        ((unsigned long long)args->state->tree->tree[args->state->picked->attachment_row].line == line))
    {
        return args->state->picked->attachment_row;
    }
    const unsigned int row = skeleton_call_tree_row_lined(
        &(SkeletonCallCfg){.state = args->state, .kinds = R2D_SKELETON_TREE_KINDS_RECORDS, .line_u64 = line});
    // the cursor stands on the active animation while nothing is the selection
    const int active = args->state->picked->deselected && (row < args->state->tree->rows) &&
                       (args->state->tree->tree[row].kind == REDDO2D_TREE_ANIMATION);
    return active ? args->state->tree->rows : row;
}

void skeleton_call_row_sets_emptied(const SkeletonCallCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->row_sets, .val = 0, .bytes = sizeof((*args->owns->row_sets)));
    args->owns->row_sets->node = REDDO2D_NONE;
    args->owns->row_sets->cursor = REDDO2D_NONE;
    args->owns->row_sets->held = REDDO2D_NONE;
}

void skeleton_call_tree_animation_read(const SkeletonCallCfg *args)
{
    R2dSkeletonTreeEditRead *const read = (R2dSkeletonTreeEditRead *)args->context;
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton});
    read->run.line = (animation != REDDO2D_NONE) ? args->skeleton->animations[animation].line : 1u;
}

void skeleton_call_tree_animation_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_tree_animation_read(&own);
}

void skeleton_call_folder_vacant_read(const SkeletonCallCfg *args)
{
    R2dSkeletonFolderCfg own = *(const R2dSkeletonFolderCfg *)args->context;
    own.skeleton_read = args->skeleton;
    (void)r2d_skeleton_folder.vacant(&own);
}

void skeleton_call_folder_vacant_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_folder_vacant_read(&own);
}

int skeleton_call_folder_offered(const SkeletonCallCfg *args)
{
    const unsigned int row = skeleton_call_tree_row_one(args);
    if ((row >= args->state->tree->rows) ||
        (args->state->picked->link_under && skeleton_read_link_held(&(SkeletonReadCfg){.state = args->state})) ||
        args->state->picked->skin_adding)
    {
        return 0;
    }
    const unsigned int kind = args->state->tree->tree[row].kind;
    return (kind == REDDO2D_TREE_EVENT) || (kind == REDDO2D_TREE_ANIMATION) || (kind == REDDO2D_TREE_CONSTRAINT) ||
           (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_DRAWN) ||
           ((kind == REDDO2D_TREE_SKIN) && (args->state->tree->tree_places[row] != args->state->tree->skin_plain));
}

unsigned int skeleton_call_tree_actions_offered(const SkeletonCallCfg *args)
{
    const unsigned int every =
        (1u << R2D_SKELETON_TREE_DUPLICATE) | (1u << R2D_SKELETON_TREE_RENAME) | (1u << R2D_SKELETON_TREE_DELETE);
    if (args->state->picked->link_under && skeleton_read_link_held(&(SkeletonReadCfg){.state = args->state}))
    {
        return 0u;
    }
    unsigned int several = 0u;
    const int among = skeleton_read_tree_rows_among(&(SkeletonReadCfg){.state = args->state});
    for (unsigned int row = 0u; among && (row < args->state->tree->rows); row += 1u)
    {
        several |= args->state->tree->tree[row].selected;
    }
    const unsigned int node =
        skeleton_read_tree_row_node(&(SkeletonReadCfg){.state = args->state, .row = skeleton_call_tree_row_one(args)});
    const int plain = (node != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(node) == REDDO2D_SKELETON_SKIN) &&
                      (REDDO2D_SKELETON_INDEX(node) == args->state->tree->skin_plain);
    const unsigned int one =
        ((node != REDDO2D_NONE) || skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state})) ? every : 0u;
    return plain ? (1u << R2D_SKELETON_TREE_DUPLICATE) : ((several != 0u) ? every : one);
}

unsigned int skeleton_call_fold_stepped_called(const SkeletonCallCfg *args)
{
    const unsigned int lead = skeleton_call_tree_row_one(args);
    if ((lead >= args->state->tree->rows) || (args->state->tree->seen == 0u))
    {
        return (args->state->tree->seen != 0u) ? args->state->tree->tree_seen[0] : REDDO2D_NONE;
    }
    // the count of the rows on show before the lead row. The row after them is the lead row, or it is not on show
    const unsigned int before = skeleton_read_fold_place(&(SkeletonReadCfg){.state = args->state, .row = lead});
    if (args->args_read->on == 0)
    {
        return (before != 0u) ? args->state->tree->tree_seen[before - 1u] : REDDO2D_NONE;
    }
    const int seen = (before < args->state->tree->seen) && (args->state->tree->tree_seen[before] == lead);
    const unsigned int after = before + (seen ? 1u : 0u);
    return (after < args->state->tree->seen) ? args->state->tree->tree_seen[after] : REDDO2D_NONE;
}

void skeleton_call_link_put(const SkeletonCallCfg *args)
{
    R2dSkeletonSkinLink *const read = (R2dSkeletonSkinLink *)args->context;
    read->skin = (read->skin == REDDO2D_NONE)
                     ? skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton})
                     : read->skin;
    r2d_skeleton_skin_link_made(args->skeleton, read);
}

void skeleton_call_link_put_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_link_put(&own);
}

void skeleton_call_link_text_read(const SkeletonCallCfg *args)
{
    R2dSkeletonSkinLink *const read = (R2dSkeletonSkinLink *)args->args->context;
    // a text of a view is under REDDO2D_FILE_BYTES and fits an unsigned int
    read->text = args->args->text;
    read->length = (unsigned int)args->args->length;
    skeleton_text_read(&(SkeletonTextCfg){
        .key = args->state->editor->key,
        .text = args->args->text,
        .length = args->args->length,
        .use = skeleton_text_use,
        .context = &(SkeletonTextUse){skeleton_call_link_put_used, &(SkeletonCallCfg){.state = args->state}, read}});
}

void skeleton_call_link_text_read_used(const EachTextLengthCfg *args)
{
    const SkeletonTextUse *const held = (const SkeletonTextUse *)args->context;
    EachTextLengthCfg text = *args;
    text.context = held->context;
    SkeletonCallCfg own = *(const SkeletonCallCfg *)held->call;
    own.args = &text;
    skeleton_call_link_text_read(&own);
}

void skeleton_call_link_skins_read(const SkeletonCallCfg *args)
{
    const int bone = args->state->picked->link_kind == REDDO2D_TREE_BONE;
    *(unsigned long long *)args->context = EMBED_CALL(
        reddo2d_skeleton_line.skins, Reddo2dSkeletonLineCfg, .skeleton_read = args->skeleton,
        .kind = bone ? REDDO2D_SKELETON_BONE : REDDO2D_SKELETON_CONSTRAINT, .place = args->state->picked->link_place);
}

void skeleton_call_link_skins_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_link_skins_read(&own);
}

void skeleton_call_parent_made(const SkeletonCallCfg *args)
{
    ParentRead *const read = (ParentRead *)args->context;
    const int renewed = read->row == REDDO2D_NONE;
    const unsigned int target = renewed ? REDDO2D_NONE : args->state->tree->tree_places[read->row];
    // the row is of the last read of the tree, and an edit of the text can move its record
    const int stays =
        renewed || ((target < args->skeleton->count.attachments) &&
                    (args->skeleton->attachments[target].line == args->state->tree->tree[read->row].line));
    if (stays)
    {
        EMBED_CALL(r2d_skeleton_attachment_change.parented, R2dSkeletonAttachmentChangeCfg,
                   .skeleton_read = args->skeleton, .run = &read->run, .line = read->line,
                   .skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton}),
                   .target = target,
                   .copies = !renewed && (args->state->tree->tree[read->row].kind == REDDO2D_TREE_ATTACHMENT));
    }
}

void skeleton_call_parent_made_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_parent_made(&own);
}

void skeleton_call_files_images_made(const SkeletonCallCfg *args)
{
    FilesDrop *const drop = (FilesDrop *)args->context;
    R2dSkeletonChangeImages *const change = &drop->change;
    if (drop->row == REDDO2D_NONE)
    {
        Reddo2dPose *const pose = (args->skeleton->count.bones != 0u)
                                      ? skeleton_work_pose_made(&(SkeletonWorkCfg){
                                            .state = args->state, .owns = args->owns, .skeleton = args->skeleton})
                                      : NULL;
        if (pose != NULL)
        {
            change->bone = 0u;
            change->pose_read = pose;
            change->x = drop->x;
            change->y = drop->y;
            r2d_skeleton_change.images(args->skeleton, change);
            g_platform_guard->buf_release(pose, g_skeleton_owner);
        }
        return;
    }
    const unsigned int place = args->state->tree->tree_places[drop->row];
    const unsigned int kind = args->state->tree->tree[drop->row].kind;
    const int bone = kind == REDDO2D_TREE_BONE;
    const int slot = (kind == REDDO2D_TREE_SLOT) || (kind == REDDO2D_TREE_DRAWN);
    const unsigned int count =
        bone ? args->skeleton->count.bones : (slot ? args->skeleton->count.slots : args->skeleton->count.attachments);
    if (place >= count)
    {
        return;
    }
    const unsigned int line =
        bone ? args->skeleton->bones[place].line
             : (slot ? args->skeleton->slots[place].line : args->skeleton->attachments[place].line);
    if (line != args->state->tree->tree[drop->row].line)
    {
        return;
    }
    change->bone = bone ? place : REDDO2D_NONE;
    change->slot = slot ? place : (bone ? REDDO2D_NONE : args->skeleton->attachments[place].slot);
    change->attachment = (kind == REDDO2D_TREE_ATTACHMENT) ? place : REDDO2D_NONE;
    r2d_skeleton_change.images(args->skeleton, change);
}

void skeleton_call_files_images_made_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_files_images_made(&own);
}

void skeleton_call_replace_missing_read(const SkeletonCallCfg *args)
{
    (void)args->context;
    char folder[PATH_MAX_LEN];
    skeleton_read_folder(&(SkeletonReadCfg){.state = args->state, .folder = folder});
    (void)EMBED_CALL(reddo2d_art.missing, Reddo2dArtCfg, .folder = folder, .skeleton_read = args->skeleton,
                     .missing_out = args->owns->replace->missing, .owner = g_skeleton_owner);
}

void skeleton_call_replace_missing_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_replace_missing_read(&own);
}

void skeleton_call_replace_read(const SkeletonCallCfg *args)
{
    R2dSkeletonReplaceRead *const read = (R2dSkeletonReplaceRead *)args->context;
    read->skin = skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = args->skeleton});
    r2d_skeleton_replace_read(args->skeleton, read);
}

void skeleton_call_replace_read_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonCallCfg own = *(const SkeletonCallCfg *)call;
    own.skeleton = skeleton;
    own.context = context;
    skeleton_call_replace_read(&own);
}

void skeleton_call_replace_missing_found(const SkeletonCallCfg *args)
{
    if (((args->owns->replace->settings.options >> R2D_SKELETON_REPLACE_MISSING) & 1u) != 0u)
    {
        R2dSkeletonTreeEditRead read = {.action = R2D_SKELETON_TREE_NONE};
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->state->editor->key,
            .use = skeleton_text_use,
            .context = &(SkeletonTextUse){skeleton_call_replace_missing_read_used,
                                          &(SkeletonCallCfg){.state = args->state, .owns = args->owns}, &read},
            .run = &read.run,
            .lined = 1});
    }
}

int skeleton_call_rows_held_called(const SkeletonCallCfg *args)
{
    const int graph = skeleton_read_foot(&(SkeletonReadCfg){.state = args->state}) == R2D_SKELETON_EDITOR_GRAPH;
    args->owns->row_sets->held = REDDO2D_NONE;
    if (args->args_read->at >= (graph ? args->state->graph->graph_rows : args->state->dopesheet->sheet_rows))
    {
        return 0;
    }
    const unsigned int kind = graph ? args->state->graph->graph[args->args_read->at].kind
                                    : args->state->dopesheet->sheet[args->args_read->at].kind;
    const unsigned int target = graph ? args->state->graph->graph[args->args_read->at].target
                                      : args->state->dopesheet->sheet[args->args_read->at].target;
    const int bone = (kind == REDDO2D_DOPESHEET_RECORD) && (REDDO2D_SKELETON_KIND(target) == REDDO2D_SKELETON_BONE);
    args->owns->row_sets->held = bone ? target : REDDO2D_NONE;
    args->owns->row_sets->held_line = graph ? args->state->graph->graph[args->args_read->at].item
                                            : args->state->dopesheet->sheet[args->args_read->at].item;
    args->owns->row_sets->held_moved = 0;
    return bone;
}

void skeleton_call_selects_read(const SkeletonCallCfg *args)
{
    *args->select = (SkeletonSelect){.id = 0ULL};
    // the lines of the rows count from 1, and the line of the cursor from 0
    const unsigned long long line = skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state});
    const unsigned int found = skeleton_call_tree_row_lined(
        &(SkeletonCallCfg){.state = args->state, .kinds = SELECTS_KINDS, .line_u64 = line});
    if (found == args->state->tree->rows)
    {
        return;
    }
    args->select->id = args->state->tree->tree[found].id;
    if (skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}))
    {
        args->select->bones = args->state->picks->pick_bones;
        args->select->first = skeleton_read_slot_first(&(SkeletonReadCfg){.state = args->state});
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->select->bone_picks, .src = args->state->picks->bone_picks,
                   .bytes = sizeof(args->select->bone_picks));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->select->slot_picks, .src = args->state->picks->slot_picks,
                   .bytes = sizeof(args->select->slot_picks));
    }
    if (args->state->shape->shape != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->select->vertex_picks, .src = args->state->shape->vertex_picks,
                   .bytes = sizeof(args->select->vertex_picks));
    }
}

void skeleton_call_selects_followed(const SkeletonCallCfg *args)
{
    SkeletonSelects *const selects = args->owns->selects;
    // a box on now selects at its release
    if (args->state->picks->bone_boxing)
    {
        return;
    }
    SkeletonSelect now;
    skeleton_call_selects_read(&(SkeletonCallCfg){.state = args->state, .select = &now});
    if ((now.id == 0ULL) ||
        ((selects->at != 0u) && skeleton_read_selects_same(&(SkeletonReadCfg){
                                    .state = args->state, .left = &now, .right = &selects->history[selects->at - 1u]})))
    {
        return;
    }
    if (selects->at == SELECTS_KEPT)
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &selects->history[0], .src = &selects->history[1],
                   .bytes = (SELECTS_KEPT - 1u) * sizeof(selects->history[0]));
        selects->at -= 1u;
    }
    selects->history[selects->at] = now;
    selects->at += 1u;
    selects->count = selects->at;
}

void skeleton_call_selects_cleared(const SkeletonCallCfg *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->selects, .val = 0, .bytes = sizeof((*args->owns->selects)));
}

void skeleton_call_lists_scrolled_called(const SkeletonCallCfg *args)
{
    if (args->args_read->at >= R2D_SKELETON_LISTS)
    {
        return;
    }
    const unsigned int count =
        skeleton_read_lists_shown(&(SkeletonReadCfg){.state = args->state}).count[args->args_read->at];
    // a turn of the wheel is a few rows, far inside an int
    const long long first = (long long)args->owns->skins->first[args->args_read->at] + (long long)args->args_read->rows;
    const long long last = (count > 0u) ? (long long)(count - 1u) : 0LL;
    // the first entry lies from 0 to the last one
    args->owns->skins->first[args->args_read->at] =
        (unsigned int)((first < 0LL) ? 0LL : ((first > last) ? last : first));
}

unsigned int skeleton_call_skin_new_written(const SkeletonCallCfg *args)
{
    // a new record goes into the picked folder in the same step of undo
    args->made_out->run.drag =
        skeleton_read_folder_picked(&(SkeletonReadCfg){.state = args->state}) ? VIEW_DRAG_BEGUN : VIEW_DRAG_NONE;
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key,
                                          .use = r2d_skeleton_change.block,
                                          .context = args->made_out,
                                          .run = &args->made_out->run,
                                          .lined = 1});
    return skeleton_read_run_put(
        &(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &args->made_out->run});
}
