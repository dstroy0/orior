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
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliIpcErrMsgCfg CliIpcErrMsgCfg;
typedef struct CliIpcClientCfg CliIpcClientCfg;
typedef struct CliIpcErrMsgAddressCfg CliIpcErrMsgAddressCfg;
typedef struct CliIpcAddressCfg CliIpcAddressCfg;
typedef struct CliIpcCfg CliIpcCfg;

// One process's end of the interface: what it joined as, the answers to what it requests, and the messages on the
// channels it listens on
typedef struct CliIpcClient CliIpcClient;

// the interface opened to the comms layer, once, its address into `address`, sized for CLI_PATH_MAX_LEN: 1, or 0 with
// why given (interface_serve.c)
int cli_ipc_open(const CliIpcAddressCfg *args);

// the interface at `address` joined with `key`: the client, or NULL with why given (interface_client.c)
CliIpcClient *cli_ipc_join(const CliIpcErrMsgAddressCfg *args);
// the name that the client joined as (interface_client.c)
const char *cli_ipc_name(const CliIpcCfg *args);
// the client let go (interface_client.c)
void cli_ipc_leave(const CliIpcClientCfg *args);

// the channel `channel` listened on: 1, or 0 with why given (interface_client.c)
int cli_ipc_listen(const CliIpcErrMsgCfg *args);
// the `size` bytes of `body`, JSON, sent on `channel`, through the transfer layer where it is long. The count of the
// listeners that received it goes into `delivered`: 1, or 0 with why given (interface_client.c)
int cli_ipc_send(const CliIpcErrMsgCfg *args);
// the next message on a channel that the client listens on, waited for up to `wait` milliseconds: 1, or 0 where none
// came. Its channel and its speaker's name each go into a field sized for CLI_NAME_MAX_LEN, and its body into `body`
// (interface_client.c)
int cli_ipc_next(const CliIpcClientCfg *args);

struct CliIpcErrMsgCfg
{
    VerbaLinea *err_msg;
    CliIpcClient *client;
    const char *channel;
    const char *body;
    unsigned long long size;
    unsigned long long *delivered;
};

struct CliIpcClientCfg
{
    CliIpcClient *client;
    unsigned long long wait;
    char *channel_out;
    char *from;
    VerbaLinea *body_verba_linea_pointer;
};

struct CliIpcErrMsgAddressCfg
{
    VerbaLinea *err_msg;
    const char *address_read;
    const char *key;
};

struct CliIpcAddressCfg
{
    char *address;
    VerbaLinea *err_msg;
};

struct CliIpcCfg
{
    const CliIpcClient *client_read;
};

typedef struct
{
    int (*open)(const CliIpcAddressCfg *args);
} CliIpcAddressNs;
EMBED_TABLE_LAYOUT(CliIpcAddressNs, open);
EMBED_TABLE_STORAGE CliIpcAddressNs cli_ipc_address EMBED_UNUSED = {
    .open = cli_ipc_open,
};

typedef struct
{
    CliIpcClient *(*join)(const CliIpcErrMsgAddressCfg *args);
} CliIpcErrMsgAddressNs;
EMBED_TABLE_LAYOUT(CliIpcErrMsgAddressNs, join);
EMBED_TABLE_STORAGE CliIpcErrMsgAddressNs cli_ipc_err_msg_address EMBED_UNUSED = {
    .join = cli_ipc_join,
};

typedef struct
{
    const char *(*name)(const CliIpcCfg *args);
} CliIpcNs;
EMBED_TABLE_LAYOUT(CliIpcNs, name);
EMBED_TABLE_STORAGE CliIpcNs cli_ipc_table EMBED_UNUSED = {
    .name = cli_ipc_name,
};

typedef struct
{
    void (*leave)(const CliIpcClientCfg *args);
    int (*next)(const CliIpcClientCfg *args);
} CliIpcClientNs;
EMBED_TABLE_LAYOUT(CliIpcClientNs, leave, next);
EMBED_TABLE_STORAGE CliIpcClientNs cli_ipc_client EMBED_UNUSED = {
    .leave = cli_ipc_leave,
    .next = cli_ipc_next,
};

typedef struct
{
    int (*listen)(const CliIpcErrMsgCfg *args);
    int (*send)(const CliIpcErrMsgCfg *args);
} CliIpcErrMsgNs;
EMBED_TABLE_LAYOUT(CliIpcErrMsgNs, listen, send);
EMBED_TABLE_STORAGE CliIpcErrMsgNs cli_ipc_err_msg EMBED_UNUSED = {
    .listen = cli_ipc_listen,
    .send = cli_ipc_send,
};

#endif
