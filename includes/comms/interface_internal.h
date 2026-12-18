// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_internal.h: what the interface's sources share: one end of a connection, the platform's pipe or socket, and
// the frames and regions that go over it
#ifndef INTERFACE_INTERNAL_H
#define INTERFACE_INTERNAL_H
#include "../interface/interface_calls.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "interface.h"
#include "../transfer/transfer.h"

// the longest frame that the interface takes, in bytes. A longer body goes through the transfer layer. The bytes of the
// capacity that a frame reads into, and of a body that the interface writes again. The bytes of a body in the buffer
// of a message; a region holds a longer one
#define IPC_MAX (16u << 20u)
#define IPC_FRAME (1u << 18u)
#define IPC_ENTRY_BODY 4096u

// A frame is the count of its bytes in four bytes, least first, then the byte of its type and its fields. A 0 ends each
// text. The first frame of a process joins by its key. Each later frame listens on a channel, or sends on one: a byte
// for the place of the body, then the body or a transfer. The interface answers each frame with a refusal and why, or
// with an answer: a name or a count. It sends what comes on a channel as a message: the channel, its sender, and the
// same byte and body
#define IPC_TYPE_JOIN 'J'
#define IPC_TYPE_LISTEN 'L'
#define IPC_TYPE_SEND 'S'
#define IPC_TYPE_REFUSED 'R'
#define IPC_TYPE_ANSWER 'A'
#define IPC_TYPE_MESSAGE 'M'
#define IPC_BODY_INLINE 'B'
#define IPC_BODY_TRANSFER 'T'

// A message queued: its channel, its speaker's name, its body's size, and its body, in the entry, or in a region where
// it is longer
typedef struct
{
    char channel[NAME_MAX_LEN];
    char from[NAME_MAX_LEN];
    unsigned long long size;
    char *body;
    int has_region;
    Region region;
} IpcEntry;

// what the read of a frame came to: the whole frame, an end that broke or a frame past the max. Or a frame past the
// capacity of the read, which the read passes over
#define IPC_FRAME_READ 1
#define IPC_FRAME_BROKEN 0
#define IPC_FRAME_PASSED (-1)

// a frame in `frame`, with room for `capacity`, and its size in `size`: what the read came to, with why where it broke.
// A write of the frame of `size` bytes at `bytes`, with the region that the caller gives: 1, or 0 where it fails. A
// text field of `size` bytes of `frame` from `at`: where it ends past its 0, or 0 where no 0 ends it. A read of the
// transfer at `transfer`, `size` bytes: 1, or 0 with why (cli_interface.c)
int ipc_frame_read(const IpcErrMsgEndCtx *args);
int ipc_frame_write(const IpcEndCtx *args);
// a frame of `size` bytes, read from `at`
typedef struct
{
    const char *frame;
    unsigned long long size;
    unsigned long long at;
} IpcFrameCfg;
unsigned long long ipc_field_end(const IpcFrameCfg *args);
int ipc_transfer(const IpcErrMsgSizeCtx *args);

struct IpcErrMsgEndCtx
{
    VerbaLinea *err_msg;
    IpcEnd *end;
    char *frame;
    unsigned long long capacity;
    unsigned long long *size_pointer;
};

struct IpcErrMsgSizeCtx
{
    VerbaLinea *err_msg;
    unsigned long long size;
    const char *transfer;
    unsigned long long *length_pointer;
    unsigned long long *handle_pointer;
};

struct IpcEndCtx
{
    IpcEnd *end;
    unsigned long long size;
    const Region *region;
    const char *bytes;
};

typedef struct
{
    int (*listening)(const IpcListenerAddressCtx *args);
} IpcListenerAddressNs;
EMBED_TABLE_LAYOUT(IpcListenerAddressNs, listening);
EMBED_TABLE_STORAGE IpcListenerAddressNs ipc_listener_address_internal EMBED_UNUSED = {
    .listening = ipc_listening,
};

typedef struct
{
    int (*accept)(const IpcListenerCtx *args);
} IpcListenerNs;
EMBED_TABLE_LAYOUT(IpcListenerNs, accept);
EMBED_TABLE_STORAGE IpcListenerNs ipc_listener_internal EMBED_UNUSED = {
    .accept = ipc_accept,
};

typedef struct
{
    int (*connect)(const IpcCtx *args);
    void (*shut)(const IpcCtx *args);
    void (*close)(const IpcCtx *args);
} IpcNsTable;
EMBED_TABLE_LAYOUT(IpcNsTable, connect, shut, close);
EMBED_TABLE_STORAGE IpcNsTable ipc_internal EMBED_UNUSED = {
    .connect = ipc_connect,
    .shut = ipc_shut,
    .close = ipc_close,
};

typedef struct
{
    int (*read)(const IpcEndBytesCtx *args);
} IpcEndBytesNs;
EMBED_TABLE_LAYOUT(IpcEndBytesNs, read);
EMBED_TABLE_STORAGE IpcEndBytesNs ipc_end_bytes_internal EMBED_UNUSED = {
    .read = ipc_read,
};

typedef struct
{
    int (*write)(const IpcEndSizeCtx *args);
} IpcEndSizeNs;
EMBED_TABLE_LAYOUT(IpcEndSizeNs, write);
EMBED_TABLE_STORAGE IpcEndSizeNs ipc_end_size_internal EMBED_UNUSED = {
    .write = ipc_write,
};

typedef struct
{
    int (*frame_read)(const IpcErrMsgEndCtx *args);
} IpcErrMsgEndNs;
EMBED_TABLE_LAYOUT(IpcErrMsgEndNs, frame_read);
EMBED_TABLE_STORAGE IpcErrMsgEndNs ipc_err_msg_end_internal EMBED_UNUSED = {
    .frame_read = ipc_frame_read,
};

typedef struct
{
    int (*frame_write)(const IpcEndCtx *args);
} IpcEndNs;
EMBED_TABLE_LAYOUT(IpcEndNs, frame_write);
EMBED_TABLE_STORAGE IpcEndNs ipc_end_internal EMBED_UNUSED = {
    .frame_write = ipc_frame_write,
};

typedef struct
{
    int (*dispatch)(const IpcErrMsgRegionCtx *args);
} IpcErrMsgRegionNs;
EMBED_TABLE_LAYOUT(IpcErrMsgRegionNs, dispatch);
EMBED_TABLE_STORAGE IpcErrMsgRegionNs ipc_err_msg_region_internal EMBED_UNUSED = {
    .dispatch = ipc_dispatch,
};

typedef struct
{
    int (*transfer)(const IpcErrMsgSizeCtx *args);
} IpcErrMsgSizeNs;
EMBED_TABLE_LAYOUT(IpcErrMsgSizeNs, transfer);
EMBED_TABLE_STORAGE IpcErrMsgSizeNs ipc_err_msg_size_internal EMBED_UNUSED = {
    .transfer = ipc_transfer,
};

#endif
