// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_calls.h: the part of interface_internal.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef INTERFACE_CALLS_H
#define INTERFACE_CALLS_H
#include "../system_calls/system_calls.h"
#include "../transfer/transfer.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"

// the max clients in one process, and the messages in the queue of one client as a power of two. Also the bytes of the
// places of their rings, the part of the clients in the block of rings
#define CLI_IPC_CLIENTS 2u
#define CLI_IPC_RECV_SHIFT 6u
#define CLI_IPC_RECV_QUEUE (1u << CLI_IPC_RECV_SHIFT)
#define CLI_INTERFACE_CLIENTS_RING_BYTES                                                                               \
    ((unsigned long long)CLI_IPC_CLIENTS * CLI_IPC_RECV_QUEUE * sizeof(EmbedTicketRingSlot))

typedef struct CliIpcErrMsgCtx CliIpcErrMsgCtx;
typedef struct CliIpcListenerCtx CliIpcListenerCtx;
typedef struct CliIpcErrMsgEndCtx CliIpcErrMsgEndCtx;
typedef struct CliIpcErrMsgRegionCtx CliIpcErrMsgRegionCtx;
typedef struct CliIpcErrMsgSizeCtx CliIpcErrMsgSizeCtx;
typedef struct CliIpcEndCtx CliIpcEndCtx;
typedef struct CliIpcEndSizeCtx CliIpcEndSizeCtx;
typedef struct CliIpcCtx CliIpcCtx;
typedef struct CliIpcListenerAddressCtx CliIpcListenerAddressCtx;
typedef struct CliIpcEndBytesCtx CliIpcEndBytesCtx;

// One end of a connection: the handle of the pipe on Windows, the descriptor of the socket elsewhere, and whether it is
// open. On Windows, the event that the end sets as it shuts, which no later read or write waits past. On a socket, the
// descriptors that came with the read
typedef struct
{
    unsigned long long handle;
    int open;
    unsigned long long shut;
    CliDescriptors pending;
} CliIpcEnd;

// A listener of its own: on Windows, the pipe instance that waits for the next process to join, and the name of the
// pipe. Elsewhere, the socket that it listens on. The interface makes a second listener while the first waits
typedef struct
{
    unsigned long long waiting;
    wchar_t name[CLI_PATH_MAX_LEN];
} CliIpcListener;

// a new listener in `listener`, and its address in `address`, with room for CLI_PATH_MAX_LEN. The next process to
// join it, its end in `end`, and the process at the other end in `peer`, where the system reports it. A join of the
// interface at `address`, with a wait of up to five seconds while each instance of a pipe has a process. A read and a
// write of all of `size` bytes; on a socket, the write sends the descriptor of the region with its first byte. The next
// descriptor that came with the read, -1 where none did and on Windows. A reader of the end, woken to its end, and the
// end let go (platform/windows_interface.c, platform/posix_interface.c)
int cli_ipc_listening(const CliIpcListenerAddressCtx *args);
int cli_ipc_accept(const CliIpcListenerCtx *args);
int cli_ipc_connect(const CliIpcCtx *args);
int cli_ipc_read(const CliIpcEndBytesCtx *args);
int cli_ipc_write(const CliIpcEndSizeCtx *args);
int cli_ipc_descriptor(const CliIpcErrMsgCtx *args);
void cli_ipc_shut(const CliIpcCtx *args);
void cli_ipc_close(const CliIpcCtx *args);

// A transfer as it is in a frame: the region's length, and on Windows the handle made for it
typedef struct
{
    unsigned long long length;
    unsigned long long handle;
} CliIpcTransfer;

// What a transfer of `region` names, written into `out`: the region's length, and on Windows the handle made in the
// process `to` where the call names one. The result is 1, or 0 with why. Then the region that the transfer of `length`
// and `handle` passes over. On Windows it comes from the process `from` where the call names one. Elsewhere it comes
// from the descriptors that came with the frame. The result is 1, or 0 with why (platform/windows_interface.c,
// platform/posix_interface.c)
int cli_ipc_dispatch(const CliIpcErrMsgRegionCtx *args);
int cli_ipc_transferred_over(const CliIpcErrMsgCtx *args);

struct CliIpcErrMsgCtx
{
    VerbaLinea *err_msg;
    CliIpcEnd *end;
    unsigned long long length;
    unsigned long long handle;
    int has_from;
    unsigned int from;
    CliRegion *region_out;
};

struct CliIpcListenerCtx
{
    CliIpcListener *listener;
    VerbaLinea *err_msg;
    CliIpcEnd *end;
    int *has_peer;
    unsigned int *peer;
};

struct CliIpcErrMsgRegionCtx
{
    VerbaLinea *err_msg;
    const CliRegion *region;
    int has_to;
    unsigned int to;
    VerbaLinea *out;
};

struct CliIpcEndSizeCtx
{
    CliIpcEnd *end;
    unsigned long long size;
    const void *bytes_read;
    const CliRegion *region;
};

struct CliIpcCtx
{
    VerbaLinea *err_msg;
    CliIpcEnd *end;
    const char *address_read;
};

struct CliIpcListenerAddressCtx
{
    CliIpcListener *listener;
    char *address;
    VerbaLinea *err_msg;
};

struct CliIpcEndBytesCtx
{
    CliIpcEnd *end;
    void *bytes;
    unsigned long long size;
};

typedef struct
{
    int (*descriptor)(const CliIpcErrMsgCtx *args);
    int (*transferred_over)(const CliIpcErrMsgCtx *args);
} CliIpcErrMsgNsTable;
EMBED_TABLE_LAYOUT(CliIpcErrMsgNsTable, descriptor, transferred_over);
EMBED_TABLE_STORAGE CliIpcErrMsgNsTable cli_ipc_err_msg_internal EMBED_UNUSED = {
    .descriptor = cli_ipc_descriptor,
    .transferred_over = cli_ipc_transferred_over,
};

#endif
