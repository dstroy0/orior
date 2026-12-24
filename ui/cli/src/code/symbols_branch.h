// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_branch.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_BRANCH_H
#define CODE_SYMBOLS_BRANCH_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "../text/sift.h"
#include "../text/sort.h"
#include "embed_dispatch_layout.h"
#include "symbols_calls.h"
#include "symbols_effect.h"
#include "symbols_effect_walk.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_signature.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

typedef struct
{
    unsigned long long size;
    unsigned long long written;
    const CliTreeWalk *walk_read;
    const char *path;
    CliTreeWalk *walk;
    const char *root;
    unsigned long long generation;
    int changed;
    unsigned int file;
} SymbolsCtx;

// One call of cli_branch_seen as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsCtx *args;
    int result;
} CliTreeJobBranchSeen;

// One call of symbols_tree_has_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathNameCfg *args;
    int result;
} CliTreeJobTreeHasFile;

// One call of symbols_tree_has_folder as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathNameCfg *args;
    int result;
} CliTreeJobTreeHasFolder;

// the places of one chunk as a two's power, and the chunks. Also the words of a chunk's bitmap of places in use, and
// the records of the run of the newest branches
#define CLI_BRANCH_CHUNK_SHIFT 10u

#define CLI_BRANCH_CHUNK (1u << CLI_BRANCH_CHUNK_SHIFT)

#define CLI_BRANCH_CHUNKS (CLI_BRANCHES_MAX / CLI_BRANCH_CHUNK)

// each chunk's cell, NULL where no place of it is in use. Also its places in use, and a bit for each in use
static const CarcerMovableEntry *s_chunk[CLI_BRANCH_CHUNKS];

typedef struct
{
    const char *path;
    unsigned int file;
    unsigned long long bytes;
    unsigned int parent;
    int folder;
    const CarcerMovableEntry *entry;
} SymbolsTableCtx;

// the walk's cells given back, and the walk itself
void cli_symbols_walk_released(const SymbolsCtx *args);

// a file's stamp, one word its time and its size both change, never 0, which a branch not stamped reads
unsigned long long cli_branch_stamp(const SymbolsCtx *args);

// the job of cli_branch_seen, run by the thread that holds the claim of the tree
void cli_branch_seen_job(void *context);

// the job of symbols_tree_has_file, run by the thread that holds the claim of the tree
void cli_tree_has_file_job(void *context);

// the job of symbols_tree_has_folder, run by the thread that holds the claim of the tree
void cli_tree_has_folder_job(void *context);

// the mounts' paths folded into one word, which any mount taken or added changes
unsigned long long cli_tree_mounts_word(void);

unsigned long long cli_hash(const SymbolsTableCtx *args);

// 1 where the branch at `place` stores the path `path`, `bytes` of it with its end
int cli_branch_is(unsigned int place, const char *path, embed_word bytes);

// `bytes` of zeros written from the start of the movable cell `cell`, a block at a time
void cli_cell_zeroed(const SymbolsTableCtx *args);

#endif
