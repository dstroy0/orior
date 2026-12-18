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
#include "../command_line/cli_internal.h"

typedef struct CliDapCtx CliDapCtx;

// the max bytes of what an adapter writes to its errors that the code keeps
#define CLI_DAP_COMPLAINT 4096u

// the adapter in orior's two queues, the places of each one's ring as a two's power, and the max messages in flight.
// Also the bytes that the places take, the adapter's part of the rings block
#define CLI_DAP_QUEUES 2u
#define CLI_DAP_RING_SHIFT 8u
#define CLI_DAP_RING_SLOTS (1u << CLI_DAP_RING_SHIFT)
#define CLI_DAP_RING_BYTES ((unsigned long long)CLI_DAP_QUEUES * CLI_DAP_RING_SLOTS * sizeof(EmbedTicketRingSlot))

// what an adapter is: a program started for the session, one that listens at an address, or one in orior
#define CLI_DAP_PROGRAM 0u
#define CLI_DAP_SOCKET 1u
#define CLI_DAP_WITHIN 2u

// the states of a request that waits on its answer: free, asked, and with its answer or its error come
#define CLI_DAP_WAIT_NONE 0u
#define CLI_DAP_WAIT_ASKED 1u
#define CLI_DAP_WAIT_CAME 2u

// A request that waits on its answer: the state of its wait and its sequence number. Then the error that the answer
// came with, empty where none did. Also the message that the answer came in, with its body. The request takes the
// message, or the waiter gives it back where the request never does
typedef struct
{
    unsigned int state;
    unsigned long long seq;
    char error[1024];
    CliLspAnswer answer;
} CliDapWaiter;

// An adapter: whether its place is in use, how many reference it, and what it is. Also whether the end of the session
// ends the program, its process or connection, and its input's writer. Also the next sequence number, the requests that
// wait, and what it wrote to its errors. The reader and the callers share these three, and only a job of the ring
// `store` reads and writes them.
//
// Also its readers that still read, woken by its wake. Also who receives it, and its readers
struct CliDap
{
    int reserved;
    unsigned int refs;
    unsigned int type;
    int ends_program;
    CliWords words;
    char path[CLI_PATH_TEXT];
    PlatformProgram spawned;
    int ended;
    CliSocket socket;
    CliLspWriter input;
    CliJobRing writes;
    CliJobRing store;
    CliWake wake;
    unsigned long long next;
    CliDapWaiter waiters[CLI_DAP_WAITERS];
    char complaint[CLI_DAP_COMPLAINT * 2u];
    unsigned long long complaint_size;
    embed_atomic_u32 read_state;
    CliDapEventFn emit;
    void *context;
    CliThread reader_thread;
    CliThread complaint_thread;
    CliLspReader reader;
};

extern CliDap g_cli_daps[CLI_DAPS_MAX];

// a place for an adapter, taken, referenced once and made empty, NULL where every place is in use (dap.c)
CliDap *cli_dap_position_alloc(void);
// the adapter's readers started. A thread of its own reads what the adapter writes, and passes each response to the
// request that waits on it. It receives each event and refuses each request of the adapter's. For a program, it keeps
// what the program writes to its errors (dap.c)
void cli_dap_readers_start(const CliDapCtx *args);
// the adapter ended: its connection ended, its process ended and waited on, an adapter in impero notified no more
// comes
void cli_dap_end(const CliDapCtx *args);
// what an adapter in impero connects through, let go as it is (dap_within.c)
void cli_dap_within_let_go(const CliDapCtx *args);

struct CliDapCtx
{
    CliDap *dap;
    int complaints;
};

typedef struct
{
    void (*readers_start)(const CliDapCtx *args);
    void (*end)(const CliDapCtx *args);
    void (*within_let_go)(const CliDapCtx *args);
} CliDapNs;
EMBED_TABLE_LAYOUT(CliDapNs, readers_start, end, within_let_go);
EMBED_TABLE_STORAGE CliDapNs cli_dap_internal EMBED_UNUSED = {
    .readers_start = cli_dap_readers_start,
    .end = cli_dap_end,
    .within_let_go = cli_dap_within_let_go,
};

#endif
