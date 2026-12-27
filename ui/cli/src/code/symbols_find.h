// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_find.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_FIND_H
#define CODE_SYMBOLS_FIND_H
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
#include "symbols_internal.h"
#include "symbols_tree.h"

// One declaration found: its points, its file and its place among its file's declarations
typedef struct
{
    long long points;
    unsigned int file;
    unsigned int symbol;
} CliScored;

// the max bytes of a declaration's line written with it, and the max bytes of a file read for that line
#define CLI_SYMBOL_LINE_MAX 240ULL

typedef struct
{
    const char *path;
    unsigned int line;
    VerbaLinea *out;
    const CliTreeBranch *branch;
    unsigned int symbol;
    const CliTreeBranch *one;
    unsigned int one_at;
    const CliTreeBranch *other;
    unsigned int other_at;
    unsigned int bytes;
    const CliScored *one_scored_pointer;
    const CliScored *other_scored_pointer;
    const CarcerMovableEntry *found;
    unsigned int count;
    unsigned int capacity;
} SymbolsFindCtx;

// the declaration's own line, `line` counted from 0 in the file at `path`, without the whitespace at either end and
// cut to CLI_SYMBOL_LINE_MAX bytes. A file without that line, or a file the call cannot read, gives nothing
void symbols_find_line_write(const SymbolsFindCtx *args);

// two runs of bytes in two stored files' cells ordered by their first difference over the shorter
int symbols_find_bytes_order(const SymbolsFindCtx *args);

// two texts in two stored files' cells ordered: a text with its terminator differs from another there at the latest
int symbols_find_text_order(const SymbolsFindCtx *args);

#endif
