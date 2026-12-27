// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lsp_internal.h: what the language server sources share. That is the running servers, each with its process, its
// readers, and the requests that wait on answers. Also what each server reported it can do, and what it wrote to its
// errors
#ifndef LSP_INTERNAL_H
#define LSP_INTERNAL_H
#include "../../program/command_line/command_line_base.h"
#include "../../program/machine/overseer.h"
#include "../../text/json_tree/json_tree.h"
#include "../toolchains/toolchains.h"
#include "embed_dispatch_layout.h"
#include "lsp.h"

// the places for servers' records, as many as the servers run at once
#define LSP_PLACES 16u

typedef struct LspInternalCtx LspInternalCtx;
typedef struct LspTypeCtx LspTypeCtx;

// the states of a request that waits on its answer: free, asked, and with its answer or its error come
#define LSP_WAIT_NONE 0u
#define LSP_WAIT_ASKED 1u
#define LSP_WAIT_CAME 2u

// A request that waits on its answer: the state of its wait, its id, and the place where its answer goes. Also the
// error that it came with, empty where none did
typedef struct
{
    unsigned int state;
    unsigned long long id;
    LspAnswer *answer;
    char error[1024];
} LspWaiter;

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
struct Lsp
{
    int reserved;
    embed_atomic_u32 refs;
    unsigned int number;
    Words words;
    PlatformSetting settings[64];
    PlatformProgram spawned;
    int ended;
    LspWriter input;
    JobRing writes;
    JobRing store;
    Wake wake;
    unsigned long long next;
    LspWaiter waiters[LSP_WAITERS];
    char complaint[LSP_COMPLAINT * 2u];
    unsigned long long complaint_size;
    embed_atomic_u32 read_state;
    const CarcerMovableEntry *capabilities;
    unsigned long long capabilities_size;
    LspRecvFn recv;
    void *context;
    Thread reader_thread;
    Thread complaint_thread;
    LspReader reader;
    char overseen[NAME_MAX_LEN];
    unsigned int overseen_role;
    int stopping;
    char method[LSP_METHODS][LSP_METHOD_LEN];
    unsigned int methods;
};

// the server's readers started. A thread of its own reads what the server writes. It passes each answer to the request
// that waits on it, and what the server sends unprompted to its receiver. It also keeps the last LSP_COMPLAINT
// bytes of what the server writes to its errors (lsp.c)
void lsp_readers_start(const LspInternalCtx *args);
// the server's process ended where it runs, and waited on (lsp.c)
void lsp_end(const LspInternalCtx *args);
// the event `event` of the server reported to the overseer under its name, where it has one (lsp.c)
void lsp_overseen(const LspInternalCtx *args);
// each file that a server has open let go, as the code lets the server go (lsp_files.c)
void lsp_files_let_go(const LspTypeCtx *args);

struct LspInternalCtx
{
    Lsp *lsp;
    unsigned int event;
};

struct LspTypeCtx
{
    const Lsp *lsp_read;
};

typedef struct
{
    void (*readers_start)(const LspInternalCtx *args);
    void (*end)(const LspInternalCtx *args);
    void (*overseen)(const LspInternalCtx *args);
} LspNsTable;
EMBED_TABLE_LAYOUT(LspNsTable, readers_start, end, overseen);
EMBED_TABLE_STORAGE LspNsTable lsp_internal EMBED_UNUSED = {
    .readers_start = lsp_readers_start,
    .end = lsp_end,
    .overseen = lsp_overseen,
};

typedef struct
{
    void (*files_let_go)(const LspTypeCtx *args);
} LspTypeNs;
EMBED_TABLE_LAYOUT(LspTypeNs, files_let_go);
EMBED_TABLE_STORAGE LspTypeNs lsp_type_internal EMBED_UNUSED = {
    .files_let_go = lsp_files_let_go,
};

#endif
