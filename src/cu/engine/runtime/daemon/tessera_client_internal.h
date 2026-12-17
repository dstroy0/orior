// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the tessera_client_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef TESSERA_CLIENT_INTERNAL_H
#define TESSERA_CLIENT_INTERNAL_H

#include "tessera_text.h"

#include "../../../../../includes/engine_tessera_link/engine_tessera_link_calls.h"
#include "../../../../../includes/platform/platform.h"
#include "embed_turnstile.h"

#define TESSERA_CHECK(condition_, evacaddr_, error_, type_)                                                            \
    engine_error_check((condition_), (type_), ENGINE_MODULE_TESSERA, (unsigned int)__LINE__,                           \
                       (const void *)(evacaddr_), (error_))

#define TESSERA_IO(condition_, evacaddr_, error_)                                                                      \
    engine_io_check((condition_), ENGINE_MODULE_TESSERA, (unsigned int)__LINE__, (const void *)(evacaddr_), (error_))

struct TesseraClient
{
    // the link to the daemon (engine_tessera_link_calls.h), TESSERA_LINK_NONE before it joins
    unsigned long long link;
    unsigned char device[TESSERA_DEVICE_BYTES];
    unsigned long long luid;
    EngineSignum signum;
    unsigned long long identity;
    unsigned long long declared;
    unsigned long long sweep_microseconds;
#if !defined(_WIN32)
    // Where no one measures a pid from outside (WSL), a thread reports the own bytes of this process at every sweep.
    // It sleeps on `stopping` between two sweeps, and ends where the word is 1
    PlatformWorker measurer;
    int measuring;
    embed_atomic_word stopping;
#endif
};

TesseraConnect tessera_connect(TesseraClient *client, const char *endpoint);

// The daemon that answered at `endpoint` is the system's. On Linux and macOS its process runs as the user who owns
// the endpoint's folder. No other user writes that folder, and only root or this user writes the folder that holds
// it. On Windows LocalService, or this user, owns the pipe. 1, or 0 where any of it fails, since a process that
// listened there first would else take the frames of every job
int tessera_daemon_trusted(const TesseraClient *client, const char *endpoint);

int tessera_send(const TesseraClient *client, const TesseraFrame *frame);

int tessera_receive(const TesseraClient *client, TesseraFrame *frame);

// the clock of the client in microseconds, from no set start, that never falls
unsigned long long tessera_client_now(void);

// 1 when a frame is ready for a read, 0 where the clock reaches `deadline` first, and -1 where the connection failed.
// A deadline of 0 is none, and answers 1 at once for tessera_receive to wait on
int tessera_readable(const TesseraClient *client, unsigned long long deadline);

void tessera_frame_start(const TesseraClient *client, TesseraFrame *frame, unsigned int type);

#endif
