// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_branch.c: the calls of symbols_branch.h, with the steps that only they take
#include "symbols_branch.h"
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

EMBED_INLINE int cli_branch_seen_run(const SymbolsCtx *args);
static int cli_tree_has_file_run(const SymbolsPathNameCfg *args);
static int cli_tree_has_folder_run(const SymbolsPathNameCfg *args);

// the walk's cells given back, and the walk itself
void cli_symbols_walk_released(const SymbolsCtx *args)
{
    CliTreeWalk *const walk = args->walk;
    g_platform_guard->buf_release(walk->read_text, g_code_owner);
    g_platform_guard->buf_release(walk->read_symbols, g_code_owner);
    g_platform_guard->buf_release(walk->file_bytes, g_code_owner);
    g_platform_guard->buf_release(walk->mount_name, g_code_owner);
    g_platform_guard->buf_release(walk, g_code_owner);
}

// a file's stamp, one word its time and its size both change, never 0, which a branch not stamped reads
unsigned long long cli_branch_stamp(const SymbolsCtx *args)
{
    return (args->written ^ ((args->size << 44u) | (args->size >> 20u))) | 1ULL;
}

// The branch of `path` joined where none is, and marked seen. 1 where a walk read it before at the stamp `written`, and
// no walk of it is due. The call runs as a job of the tree
EMBED_INLINE int cli_branch_seen_run(const SymbolsCtx *args)
{
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->path);
    if (file == CLI_BRANCHES_MAX)
    {
        return 0;
    }
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    branch.seen = 1;
    EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = file, .branch = &branch);
    return branch.walked && (branch.written == args->written);
}

// the job of cli_branch_seen, run by the thread that holds the claim of the tree
void cli_branch_seen_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobBranchSeen *const call = (CliTreeJobBranchSeen *)context;
    call->result = cli_branch_seen_run(call->args);
}

static int cli_tree_has_file_run(const SymbolsPathNameCfg *args)
{
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->path);
    CliTreeBranch branch = {0};
    if (file != CLI_BRANCHES_MAX)
    {
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    }
    const int has = (file != CLI_BRANCHES_MAX) && !branch.folder;
    return has;
}

// the job of symbols_tree_has_file, run by the thread that holds the claim of the tree
void cli_tree_has_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeHasFile *const call = (CliTreeJobTreeHasFile *)context;
    call->result = cli_tree_has_file_run(call->args);
}

static int cli_tree_has_folder_run(const SymbolsPathNameCfg *args)
{
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->path);
    CliTreeBranch branch = {0};
    if (file != CLI_BRANCHES_MAX)
    {
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    }
    const int has = (file != CLI_BRANCHES_MAX) && branch.folder;
    return has;
}

// the job of symbols_tree_has_folder, run by the thread that holds the claim of the tree
void cli_tree_has_folder_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeHasFolder *const call = (CliTreeJobTreeHasFolder *)context;
    call->result = cli_tree_has_folder_run(call->args);
}

// the mounts' paths folded into one word, which any mount taken or added changes
unsigned long long cli_tree_mounts_word(void)
{
    const Mounts mounts = capacity_names_internal.mounts();
    unsigned long long word_text = 0ULL;
    for (unsigned int at = 0u; at < mounts.count; at += 1u)
    {
        // each mount read out of the process's cell
        Mount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(Mount), .dst = &mount, .bytes = sizeof(mount)});
        for (const char *character = mount.path; character[0] != '\0'; character += 1)
        {
            word_text = (word_text ^ (unsigned char)character[0]) * 0x100000001b3ULL;
        }
    }
    return word_text;
}

unsigned long long cli_hash(const SymbolsTableCtx *args)
{
    unsigned long long value = 0xcbf29ce484222325ULL;
    for (const char *at = args->path; at[0] != '\0'; at += 1)
    {
        value = (value ^ (unsigned char)at[0]) * 0x100000001b3ULL;
    }
    return value;
}

// 1 where the branch at `place` stores the path `path`, `bytes` of it with its end
int cli_branch_is(unsigned int place, const char *path, embed_word bytes)
{
    CliTreeBranch branch;
    EMBED_CALL(cli_branch_read, CliSymbolsTreeAtCfg, .file = place, .branch_out = &branch);
    return g_platform_guard->movable_buf_compare(
               &(CarcerMovableCfg){.cell = branch.cell, .offset = branch.path, .src = path, .bytes = bytes}) == 0;
}

void cli_branch_read(const CliSymbolsTreeAtCfg *args)
{
    const CarcerMovableEntry *const chunk = s_chunk[args->file >> CLI_BRANCH_CHUNK_SHIFT];
    if (chunk == NULL)
    {
        // a place of no chunk is free
        memor.set(&(MemoriaCfg){.dst = args->branch_out, .val = 0, .bytes = sizeof(*args->branch_out)});
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = chunk,
        .offset = (unsigned long long)(args->file & (CLI_BRANCH_CHUNK - 1u)) * sizeof(CliTreeBranch),
        .dst = args->branch_out,
        .bytes = sizeof(CliTreeBranch)});
}

void cli_branch_write(const CliSymbolsTreeAtCfg *args)
{
    const CarcerMovableEntry *const chunk = s_chunk[args->file >> CLI_BRANCH_CHUNK_SHIFT];
    if (chunk == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = chunk,
        .offset = (unsigned long long)(args->file & (CLI_BRANCH_CHUNK - 1u)) * sizeof(CliTreeBranch),
        .src = args->branch,
        .bytes = sizeof(CliTreeBranch)});
}

const char *cli_branch_copy_path(const CliSymbolsTreeBranchScratchCfg *args)
{
    return args->scratch_read + args->branch->path;
}

const CliDeclaration *cli_branch_copy_declarations(const CliSymbolsTreeBranchScratchCfg *args)
{
    return (const CliDeclaration *)(const void *)args->scratch_read;
}

void cli_branch_path_read(const CliSymbolsTreeBranchPathCfg *args)
{
    const embed_word measured = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = args->branch->cell, .offset = args->branch->path});
    const embed_word bytes = (measured < PATH_MAX_LEN) ? measured : (PATH_MAX_LEN - 1u);

    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->branch->cell, .offset = args->branch->path, .dst = args->path_out, .bytes = bytes});
    args->path_out[bytes] = '\0';
}

// `bytes` of zeros written from the start of the movable cell `cell`, a block at a time
void cli_cell_zeroed(const SymbolsTableCtx *args)
{
    static const unsigned char s_zeros[4096];
    for (unsigned long long done = 0ULL; done < args->bytes; done += sizeof(s_zeros))
    {
        const unsigned long long step =
            ((args->bytes - done) < sizeof(s_zeros)) ? (args->bytes - done) : sizeof(s_zeros);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->entry, .offset = done, .src = s_zeros, .bytes = step});
    }
}
