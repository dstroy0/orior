// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// file_cell.c: a file's bytes read straight into one cell that a caller's owner holds, whole or a piece. Thus every
// read of them stays in the pool that the cellblock bounds. That includes the word that a walk loads over a text's last
// bytes
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/command_line_base.h"
#include "../../text/text.h"

unsigned char *machine_file_piece_alloc(const CommandLinePathCtx *args)
{
    unsigned long long *size = args->size_pointer;
    *size = 0ULL;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(args->count_u64 + FILE_SLACK, args->owner);
    if (cell == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // no bytes asked of a file are none, whether it opens or not
    if (!EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = args->path, .from = args->from,
                    .bytes_bytes = cell, .count_u64 = args->count_u64, .got = size) &&
        (args->count_u64 != 0ULL))
    {
        g_platform_guard->buf_release(cell, args->owner);
        *size = 0ULL;
        return EMBED_NULL;
    }
    // the call does not zero a take, and it zeroes the slack after the read bytes
    memor.set(&(MemoriaCfg){.dst = cell + *size, .val = 0, .bytes = FILE_SLACK});
    return cell;
}

unsigned char *machine_file_alloc(const CommandLinePathCtx *args)
{
    unsigned long long *size = args->size_pointer;
    unsigned long long whole = 0ULL;
    *size = 0ULL;
    return EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = args->path, .size_pointer = &whole)
               ? EMBED_CALL(path_internal.file_piece_alloc, CommandLinePathCtx, .path = args->path, .from = 0ULL,
                            .count_u64 = whole, .size_pointer = size, .owner = args->owner)
               : EMBED_NULL;
}

unsigned char *machine_file_alloc_utf8(const CommandLinePathCtx *args)
{
    unsigned long long *size = args->size_pointer;
    unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                            .size_pointer = size, .owner = args->owner);
    if ((bytes != EMBED_NULL) &&
        !EMBED_CALL(text_size_type.utf8_valid, TextSizeTypeCfg, .text_bytes = bytes, .size = *size))
    {
        g_platform_guard->buf_release(bytes, args->owner);
        *size = 0ULL;
        return EMBED_NULL;
    }
    return bytes;
}

// A walk that sums the bytes of every file under a folder: the path walked, sized for PATH_MAX_LEN, and the sum
typedef struct
{
    char path[PATH_MAX_LEN];
    unsigned long long bytes;
} TreeBytes;

// the folders that a walk does not go into. That is version control's own, and those that the tree's git ignores as a
// rule: cargo's target, the build folder and node_modules. The walk runs before the pool does, and it cannot query git
// itself
static const char *const s_tree_skipped[4] = {".git", "target", "build", "node_modules"};

static void tree_bytes_each(const EachNameIsFolderCfg *args)
{
    void *context = args->context;
    TreeBytes *const walk = context;
    for (unsigned int at = 0u; args->is_folder && (at < 4u); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_tree_skipped[at], .cap = NAME_MAX_LEN}))
        {
            return;
        }
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = walk->path, .cap = PATH_MAX_LEN});
    VerbaLinea line = {walk->path, EMBED_SIZEOF(walk->path), length};
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        walk->path[length] = '\0';
        return;
    }
    if (args->is_folder)
    {
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = walk->path,
                   .each = tree_bytes_each, .context_bytess = walk);
    }
    else
    {
        unsigned long long size = 0ULL;
        walk->bytes += EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = walk->path, .size_pointer = &size)
                           ? size
                           : 0ULL;
    }
    walk->path[length] = '\0';
}

// What one call of command_line_tree_bytes works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    TreeBytes walk;
} TreeBytesCell;

// command_line_tree_bytes, working in `cell`
static unsigned long long tree_bytes_with(const PathRootCtx *args, TreeBytesCell *cell)
{
    VerbaLinea line = {cell->walk.path, EMBED_SIZEOF(cell->walk.path), 0ULL};
    mmgr_line_put(&line, args->root);
    cell->walk.bytes = 0ULL;
    if (mmgr_line_finish(&line) != 0ULL)
    {
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = cell->walk.path,
                   .each = tree_bytes_each, .context_bytess = &cell->walk);
    }
    const unsigned long long bytes = cell->walk.bytes;
    return bytes;
}

unsigned long long command_line_tree_bytes(const PathRootCtx *args)
{
    TreeBytesCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_machine_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const unsigned long long done = tree_bytes_with(args, cell);
    g_platform_guard->buf_release(cell, g_machine_owner);
    return done;
}
