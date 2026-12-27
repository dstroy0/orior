// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_step_merge.c: the drop of a skin or of a skin placeholder on a skin, as Spine 4.3 has it. The skin takes a
// copy of each attachment, with its bones and its constraints. The pane of Duplicate asks for the options first.
//
// The attachments that the copies replace go first, with their keys. The copies follow, then the bones and the
// constraints. All of it is one step of undo. A mesh of the skin stays where a linked mesh has it as its
// parent, as for Set Parent. The copy for its placeholder then stays out
#include "skeleton_step.h"

// the most nodes of a drop: an attachment for each placeholder, and the bones and the constraints of a skin
#define MERGE_NODES (REDDO2D_ATTACHMENTS + REDDO2D_BONES + REDDO2D_CONSTRAINTS)

// What a drop does, read from the skeleton. First come the copy, and the attachments that go with their count. Then
// come the bones and the constraints of the source after them, with their count. `skin` is the node of the skin that
// takes the drop, and `goes` is 1 where an attachment has a copy
typedef struct
{
    const R2dSkeletonSkinCopy *copy;
    unsigned int *nodes;
    unsigned int count;
    unsigned int links;
    unsigned int skin;
    int goes;
} MergeRead;

// 1 where a linked mesh of `skeleton` has the attachment `at` as its parent
static int merge_parent(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    int parent = 0;
    for (unsigned int one = 0u; !parent && (one < skeleton->count.attachments); one += 1u)
    {
        parent = (skeleton->attachments[one].type == REDDO2D_ATTACHMENT_LINKEDMESH) &&
                 (skeleton->attachments[one].parent == at);
    }
    return parent;
}

// the nodes of the drop at `context`, a MergeRead
static void merge_read(const Reddo2dSkeleton *skeleton, void *context)
{
    MergeRead *const read = (MergeRead *)context;
    const unsigned int from = r2d_skeleton_skin_copy.place(skeleton, read->copy->skin);
    const unsigned int into = r2d_skeleton_skin_copy.place(skeleton, read->copy->into);
    if ((from == REDDO2D_NONE) || (into == REDDO2D_NONE) || (from == into))
    {
        return;
    }
    read->skin = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, into);
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        if ((one->skin != from) || !r2d_skeleton_skin_copy.takes(skeleton, read->copy, at))
        {
            continue;
        }
        const unsigned int old = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                            .name = one->name, .skin = into, .slot = one->slot);
        const int stays = (old != REDDO2D_NONE) && merge_parent(skeleton, old);
        read->goes = read->goes || !stays;
        if ((old != REDDO2D_NONE) && !stays)
        {
            read->nodes[read->count] = REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, old);
            read->count += 1u;
        }
    }
    // a placeholder takes no bone and no constraint with it
    const unsigned int links = (read->copy->slot == REDDO2D_NONE) ? skeleton->skins[from].links : 0u;
    for (unsigned int at = 0u; (at < links) && ((read->count + at) < MERGE_NODES); at += 1u)
    {
        read->nodes[read->count + at] = skeleton->links[skeleton->skins[from].first_link + at];
        read->links += 1u;
    }
}

int skeleton_step_merge_opened_called(const SkeletonStepCfg *args)
{
    const SkeletonTree *const tree = args->state->tree;
    SkeletonPicked *const picked = args->owns->picked;
    const unsigned int from = args->args->at;
    const unsigned int into = args->args->to;
    if ((from >= tree->rows) || (into >= tree->rows) || (from == into) ||
        (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return 0;
    }
    const int placeholder = tree->tree[from].kind == REDDO2D_TREE_PLACEHOLDER;
    // the slot of a placeholder is the first row over it that is a slot
    unsigned int slot = from;
    while (placeholder && (slot > 0u) && (tree->tree[slot].kind != REDDO2D_TREE_SLOT))
    {
        slot -= 1u;
    }
    const char *const source = placeholder ? args->state->skins->active : tree->tree[from].name;
    if ((source[0] == '\0') || (tree->tree[into].kind != REDDO2D_TREE_SKIN) ||
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = source, .other = tree->tree[into].name,
                   .cap = REDDO2D_CHAIN_BYTES))
    {
        return 0;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = picked->merge_from, .src = source, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = picked->merge_into, .src = tree->tree[into].name,
               .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = picked->merge_name, .src = placeholder ? tree->tree[from].name : "",
               .cap = REDDO2D_CHAIN_BYTES);
    picked->merge_slot = placeholder ? tree->tree_places[slot] : REDDO2D_NONE;
    R2dSkeletonSkinCopy copy = skeleton_read_merge_copy(&(SkeletonReadCfg){.state = args->state});
    skeleton_text_used(
        &(SkeletonTextCfg){.key = args->args->key, .use = r2d_skeleton_skin_copy.offered, .context = &copy});
    picked->duplicate_offers = copy.options;
    picked->duplicate_open = 1;
    return 1;
}

unsigned int skeleton_step_merge_put(const SkeletonStepCfg *args)
{
    R2dSkeletonSkinCopy copy = skeleton_read_merge_copy(&(SkeletonReadCfg){.state = args->state});
    // the pane is of Duplicate again after this drop
    char into[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = into, .src = copy.into, .cap = EMBED_SIZEOF(into));
    args->owns->picked->merge_into[0] = '\0';
    copy.into = into;
    MergeRead read = {
        .copy = &copy,
        .nodes = g_platform_guard->temporary_buf_alloc(MERGE_NODES * EMBED_SIZEOF(unsigned int), g_skeleton_owner)};
    if (read.nodes == EMBED_NULL)
    {
        return 0u;
    }
    skeleton_text_used(&(SkeletonTextCfg){.key = args->key, .use = merge_read, .context = &read});
    unsigned int line = 0u;
    if (read.count != 0u)
    {
        R2dSkeletonTreeEditRead gone = skeleton_work_tree_edit_read_begun(
            &(SkeletonWorkCfg){.state = args->state, .action_u32 = R2D_SKELETON_TREE_DELETE});
        gone.options = 0u;
        gone.nodes = read.nodes;
        gone.count = read.count;
        gone.run.drag = R2D_TEXT_BEGUN;
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->key, .use = r2d_skeleton_tree_edit_put, .context = &gone, .run = &gone.run, .lined = 1});
        line = skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &gone.run});
    }
    const int cleared = line != 0u;
    if (read.goes)
    {
        copy.run.drag = cleared ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN;
        skeleton_text_used(&(SkeletonTextCfg){
            .key = args->key, .use = r2d_skeleton_skin_copy.made, .context = &copy, .run = &copy.run, .lined = 1});
        line = skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = &copy.run});
    }
    if (read.goes && (line == 0u))
    {
        if (cleared)
        {
            // the copies do not go, and the attachments of the skin come back
            char why[ERR_MSG_MAX_LEN];
            VerbaLinea err_msg = mmgr_line_over(why, EMBED_SIZEOF(why));
            (void)EMBED_CALL(r2d_text.stepped, R2dTextCfg, .key = args->key, .name = "undo", .err_msg = &err_msg);
        }
        read.links = 0u;
    }
    for (unsigned int at = 0u; at < read.links; at += 1u)
    {
        const int linked = skeleton_act_link_nodes_written(
            &(SkeletonActCfg){.state = args->state,
                              .key = args->key,
                              .one = read.skin,
                              .other = read.nodes[read.count + at],
                              .first = (line != 0u) ? R2D_TEXT_JOINED : R2D_TEXT_BEGUN});
        line = ((line == 0u) && linked) ? 1u : line;
    }
    g_platform_guard->buf_release(read.nodes, g_skeleton_owner);
    if (line == 0u)
    {
        return 0u;
    }
    job_ring_run(args->state->jobs->ring, args->state->jobs->tree_read, EMBED_NULL);
    // the skin that took the drop is the selection
    const SkeletonTree *const tree = args->state->tree;
    for (unsigned int row = 0u; row < tree->rows; row += 1u)
    {
        const int own = (tree->tree[row].kind == REDDO2D_TREE_SKIN) &&
                        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = tree->tree[row].name, .other = into,
                                   .cap = EMBED_SIZEOF(into));
        line = own ? tree->tree[row].line : line;
        args->owns->picked->skin_row = own ? row : args->owns->picked->skin_row;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->owns->picked->skin_picked, .src = into,
               .cap = REDDO2D_CHAIN_BYTES);
    return line;
}
