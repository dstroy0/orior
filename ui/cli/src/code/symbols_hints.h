// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_hints.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_HINTS_H
#define CODE_SYMBOLS_HINTS_H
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
#include "symbols_internal.h"
#include "symbols_tree.h"

// the place of no head among the heads
#define CLI_HINTS_NO_HEAD 0xffffffffu

// One name that a call on the lines names: its text among the leaves' text, and its bytes. Then its declarations in
// files of the text's language, each the file's place among the branches and its line, CLI_SYMBOLS_HEADS at max. Last,
// the place of its head among the heads, CLI_HINTS_NO_HEAD where it has none
typedef struct
{
    const char *name;
    unsigned long long length;
    unsigned int declared;
    unsigned int file[CLI_SYMBOLS_HEADS];
    unsigned int line[CLI_SYMBOLS_HEADS];
    unsigned int head;
} HintsName;

typedef struct
{
    const CliLeafRead *read;
    unsigned int leaf;
    unsigned int open;
    const CliSymbolHead *head;
    Hinted each;
    void *context;
    HintsName *names;
    unsigned int count;
    const char *name;
    unsigned long long length;
    unsigned long long *length_out;
    unsigned int param;
    CliSymbolHead *heads;
    const char *root;
    const char *language;
    unsigned long long from;
    unsigned long long to;
} SymbolsHintsCtx;

// each argument of the call whose opening bracket is the leaf `open` of `read`, given the name of its parameter in
// `head`. Its first leaf past the blanks goes to `each` with the name, where the parameter has one and the argument is
// not that name alone
void symbols_hints_arguments(const SymbolsHintsCtx *args);

// the bracket that opens the call whose name is the leaf `leaf` of `read`. It is `read->count` where the leaf is not a
// call's name on the lines from `from` to `to`, or no bracket opens past it
unsigned int symbols_hints_call_open(const SymbolsHintsCtx *args);

// two names in order: the shorter first, then by their bytes
int symbols_hints_name_order(const void *one, const void *other);

// the place of `name`, `length` bytes, among the `count` sorted names of `names`, `count` where it is not among them
unsigned int symbols_hints_name_find(const SymbolsHintsCtx *args);

// the head of each of the `count` names of `names`, read at each of its declarations into the heads `heads`. A name
// whose read heads all agree gets the first. A name with none read, or with two that differ, gets none
void symbols_hints_heads(const SymbolsHintsCtx *args);

#endif
