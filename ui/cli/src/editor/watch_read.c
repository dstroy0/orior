// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// watch_read.c: the tree read every two seconds where the system does not report its changes. The call lists it again,
// and reports each file that came or went. It sets each file's stamp, and git's index and HEAD, against the last
// reading
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/text.h"
#include "files_internal.h"
#include "watch_internal.h"

// how often the call reads the tree, in milliseconds
#define CLI_WATCH_POLL_EVERY 2000u

// git's index and HEAD, read in every reading, and when each was last written, 0 where it is not there
static const char *const s_git_paths[2] = {".git/index", ".git/HEAD"};
static unsigned long long s_git_stamps[2];

typedef struct
{
    const char *root;
    CliWatchChangeFn emit;
    void *context;
} WatchReadCtx;
// git's index and HEAD read, with each one that moved passed to `emit` where the caller gives it
EMBED_INLINE void cli_git_stamp(const WatchReadCtx *args)
{
    const char *root = args->root;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = s_git_paths[at], .joined = full);
        unsigned long long size = 0ULL;
        unsigned long long written = 0ULL;
        const unsigned long long stamp = EMBED_CALL(path_size_internal.file_stamp, PathSizeCtx, .path = full,
                                                    .size_pointer = &size, .changed = &written)
                                             ? written
                                             : 0ULL;
        if ((stamp != s_git_stamps[at]) && (args->emit != EMBED_NULL))
        {
            EMBED_CALL(args->emit, EachPathTypeCfg, .context = args->context, .path = s_git_paths[at],
                       .type = CHANGE_MODIFIED);
        }
        s_git_stamps[at] = stamp;
    }
}

int cli_watch_first_read_state(const CliWatchCtx *args)
{
    const char *root = args->root;
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = root);
    EMBED_CALL(symbols_context.tree_stamp, SymbolsContextCfg, .root = root, .emit = EMBED_NULL, .context = EMBED_NULL);
    EMBED_CALL(cli_git_stamp, WatchReadCtx, .root = root, .emit = EMBED_NULL, .context = EMBED_NULL);
    return 1;
}

void cli_watch_read_again(const CliWatchCtx *args)
{
    const char *root = args->root;
    CliWatchChangeFn emit = args->emit;
    void *context = args->context;
    EMBED_CALL(symbols_context.tree_relist, SymbolsContextCfg, .root = root, .emit = emit, .context = context);
    EMBED_CALL(symbols_context.tree_stamp, SymbolsContextCfg, .root = root, .emit = emit, .context = context);
    EMBED_CALL(cli_git_stamp, WatchReadCtx, .root = root, .emit = emit, .context = context);
}

void cli_watch_poll(void *context)
{
    const char *const root = (const char *)context;
    int passed = 1;
    while (passed && !cli_watch_rested(CLI_WATCH_POLL_EVERY))
    {
        // No caller waits for the poller, and a read of the tree works in cells of the pool. Thus each read holds a
        // pass of the pool, and the poller holds none while it pauses. Where the pool refuses the pass, the process
        // ends, and the poller ends with its static end count alone
        PlatformPoolPass pass;
        passed = platform_pool_pass_entered(&pass);
        if (passed)
        {
            EMBED_CALL(cli_watch_internal.read_again, CliWatchCtx, .root = root, .emit = cli_watch_change,
                       .context = EMBED_NULL);
            platform_pool_pass_left(&pass);
        }
    }
    cli_watch_poll_end();
}
