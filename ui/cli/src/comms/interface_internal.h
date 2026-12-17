// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_internal.h: what the interface's sources share: one end of a connection, the platform's pipe or socket, and
// the frames and regions that go over it
#ifndef INTERFACE_INTERNAL_H
#define INTERFACE_INTERNAL_H
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "interface.h"
#include "../../../../includes/transfer/transfer.h"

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

// the longest frame that the interface takes, in bytes. A longer body goes through the transfer layer. The bytes of the
// capacity that a frame reads into, and of a body that the interface writes again. The bytes of a body in the buffer
// of a message; a region holds a longer one
#define CLI_IPC_MAX (16u << 20u)
#define CLI_IPC_FRAME (1u << 18u)
#define CLI_IPC_ENTRY_BODY 4096u

// A frame is the count of its bytes in four bytes, least first, then the byte of its type and its fields. A 0 ends each
// text. The first frame of a process joins by its key. Each later frame listens on a channel, or sends on one: a byte
// for the place of the body, then the body or a transfer. The interface answers each frame with a refusal and why, or
// with an answer: a name or a count. It sends what comes on a channel as a message: the channel, its sender, and the
// same byte and body
#define CLI_IPC_TYPE_JOIN 'J'
#define CLI_IPC_TYPE_LISTEN 'L'
#define CLI_IPC_TYPE_SEND 'S'
#define CLI_IPC_TYPE_REFUSED 'R'
#define CLI_IPC_TYPE_ANSWER 'A'
#define CLI_IPC_TYPE_MESSAGE 'M'
#define CLI_IPC_BODY_INLINE 'B'
#define CLI_IPC_BODY_TRANSFER 'T'

// A message queued: its channel, its speaker's name, its body's size, and its body, in the entry, or in a region where
// it is longer
typedef struct
{
    char channel[CLI_NAME_MAX_LEN];
    char from[CLI_NAME_MAX_LEN];
    unsigned long long size;
    char *body;
    int has_region;
    CliRegion region;
} CliIpcEntry;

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

// what the read of a frame came to: the whole frame, an end that broke or a frame past the max. Or a frame past the
// capacity of the read, which the read passes over
#define CLI_IPC_FRAME_READ 1
#define CLI_IPC_FRAME_BROKEN 0
#define CLI_IPC_FRAME_PASSED (-1)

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

// a frame in `frame`, with room for `capacity`, and its size in `size`: what the read came to, with why where it broke.
// A write of the frame of `size` bytes at `bytes`, with the region that the caller gives: 1, or 0 where it fails. A
// text field of `size` bytes of `frame` from `at`: where it ends past its 0, or 0 where no 0 ends it. A read of the
// transfer at `transfer`, `size` bytes: 1, or 0 with why (cli_interface.c)
int cli_ipc_frame_read(const CliIpcErrMsgEndCtx *args);
int cli_ipc_frame_write(const CliIpcEndCtx *args);
// a frame of `size` bytes, read from `at`
typedef struct
{
    const char *frame;
    unsigned long long size;
    unsigned long long at;
} CliIpcFrameCfg;
unsigned long long cli_ipc_field_end(const CliIpcFrameCfg *args);
int cli_ipc_transfer(const CliIpcErrMsgSizeCtx *args);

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

struct CliIpcErrMsgEndCtx
{
    VerbaLinea *err_msg;
    CliIpcEnd *end;
    char *frame;
    unsigned long long capacity;
    unsigned long long *size_pointer;
};

struct CliIpcErrMsgRegionCtx
{
    VerbaLinea *err_msg;
    const CliRegion *region;
    int has_to;
    unsigned int to;
    VerbaLinea *out;
};

struct CliIpcErrMsgSizeCtx
{
    VerbaLinea *err_msg;
    unsigned long long size;
    const char *transfer;
    unsigned long long *length_pointer;
    unsigned long long *handle_pointer;
};

struct CliIpcEndCtx
{
    CliIpcEnd *end;
    unsigned long long size;
    const CliRegion *region;
    const char *bytes;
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
    int (*listening)(const CliIpcListenerAddressCtx *args);
} CliIpcListenerAddressNs;
EMBED_TABLE_LAYOUT(CliIpcListenerAddressNs, listening);
EMBED_TABLE_STORAGE CliIpcListenerAddressNs cli_ipc_listener_address_internal EMBED_UNUSED = {
    .listening = cli_ipc_listening,
};

typedef struct
{
    int (*accept)(const CliIpcListenerCtx *args);
} CliIpcListenerNs;
EMBED_TABLE_LAYOUT(CliIpcListenerNs, accept);
EMBED_TABLE_STORAGE CliIpcListenerNs cli_ipc_listener_internal EMBED_UNUSED = {
    .accept = cli_ipc_accept,
};

typedef struct
{
    int (*connect)(const CliIpcCtx *args);
    void (*shut)(const CliIpcCtx *args);
    void (*close)(const CliIpcCtx *args);
} CliIpcNsTable;
EMBED_TABLE_LAYOUT(CliIpcNsTable, connect, shut, close);
EMBED_TABLE_STORAGE CliIpcNsTable cli_ipc_internal EMBED_UNUSED = {
    .connect = cli_ipc_connect,
    .shut = cli_ipc_shut,
    .close = cli_ipc_close,
};

typedef struct
{
    int (*read)(const CliIpcEndBytesCtx *args);
} CliIpcEndBytesNs;
EMBED_TABLE_LAYOUT(CliIpcEndBytesNs, read);
EMBED_TABLE_STORAGE CliIpcEndBytesNs cli_ipc_end_bytes_internal EMBED_UNUSED = {
    .read = cli_ipc_read,
};

typedef struct
{
    int (*write)(const CliIpcEndSizeCtx *args);
} CliIpcEndSizeNs;
EMBED_TABLE_LAYOUT(CliIpcEndSizeNs, write);
EMBED_TABLE_STORAGE CliIpcEndSizeNs cli_ipc_end_size_internal EMBED_UNUSED = {
    .write = cli_ipc_write,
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

typedef struct
{
    int (*frame_read)(const CliIpcErrMsgEndCtx *args);
} CliIpcErrMsgEndNs;
EMBED_TABLE_LAYOUT(CliIpcErrMsgEndNs, frame_read);
EMBED_TABLE_STORAGE CliIpcErrMsgEndNs cli_ipc_err_msg_end_internal EMBED_UNUSED = {
    .frame_read = cli_ipc_frame_read,
};

typedef struct
{
    int (*frame_write)(const CliIpcEndCtx *args);
} CliIpcEndNs;
EMBED_TABLE_LAYOUT(CliIpcEndNs, frame_write);
EMBED_TABLE_STORAGE CliIpcEndNs cli_ipc_end_internal EMBED_UNUSED = {
    .frame_write = cli_ipc_frame_write,
};

typedef struct
{
    int (*dispatch)(const CliIpcErrMsgRegionCtx *args);
} CliIpcErrMsgRegionNs;
EMBED_TABLE_LAYOUT(CliIpcErrMsgRegionNs, dispatch);
EMBED_TABLE_STORAGE CliIpcErrMsgRegionNs cli_ipc_err_msg_region_internal EMBED_UNUSED = {
    .dispatch = cli_ipc_dispatch,
};

typedef struct
{
    int (*transfer)(const CliIpcErrMsgSizeCtx *args);
} CliIpcErrMsgSizeNs;
EMBED_TABLE_LAYOUT(CliIpcErrMsgSizeNs, transfer);
EMBED_TABLE_STORAGE CliIpcErrMsgSizeNs cli_ipc_err_msg_size_internal EMBED_UNUSED = {
    .transfer = cli_ipc_transfer,
};

#endif
