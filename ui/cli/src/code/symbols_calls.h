// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_calls.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_CALLS_H
#define CODE_SYMBOLS_CALLS_H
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
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"

// One function of a file's leaves: its head's first leaf, and the bracket that opens its region. Also the leaf after
// the one that closes it, and the leaf that declares its name
typedef struct
{
    unsigned int head;
    unsigned int open;
    unsigned int end;
    unsigned int name;
} CliCallsFunction;

// A file read for its calls: its text, `open_text`'s or the disk's mapped, and its size and which. Also its leaves, and
// its functions in a line, how many
typedef struct
{
    char *text;
    unsigned long long size;
    int mapped;
    CliLeafRead read;
    int leaved;
    PlatformText functions;
    unsigned int count;
} CliCallsFile;

// The found calls: each one, and its paths with a zero after each. Also the file that the code reads the usages in
typedef struct
{
    PlatformText found;
    PlatformText paths;
    unsigned int count;
} CliCallsFound;

// the max bytes the regions, the calls and the usages each grow to
#define CLI_CALLS_CAPACITY (4ULL << 20u)

// One found call: the file and line of its definition in effect, or of the function that it is in, a place among the
// paths. Also its name's span, and where the call is
typedef struct
{
    unsigned long long path;
    unsigned int line;
    unsigned int from;
    unsigned int to;
    SymbolPosition site;
} CliCallFound;

typedef struct
{
    const CliLeafRead *read;
    unsigned int leaf;
    const CliCallsFile *file;
    unsigned int at;
    CliCallsFile *file_out;
    const char *path;
    OpenText open_text;
    void *open_text_context;
    unsigned int line;
    int body;
    CliCallsFunction one;
    const SymbolPosition *sites;
    unsigned int count;
    CallReached each;
    void *context;
    const CliCallsFound *calls_read;
    CliCallsFound *calls;
    unsigned int from;
    unsigned int to;
    SymbolPosition site;
    unsigned int col;
    const CliCallsFound *usages;
    unsigned int first;
    unsigned int end;
} SymbolsCallsCtx;

// The definition of a call found as Go to Definition finds it: the calls found, and where the call is
typedef struct
{
    CliCallsFound *calls;
    SymbolPosition site;
} CliCallsDefined;

// the column of the leaf `leaf` of `read` on its line, in UTF-16 units
unsigned int symbols_calls_col(const SymbolsCallsCtx *args);

// whether the leaf `leaf` of `read` is a call: a name its grammar names a call
int symbols_calls_is_call(const SymbolsCallsCtx *args);

// the function at `at` of the file's
CliCallsFunction symbols_calls_function_at(const SymbolsCallsCtx *args);

// the functions of the file's leaves, read. Each is a region that its grammar's opening bracket opens at no depth,
// whose head holds the leaf that declares a function. Its head goes after the last statement's end, or region at no
// depth, or the last directive's line
void symbols_calls_functions_read(const SymbolsCallsCtx *args);

// the place among the file's functions of the one whose name is on `line`, else where `body` is 1 whose head or
// body does: JSON_NONE where none does
unsigned int symbols_calls_function_on(const SymbolsCallsCtx *args);

// the function `one` of the file at `path` passed to `each` with the calls `sites`, `count` of them
void symbols_calls_dispatch(const SymbolsCallsCtx *args);

// the file's cells given back: its functions, its leaves where it read them and its text, mapped or
// read
void symbols_calls_file_released(const SymbolsCallsCtx *args);

// the call at `at` of those found
CliCallFound symbols_calls_found_at(const SymbolsCallsCtx *args);

// a usage of the function's name put among those found as its path, its line and its span
void symbols_calls_usage_append(const UsageCfg *args);

// the calls found begun, 1, or 0 where the cells cannot meet them; and given back
int symbols_calls_found_begin(const SymbolsCallsCtx *args);

// the leaf of `file` at `line`, `col` in UTF-16 units, `file->read.count` where none starts there
unsigned int symbols_calls_leaf_at(const SymbolsCallsCtx *args);

// a call's definition in effect put among the calls found, keyed by its file and line
void symbols_calls_defined_append(const UsageCfg *args);

// the calls found passed to `each` grouped by their definitions, each definition once with its calls' places, in the
// order each was first called
void symbols_calls_callees_dispatch(const SymbolsCallsCtx *args);

#endif
