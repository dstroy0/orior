// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zmtp.h: ZeroMQ's wire protocol as a Jupyter kernel uses it (zmtp.c). That is a connection to one of a peer's sockets,
// greeted as the named type, and messages of frames sent and received
#ifndef ZMTP_H
#define ZMTP_H
#include "../../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct ZmtpSocketHostCfg ZmtpSocketHostCfg;
typedef struct ZmtpSocketCfg ZmtpSocketCfg;
typedef struct ZmtpCfg ZmtpCfg;
typedef struct ZmtpFramesCountCfg ZmtpFramesCountCfg;

// one frame of a message: its bytes and their count
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
} ZmtpFrame;

// a connection to `host`:`port` as a socket of the type named, DEALER, SUB or REQ, the peer greeted: 1, or 0 with why
// given
int zmtp_connect(const ZmtpSocketHostCfg *args);
// a message of the given frames, written whole as the wire carries it, each frame's head before its body. It is in a
// cell of its size, with that size into `size`. The caller gives the cell back with
// g_platform_guard->buf_release. The message, or EMBED_NULL where the cells cannot meet it
unsigned char *zmtp_message_init(const ZmtpCfg *args);
// the given frames sent as one message in one write. 1, or 0 where the connection failed or the cells cannot meet the
// message
int zmtp_send(const ZmtpFramesCountCfg *args);
// the next message's frames, each body in `capacity`. The call passes over the commands between messages, and a message
// larger than the capacity whole, and reads the next one. Their count, or 0 where the connection failed
unsigned int zmtp_receive(const ZmtpSocketCfg *args);

struct ZmtpSocketHostCfg
{
    Socket *socket_out;
    const char *host;
    unsigned int port;
    const char *type;
    VerbaLinea *err_msg;
};

struct ZmtpSocketCfg
{
    const Socket *socket;
    unsigned char *capacity;
    unsigned long long capacity_bytes;
    ZmtpFrame *frames_out;
    unsigned int max;
};

struct ZmtpCfg
{
    const ZmtpFrame *frames;
    unsigned int count;
    unsigned long long *size;
};

struct ZmtpFramesCountCfg
{
    const ZmtpFrame *frames;
    unsigned int count;
    const Socket *socket;
};

typedef struct
{
    int (*connect)(const ZmtpSocketHostCfg *args);
} ZmtpSocketHostNs;
EMBED_TABLE_LAYOUT(ZmtpSocketHostNs, connect);
EMBED_TABLE_STORAGE ZmtpSocketHostNs zmtp_socket_host EMBED_UNUSED = {
    .connect = zmtp_connect,
};

typedef struct
{
    unsigned char *(*message_init)(const ZmtpCfg *args);
} ZmtpNs;
EMBED_TABLE_LAYOUT(ZmtpNs, message_init);
EMBED_TABLE_STORAGE ZmtpNs zmtp EMBED_UNUSED = {
    .message_init = zmtp_message_init,
};

typedef struct
{
    int (*send)(const ZmtpFramesCountCfg *args);
} ZmtpFramesCountNs;
EMBED_TABLE_LAYOUT(ZmtpFramesCountNs, send);
EMBED_TABLE_STORAGE ZmtpFramesCountNs zmtp_frames_count EMBED_UNUSED = {
    .send = zmtp_send,
};

typedef struct
{
    unsigned int (*receive)(const ZmtpSocketCfg *args);
} ZmtpSocketNs;
EMBED_TABLE_LAYOUT(ZmtpSocketNs, receive);
EMBED_TABLE_STORAGE ZmtpSocketNs zmtp_socket EMBED_UNUSED = {
    .receive = zmtp_receive,
};

#endif
