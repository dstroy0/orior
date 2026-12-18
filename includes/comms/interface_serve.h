// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_serve.h: the interface's container side (interface_serve.c, interface_requests.c). That is each joined
// process's place, its end, its key, what it listens on, and the queue of what it receives
#ifndef INTERFACE_SERVE_H
#define INTERFACE_SERVE_H
#include "comms.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "interface_internal.h"

typedef struct IpcServeCfg IpcServeCfg;
typedef struct IpcServeChannelCfg IpcServeChannelCfg;
typedef struct IpcServeErrorCfg IpcServeErrorCfg;

// the max processes joined at once, and the messages queued for one process, a power of two. Also the channels one
// process listens on, and the bytes of an answer that waits for its write
#define IPC_JOINED 16u
#define IPC_ENTRIES_SHIFT 7u
#define IPC_ENTRIES (1u << IPC_ENTRIES_SHIFT)
#define IPC_LISTENS 32u
// the bytes of the places of the rings of the joined processes, their part of the block of rings
#define INTERFACE_JOINED_RING_BYTES                                                                                \
    ((unsigned long long)IPC_JOINED * IPC_ENTRIES * sizeof(EmbedTicketRingSlot))
#define IPC_SERVE_ANSWER (ERR_MSG_MAX_LEN + NAME_MAX_LEN + 8u)

// A joined process's place, a cell of the cellblock from its join to the end of its last thread. That is where it is
// among the places, and how many of its two threads go on. Also its end and the process at the other end, its key, and
// the frame read.
//
// Also the messages queued for it on a ticket ring. Any thread takes a ticket and pushes the entry of its place. The
// writer of the end pops them in the order of their tickets. Then the turnstiles and places of the ring, the next
// ticket taken and the next popped. Also the answer that its reader has for the writer, whether one waits, and the wake
// of the two threads. Also whether its reader goes on, whether its end still takes writes, the listeners it owns, and
// its two threads.
//
// The end has one writer, the thread that sends the messages, which writes the reader's answers too. Thus a frame never
// falls inside another
typedef struct
{
    unsigned int place;
    embed_atomic_u32 going;
    IpcEnd end;
    int has_peer;
    unsigned int peer;
    char key[COMMS_KEY];
    char *frame;
    IpcEntry entries[IPC_ENTRIES];
    EmbedTurnstiles turnstiles;
    EmbedTicketRing ring;
    embed_atomic_u32 claimed;
    embed_u32 taken;
    char *answer;
    unsigned long long answer_size;
    embed_atomic_u32 answer_waits;
    Wake queue_wake;
    embed_atomic_u32 read_state;
    embed_atomic_u32 sending;
    unsigned int listeners[IPC_LISTENS];
    unsigned int listens;
    Thread reader;
    Thread reporter;
} IpcJoined;

// The interface's container side: whether it is open, and its address, which only a job of the comms reads and
// writes. Also the thread that takes the processes that join
typedef struct
{
    int open;
    char address[PATH_MAX_LEN];
    Thread accepter;
} IpcServed;

// the interface's container side, and the cells its places and the processes it lists occupy
extern IpcServed g_ipc_served;

// the channel `channel` listened on for the joined process: 1, or 0 with why given (interface_serve.c)
int comms_ipc_listen_request(const IpcServeChannelCfg *args);
// a refusal answered, `size` bytes of why: 1, or 0 where its end is broken (interface_serve.c)
int comms_ipc_reject(const IpcServeErrorCfg *args);
// an answer of `size` bytes passed to the writer of its end: 1, or 0 where its end is broken (interface_serve.c)
int comms_ipc_answer(const IpcServeCfg *args);

// what a joined process requests, a frame at a time, answered until its end breaks (interface_requests.c)
void comms_ipc_requests_serve(const IpcServeCfg *args);

struct IpcServeCfg
{
    IpcJoined *joined;
    unsigned long long size;
    const char *bytes;
};

struct IpcServeChannelCfg
{
    IpcJoined *joined;
    const char *channel;
    VerbaLinea *err_msg;
};

struct IpcServeErrorCfg
{
    IpcJoined *joined;
    const char *why;
    unsigned long long size;
};

typedef struct
{
    int (*ipc_listen_request)(const IpcServeChannelCfg *args);
} IpcServeChannelNs;
EMBED_TABLE_LAYOUT(IpcServeChannelNs, ipc_listen_request);
EMBED_TABLE_STORAGE IpcServeChannelNs ipc_serve_channel EMBED_UNUSED = {
    .ipc_listen_request = comms_ipc_listen_request,
};

typedef struct
{
    int (*ipc_reject)(const IpcServeErrorCfg *args);
} IpcServeErrorNs;
EMBED_TABLE_LAYOUT(IpcServeErrorNs, ipc_reject);
EMBED_TABLE_STORAGE IpcServeErrorNs ipc_serve_error EMBED_UNUSED = {
    .ipc_reject = comms_ipc_reject,
};

typedef struct
{
    int (*ipc_answer)(const IpcServeCfg *args);
    void (*ipc_requests_serve)(const IpcServeCfg *args);
} IpcServeNs;
EMBED_TABLE_LAYOUT(IpcServeNs, ipc_answer, ipc_requests_serve);
EMBED_TABLE_STORAGE IpcServeNs ipc_serve EMBED_UNUSED = {
    .ipc_answer = comms_ipc_answer,
    .ipc_requests_serve = comms_ipc_requests_serve,
};

#endif
