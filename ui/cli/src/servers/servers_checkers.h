// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_checkers.h: the calls of servers_start.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in servers_start.c.
#ifndef SERVERS_SERVERS_CHECKERS_H
#define SERVERS_SERVERS_CHECKERS_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/overseer.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/builds.h"
#include "../builds/compile_db.h"
#include "../code/python_paths.h"
#include "../code/schema.h"
#include "../machine/trust.h"
#include "../toolchains/checkers.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"
#include "servers_changed.h"
#include "servers_messages.h"

typedef struct
{
    const char *key;
    const char *id;
    char *joined;
    unsigned long long capacity;
    const char *path;
    char *into;
} ServersCheckersCtx;

// the reader's setting that names the checkers: a list of names, or one text of names that commas or white space
// part. Each is a checker's toolchain id or its name in any case. Then the bytes that part two names
#define CLI_SERVERS_CHECKERS_KEY "checkers"

// What a read of the checkers' setting reads, a cell of the temporary tier of the read. That is the reader's chain, an
// empty chain for a tree, and their layers. Then the checkers named, each by its toolchain's id, and how many
typedef struct
{
    MachineChain reader;
    MachineChain none;
    Layers layers;
    char id[SERVERS_CHECKERS][NAME_MAX_LEN];
    unsigned int count;
} CliServersCheckersRead;

// A file that the check gives its server in slices. It holds its checker, path, URI and key, its server and language,
// and where the reports of the check go. Also whether the check gave a window of it, and whether it could not give one.
// Last, its diagnostics on every window's own lines, a line, and whether the check wrote one
typedef struct
{
    unsigned int checker;
    const char *path;
    const char *uri;
    const char *key;
    const ServersWaiting *one;
    const ServersSink *sink;
    int supplied;
    int stopped;
    PlatformText all;
    int written;
} CliServersCheckSliced;

typedef struct
{
    unsigned int checker;
    unsigned long long milliseconds;
    unsigned long long pid;
    int record;
    const char *path;
    const char *uri;
    const char *key;
    const ServersWaiting *one;
    const char *text;
    unsigned long long size;
    const ServersSink *sink;
    CliServersCheckSliced *sliced;
    const char *gathered;
    unsigned int first;
    unsigned int last;
} ServersCheckOneCtx;

// the key that counts a run: the file's key and the checker's id
void servers_checkers_run_key(const ServersCheckersCtx *args);

// a path copied into a buffer with room for PATH_MAX_LEN
void servers_checkers_path_copy(const ServersCheckersCtx *args);

// each name of `size` bytes of `names`, which commas or white space part, put among those read
void servers_checkers_names_put(CliServersCheckersRead *read, const char *names, unsigned long long size);

// the names of the reader's own settings.json put among those read: each string of a list, or a string's names
void servers_checkers_own_put(CliServersCheckersRead *read);

// the diagnostics `gathered`, `size` bytes, those on the lines `first` to `last` put after those the file has
void servers_check_one_window_save(const ServersCheckOneCtx *args);

#endif
