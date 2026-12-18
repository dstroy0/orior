// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lsp_internal.h: what the language server sources share. That is the running servers, each with its process, its
// readers, and the requests that wait on answers. Also what each server reported it can do, and what it wrote to its
// errors
#ifndef LSP_INTERNAL_H
#define LSP_INTERNAL_H
#include "../machine/overseer.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "embed_dispatch_layout.h"
#include "../../../../includes/servers/lsp.h"
#include "../../../../includes/command_line/cli_internal.h"

// the places for servers' records, as many as the servers run at once
#define CLI_LSP_PLACES 16u

typedef struct CliLspCtx CliLspCtx;
typedef struct CliLspTypeCtx CliLspTypeCtx;

// the states of a request that waits on its answer: free, asked, and with its answer or its error come
#define CLI_LSP_WAIT_NONE 0u
#define CLI_LSP_WAIT_ASKED 1u
#define CLI_LSP_WAIT_CAME 2u

// A request that waits on its answer: the state of its wait, its id, and the place where its answer goes. Also the
// error that it came with, empty where none did
typedef struct
{
    unsigned int state;
    unsigned long long id;
    CliLspAnswer *answer;
    char error[1024];
} CliLspWaiter;

// A server: whether its place is in use, how many reference it, its words, settings and process, and whether it ended.
// Also the writer of its input, the next id, the requests that wait, and what it wrote to its errors.
//
// Also its readers that still read, woken by its wake. Also what it reported it can do, in a movable cell of its size
// that goes back with the server, and its bytes. Also its receiver and its readers.
//
// Last are its name for the overseer, empty for none, and whether a stop or a let-go is under way. Then the methods
// that its receiver takes, in the order of memor.cmp, each name zero-filled to its width, and their count.
//
// The reader and the callers share `ended`, the next id, the requests that wait, what the server wrote to its errors,
// and `stopping`. Only a job of the ring `store` reads and writes them
struct CliLsp
{
    int reserved;
    embed_atomic_u32 refs;
    unsigned int number;
    CliWords words;
    PlatformSetting settings[64];
    PlatformProgram spawned;
    int ended;
    CliLspWriter input;
    CliJobRing writes;
    CliJobRing store;
    CliWake wake;
    unsigned long long next;
    CliLspWaiter waiters[CLI_LSP_WAITERS];
    char complaint[CLI_LSP_COMPLAINT * 2u];
    unsigned long long complaint_size;
    embed_atomic_u32 read_state;
    const CarcerMovableEntry *capabilities;
    unsigned long long capabilities_size;
    CliLspRecvFn recv;
    void *context;
    CliThread reader_thread;
    CliThread complaint_thread;
    CliLspReader reader;
    char overseen[CLI_NAME_MAX_LEN];
    unsigned int overseen_role;
    int stopping;
    char method[CLI_LSP_METHODS][CLI_LSP_METHOD_LEN];
    unsigned int methods;
};

// the server's readers started. A thread of its own reads what the server writes. It passes each answer to the request
// that waits on it, and what the server sends unprompted to its receiver. It also keeps the last CLI_LSP_COMPLAINT
// bytes of what the server writes to its errors (lsp.c)
void cli_lsp_readers_start(const CliLspCtx *args);
// the server's process ended where it runs, and waited on (lsp.c)
void cli_lsp_end(const CliLspCtx *args);
// the event `event` of the server reported to the overseer under its name, where it has one (lsp.c)
void cli_lsp_overseen(const CliLspCtx *args);
// each file that a server has open let go, as the code lets the server go (lsp_files.c)
void cli_lsp_files_let_go(const CliLspTypeCtx *args);

struct CliLspCtx
{
    CliLsp *lsp;
    unsigned int event;
};

struct CliLspTypeCtx
{
    const CliLsp *lsp_read;
};

typedef struct
{
    void (*readers_start)(const CliLspCtx *args);
    void (*end)(const CliLspCtx *args);
    void (*overseen)(const CliLspCtx *args);
} CliLspNsTable;
EMBED_TABLE_LAYOUT(CliLspNsTable, readers_start, end, overseen);
EMBED_TABLE_STORAGE CliLspNsTable cli_lsp_internal EMBED_UNUSED = {
    .readers_start = cli_lsp_readers_start,
    .end = cli_lsp_end,
    .overseen = cli_lsp_overseen,
};

typedef struct
{
    void (*files_let_go)(const CliLspTypeCtx *args);
} CliLspTypeNs;
EMBED_TABLE_LAYOUT(CliLspTypeNs, files_let_go);
EMBED_TABLE_STORAGE CliLspTypeNs cli_lsp_type_internal EMBED_UNUSED = {
    .files_let_go = cli_lsp_files_let_go,
};

#endif
