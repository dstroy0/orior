// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_folder.c: the edits of the folders of the tree. Each one makes the new names of the records, and the engine
// puts them into the text as one rename (edit_tree.h)
#include "skeleton_folder.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/reddo/reddo2d/edit_tree.h"
#include "../../../includes/reddo/reddo2d/tree_folder.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"

// The new names of a move: the nodes that move, their names, and the texts of the names
typedef struct
{
    unsigned int *nodes;
    const char **names;
    char (*made)[REDDO2D_CHAIN_BYTES];
    unsigned int count;
} FolderNames;

static embed_word folder_length(const char *name)
{
    return EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
}

static int folder_equal(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

static int folder_starts(const char *name, const char *path)
{
    return EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = name, .other = path, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// the first `bytes` bytes of `front` and then `rest` into `made`. 1, or 0 where the name is too long
static int folder_put(char *made, const char *front, embed_word bytes, const char *rest)
{
    VerbaLinea line = mmgr_line_over(made, REDDO2D_CHAIN_BYTES);
    mmgr_line_put_n(&line, front, bytes);
    mmgr_line_put(&line, rest);
    return mmgr_line_finish(&line) != 0u;
}

// the name of the node `node` as Rename takes it, or EMBED_NULL for no such node
static const char *folder_node_name(const Reddo2dSkeleton *skeleton, unsigned int node)
{
    return EMBED_CALL(reddo2d_edit_tree.named, Reddo2dEditTreeCfg, .skeleton_read = skeleton, .nodes_read = &node,
                      .nodes = 1u);
}

// 1 where no record of the kind `kind` has a name in the folder `path`
static int folder_vacant(const Reddo2dSkeleton *skeleton, unsigned int kind, const char *path)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const unsigned int counts[REDDO2D_SKELETON_ANIMATION + 1u] = {[REDDO2D_SKELETON_SLOT] = count->slots,
                                                                  [REDDO2D_SKELETON_CONSTRAINT] = count->constraints,
                                                                  [REDDO2D_SKELETON_EVENT] = count->events,
                                                                  [REDDO2D_SKELETON_SKIN] = count->skins,
                                                                  [REDDO2D_SKELETON_ANIMATION] = count->animations};
    const unsigned int records = (kind <= REDDO2D_SKELETON_ANIMATION) ? counts[kind] : 0u;
    int vacant = 1;
    for (unsigned int at = 0u; vacant && (at < records); at += 1u)
    {
        const char *const name = folder_node_name(skeleton, REDDO2D_SKELETON_PLACE(kind, at));
        vacant = (name == EMBED_NULL) || !folder_starts(name, path);
    }
    return vacant;
}

int r2d_skeleton_folder_vacant(const R2dSkeletonFolderCfg *args)
{
    embed_word stem = folder_length(args->path);
    stem -= ((stem != 0u) && (args->path[stem - 1u] == '/')) ? 1u : 0u;
    if (args->free && folder_vacant(args->skeleton_read, args->kind, args->path))
    {
        return folder_put(args->path_out, args->path, stem, "/");
    }
    // the digits at the end of the name are a number that the new one takes the place of
    const embed_word digits =
        EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = args->path, .cap = stem, .other = "0123456789");
    const char *const last = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->path, .cap = stem, .byte = '/');
    // the last slash stands in the path, and the name after it keeps one byte at the least
    const embed_word front = (last != EMBED_NULL) ? ((embed_word)(last - args->path) + 1u) : 0u;
    stem -= ((stem - digits) > front) ? digits : 0u;
    int fits = 1;
    int vacant = 0;
    // each record has one folder at most of the names that the walk tries
    for (unsigned int number = 2u; fits && !vacant; number += 1u)
    {
        char end[16];
        VerbaLinea line = mmgr_line_over(end, EMBED_SIZEOF(end));
        mmgr_line_decimal(&line, number, 1u);
        mmgr_line_ch(&line, '/');
        (void)mmgr_line_finish(&line);
        fits = folder_put(args->path_out, args->path, stem, end);
        vacant = fits && folder_vacant(args->skeleton_read, args->kind, args->path_out);
    }
    return vacant;
}

int r2d_skeleton_folder_named(const R2dSkeletonFolderCfg *args)
{
    // with a record in it, each part of the path is a folder
    char whole[REDDO2D_CHAIN_BYTES];
    if (!folder_put(whole, args->name, folder_length(args->name), "/r"))
    {
        return 0;
    }
    embed_word slashes = 0u;
    const char *at = whole;
    while (at != EMBED_NULL)
    {
        // the rest of the name is shorter than the whole name
        at = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = folder_length(at), .byte = '/');
        slashes += (at != EMBED_NULL) ? 1u : 0u;
        at = (at != EMBED_NULL) ? (at + 1) : EMBED_NULL;
    }
    return EMBED_CALL(reddo2d_tree_folder.depth, Reddo2dTreeFolderCfg, .name = whole) == slashes;
}

void r2d_skeleton_folder_dropped(const R2dSkeletonFolderCfg *args)
{
    args->path_out[0] = '\0';
    if (args->above >= args->count)
    {
        return;
    }
    const R2dSkeletonTreeRow *const above = &args->rows_read[args->above];
    // an open folder over the gap takes the record, and a closed one gives it to its own folder
    const int folder = (above->kind == REDDO2D_TREE_FOLDER) && (above->closed == 0u);
    const int record = (above->kind == REDDO2D_TREE_FOLDER) || (above->kind == REDDO2D_TREE_SKIN) ||
                       (above->kind == REDDO2D_TREE_CONSTRAINT) || (above->kind == REDDO2D_TREE_EVENT) ||
                       (above->kind == REDDO2D_TREE_ANIMATION) || (above->kind == REDDO2D_TREE_DRAWN);
    if (!record)
    {
        return;
    }
    embed_word bytes = folder ? folder_length(above->name)
                              : EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = above->name);
    (void)folder_put(args->path_out, above->name, bytes, folder ? "/" : "");
    // the depth of a record in the path, and the depth of the row under the gap that the path cannot pass
    unsigned int depth = folder ? (above->depth + 1u) : above->depth;
    const unsigned int under = (args->to < args->count) ? args->rows_read[args->to].depth : 1u;
    const unsigned int floor = (under > args->level) ? under : args->level;
    while (!folder && (depth > floor) && (depth > 1u))
    {
        bytes = folder_length(args->path_out);
        // the path less its last folder: the last slash goes, and then the name before it
        args->path_out[(bytes != 0u) ? (bytes - 1u) : 0u] = '\0';
        const char *const last = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->path_out,
                                            .cap = REDDO2D_CHAIN_BYTES, .byte = '/');
        args->path_out[(last != EMBED_NULL) ? ((embed_word)(last - args->path_out) + 1u) : 0u] = '\0';
        depth -= 1u;
    }
}

// The new name of the record `name` of the move `read` into `made`. 1, or 0 where the record stays
static int folder_name_made(const R2dSkeletonFolderRead *read, const char *name, char *made)
{
    if (read->given != EMBED_NULL)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made, .src = read->given, .cap = REDDO2D_CHAIN_BYTES);
        return 1;
    }
    if ((read->from != EMBED_NULL) && !folder_starts(name, read->from))
    {
        return 0;
    }
    const embed_word strip = (read->from != EMBED_NULL)
                                 ? read->strip
                                 : EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = name);
    return folder_put(made, read->path_out, folder_length(read->path_out), name + strip) && !folder_equal(made, name);
}

// The names of the nodes of the move `read` after it, into `names`
static void folder_names_made(const Reddo2dSkeleton *skeleton, R2dSkeletonFolderRead *read, FolderNames *names)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(read->lead);
    for (unsigned int node = 0u; node < read->count; node += 1u)
    {
        const unsigned int place = read->nodes[node];
        const int plain = (kind == REDDO2D_SKELETON_SKIN) && (REDDO2D_SKELETON_INDEX(place) == read->plain);
        const char *const name =
            ((REDDO2D_SKELETON_KIND(place) == kind) && !plain) ? folder_node_name(skeleton, place) : EMBED_NULL;
        char *const made = names->made[names->count];
        if ((name == EMBED_NULL) || !folder_name_made(read, name, made))
        {
            continue;
        }
        if ((read->followed != EMBED_NULL) && folder_equal(name, read->followed))
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = read->followed_out, .src = made,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
        names->nodes[names->count] = place;
        names->names[names->count] = made;
        names->count += 1u;
    }
}

// The path of the folder that the move `read` ends in, into its `path_out`. 1, or 0 where it cannot stand
static int folder_path_made(const Reddo2dSkeleton *skeleton, R2dSkeletonFolderRead *read)
{
    if (!read->grows)
    {
        return folder_put(read->path_out, read->to, folder_length(read->to), "") || (read->to[0] == '\0');
    }
    const char *const name = folder_node_name(skeleton, read->lead);
    if (name == EMBED_NULL)
    {
        return 0;
    }
    char path[REDDO2D_CHAIN_BYTES];
    const int fits =
        folder_put(path, name, EMBED_CALL(reddo2d_tree_folder.path, Reddo2dTreeFolderCfg, .name = name), "folder/");
    return fits &&
           EMBED_CALL(r2d_skeleton_folder_vacant, R2dSkeletonFolderCfg, .skeleton_read = skeleton,
                      .kind = REDDO2D_SKELETON_KIND(read->lead), .path = path, .free = 1, .path_out = read->path_out);
}

void r2d_skeleton_folder_moved(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonFolderRead *const read = (R2dSkeletonFolderRead *)context;
    read->followed_out[0] = '\0';
    // a folder does not move into itself
    const int inside = (read->from != EMBED_NULL) && !read->grows && (read->strip < folder_length(read->from)) &&
                       folder_starts(read->to, read->from);
    if (inside || (read->count == 0u) || !folder_path_made(skeleton, read))
    {
        return;
    }
    const embed_word each = EMBED_SIZEOF(char *) + EMBED_SIZEOF(unsigned int) + REDDO2D_CHAIN_BYTES;
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(((embed_word)read->count + 1u) * each, read->run.owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the pointers come first at the alignment of the cell, then the nodes, and then the texts
    const embed_word room = (embed_word)read->count + 1u;
    FolderNames names = {.names = (const char **)(void *)cell,
                         .nodes = (unsigned int *)(void *)(cell + (room * EMBED_SIZEOF(char *))),
                         .made = (char (*)[REDDO2D_CHAIN_BYTES])(
                             void *)(cell + (room * (EMBED_SIZEOF(char *) + EMBED_SIZEOF(unsigned int))))};
    folder_names_made(skeleton, read, &names);
    // the cell of the run outlasts that of the names, and so the names go to the text first
    if (names.count != 0u)
    {
        (void)EMBED_CALL(r2d_skeleton_run.renamed, R2dSkeletonRunCfg, .run = &read->run, .skeleton_read = skeleton,
                         .nodes_read = names.nodes, .names_read = names.names, .nodes = names.count,
                         .options = REDDO2D_RENAME_KEEP_PATH);
    }
    if (read->from != EMBED_NULL)
    {
        // a folder that goes under another one keeps the end of its own path
        const char *const rest = read->from + read->strip;
        VerbaLinea line = mmgr_line_over(read->path_out, EMBED_SIZEOF(read->path_out));
        mmgr_line_put(&line, read->to);
        mmgr_line_put(&line, rest);
        (void)mmgr_line_finish(&line);
    }
    g_platform_guard->buf_release(cell, read->run.owner);
}
