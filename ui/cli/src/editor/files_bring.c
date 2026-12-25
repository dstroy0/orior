// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_bring.c: files and folders copied into the tree as a paste copies them, with each file reported as the call
// copies it. Also files copied into a tree on another machine through calls of the tree's side there, a part at a time
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../text/base64.h"
#include "files_internal.h"

// What a bring over a link copies: the call of the tree's side, and who gets notice of how far it is. Also a call's
// arguments and its answer, each a line given back once the bring ends
typedef struct
{
    Call call;
    void *call_context;
    CliProgressFn progress;
    void *context;
    VerbaLinea arguments;
    VerbaLinea answer;
} CliOver;
// how often a file that the call brings into the tree reports how far along its copy is, in milliseconds. Also how much
// of a file goes into one write here, or over the link in one part
#define CLI_FETCH_PROGRESS_EVERY 100ULL
#define CLI_PART_BYTES (1ULL << 20u)

// the bytes that the call writes a call's arguments and an answer of the tree's side in
#define CLI_OVER_ARGUMENTS_CAPACITY (64ULL << 20u)
#define CLI_OVER_ANSWER_CAPACITY (64ULL << 20u)

// What a bring copies: the tree, and the path that the caller asked for, which a failure names. Also who gets notice of
// how far it is
typedef struct
{
    const char *root;
    const char *source;
    CliProgressFn progress;
    void *context;
} CliFetching;

typedef struct
{
    CliOver *over;
    const char *name;
    VerbaLinea *err_msg;
    const char *into;
    char *to;
    const char *const *from;
    unsigned int count;
    VerbaLinea *out;
} FilesBringCtx;
