// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_signature.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_SIGNATURE_H
#define CODE_SYMBOLS_SIGNATURE_H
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
#include "symbols_calls.h"
#include "symbols_effect.h"
#include "symbols_effect_walk.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

#define CLI_SYMBOLS_ARGUMENTS 32u

// The call that the cursor is in: its name's leaf, its bracket's, and the argument that the cursor is in. Also each
// argument's first leaf, the leaf after its last, and its type
typedef struct
{
    unsigned int name;
    unsigned int open;
    unsigned int active;
    unsigned int arguments;
    unsigned int first[CLI_SYMBOLS_ARGUMENTS];
    unsigned int end[CLI_SYMBOLS_ARGUMENTS];
    CliSymbolType type[CLI_SYMBOLS_ARGUMENTS];
} CliSymbolCall;

// A signature worked out, in a cell of its own: the call, the heads of its name's declarations, and how many. Also the
// places of those read in order of fit, how many, and the tree's top. Then the path and line of a name's sought
// declaration, and the id of the language that the code reads the call in
typedef struct
{
    CliSymbolCall call;
    CliSymbolHead head[CLI_SYMBOLS_HEADS];
    unsigned int heads;
    unsigned int order[CLI_SYMBOLS_HEADS];
    unsigned int ordered;
    char root[PATH_MAX_LEN];
    char needle[PATH_MAX_LEN];
    unsigned int needle_line;
    char language[NAME_MAX_LEN];
} CliSymbolSignature;

typedef struct
{
    const CliSymbolSignature *signature_read;
    const char *path;
    const char *text;
    unsigned long long size;
    unsigned int line;
    unsigned int col;
    const CliLeafRead *read;
    unsigned long long cursor;
    CliSymbolCall *call;
    unsigned int first;
    unsigned int end;
    CliSymbolSignature *signature;
    const CliTreeBranch *branch;
    char *scratch;
    const char *name;
    unsigned long long length;
    CliSymbolType *type;
    unsigned int argument;
    VerbaLinea *out;
    const CellOwner *owner;
    SignatureStore *store;
} SymbolsSignatureCtx;

// the byte of `size` bytes of `text` the place `line`, `col` is at, `size` where the text has no such line
unsigned long long cli_signature_cursor(const SymbolsSignatureCtx *args);

// the call that the cursor at byte `cursor` of line `line` is in, walked back over the leaves before it, each as its
// grammar names it. Its bracket is the first that opens at depth 0, with a name named a call right before it. The code
// counts the separators at that depth. 1, or 0 where it fails. It fails where a bracket opens at depth 0 with no call
// before it, a statement ends at depth 0, or the lines' reach comes first
int cli_signature_call(const SymbolsSignatureCtx *args);

// the call's arguments from its bracket on, each the leaves between separators at its depth. That goes to the bracket
// that closes it or the last leaf of the cursor's line
void cli_signature_arguments(const SymbolsSignatureCtx *args);

// whether a stored file is one of the call's language, its cell copied into `scratch` where it is
int cli_signature_file_read(const SymbolsSignatureCtx *args);

// the first declaration that the call can be of, written into `store` as a panel, with the call's parameter and those
// that the arguments differ from. The code cuts the parameters to the store's. 1, or 0 where the code knows no
// declaration
int cli_signature_store_written(const SymbolsSignatureCtx *args);

#endif
