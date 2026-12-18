// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dap_internal.h: what the debug adapter sources share. That is the open adapters, each with its process or connection,
// its readers, and the requests that wait on answers. Also the queues through which an adapter in impero connects
#ifndef DAP_INTERNAL_H
#define DAP_INTERNAL_H
#include "../servers/lsp.h"
#include "../json_tree/json_tree.h"
#include "../toolchains/toolchains.h"
#include "dap.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "../command_line/command_line_base.h"

typedef struct DebugDapCtx DebugDapCtx;

// the max bytes of what an adapter writes to its errors that the code keeps
#define DAP_COMPLAINT 4096u

// the adapter in orior's two queues, the places of each one's ring as a two's power, and the max messages in flight.
// Also the bytes that the places take, the adapter's part of the rings block
#define DAP_QUEUES 2u
#define DAP_RING_SHIFT 8u
#define DAP_RING_SLOTS (1u << DAP_RING_SHIFT)
#define DAP_RING_BYTES ((unsigned long long)DAP_QUEUES * DAP_RING_SLOTS * sizeof(EmbedTicketRingSlot))

// what an adapter is: a program started for the session, one that listens at an address, or one in orior
#define DAP_PROGRAM 0u
#define DAP_SOCKET 1u
#define DAP_WITHIN 2u

// the states of a request that waits on its answer: free, asked, and with its answer or its error come
#define DAP_WAIT_NONE 0u
#define DAP_WAIT_ASKED 1u
#define DAP_WAIT_CAME 2u

// A request that waits on its answer: the state of its wait and its sequence number. Then the error that the answer
// came with, empty where none did. Also the message that the answer came in, with its body. The request takes the
// message, or the waiter gives it back where the request never does
typedef struct
{
    unsigned int state;
    unsigned long long seq;
    char error[1024];
    LspAnswer answer;
} DapWaiter;

// An adapter: whether its place is in use, how many reference it, and what it is. Also whether the end of the session
// ends the program, its process or connection, and its input's writer. Also the next sequence number, the requests that
// wait, and what it wrote to its errors. The reader and the callers share these three, and only a job of the ring
// `store` reads and writes them.
//
// Also its readers that still read, woken by its wake. Also who receives it, and its readers
struct Dap
{
    int reserved;
    unsigned int refs;
    unsigned int type;
    int ends_program;
    Words words;
    char path[PATH_TEXT];
    PlatformProgram spawned;
    int ended;
    Socket socket;
    LspWriter input;
    JobRing writes;
    JobRing store;
    Wake wake;
    unsigned long long next;
    DapWaiter waiters[DAP_WAITERS];
    char complaint[DAP_COMPLAINT * 2u];
    unsigned long long complaint_size;
    embed_atomic_u32 read_state;
    DapEventFn emit;
    void *context;
    Thread reader_thread;
    Thread complaint_thread;
    LspReader reader;
};

extern Dap g_daps[DAPS_MAX];

// a place for an adapter, taken, referenced once and made empty, NULL where every place is in use (dap.c)
Dap *dap_position_alloc(void);
// the adapter's readers started. A thread of its own reads what the adapter writes, and passes each response to the
// request that waits on it. It receives each event and refuses each request of the adapter's. For a program, it keeps
// what the program writes to its errors (dap.c)
void dap_readers_start(const DebugDapCtx *args);
// the adapter ended: its connection ended, its process ended and waited on, an adapter in impero notified no more
// comes
void dap_end(const DebugDapCtx *args);
// what an adapter in impero connects through, let go as it is (dap_within.c)
void dap_within_let_go(const DebugDapCtx *args);

struct DebugDapCtx
{
    Dap *dap;
    int complaints;
};

typedef struct
{
    void (*readers_start)(const DebugDapCtx *args);
    void (*end)(const DebugDapCtx *args);
    void (*within_let_go)(const DebugDapCtx *args);
} DapNs;
EMBED_TABLE_LAYOUT(DapNs, readers_start, end, within_let_go);
EMBED_TABLE_STORAGE DapNs dap_internal EMBED_UNUSED = {
    .readers_start = dap_readers_start,
    .end = dap_end,
    .within_let_go = dap_within_let_go,
};

#endif
