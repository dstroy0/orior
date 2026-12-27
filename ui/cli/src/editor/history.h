// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// history.h: Local History (history.c): each file of a tree as it was at each save, stored in orior's own folder apart
// from git. The reader can see and take back a version that git never saw. The call stores a snapshot each time the
// editor writes a file. That includes the text as it was before the first one among them, and no snapshot the same as
// the one before it. Each file keeps its newest 100.
//
// The snapshots of a file are in history/<tree>/<file>/<milliseconds>.txt under orior's folder. A hash of its path
// names the tree and the file, and the file's name goes after the hash too
#ifndef HISTORY_H
#define HISTORY_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliHistoryBeforeCfg CliHistoryBeforeCfg;
typedef struct CliHistoryCfg CliHistoryCfg;

// `size` bytes of `text` stored as the newest snapshot of the file at `path` under the tree at `root`. Where the file
// has none yet and `before` is not EMBED_NULL, `before_size` bytes of `before`, the text that the file contained, go
// ahead of it. 1, or 0 with why given
int cli_history_save(const CliHistoryBeforeCfg *args);
// the text of the snapshot stored at `at` put into `out`: 1, or 0 with why given
int cli_history_read(const CliHistoryCfg *args);
// the stamps of the snapshots of the file at `path` under the tree at `root`, the oldest first, into `stamps_out`,
// `capacity` of them at max. How many the call wrote, 0 where the file has none
typedef struct
{
    const char *root;
    const char *path;
    unsigned long long *stamps_out;
    unsigned int capacity;
} CliHistoryStampsCfg;
unsigned int cli_history_stamps(const CliHistoryStampsCfg *args);

struct CliHistoryBeforeCfg
{
    const char *root;
    const char *path;
    const char *before;
    unsigned long long before_size;
    const char *text;
    unsigned long long size;
    VerbaLinea *err_msg;
};

struct CliHistoryCfg
{
    const char *root;
    const char *path;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    unsigned long long at;
};

typedef struct
{
    int (*save)(const CliHistoryBeforeCfg *args);
} CliHistoryBeforeNs;
EMBED_TABLE_LAYOUT(CliHistoryBeforeNs, save);
EMBED_TABLE_STORAGE CliHistoryBeforeNs cli_history_before EMBED_UNUSED = {
    .save = cli_history_save,
};

typedef struct
{
    int (*read)(const CliHistoryCfg *args);
} CliHistoryNs;
EMBED_TABLE_LAYOUT(CliHistoryNs, read);
EMBED_TABLE_STORAGE CliHistoryNs cli_history EMBED_UNUSED = {
    .read = cli_history_read,
};

typedef struct
{
    unsigned int (*stamps)(const CliHistoryStampsCfg *args);
} CliHistoryStampsNs;
EMBED_TABLE_LAYOUT(CliHistoryStampsNs, stamps);
EMBED_TABLE_STORAGE CliHistoryStampsNs cli_history_stamps_table EMBED_UNUSED = {
    .stamps = cli_history_stamps,
};

#endif
