// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zmtp.c: ZeroMQ's wire protocol, ZMTP 3.0 with its EMBED_NULL mechanism, as a Jupyter kernel uses it on the machine's
// own loopback. That is the opening handshake, the READY command that names a socket's type, and messages of one or
// more frames. The CLI, impero, is the side that connects to each of a kernel's sockets. It is a DEALER to its ROUTERs,
// a SUB to its PUB, and a REQ to its REP. A SUB subscribes as ZMTP 3.0 has it, by a message whose first byte is 1. A
// peer that uses 3.1 takes that from a 3.0 peer as well
#include "../../../../includes/develop/jupyter/zmtp.h"
#include "../../../../includes/text/messages/messages.h"

#define CLI_ZMTP_MORE 0x01u

#define CLI_ZMTP_LONG 0x02u

#define CLI_ZMTP_COMMAND 0x04u

typedef struct
{
    unsigned char *head;
    unsigned long long size;
    unsigned int flags;
    const Socket *socket;
    const void *body;
    unsigned int *flags_pointer;
    unsigned char *body_bytes;
    unsigned long long capacity;
    unsigned long long *size_pointer;
    const char *type;
    VerbaLinea *err_msg;
} ZmtpCtx;
// the head of a frame of `size` bytes with `flags` written into `head`, sized for 9: how many bytes it takes
EMBED_INLINE unsigned int cli_zmtp_head(const ZmtpCtx *args)
{
    if (args->size > 255ULL)
    {
        args->head[0] = (unsigned char)(args->flags | CLI_ZMTP_LONG);
        for (unsigned int at = 0u; at < 8u; at += 1u)
        {
            args->head[1u + at] = (unsigned char)((args->size >> (56u - (8u * at))) & 0xffULL);
        }
        return 9u;
    }
    args->head[0] = (unsigned char)args->flags;
    // a size at max 255 fits a byte
    args->head[1] = (unsigned char)args->size;
    return 2u;
}

// one frame of the opening handshake written: its flags, its size, one byte or eight, and its body
EMBED_INLINE int cli_zmtp_frame_write(const ZmtpCtx *args)
{
    unsigned long long size = args->size;
    unsigned char head[9];
    const unsigned int length = EMBED_CALL(cli_zmtp_head, ZmtpCtx, .head = head, .size = size, .flags = args->flags);
    return EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->socket, .bytes = head,
                      .size = length) &&
           EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->socket, .bytes = args->body,
                      .size = size);
}

// what reading a frame came to: the connection failed, the frame read, or its body larger than the capacity and passed
// over
#define CLI_ZMTP_FRAME_FAILED 0
#define CLI_ZMTP_FRAME_READ 1
#define CLI_ZMTP_FRAME_PASSED 2

// one frame read: its flags and its body into `body`, sized for `capacity`, its size into `size`: what the read came to
static int cli_zmtp_frame_read(const ZmtpCtx *args)
{
    unsigned int *flags = args->flags_pointer;
    unsigned long long *size = args->size_pointer;
    unsigned char first = 0u;
    if (!EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = args->socket, .bytes_out = &first,
                    .size = 1ULL))
    {
        return 0;
    }
    *flags = first;
    *size = 0ULL;
    if ((first & CLI_ZMTP_LONG) != 0u)
    {
        unsigned char length[8];
        if (!EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = args->socket, .bytes_out = length,
                        .size = 8ULL))
        {
            return 0;
        }
        for (unsigned int at = 0u; at < 8u; at += 1u)
        {
            *size = (*size << 8u) | length[at];
        }
    }
    else
    {
        unsigned char length = 0u;
        if (!EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = args->socket, .bytes_out = &length,
                        .size = 1ULL))
        {
            return 0;
        }
        *size = length;
    }
    if (*size <= args->capacity)
    {
        return EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = args->socket,
                          .bytes_out = args->body_bytes, .size = *size)
                   ? CLI_ZMTP_FRAME_READ
                   : CLI_ZMTP_FRAME_FAILED;
    }
    // the call reads a body larger than the capacity and lets it go. Thus it reads the next frame where it starts
    unsigned char piece[4096];
    for (unsigned long long left = *size; left > 0ULL;)
    {
        const unsigned long long reserved = (left < EMBED_SIZEOF(piece)) ? left : EMBED_SIZEOF(piece);
        if (!EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = args->socket, .bytes_out = piece,
                        .size = reserved))
        {
            return CLI_ZMTP_FRAME_FAILED;
        }
        left -= reserved;
    }
    return CLI_ZMTP_FRAME_PASSED;
}

// the opening handshake: ZMTP 3, the EMBED_NULL mechanism, and the READY command that names the socket's type
EMBED_INLINE int cli_zmtp_greet(const ZmtpCtx *args)
{
    unsigned char greeting[64];
    memor.set(&(MemoriaCfg){.dst = greeting, .val = 0, .bytes = EMBED_SIZEOF(greeting)});
    greeting[0] = 0xffu;
    greeting[9] = 0x7fu;
    greeting[10] = 3u;
    greeting[11] = 0u;
    memor.cpy(&(MemoriaCfg){.dst = &greeting[12], .src = "NULL", .bytes = 4u});
    unsigned char theirs[64];
    if (!EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = args->socket, .bytes = greeting,
                    .size = EMBED_SIZEOF(greeting)) ||
        !EMBED_CALL(size_bytes_internal.socket_read, SizeBytesCtx, .sock = args->socket, .bytes_out = theirs,
                    .size = EMBED_SIZEOF(theirs)))
    {
        mmgr_line_put(args->err_msg, command_line_message("zmtp.kernel-s-greeting-not"));
        return 0;
    }
    if ((theirs[0] != 0xffu) || (theirs[9] != 0x7fu) || (theirs[10] < 3u))
    {
        mmgr_line_put(args->err_msg, command_line_message("zmtp.peer-uses-no-zmtp"));
        return 0;
    }
    if (memor.cmp(&(MemoriaCfg){.src = &theirs[12], .other = "NULL", .bytes = 4u}) != 0)
    {
        unsigned int length = 0u;
        const unsigned char *const ended = memor.chr(&(MemoriaCfg){.src = &theirs[12], .val = 0, .bytes = 20u});
        // a 0 found lies in the 20 bytes, which an unsigned int stores
        length = (ended != EMBED_NULL) ? (unsigned int)(ended - &theirs[12]) : 20u;
        char mechanism[21];
        VerbaLinea mechanism_line = {mechanism, EMBED_SIZEOF(mechanism), 0ULL};
        (void)mmgr_line_put_n(&mechanism_line, (const char *)&theirs[12], length);
        (void)mmgr_line_finish(&mechanism_line);
        command_line_message_put(&(MessageCfg){.id = "zmtp.mechanism-unsupported",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"mechanism"},
                                               .values = (const char *const[]){mechanism},
                                               .count = 1u});
        return 0;
    }
    unsigned char ready[64];
    const embed_word type_length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = POOL_BYTES});
    unsigned int at = 0u;
    ready[at++] = 5u;
    memor.cpy(&(MemoriaCfg){.dst = &ready[at], .src = "READY", .bytes = 5u});
    at += 5u;
    ready[at++] = 11u;
    memor.cpy(&(MemoriaCfg){.dst = &ready[at], .src = "Socket-Type", .bytes = 11u});
    at += 11u;
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        // a socket's type is a few characters, which a 32-bit length stores
        ready[at++] = (unsigned char)((type_length >> (24u - (8u * byte))) & 0xffu);
    }
    memor.cpy(&(MemoriaCfg){.dst = &ready[at], .src = args->type, .bytes = type_length});
    at += (unsigned int)type_length;
    unsigned char answer[4096];
    unsigned int flags = 0u;
    unsigned long long size = 0ULL;
    if (!EMBED_CALL(cli_zmtp_frame_write, ZmtpCtx, .socket = args->socket, .body = ready, .size = at,
                    .flags = CLI_ZMTP_COMMAND) ||
        (EMBED_CALL(cli_zmtp_frame_read, ZmtpCtx, .socket = args->socket, .flags_pointer = &flags, .body_bytes = answer,
                    .capacity = EMBED_SIZEOF(answer), .size_pointer = &size) != CLI_ZMTP_FRAME_READ) ||
        ((flags & CLI_ZMTP_COMMAND) == 0u) || (size < 6ULL) ||
        (memor.cmp(&(MemoriaCfg){.src = answer, .other = "\x05READY", .bytes = 6u}) != 0))
    {
        mmgr_line_put(args->err_msg, command_line_message("zmtp.peer-answered-greeting-no"));
        return 0;
    }
    return 1;
}

int zmtp_connect(const ZmtpSocketHostCfg *args)
{
    if (!EMBED_CALL(err_msg_internal.socket_connect, ErrMsgCtx, .sock_out = args->socket_out, .host = args->host,
                    .port = args->port, .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(cli_zmtp_greet, ZmtpCtx, .socket = args->socket_out, .type = args->type, .err_msg = args->err_msg))
    {
        EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = args->socket_out);
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = "SUB", .cap = POOL_BYTES}))
    {
        const unsigned char subscribe = 1u;
        const ZmtpFrame frame = {&subscribe, 1ULL};
        return EMBED_CALL(zmtp_frames_count.send, ZmtpFramesCountCfg, .socket = args->socket_out, .frames = &frame,
                          .count = 1u);
    }
    return 1;
}

unsigned char *zmtp_message_init(const ZmtpCfg *args)
{
    unsigned long long *size = args->size;
    unsigned long long total = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        total += ((args->frames[at].size > 255ULL) ? 9ULL : 2ULL) + args->frames[at].size;
    }
    unsigned char *const message = g_platform_guard->temporary_buf_alloc(total, g_notebook_owner);
    if (message == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        used += EMBED_CALL(cli_zmtp_head, ZmtpCtx, .head = message + used, .size = args->frames[at].size,
                           .flags = ((at + 1u) < args->count) ? CLI_ZMTP_MORE : 0u);
        // a frame's body is below the message's size, which a cell of it stores
        memor.cpy(&(MemoriaCfg){
            .dst = message + used, .src = args->frames[at].bytes, .bytes = (embed_word)args->frames[at].size});
        used += args->frames[at].size;
    }
    *size = total;
    return message;
}

int zmtp_send(const ZmtpFramesCountCfg *args)
{
    unsigned long long size = 0ULL;
    unsigned char *const message =
        EMBED_CALL(zmtp.message_init, ZmtpCfg, .frames = args->frames, .count = args->count, .size = &size);
    const int sent = (message != EMBED_NULL) && EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx,
                                                           .sock = args->socket, .bytes = message, .size = size);
    g_platform_guard->buf_release(message, g_notebook_owner);
    return sent;
}

unsigned int zmtp_receive(const ZmtpSocketCfg *args)
{
    unsigned int count = 0u;
    unsigned long long used = 0ULL;
    int whole = 1;
    for (;;)
    {
        unsigned int flags = 0u;
        unsigned long long size = 0ULL;
        const int read = EMBED_CALL(cli_zmtp_frame_read, ZmtpCtx, .socket = args->socket, .flags_pointer = &flags,
                                    .body_bytes = args->capacity + used, .capacity = args->capacity_bytes - used,
                                    .size_pointer = &size);
        if (read == CLI_ZMTP_FRAME_FAILED)
        {
            return 0u;
        }
        // the commands between messages passed over
        if ((flags & CLI_ZMTP_COMMAND) != 0u)
        {
            continue;
        }
        whole = whole && (read == CLI_ZMTP_FRAME_READ);
        if (whole && (count < args->max))
        {
            args->frames_out[count].bytes = args->capacity + used;
            args->frames_out[count].size = size;
            count += 1u;
        }
        used += whole ? size : 0ULL;
        if ((flags & CLI_ZMTP_MORE) != 0u)
        {
            continue;
        }
        if (whole)
        {
            return count;
        }
        // the call passes over a message larger than the capacity whole, and reads the next one
        count = 0u;
        used = 0ULL;
        whole = 1;
    }
}
