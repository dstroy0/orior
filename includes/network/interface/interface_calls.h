// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_calls.h: the part of interface_internal.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef INTERFACE_CALLS_H
#define INTERFACE_CALLS_H
#include "../../base/system_calls/system_calls.h"
#include "../transfer/transfer.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"

// the max clients in one process, and the messages in the queue of one client as a power of two. Also the bytes of the
// places of their rings, the part of the clients in the block of rings
#define IPC_CLIENTS 2u
#define IPC_RECV_SHIFT 6u
#define IPC_RECV_QUEUE (1u << IPC_RECV_SHIFT)
#define INTERFACE_CLIENTS_RING_BYTES                                                                                   \
    ((unsigned long long)IPC_CLIENTS * IPC_RECV_QUEUE * EMBED_SIZEOF(EmbedTicketRingSlot))

typedef struct IpcErrMsgCtx IpcErrMsgCtx;
typedef struct IpcListenerCtx IpcListenerCtx;
typedef struct IpcErrMsgEndCtx IpcErrMsgEndCtx;
typedef struct IpcErrMsgRegionCtx IpcErrMsgRegionCtx;
typedef struct IpcErrMsgSizeCtx IpcErrMsgSizeCtx;
typedef struct IpcEndCtx IpcEndCtx;
typedef struct IpcEndSizeCtx IpcEndSizeCtx;
typedef struct IpcCtx IpcCtx;
typedef struct IpcListenerAddressCtx IpcListenerAddressCtx;
typedef struct IpcEndBytesCtx IpcEndBytesCtx;

// One end of a connection: the handle of the pipe on Windows, the descriptor of the socket elsewhere, and whether it is
// open. On Windows, the event that the end sets as it shuts, which no later read or write waits past. On a socket, the
// descriptors that came with the read
typedef struct
{
    unsigned long long handle;
    int open;
    unsigned long long shut;
    Descriptors pending;
} IpcEnd;

// A listener of its own: on Windows, the pipe instance that waits for the next process to join, and the name of the
// pipe. Elsewhere, the socket that it listens on. The interface makes a second listener while the first waits
typedef struct
{
    unsigned long long waiting;
    embed_u16 name[PATH_MAX_LEN];
} IpcListener;

// a new listener in `listener`, and its address in `address`, with room for PATH_MAX_LEN. The next process to
// join it, its end in `end`, and the process at the other end in `peer`, where the system reports it. A join of the
// interface at `address`, with a wait of up to five seconds while each instance of a pipe has a process. A read and a
// write of all of `size` bytes; on a socket, the write sends the descriptor of the region with its first byte. The next
// descriptor that came with the read, -1 where none did and on Windows. A reader of the end, woken to its end, and the
// end let go (platform/windows_interface.c, platform/posix_interface.c)
int ipc_listening(const IpcListenerAddressCtx *args);
int ipc_accept(const IpcListenerCtx *args);
int ipc_connect(const IpcCtx *args);
int ipc_read(const IpcEndBytesCtx *args);
int ipc_write(const IpcEndSizeCtx *args);
int ipc_descriptor(const IpcErrMsgCtx *args);
void ipc_shut(const IpcCtx *args);
void ipc_close(const IpcCtx *args);

// A transfer as it is in a frame: the region's length, and on Windows the handle made for it
typedef struct
{
    unsigned long long length;
    unsigned long long handle;
} IpcTransfer;

// What a transfer of `region` names, written into `out`: the region's length, and on Windows the handle made in the
// process `to` where the call names one. The result is 1, or 0 with why. Then the region that the transfer of `length`
// and `handle` passes over. On Windows it comes from the process `from` where the call names one. Elsewhere it comes
// from the descriptors that came with the frame. The result is 1, or 0 with why (platform/windows_interface.c,
// platform/posix_interface.c)
int ipc_dispatch(const IpcErrMsgRegionCtx *args);
int ipc_transferred_over(const IpcErrMsgCtx *args);

struct IpcErrMsgCtx
{
    VerbaLinea *err_msg;
    IpcEnd *end;
    unsigned long long length;
    unsigned long long handle;
    int has_from;
    unsigned int from;
    Region *region_out;
};

struct IpcListenerCtx
{
    IpcListener *listener;
    VerbaLinea *err_msg;
    IpcEnd *end;
    int *has_peer;
    unsigned int *peer;
};

struct IpcErrMsgRegionCtx
{
    VerbaLinea *err_msg;
    const Region *region;
    int has_to;
    unsigned int to;
    VerbaLinea *out;
};

struct IpcEndSizeCtx
{
    IpcEnd *end;
    unsigned long long size;
    const void *bytes_read;
    const Region *region;
};

struct IpcCtx
{
    VerbaLinea *err_msg;
    IpcEnd *end;
    const char *address_read;
};

struct IpcListenerAddressCtx
{
    IpcListener *listener;
    char *address;
    VerbaLinea *err_msg;
};

struct IpcEndBytesCtx
{
    IpcEnd *end;
    void *bytes;
    unsigned long long size;
};

typedef struct
{
    int (*descriptor)(const IpcErrMsgCtx *args);
    int (*transferred_over)(const IpcErrMsgCtx *args);
} IpcErrMsgNsTable;
EMBED_TABLE_LAYOUT(IpcErrMsgNsTable, descriptor, transferred_over);
EMBED_TABLE_STORAGE IpcErrMsgNsTable ipc_err_msg_internal EMBED_UNUSED = {
    .descriptor = ipc_descriptor,
    .transferred_over = ipc_transferred_over,
};

#endif
