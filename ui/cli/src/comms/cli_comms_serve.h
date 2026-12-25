// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_serve.h: the calls of cli_comms.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in cli_comms.c.
#ifndef COMMS_CLI_COMMS_SERVE_H
#define COMMS_CLI_COMMS_SERVE_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/network/comms/comms.h"
#include "../../../../includes/network/comms/comms_internal.h"
#include "../../../../includes/network/comms/interface_internal.h"
#include "../../../../includes/network/comms/interface_serve.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/program/machine/net.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../requests/requests.h"
#include "cli_comms_grants.h"
#include "cli_comms_view.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

typedef struct
{
    IpcJoined *joined;
    const char *bytes;
    unsigned long long size;
    const char *why;
    IpcEntry *entry;
    const char *key;
    const char *name;
} InterfaceServeCtx;

typedef struct
{
    IpcJoined *joined;
    const char *channel;
    const char *rest;
    unsigned long long size;
    unsigned long long *delivered;
    unsigned long long *moved;
    VerbaLinea *err_msg;
} InterfaceRequestsCtx;

// an answer passed to the writer of the process's end, once the one before it went: 1, or 0 where its end is broken
int comms_serve_answer(const InterfaceServeCtx *args);

// a refusal answered, with the reason given
int comms_serve_reject(const InterfaceServeCtx *args);

// a queued message sent to the process, through the transfer layer where its body is long: 1, or 0 where it did not go
int comms_serve_send(const InterfaceServeCtx *args);

// the end of the process, which takes no more messages: the code lets its reader go, and writes no more
void comms_serve_end_broken(const InterfaceServeCtx *args);

// whether the process at the other end may take the key's part. That is a persistent part's key from any process, else
// only the process that the key went to or one under it. The code refuses it where it may not
int comms_serve_may_join(const InterfaceServeCtx *args);

// the channel `channel` listened on for the joined process: 1, or 0 with why given (cli_comms.c)
int comms_ipc_listen_request(const IpcServeChannelCfg *args);

// a refusal answered, `size` bytes of why: 1, or 0 where its end is broken (cli_comms.c)
int comms_ipc_reject(const IpcServeErrorCfg *args);

// an answer of `size` bytes passed to the writer of its end: 1, or 0 where its end is broken (cli_comms.c)
int comms_ipc_answer(const IpcServeCfg *args);

// `size` bytes of `rest` read: a byte that says where the body is, and then the body or its transfer. The call sends
// the body, and puts how many received it into `delivered`. It puts the bytes that a region moved into `moved`. 1, or 0
// with why
int comms_request_send(const InterfaceRequestsCtx *args);

#endif
