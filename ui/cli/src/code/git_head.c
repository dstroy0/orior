// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_head.c: a file as the last commit has it, read from git on a worker. The call stores it beside its text in the
// document store. There the store's diff reads it for the changes of the open file
#include "git.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../editor/document_internal.h"

// the max bytes of the file as the last commit has it a read takes
#define GIT_HEAD_MAX (1ULL << 20u)

// A read lined up for a worker: the tree's root, the file's path, and the key that the store keeps its text under
typedef struct
{
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char key[NAME_MAX_LEN];
} GitHeadRead;

// the store told nothing of a change: the call stores the head alone
static void head_stored_each(const EachHunkCfg *args)
{
    (void)args;
}

// the worker's read: the head's text lives through this call alone, a cell of the temporary tier. The call stores a
// file that the last commit does not contain as none
static void head_read_job(const ServersJobCfg *args)
{
    if (args->size < EMBED_SIZEOF(GitHeadRead))
    {
        return;
    }
    GitHeadRead read;
    memor.cpy(&(MemoriaCfg){.dst = &read, .src = args->job, .bytes = EMBED_SIZEOF(read)});
    char *const scratch = g_platform_guard->temporary_buf_alloc(GIT_HEAD_MAX, g_git_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, GIT_HEAD_MAX, 0ULL};
    const int tracked = EMBED_CALL(cli_git_root_file_stage.head_text, CliGitRootFileStageCfg, .root = read.root,
                                   .file = read.path, .out = &out) &&
                        mmgr_line_ok(&out);
    (void)EMBED_CALL(document_out_key_head_input.changes, DocumentOutKeyHeadInputCfg, .key = read.key, .head_given = 1,
                     .head = tracked ? scratch : EMBED_NULL, .head_size = tracked ? out.at : 0ULL,
                     .each = head_stored_each, .context = EMBED_NULL);
    g_platform_guard->buf_release(scratch, g_git_owner);
    cli_document_colored_wake();
}

void cli_git_head_later(const CliGitRootPathKeyCfg *args)
{
    if ((args->root == EMBED_NULL) || (args->path == EMBED_NULL) || (args->key == EMBED_NULL) ||
        EMBED_CALL(editor_document.has_head, DocumentCfg, .key = args->key))
    {
        return;
    }
    GitHeadRead read;
    memor.set(&(MemoriaCfg){.dst = &read, .val = 0, .bytes = EMBED_SIZEOF(read)});
    memor.cpy(&(MemoriaCfg){.dst = read.root,
                            .src = args->root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = PATH_MAX_LEN - 1u})});
    memor.cpy(&(MemoriaCfg){.dst = read.path,
                            .src = args->path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN - 1u})});
    memor.cpy(&(MemoriaCfg){.dst = read.key,
                            .src = args->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = NAME_MAX_LEN - 1u})});
    (void)EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = head_read_job, .job = &read,
                     .size = EMBED_SIZEOF(read));
}
