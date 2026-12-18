// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface.h: the comms layer that another process reaches. On Windows that is a named pipe of the container's own,
// which takes no one from another machine. Elsewhere it is a socket in a folder that only the reader can open.
//
// A frame is the length of its JSON in four bytes, least first, then the JSON. A process joins by its first frame,
// {"key": its key}, and the container takes it only where the key is a part's. Also, the system must report that the
// key went to the process at the other end, or to a process that it is under. For example, a shell of the window's gets
// a key for every program that runs in it. The container takes a part registered as persistent from any process with
// its key. The code stores that key where only the reader can read it.
//
// Then the process requests {"listen": channel} and {"send": channel, "body": what}. The container answers each with
// {"ok": what it did} or {"refused": why}. Each message sent on a channel that the process listens on comes as
// {"message": {"channel", "from", "body"}}.
//
// A body longer than the transfer layer's SMALL goes through it. The frame contains {"transfer": {"length"}} where the
// body would be, and the region passed over with the frame contains the body's JSON. On Windows the transfer names the
// region's handle too. That is the handle of the process that sends, which the container takes from it. Or it is the
// handle that the container made in the process that listens (cli_interface.c, interface_serve.c, interface_client.c,
// windows_interface.c, posix_interface.c)
#ifndef INTERFACE_H
#define INTERFACE_H
#include "../command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct IpcErrMsgCfg IpcErrMsgCfg;
typedef struct IpcClientCfg IpcClientCfg;
typedef struct IpcErrMsgAddressCfg IpcErrMsgAddressCfg;
typedef struct IpcAddressCfg IpcAddressCfg;
typedef struct IpcCfg IpcCfg;

// One process's end of the interface: what it joined as, the answers to what it requests, and the messages on the
// channels it listens on
typedef struct IpcClient IpcClient;

// the interface opened to the comms layer, once, its address into `address`, sized for PATH_MAX_LEN: 1, or 0 with
// why given (interface_serve.c)
int ipc_open(const IpcAddressCfg *args);

// the interface at `address` joined with `key`: the client, or NULL with why given (interface_client.c)
IpcClient *ipc_join(const IpcErrMsgAddressCfg *args);
// the name that the client joined as (interface_client.c)
const char *ipc_name(const IpcCfg *args);
// the client let go (interface_client.c)
void ipc_leave(const IpcClientCfg *args);

// the channel `channel` listened on: 1, or 0 with why given (interface_client.c)
int ipc_listen(const IpcErrMsgCfg *args);
// the `size` bytes of `body`, JSON, sent on `channel`, through the transfer layer where it is long. The count of the
// listeners that received it goes into `delivered`: 1, or 0 with why given (interface_client.c)
int ipc_send(const IpcErrMsgCfg *args);
// the next message on a channel that the client listens on, waited for up to `wait` milliseconds: 1, or 0 where none
// came. Its channel and its speaker's name each go into a field sized for NAME_MAX_LEN, and its body into `body`
// (interface_client.c)
int ipc_next(const IpcClientCfg *args);

struct IpcErrMsgCfg
{
    VerbaLinea *err_msg;
    IpcClient *client;
    const char *channel;
    const char *body;
    unsigned long long size;
    unsigned long long *delivered;
};

struct IpcClientCfg
{
    IpcClient *client;
    unsigned long long wait;
    char *channel_out;
    char *from;
    VerbaLinea *body_verba_linea_pointer;
};

struct IpcErrMsgAddressCfg
{
    VerbaLinea *err_msg;
    const char *address_read;
    const char *key;
};

struct IpcAddressCfg
{
    char *address;
    VerbaLinea *err_msg;
};

struct IpcCfg
{
    const IpcClient *client_read;
};

typedef struct
{
    int (*open)(const IpcAddressCfg *args);
} IpcAddressNs;
EMBED_TABLE_LAYOUT(IpcAddressNs, open);
EMBED_TABLE_STORAGE IpcAddressNs comms_ipc_address EMBED_UNUSED = {
    .open = ipc_open,
};

typedef struct
{
    IpcClient *(*join)(const IpcErrMsgAddressCfg *args);
} IpcErrMsgAddressNs;
EMBED_TABLE_LAYOUT(IpcErrMsgAddressNs, join);
EMBED_TABLE_STORAGE IpcErrMsgAddressNs ipc_err_msg_address EMBED_UNUSED = {
    .join = ipc_join,
};

typedef struct
{
    const char *(*name)(const IpcCfg *args);
} IpcNs;
EMBED_TABLE_LAYOUT(IpcNs, name);
EMBED_TABLE_STORAGE IpcNs ipc_table EMBED_UNUSED = {
    .name = ipc_name,
};

typedef struct
{
    void (*leave)(const IpcClientCfg *args);
    int (*next)(const IpcClientCfg *args);
} IpcClientNs;
EMBED_TABLE_LAYOUT(IpcClientNs, leave, next);
EMBED_TABLE_STORAGE IpcClientNs ipc_client EMBED_UNUSED = {
    .leave = ipc_leave,
    .next = ipc_next,
};

typedef struct
{
    int (*listen)(const IpcErrMsgCfg *args);
    int (*send)(const IpcErrMsgCfg *args);
} IpcErrMsgNs;
EMBED_TABLE_LAYOUT(IpcErrMsgNs, listen, send);
EMBED_TABLE_STORAGE IpcErrMsgNs ipc_err_msg EMBED_UNUSED = {
    .listen = ipc_listen,
    .send = ipc_send,
};

#endif
