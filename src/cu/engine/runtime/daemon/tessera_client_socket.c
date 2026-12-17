// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_client_socket.c: the client connects to the system's daemon and checks that the daemon is the system's. It
// also sends and receives frames. No client starts a daemon: the daemon's service does. The link to the daemon is the
// platform's (engine_tessera_link_calls.h)
#include "tessera_client_internal.h"

#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

TesseraConnect tessera_connect(TesseraClient *client, const char *endpoint)
{
    return tessera_link_joined(endpoint, &client->link);
}

int tessera_daemon_trusted(const TesseraClient *client, const char *endpoint)
{
    return tessera_link_trusted(client->link, endpoint);
}

int tessera_send(const TesseraClient *client, const TesseraFrame *frame)
{
    unsigned char bytes[TESSERA_FRAME_BYTES];
    if (!tessera_frame_pack(frame, bytes))
    {
        return 0;
    }
    // The thread that measures and the caller share the socket. A frame goes out in one write of 128 bytes, and the
    // kernel queues one write of that size to a local socket whole. So the frames of the two threads never mix
    return tessera_link_written(client->link, bytes, TESSERA_FRAME_BYTES);
}

int tessera_receive(const TesseraClient *client, TesseraFrame *frame)
{
    unsigned char bytes[TESSERA_FRAME_BYTES];
    if (!tessera_link_read(client->link, bytes, TESSERA_FRAME_BYTES))
    {
        return 0;
    }
    return tessera_frame_unpack(bytes, frame);
}

unsigned long long tessera_client_now(void)
{
    return platform_clock_ns() / 1000ULL;
}

int tessera_readable(const TesseraClient *client, unsigned long long deadline)
{
    if (deadline == 0ULL)
    {
        return 1;
    }
    return tessera_link_readable(client->link, deadline);
}

void tessera_frame_start(const TesseraClient *client, TesseraFrame *frame, unsigned int type)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .bytes = sizeof(*frame), .val = 0);
    frame->magic = TESSERA_MAGIC;
    frame->version = TESSERA_VERSION;
    frame->type = type;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = frame->device, .src = client->device, .bytes = TESSERA_DEVICE_BYTES);
    frame->signum = client->signum;
    frame->identity = client->identity;
    frame->luid = client->luid;
}
