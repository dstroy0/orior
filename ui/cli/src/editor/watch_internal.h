// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// watch_internal.h: what the watch sources share: a change put for the batches, and whether the watch stops now. Also
// the tree read every two seconds, where the system does not report its changes
#ifndef WATCH_INTERNAL_H
#define WATCH_INTERNAL_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "watch.h"

typedef struct CliWatchPathsCtx CliWatchPathsCtx;
typedef struct CliWatchCtx CliWatchCtx;

// a change put for the next batch, with its path from the tree's top
void cli_watch_change(const EachPathTypeCfg *args);
// whether the watch stops now, and a rest of `milliseconds` that a stop ends at once: 1 where the watch stops
int cli_watch_stopping(void);
int cli_watch_rested(unsigned long long milliseconds);
// the end of the thread
void cli_watch_poll_end(void);

// the tree at `root` read as the first reading, with its readings' cells counted to the files. The answer is 1. A
// reading that the call could not make counts as none, and the next reading takes its place (watch_read.c)
int cli_watch_first_read_state(const CliWatchCtx *args);
// on a thread of its own, the tree read every two seconds. Each change since the last reading goes to the batches,
// until the watch stops. As it ends, the call gives the readings back
void cli_watch_poll(void *context);

// a change reported: its path from the tree's top, and its type
typedef void (*CliWatchChangeFn)(const EachPathTypeCfg *args);

// the tree at `root` read again and set against the last reading, each change since it passed to `emit` (watch_read.c)
void cli_watch_read_again(const CliWatchCtx *args);

// the changes `paths`, `count` of them, each of its type in `types`, of the tree at `root`. The call gathers them and
// passes them to `take` as a batch, while no watch runs. 1 where any remain (watch.c)
int cli_watch_gathered_get(const CliWatchPathsCtx *args);

struct CliWatchPathsCtx
{
    const char *root;
    const char *const *paths;
    const unsigned int *types;
    unsigned int count;
    CliWatchTake take;
    void *context;
};

struct CliWatchCtx
{
    const char *root;
    CliWatchChangeFn emit;
    void *context;
};

typedef struct
{
    void (*change)(const EachPathTypeCfg *args);
} CliEachPathTypeNs;
EMBED_TABLE_LAYOUT(CliEachPathTypeNs, change);
EMBED_TABLE_STORAGE CliEachPathTypeNs cli_each_path_type EMBED_UNUSED = {
    .change = cli_watch_change,
};

typedef struct
{
    int (*first_read_state)(const CliWatchCtx *args);
    void (*read_again)(const CliWatchCtx *args);
} CliWatchNsTable;
EMBED_TABLE_LAYOUT(CliWatchNsTable, first_read_state, read_again);
EMBED_TABLE_STORAGE CliWatchNsTable cli_watch_internal EMBED_UNUSED = {
    .first_read_state = cli_watch_first_read_state,
    .read_again = cli_watch_read_again,
};

typedef struct
{
    int (*gathered_get)(const CliWatchPathsCtx *args);
} CliWatchPathsNs;
EMBED_TABLE_LAYOUT(CliWatchPathsNs, gathered_get);
EMBED_TABLE_STORAGE CliWatchPathsNs cli_watch_paths_internal EMBED_UNUSED = {
    .gathered_get = cli_watch_gathered_get,
};

#endif
