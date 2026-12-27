// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_ranks.c: the calls of symbols_ranks.h, with the steps that only they take
#include "symbols_ranks.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/sift.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "embed_dispatch_layout.h"
#include "symbols_branch.h"
#include "symbols_calls.h"
#include "symbols_effect.h"
#include "symbols_effect_walk.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_signature.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

EMBED_INLINE int cli_ranks_before(const SymbolsFindCtx *args);

// the order of two records, by the hash of the path: below 0, 0 or above 0
int cli_record_order(const void *left, const void *right)
{
    const CliBranchRecord *const one = (const CliBranchRecord *)left;
    const CliBranchRecord *const other = (const CliBranchRecord *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// whether one found ranks before another: more points, then by name, path, type and line
EMBED_INLINE int cli_ranks_before(const SymbolsFindCtx *args)
{
    if (args->one_scored_pointer->points != args->other_scored_pointer->points)
    {
        return args->one_scored_pointer->points > args->other_scored_pointer->points;
    }
    CliTreeBranch one_read;
    CliTreeBranch other_read;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = args->one_scored_pointer->file,
               .branch_out = &one_read);
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = args->other_scored_pointer->file,
               .branch_out = &other_read);
    const CliTreeBranch *const one_file = &one_read;
    const CliTreeBranch *const other_file = &other_read;
    CliDeclaration left = {0u, 0u, 0u, 0u};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one_file->cell,
                            .offset = (embed_word)args->one_scored_pointer->symbol * EMBED_SIZEOF(CliDeclaration),
                            .dst = &left,
                            .bytes = EMBED_SIZEOF(left)});
    CliDeclaration right = {0u, 0u, 0u, 0u};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = other_file->cell,
                            .offset = (embed_word)args->other_scored_pointer->symbol * EMBED_SIZEOF(CliDeclaration),
                            .dst = &right,
                            .bytes = EMBED_SIZEOF(right)});
    const unsigned int shorter = (left.length < right.length) ? left.length : right.length;
    int order = EMBED_CALL(symbols_find_bytes_order, SymbolsFindCtx, .one = one_file, .one_at = left.name,
                           .other = other_file, .other_at = right.name, .bytes = shorter);
    if (order == 0)
    {
        if (left.length < right.length)
        {
            order = -1;
        }
        else if (left.length > right.length)
        {
            order = 1;
        }
        else
        {
            order = 0;
        }
    }
    order = (order != 0) ? order
                         : EMBED_CALL(symbols_find_text_order, SymbolsFindCtx, .one = one_file,
                                      .one_at = one_file->path, .other = other_file, .other_at = other_file->path);
    order = (order != 0) ? order
                         : EMBED_CALL(symbols_find_text_order, SymbolsFindCtx, .one = one_file, .one_at = left.type,
                                      .other = other_file, .other_at = right.type);
    return (order != 0) ? (order < 0) : (left.line < right.line);
}

// `one_scored_pointer` put in rank among the best `capacity` of the `count` in the movable cell `found`, after each
// that ranks before it: the count after. The call reads and writes each entry through the cell at its offset
unsigned int cli_rank_in(const SymbolsFindCtx *args)
{
    unsigned int place = (args->count < args->capacity) ? args->count : args->capacity;
    while (place > 0u)
    {
        CliScored before;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->found,
                                                                     .offset = (place - 1u) * EMBED_SIZEOF(CliScored),
                                                                     .dst = &before,
                                                                     .bytes = EMBED_SIZEOF(before)});
        if (!EMBED_CALL(cli_ranks_before, SymbolsFindCtx, .one_scored_pointer = args->one_scored_pointer,
                        .other_scored_pointer = &before))
        {
            break;
        }
        if (place < args->capacity)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->found,
                                                                          .offset = place * EMBED_SIZEOF(CliScored),
                                                                          .src = &before,
                                                                          .bytes = EMBED_SIZEOF(before)});
        }
        place -= 1u;
    }
    if (place >= args->capacity)
    {
        return args->count;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->found,
                                                                  .offset = place * EMBED_SIZEOF(CliScored),
                                                                  .src = args->one_scored_pointer,
                                                                  .bytes = EMBED_SIZEOF(CliScored)});
    return args->count + ((args->count < args->capacity) ? 1u : 0u);
}
