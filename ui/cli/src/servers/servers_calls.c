// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_calls.c: the call hierarchy. Its top is the function at a place, as its server finds it where the server
// answers for calls. Else it is as the tree's leaves give it, where the file's grammar names its functions and regions
// (symbols.c). Then come the functions that call a function, or that it calls. Each has the places of its calls,
// from where the hierarchy's top came from.
//
// The call writes a function with its name and what the server reports of it: its file and the span of its name. Also
// the file that its calls are in, and where each starts. Last, the server's or the tree's own name for it, which comes
// back to read the level below it.
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/servers/servers_internal.h"

#include "../../../../includes/text/text.h"

// What the call writes a level of the tree's hierarchy with: the tree and the tree's root, and the file that the
// hierarchy is at. Also whether its calls come in, where it goes, and whether one is there
typedef struct
{
    const char *tree;
    const char *root;
    const char *file;
    int incoming;
    VerbaLinea *out;
    int written;
} CliServersCalls;

typedef struct
{
    const char *tree;
    const char *path;
    VerbaLinea *out;
    const TextPosition *sites;
    unsigned int count;
    const Json *json;
    unsigned int item;
    const char *site;
    const CliServersCalls *calls;
    const char *file;
    char *root;
    char *file_out;
    VerbaLinea *err_msg;
} ServersCallsCtx;
// The tree's call hierarchy in its write: the tree's top, and the tree's file that the calls are in, where they are the
// asked function's. EMBED_NULL where each is in its own. Also where it goes, and whether one is there
typedef struct
{
    const char *tree;
    const char *site;
    VerbaLinea *out;
    int written;
} CliServersTreeCalls;
