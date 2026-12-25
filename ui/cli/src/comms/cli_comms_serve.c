// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_serve.c: the calls of cli_comms_serve.h, with the steps that only they take
#include "cli_comms_serve.h"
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

static int serve_recv(const CommsRecvCfg *args);

// an answer passed to the writer of the process's end, once the one before it went: 1, or 0 where its end is broken
int comms_serve_answer(const InterfaceServeCtx *args)
{
    IpcJoined *const joined = args->joined;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &joined->queue_wake);
        if (EMBED_ATOMIC_LOAD(&joined->sending) == 0u)
        {
            return 0;
        }
        if (EMBED_ATOMIC_LOAD(&joined->answer_waits) == 0u)
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &joined->queue_wake, .seen = seen);
    }
    const unsigned long long size = (args->size < IPC_SERVE_ANSWER) ? args->size : IPC_SERVE_ANSWER;
    memor.cpy(&(MemoriaCfg){.dst = joined->answer, .src = args->bytes, .bytes = (embed_word)size});
    joined->answer_size = size;
    EMBED_ATOMIC_STORE(&joined->answer_waits, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
    return 1;
}

// a refusal answered, with the reason given
int comms_serve_reject(const InterfaceServeCtx *args)
{
    char answer[ERR_MSG_MAX_LEN + 8u];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    mmgr_line_ch(&out, IPC_TYPE_REFUSED);
    mmgr_line_put_n(&out, args->why, args->size);
    return EMBED_CALL(comms_serve_answer, InterfaceServeCtx, .joined = args->joined, .bytes = out.out, .size = out.at);
}

// A message on a channel that the process listens on, which any thread puts in its queue. The code takes a ticket and
// gets its position before it writes and pushes the entry. Returns 1, 0 where the process no longer exists, or -1
// where every position is in flight
static int serve_recv(const CommsRecvCfg *args)
{
    unsigned long long size = args->size;
    IpcJoined *const joined = (IpcJoined *)args->context;
    if (EMBED_ATOMIC_LOAD(&joined->read_state) == 0u)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    Region region;
    const int has_region = (size > IPC_ENTRY_BODY);
    if (has_region && !EMBED_CALL(transfer_region_bytes.region_with, TransferRegionBytesCfg, .region = &region,
                                  .bytes = args->body, .size = size, .err_msg = &err_msg))
    {
        return -1;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&joined->claimed, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    IpcEntry *const entry = &joined->entries[ticket & (IPC_ENTRIES - 1u)];
    // Explicit cast carries the entry's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)entry;
    embed_word seen = 0u;
    // the queue grants the position once it sends and releases the entry a lap before it. This thread sleeps on the
    // queue's wake until then. The code lets go a message that comes once a thread of the place ended
    for (;;)
    {
        const unsigned int room = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &joined->queue_wake);
        if (ticket_order_room(&joined->ring, ticket) &&
            EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &joined->turnstiles, address,
                       &joined->ring, stamp, &seen))
        {
            break;
        }
        if (EMBED_ATOMIC_LOAD(&joined->going) != 2u)
        {
            if (has_region)
            {
                EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &region);
            }
            return -1;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &joined->queue_wake, .seen = room);
    }
    memor.cpy(&(MemoriaCfg){.dst = entry->channel,
                            .src = args->channel,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->channel, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = entry->from,
                            .src = args->from,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->from, .cap = POOL_BYTES}) + 1u});
    entry->size = size;
    entry->has_region = has_region;
    if (has_region)
    {
        entry->region = region;
    }
    else
    {
        memor.cpy(&(MemoriaCfg){.dst = entry->body, .src = args->body, .bytes = (embed_word)size});
    }
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &joined->turnstiles, address,
                     &joined->ring, stamp, entry, &seen);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
    return 1;
}

// a queued message sent to the process, through the transfer layer where its body is long: 1, or 0 where it did not go
int comms_serve_send(const InterfaceServeCtx *args)
{
    char head[NAME_MAX_LEN * 3u + 512u];
    VerbaLinea prefix = {head, sizeof(head), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int inline_body = (args->entry->size <= TRANSFER_SMALL);
    const char *const body = args->entry->has_region ? (const char *)args->entry->region.view : args->entry->body;
    mmgr_line_ch(&prefix, IPC_TYPE_MESSAGE);
    mmgr_line_put(&prefix, args->entry->channel);
    mmgr_line_ch(&prefix, '\0');
    mmgr_line_put(&prefix, args->entry->from);
    mmgr_line_ch(&prefix, '\0');
    mmgr_line_ch(&prefix, inline_body ? IPC_BODY_INLINE : IPC_BODY_TRANSFER);
    if (!inline_body &&
        !EMBED_CALL(ipc_err_msg_region_internal.dispatch, IpcErrMsgRegionCtx, .region = &args->entry->region,
                    .has_to = args->joined->has_peer, .to = args->joined->peer, .out = &prefix, .err_msg = &err_msg))
    {
        return 0;
    }
    if (!mmgr_line_ok(&prefix))
    {
        return 0;
    }
    const unsigned long long size = prefix.at + (inline_body ? args->entry->size : 0ULL);
    const unsigned char length[4] = {(unsigned char)(size & 0xffu), (unsigned char)((size >> 8u) & 0xffu),
                                     (unsigned char)((size >> 16u) & 0xffu), (unsigned char)((size >> 24u) & 0xffu)};
    const int sent =
        EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end, .bytes_read = length,
                   .size = sizeof(length), .region = inline_body ? NULL : &args->entry->region) &&
        EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end, .bytes_read = prefix.out,
                   .size = prefix.at, .region = NULL) &&
        (!inline_body || EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end,
                                    .bytes_read = body, .size = args->entry->size, .region = NULL));
    if (sent && !inline_body)
    {
        EMBED_CALL(comms_channel_bytes.transfer, CommsChannelBytesCfg, .channel = args->entry->channel,
                   .bytes = args->entry->size);
    }
    return sent;
}

// the end of the process, which takes no more messages: the code lets its reader go, and writes no more
void comms_serve_end_broken(const InterfaceServeCtx *args)
{
    EMBED_ATOMIC_STORE(&args->joined->sending, 0u);
    EMBED_ATOMIC_STORE(&args->joined->read_state, 0u);
    EMBED_CALL(ipc_internal.shut, IpcCtx, .end = &args->joined->end);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &args->joined->queue_wake);
}

// whether the process at the other end may take the key's part. That is a persistent part's key from any process, else
// only the process that the key went to or one under it. The code refuses it where it may not
int comms_serve_may_join(const InterfaceServeCtx *args)
{
    const char *key = args->key;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned int supplied = 0u;
    if (EMBED_CALL(comms_process.is_persistent, CommsProcessCfg, .key = key))
    {
        return 1;
    }
    if (!EMBED_CALL(comms_key_process.process_get, CommsKeyProcessCfg, .key = key, .process_pointer = &supplied))
    {
        command_line_message_put(&(MessageCfg){.id = "interface-serve.key-given-no-process",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        (void)EMBED_CALL(comms_serve_reject, InterfaceServeCtx, .joined = args->joined, .why = err_msg.out,
                         .size = err_msg.at);
        return 0;
    }
    unsigned int count = 0u;
    Process *const parents =
        EMBED_CALL(container_container.processes_alloc, ContainerCfg, .owner = g_ipc_owner, .count_pointer = &count);
    const int under =
        args->joined->has_peer &&
        ((args->joined->peer == supplied) || EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = supplied,
                                                        .id = args->joined->peer, .parents = parents, .count = count));
    g_platform_guard->buf_release(parents, g_ipc_owner);
    if (!under)
    {
        command_line_message_put(&(MessageCfg){.id = "interface-serve.key-given-another-process",
                                               .out = &err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        (void)EMBED_CALL(comms_serve_reject, InterfaceServeCtx, .joined = args->joined, .why = err_msg.out,
                         .size = err_msg.at);
    }
    return under;
}

int comms_ipc_listen_request(const IpcServeChannelCfg *args)
{
    const char *channel = args->channel;
    VerbaLinea *err_msg = args->err_msg;
    unsigned int listener = 0u;
    if (args->joined->listens == IPC_LISTENS)
    {
        mmgr_line_put(err_msg, command_line_message("interface-serve.process-listens-max-32"));
        return 0;
    }
    if (!EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = args->joined->key, .channel = channel, .queued = 1,
                    .recv = serve_recv, .context = args->joined, .listener = &listener, .err_msg = err_msg))
    {
        return 0;
    }
    args->joined->listeners[args->joined->listens] = listener;
    args->joined->listens += 1u;
    return 1;
}

int comms_ipc_reject(const IpcServeErrorCfg *args)
{
    return EMBED_CALL(comms_serve_reject, InterfaceServeCtx, .joined = args->joined, .why = args->why,
                      .size = args->size);
}

int comms_ipc_answer(const IpcServeCfg *args)
{
    return EMBED_CALL(comms_serve_answer, InterfaceServeCtx, .joined = args->joined, .bytes = args->bytes,
                      .size = args->size);
}

// `size` bytes of `rest` read: a byte that says where the body is, and then the body or its transfer. The call sends
// the body, and puts how many received it into `delivered`. It puts the bytes that a region moved into `moved`. 1, or 0
// with why
int comms_request_send(const InterfaceRequestsCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    *args->moved = 0ULL;
    if (args->size == 0ULL)
    {
        mmgr_line_put(err_msg, command_line_message("interface-requests.frame-names-where-body"));
        return 0;
    }
    if (args->rest[0] == IPC_BODY_TRANSFER)
    {
        unsigned long long region_length = 0ULL;
        unsigned long long handle = 0ULL;
        Region region;
        if (!EMBED_CALL(ipc_err_msg_size_internal.transfer, IpcErrMsgSizeCtx, .transfer = args->rest + 1,
                        .size = args->size - 1ULL, .length_pointer = &region_length, .handle_pointer = &handle,
                        .err_msg = err_msg) ||
            !EMBED_CALL(ipc_err_msg_internal.transferred_over, IpcErrMsgCtx, .end = &args->joined->end,
                        .length = region_length, .handle = handle, .has_from = args->joined->has_peer,
                        .from = args->joined->peer, .region_out = &region, .err_msg = err_msg))
        {
            return 0;
        }
        const int sent = EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = args->joined->key,
                                    .channel = args->channel, .body = (const char *)region.view, .size = region.length,
                                    .delivered = args->delivered, .err_msg = err_msg);
        *args->moved = sent ? region.length : 0ULL;
        EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &region);
        return sent;
    }
    return EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = args->joined->key,
                      .channel = args->channel, .body = args->rest + 1, .size = args->size - 1ULL,
                      .delivered = args->delivered, .err_msg = err_msg);
}
