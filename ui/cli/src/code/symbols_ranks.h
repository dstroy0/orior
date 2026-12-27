// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_ranks.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_RANKS_H
#define CODE_SYMBOLS_RANKS_H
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

// a record of a branch: the hash of its path and its place, BRANCHES_MAX in the order where the branch left
typedef struct
{
    unsigned long long hash;
    unsigned int place;
} CliBranchRecord;

// the order of two records, by the hash of the path: below 0, 0 or above 0
int cli_record_order(const void *left, const void *right);

// `one_scored_pointer` put in rank among the best `capacity` of the `count` in the movable cell `found`, after each
// that ranks before it: the count after. The call reads and writes each entry through the cell at its offset
unsigned int cli_rank_in(const SymbolsFindCtx *args);

#endif
