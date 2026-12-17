// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// state_internal.h: what state.c and state_save.c share: where the call stores an entry, and a file of them read. Also
// the JSON files of a folder
#ifndef STATE_INTERNAL_H
#define STATE_INTERNAL_H
#include "../../../../includes/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "state.h"

typedef struct CliStateJsonCtx CliStateJsonCtx;
typedef struct CliStateFolderCtx CliStateFolderCtx;
typedef struct CliStateCtx CliStateCtx;

// where the call stores an entry
enum
{
    CLI_STATE_SETTINGS,
    CLI_STATE_FILE,
    CLI_STATE_THEMES,
    CLI_STATE_BACKUP
};

// the max bytes of a file of entries read, and so of one written, and the max JSON files of a folder
#define CLI_STATE_BYTES (1u << 22u)

#define CLI_STATE_FILES 4096u

// The JSON files of a folder, by name, in order, in a cell of their count
typedef struct
{
    char (*name)[CLI_NAME_MAX_LEN];
    unsigned int count;
} CliJsonFiles;

// where the call stores the entry `key` (state.c)
unsigned int cli_state_position(const CliStateCtx *args);
// the object that the file at `path` contains, read as JSON with comments and commas at the end, into `json`. That is a
// tree of its own sized to the file's tokens and bytes, with `nodes_more` nodes and `text_more` bytes over to begin
// with. It is an empty one where the file is not there or does not read. Its root, CLI_JSON_NONE where the pool refuses
// the tree's cell. The call releases the tree through buf_release either way
unsigned int cli_state_map_read(const CliStateJsonCtx *args);
// the JSON files of `folder` into `files`, by name, in order, with the cell that holds them given back
void cli_state_json_files(const CliStateFolderCtx *args);

struct CliStateJsonCtx
{
    CliJson *json;
    const char *path;
    unsigned int nodes_more;
    unsigned long long text_more;
};

struct CliStateFolderCtx
{
    const char *folder;
    CliJsonFiles *files;
};

struct CliStateCtx
{
    const char *key;
};

typedef struct
{
    unsigned int (*place)(const CliStateCtx *args);
} CliStateNsTable;
EMBED_TABLE_LAYOUT(CliStateNsTable, place);
EMBED_TABLE_STORAGE CliStateNsTable cli_state_internal EMBED_UNUSED = {
    .place = cli_state_position,
};

typedef struct
{
    unsigned int (*map_read)(const CliStateJsonCtx *args);
} CliStateJsonNsTable;
EMBED_TABLE_LAYOUT(CliStateJsonNsTable, map_read);
EMBED_TABLE_STORAGE CliStateJsonNsTable cli_state_json_internal EMBED_UNUSED = {
    .map_read = cli_state_map_read,
};

typedef struct
{
    void (*json_files)(const CliStateFolderCtx *args);
} CliStateFolderNsTable;
EMBED_TABLE_LAYOUT(CliStateFolderNsTable, json_files);
EMBED_TABLE_STORAGE CliStateFolderNsTable cli_state_folder_internal EMBED_UNUSED = {
    .json_files = cli_state_json_files,
};

#endif
