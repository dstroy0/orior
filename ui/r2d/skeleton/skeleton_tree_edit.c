// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_edit.c: Delete, Rename and Duplicate of the selected nodes of the tree. The engine makes each change of
// the text (edit_tree.h)
#include "skeleton_tree_edit.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/pose.h"
#include "skeleton_folder.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"

// The room of the change of Duplicate. It is some times the text for the copies and their new names. Then comes a part
// for the keys of the draw order
#define TREE_COPY_TIMES 8u
#define TREE_COPY_ADDS (1u << 16u)
// the bytes that one use of a name takes at most: the new name, and a `path` with the old one
#define TREE_NAME_ADDS ((2u * REDDO2D_CHAIN_BYTES) + 16u)

// the options of the panes in the order of their rows, and those of each edit
static const unsigned int s_tree_options[R2D_SKELETON_TREE_OPTIONS] = {
    REDDO2D_DELETE_PLACEHOLDERS, REDDO2D_RENAME_SLOT,           REDDO2D_RENAME_ATTACHMENT, REDDO2D_RENAME_KEEP_PATH,
    REDDO2D_DUPLICATE_KEYS,      REDDO2D_DUPLICATE_CONSTRAINTS, REDDO2D_DUPLICATE_BONES};
static const unsigned int s_tree_action_options[R2D_SKELETON_TREE_ACTIONS] = {
    0u, REDDO2D_DUPLICATE_KEYS | REDDO2D_DUPLICATE_CONSTRAINTS | REDDO2D_DUPLICATE_BONES,
    REDDO2D_RENAME_SLOT | REDDO2D_RENAME_ATTACHMENT | REDDO2D_RENAME_KEEP_PATH, REDDO2D_DELETE_PLACEHOLDERS};
_Static_assert((R2D_SKELETON_TREE_DUPLICATE == 1u) && (R2D_SKELETON_TREE_RENAME == 2u) &&
                   (R2D_SKELETON_TREE_DELETE == 3u),
               "skeleton_tree_edit.c: the options of the tree stand in the order of its edits");

unsigned int r2d_skeleton_tree_edit_option(unsigned int row)
{
    return (row < R2D_SKELETON_TREE_OPTIONS) ? s_tree_options[row] : 0u;
}

unsigned int r2d_skeleton_tree_edit_rows(unsigned int options)
{
    unsigned int rows = 0u;
    for (unsigned int row = 0u; row < R2D_SKELETON_TREE_OPTIONS; row += 1u)
    {
        rows |= ((options & s_tree_options[row]) != 0u) ? (1u << row) : 0u;
    }
    return rows;
}

// The nodes of `read` that its edit takes, in the place of all of them. Rename takes the one that the pane asks for
static void tree_nodes_kept(const Reddo2dSkeleton *skeleton, R2dSkeletonTreeEditRead *read)
{
    unsigned int kept = 0u;
    for (unsigned int node = 0u; node < read->count; node += 1u)
    {
        const unsigned int place = read->nodes[node];
        const unsigned int kind = REDDO2D_SKELETON_KIND(place);
        const unsigned int at = REDDO2D_SKELETON_INDEX(place);
        const int bone = (kind == REDDO2D_SKELETON_BONE) && (at < skeleton->count.bones);
        const int rooted = bone && (skeleton->bones[at].parent == REDDO2D_NONE);
        const int plain = (kind == REDDO2D_SKELETON_SKIN) && (at == read->plain);
        const int stays =
            plain || ((read->action == R2D_SKELETON_TREE_DELETE) && rooted && (at == 0u)) ||
            ((read->action == R2D_SKELETON_TREE_DUPLICATE) && (rooted || (kind == REDDO2D_SKELETON_SKIN))) ||
            ((read->action == R2D_SKELETON_TREE_RENAME) && (node != read->at));
        read->nodes[kept] = place;
        kept += stays ? 0u : 1u;
    }
    read->count = kept;
}

// the options that the nodes of `read` have a use for in its edit, with the options that are on now
static unsigned int tree_offers_found(const Reddo2dSkeleton *skeleton, const R2dSkeletonTreeEditRead *read)
{
    return EMBED_CALL(reddo2d_edit_tree.offered, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                      .nodes_read = read->nodes, .nodes = read->count, .options = read->options) &
           s_tree_action_options[read->action];
}

// The change of Delete of the nodes of `read` onto its run, and what else goes into `gone`. The view of the read
// gives the lines that the records name, and no other line comes. 1, or 0 where nothing changes
static int tree_deleted(const Reddo2dSkeleton *skeleton, R2dSkeletonTreeEditRead *read, Reddo2dEditTreeGone *gone)
{
    const CellOwner *const owner = read->run.owner;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), owner);
    if (pose == NULL)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = pose, .skin = REDDO2D_NONE,
               .every_bone = 1);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
    // the new lines grow through the edit, and thus they go onto the movable tier. One cell then takes them at their
    // size
    PlatformText lines;
    platform_text_begun(&lines, REDDO2D_FILE_BYTES, platform_owner_place(owner), PLATFORM_TIER_MOVABLE);
    unsigned int places[2] = {0u, 0u};
    int made = EMBED_CALL(reddo2d_edit_tree.deleted, Reddo2dEditTreeCfg, .skeleton_read = skeleton, .pose_read = pose,
                          .lines = read->lines, .context = read->key, .nodes_read = read->nodes, .nodes = read->count,
                          .options = read->options & read->offers, .out = &lines.line, .places_out = places,
                          .pieces_out = EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = &read->run,
                                                   .way = REDDO2D_PIECES_GO),
                          .gone_out = gone, .owner = owner);
    g_platform_guard->buf_release(pose, owner);
    const size_t bytes = (size_t)platform_text_size(&lines);
    read->run.cell = made ? g_platform_guard->temporary_buf_alloc(bytes + 1u, owner) : NULL;
    made = (read->run.cell != NULL) && ((bytes == 0u) || platform_text_read(&lines, 0ULL, read->run.cell, bytes));
    platform_text_ended(&lines);
    read->run.bytes = bytes;
    read->run.line = made ? 1u : 0u;
    return made;
}

// the line of the pane of Delete, with the count of each kind of thing that goes besides the nodes
static void tree_note_put(const Reddo2dEditTreeGone *gone, R2dSkeletonTreeEditRead *read)
{
    const char *const words[3] = {"Constraints ", "Linked meshes ", "Attachment keys "};
    const unsigned int counts[3] = {gone->constraints, gone->linked_meshes, gone->attachment_keys};
    VerbaLinea line = {read->note, sizeof(read->note), 0u, NULL, NULL, 0u};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (counts[at] != 0u)
        {
            (void)mmgr_line_put_n(&line, "  ", (line.at != 0u) ? 2u : 0u);
            (void)mmgr_line_put_n(
                &line, words[at],
                EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = words[at], .cap = R2D_SKELETON_TREE_NOTE));
            mmgr_line_decimal(&line, counts[at], 1u);
        }
    }
    read->note[line.at] = '\0';
}

void r2d_skeleton_tree_edit_opened(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonTreeEditRead *const read = (R2dSkeletonTreeEditRead *)context;
    tree_nodes_kept(skeleton, read);
    if (read->count == 0u)
    {
        return;
    }
    const char *const name = EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                                        .nodes_read = read->nodes, .nodes = read->count);
    if (name == NULL)
    {
        return;
    }
    read->offers = tree_offers_found(skeleton, read);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->title, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    if (read->count > 1u)
    {
        // several nodes show their count in the place of a name
        VerbaLinea line = {read->title, sizeof(read->title), 0u, NULL, NULL, 0u};
        mmgr_line_decimal(&line, read->count, 1u);
        read->title[line.at] = '\0';
    }
    read->note[0] = '\0';
    read->ready = 1;
    if (read->action == R2D_SKELETON_TREE_DELETE)
    {
        Reddo2dEditTreeGone gone = {0u, 0u, 0u};
        read->ready = tree_deleted(skeleton, read, &gone);
        tree_note_put(&gone, read);
        EMBED_CALL(r2d_skeleton_run.ended, R2dSkeletonRunCfg, .run = &read->run);
        if (read->run.cell != NULL)
        {
            g_platform_guard->buf_release(read->run.cell, read->run.owner);
            read->run.cell = NULL;
        }
    }
}

void r2d_skeleton_tree_edit_offered(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonTreeEditRead *const read = (R2dSkeletonTreeEditRead *)context;
    tree_nodes_kept(skeleton, read);
    read->offers = tree_offers_found(skeleton, read);
}

// 1 where the names `one` and `other` are the same
static int tree_names_equal(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// the change of Rename of the one node of `read`, onto its run
static void tree_renamed(const Reddo2dSkeleton *skeleton, R2dSkeletonTreeEditRead *read)
{
    const char *const name = read->typed;
    // each place that holds the old name takes the new name at most, and an attachment takes a `path` too
    const size_t room =
        (size_t)read->run.length +
        ((EMBED_CALL(r2d_skeleton_run.names, R2dSkeletonRunCfg, .run = &read->run, .name = read->name) + 1u) *
         TREE_NAME_ADDS);
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, read->run.owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(reddo2d_edit_tree.renamed, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
                                // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                .text = read->run.text, .length = (unsigned int)read->run.length,
                                .nodes_read = read->nodes, .names_read = &name, .nodes = read->count,
                                .options = read->options & read->offers, .out = &out, .places_out = places,
                                .pieces_out = EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = &read->run,
                                                         .way = REDDO2D_PIECES_RENAME),
                                .owner = read->run.owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
               .line = made ? 1u : 0u);
}

// the change of Duplicate of the nodes of `read` onto its run, with the names of the copies
static void tree_duplicated(const Reddo2dSkeleton *skeleton, R2dSkeletonTreeEditRead *read)
{
    const int foldered =
        (read->folder != NULL) &&
        EMBED_CALL(r2d_skeleton_folder.vacant, R2dSkeletonFolderCfg, .skeleton_read = skeleton,
                   .kind = REDDO2D_SKELETON_KIND(read->nodes[0]), .path = read->folder, .path_out = read->folder_made);
    const size_t room = (TREE_COPY_TIMES * (size_t)read->run.length) + TREE_COPY_ADDS;
    read->run.cell = g_platform_guard->temporary_buf_alloc(room, read->run.owner);
    if (read->run.cell == NULL)
    {
        return;
    }
    VerbaLinea out = mmgr_line_over(read->run.cell, room);
    unsigned int places[2] = {0u, 0u};
    const int made = EMBED_CALL(
        reddo2d_edit_tree.duplicated, Reddo2dEditTreeCfg, .skeleton_read = skeleton,
        // a text under REDDO2D_FILE_BYTES fits an unsigned int
        .text = read->run.text, .length = (unsigned int)read->run.length, .nodes_read = read->nodes,
        .names_out = read->names, .nodes = read->count, .options = read->options & read->offers, .out = &out,
        .folder_read = foldered ? read->folder : NULL, .folder_made = read->folder_made, .places_out = places,
        .pieces_out =
            EMBED_CALL(r2d_skeleton_run.pieced, R2dSkeletonRunCfg, .run = &read->run, .way = REDDO2D_PIECES_COME),
        .owner = read->run.owner);
    EMBED_CALL(r2d_skeleton_run.made, R2dSkeletonRunCfg, .run = &read->run, .places_read = places, .bytes = out.at,
               .line = made ? 1u : 0u);
    // the first attachment keeps the names of its `slot` and of its skin, as its copy stands there
    for (unsigned int node = read->count; node > 0u; node -= 1u)
    {
        const unsigned int at = REDDO2D_SKELETON_INDEX(read->nodes[node - 1u]);
        if ((REDDO2D_SKELETON_KIND(read->nodes[node - 1u]) >= REDDO2D_NODE_ATTACHMENT) &&
            (at < skeleton->count.attachments))
        {
            const Reddo2dAttachment *const one = &skeleton->attachments[at];
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->slot, .src = skeleton->slots[one->slot].name,
                       .cap = REDDO2D_CHAIN_BYTES);
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->skin,
                       .src = (one->skin != REDDO2D_NONE) ? skeleton->skins[one->skin].name : "",
                       .cap = REDDO2D_CHAIN_BYTES);
        }
    }
}

void r2d_skeleton_tree_edit_put(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonTreeEditRead *const read = (R2dSkeletonTreeEditRead *)context;
    Reddo2dEditTreeGone gone = {0u, 0u, 0u};
    tree_nodes_kept(skeleton, read);
    if (read->count == 0u)
    {
        return;
    }
    if (read->action == R2D_SKELETON_TREE_DELETE)
    {
        (void)tree_deleted(skeleton, read, &gone);
        read->gone_keys = gone.attachment_keys;
    }
    else if (read->action == R2D_SKELETON_TREE_RENAME)
    {
        tree_renamed(skeleton, read);
    }
    else if (read->names != NULL)
    {
        tree_duplicated(skeleton, read);
    }
}

// The place in its table of the copy of the node `node` of `read`, REDDO2D_NONE where it has none of its own
static unsigned int tree_copy_found(const Reddo2dSkeleton *skeleton, const R2dSkeletonTreeEditRead *read,
                                    unsigned int node)
{
    const char *const name = read->names[node];
    const unsigned int kind = REDDO2D_SKELETON_KIND(read->nodes[node]);
    if (name[0] == '\0')
    {
        return REDDO2D_NONE;
    }
    if (kind < REDDO2D_NODE_ATTACHMENT)
    {
        const unsigned int found =
            EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name);
        return ((found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == kind)) ? REDDO2D_SKELETON_INDEX(found)
                                                                                   : REDDO2D_NONE;
    }
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        const char *const skin = (one->skin != REDDO2D_NONE) ? skeleton->skins[one->skin].name : "";
        const int same = tree_names_equal(skeleton->slots[one->slot].name, read->slot) &&
                         tree_names_equal(skin, read->skin) &&
                         (tree_names_equal(one->name, name) || tree_names_equal(one->path, name));
        found = same ? at : found;
    }
    return found;
}

void r2d_skeleton_tree_edit_copied(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonTreeEditRead *const read = (R2dSkeletonTreeEditRead *)context;
    for (unsigned int node = 0u; node < read->count; node += 1u)
    {
        const unsigned int kind = REDDO2D_SKELETON_KIND(read->nodes[node]);
        const unsigned int place = tree_copy_found(skeleton, read, node);
        if (place == REDDO2D_NONE)
        {
            continue;
        }
        if (read->kind == 0u)
        {
            read->kind = kind;
            read->place = place;
        }
        // the node of the copy takes the place of its source
        read->nodes[read->copies] = REDDO2D_SKELETON_PLACE(kind, place);
        read->copies += 1u;
    }
}
