// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_client.c: a process's end of the interface, joined by its key. A thread reads what comes, and queues each
// message on a channel that it listens on. It stores each answer for the thread that waits on it. The end writes what
// it requests a frame at a time, and passes the region of a long body over with its frame
#include "../../../../includes/command_line/cli_internal.h"
#include "../../../../includes/command_line/rings.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/comms/interface_internal.h"

// the bytes of an answer stored
#define CLI_IPC_ANSWER (1u << 16u)
// An end of the interface. The messages that come go on a ticket ring. The reader's thread takes a ticket and pushes
// the entry of its place. The thread that asks for the next pops them in the order of their tickets. The thread that
// holds the end alone writes the rest of it
struct CliIpcClient
{
    CliIpcEnd end;
    char name[CLI_NAME_MAX_LEN];
    CliWake wake;
    embed_atomic_u32 read_state;
    char *answer;
    unsigned long long answer_size;
    embed_atomic_u32 answered;
    char *frame;
    CliIpcEntry recv_queue[CLI_IPC_RECV_QUEUE];
    EmbedTurnstiles turnstiles;
    EmbedTicketRing ring;
    embed_u32 ticket;
    embed_u32 taken;
    CliThread reader;
};
static CliIpcClient s_clients[CLI_IPC_CLIENTS];

// The stamp of each end's grant, which the holder of the end alone reads and writes. Then the ends as a ticket ring of
// embedded_types, one place for each end, behind its turnstiles, and the next ticket
static embed_word s_stamps[CLI_IPC_CLIENTS];
EMBED_STATIC_ASSERT((CLI_IPC_CLIENTS & (CLI_IPC_CLIENTS - 1u)) == 0u, "CLI_IPC_CLIENTS must be a power of two");
static EmbedTicketRingSlot s_place_slots[CLI_IPC_CLIENTS];
static EmbedTicketRing s_place_ring = {.mask = CLI_IPC_CLIENTS - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;

typedef struct
{
    unsigned long long size;
    CliIpcClient *client;
    const char *message;
    const char *request;
    const CliRegion *region;
    unsigned long long *delivered;
    VerbaLinea *err_msg;
    embed_word stamp;
} InterfaceClientCtx;

// the message of `size` bytes at `message` queued, with its body in its entry or a region. The code passes over a
// message past the queue's capacity, or a message that is not whole
EMBED_INLINE void client_recv(const InterfaceClientCtx *args)
{
    unsigned long long size = args->size;
    const unsigned long long channel_end =
        cli_ipc_field_end(&(CliIpcFrameCfg){.frame = args->message, .size = size, .at = 0ULL});
    const unsigned long long from_end =
        (channel_end != 0ULL)
            ? cli_ipc_field_end(&(CliIpcFrameCfg){.frame = args->message, .size = size, .at = channel_end})
            : 0ULL;
    if ((from_end == 0ULL) || (from_end >= size))
    {
        return;
    }
    // the place of the next ticket granted, which fails while the entry of that place is still queued. The entry is the
    // reader's alone until the reader pushes it
    CliIpcClient *const client = args->client;
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), client->ticket);
    CliIpcEntry *const entry = &client->recv_queue[client->ticket & (CLI_IPC_RECV_QUEUE - 1u)];
    // Explicit cast carries the entry's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)entry;
    embed_u64 seen = 0u;
    if (!EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &client->turnstiles, address,
                    &client->ring, stamp, &seen))
    {
        return;
    }
    client->ticket += 1u;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    VerbaLinea channel = {entry->channel, sizeof(entry->channel), 0ULL};
    mmgr_line_put(&channel, args->message);
    (void)mmgr_line_finish(&channel);
    VerbaLinea from = {entry->from, sizeof(entry->from), 0ULL};
    mmgr_line_put(&from, args->message + channel_end);
    (void)mmgr_line_finish(&from);
    const char *const rest = args->message + from_end + 1ULL;
    const unsigned long long rest_size = size - from_end - 1ULL;
    entry->has_region = 0;
    if (args->message[from_end] == CLI_IPC_BODY_TRANSFER)
    {
        unsigned long long region_length = 0ULL;
        unsigned long long handle = 0ULL;
        if (!EMBED_CALL(cli_ipc_err_msg_size_internal.transfer, CliIpcErrMsgSizeCtx, .transfer = rest,
                        .size = rest_size, .length_pointer = &region_length, .handle_pointer = &handle,
                        .err_msg = &err_msg) ||
            !EMBED_CALL(cli_ipc_err_msg_internal.transferred_over, CliIpcErrMsgCtx, .end = &args->client->end,
                        .length = region_length, .handle = handle, .has_from = 0, .from = 0u,
                        .region_out = &entry->region, .err_msg = &err_msg))
        {
            return;
        }
        entry->has_region = 1;
        entry->size = entry->region.length;
    }
    else
    {
        if ((rest_size >= CLI_IPC_ENTRY_BODY) &&
            !EMBED_CALL(cli_transfer_region_bytes.region_with, CliTransferRegionBytesCfg, .region = &entry->region,
                        .bytes = rest, .size = rest_size, .err_msg = &err_msg))
        {
            return;
        }
        entry->has_region = (rest_size >= CLI_IPC_ENTRY_BODY);
        if (!entry->has_region)
        {
            memor.cpy(&(MemoriaCfg){.dst = entry->body, .src = rest, .bytes = (embed_word)rest_size});
        }
        entry->size = rest_size;
    }
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &client->turnstiles, address,
                     &client->ring, stamp, entry, &seen);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &client->wake);
}

// the next queued entry popped off the ring, where the reader pushed one, into `entry_out` with its stamp into
// `stamp_out`
static int client_popped(CliIpcClient *client, CliIpcEntry **entry_out, embed_word *stamp_out)
{
    void *job = NULL;
    embed_word seen = 0u;
    // Explicit cast carries the end's address as the pass's entry
    if (!ticket_order_pushed(&client->ring, client->taken, stamp_out) ||
        !EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &client->turnstiles,
                    (embed_atomic_uptr_value)(embed_word)client, &client->ring, *stamp_out, &job, &seen))
    {
        return 0;
    }
    *entry_out = job;
    return 1;
}

// the place of a popped entry released and the next ticket moved past it
static void client_released(const InterfaceClientCtx *args)
{
    embed_u64 seen = 0u;
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &args->client->turnstiles,
                     &args->client->ring, args->stamp, &seen);
    args->client->taken += 1u;
}

// what comes read until the end breaks: each message queued, and each other frame stored as the answer waited on
static void client_read(void *context)
{
    CliIpcClient *const client = (CliIpcClient *)context;
    for (;;)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        unsigned long long size = 0ULL;
        const int read =
            EMBED_CALL(cli_ipc_err_msg_end_internal.frame_read, CliIpcErrMsgEndCtx, .end = &client->end,
                       .frame = client->frame, .capacity = CLI_IPC_FRAME, .size_pointer = &size, .err_msg = &err_msg);
        if (read == CLI_IPC_FRAME_BROKEN)
        {
            break;
        }
        if (read == CLI_IPC_FRAME_PASSED)
        {
            continue;
        }
        if ((size != 0ULL) && (client->frame[0] == CLI_IPC_TYPE_MESSAGE))
        {
            EMBED_CALL(client_recv, InterfaceClientCtx, .client = client, .message = client->frame + 1,
                       .size = size - 1ULL);
            continue;
        }
        const unsigned long long pending = (size < CLI_IPC_ANSWER) ? size : 0ULL;
        memor.cpy(&(MemoriaCfg){.dst = client->answer, .src = client->frame, .bytes = (embed_word)pending});
        client->answer_size = pending;
        EMBED_ATOMIC_STORE(&client->answered, 1u);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &client->wake);
    }
    EMBED_ATOMIC_STORE(&client->read_state, 0u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &client->wake);
}

// the `size` bytes of `request` written, with the region passed over with it where the caller gives one, and the answer
// waited for. The wait is ten seconds, and two more for each mebibyte of the region, as the container reads it whole
// first. The count received, where the answer reports it, goes into `delivered`. The code reads it while no other
// request can take the answer's capacity: 1, or 0 with why given, a refusal with its reason
static int client_request(const InterfaceClientCtx *args)
{
    unsigned long long size = args->size;
    const CliRegion *region = args->region;
    unsigned long long *delivered = args->delivered;
    EMBED_ATOMIC_STORE(&args->client->answered, 0u);
    if (!EMBED_CALL(cli_ipc_end_internal.frame_write, CliIpcEndCtx, .end = &args->client->end, .bytes = args->request,
                    .size = size, .region = region))
    {
        mmgr_line_put(args->err_msg, cli_message("interface.interface-s-end-closed"));
        return 0;
    }
    const unsigned long long wait = 10000ULL + (2000ULL * ((region != NULL) ? (region->length >> 20u) : 0ULL));
    const unsigned long long until = cli_clock_milliseconds() + wait;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->client->wake);
        const unsigned long long now = cli_clock_milliseconds();
        if ((EMBED_ATOMIC_LOAD(&args->client->answered) != 0u) ||
            (EMBED_ATOMIC_LOAD(&args->client->read_state) == 0u) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &args->client->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    const int answered = EMBED_ATOMIC_LOAD(&args->client->answered) != 0u;
    if (!answered)
    {
        mmgr_line_put(args->err_msg, cli_message("interface-client.container-did-not-answer"));
        return 0;
    }
    if ((args->client->answer_size != 0ULL) && (args->client->answer[0] == CLI_IPC_TYPE_REFUSED))
    {
        mmgr_line_put_n(args->err_msg, args->client->answer + 1, args->client->answer_size - 1ULL);
        return 0;
    }
    if ((delivered != NULL) && (args->client->answer_size > 1ULL))
    {
        *delivered = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->client->answer, .at = 1ULL,
                                .size = args->client->answer_size, .end = NULL);
    }
    return 1;
}

CliIpcClient *cli_ipc_join(const CliIpcErrMsgAddressCfg *args)
{
    embed_word stamp = 0u;
    const unsigned int place = cli_ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                      (unsigned char *)s_clients, sizeof(s_clients[0]), &stamp);
    CliIpcClient *const client = (place < CLI_IPC_CLIENTS) ? &s_clients[place] : NULL;
    if (client != NULL)
    {
        s_stamps[place] = stamp;
    }
    if (client == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("interface-client.process-maximum-number-interface"));
        return NULL;
    }
    // an end's answer, frame and queued bodies are the buffers of the reader's thread. Thus they stay fixed outside the
    // pool, one set for each end, where they punch no hole in the persistent tier
    static char s_answers[CLI_IPC_CLIENTS][CLI_IPC_ANSWER + CLI_IPC_FRAME + (CLI_IPC_RECV_QUEUE * CLI_IPC_ENTRY_BODY)];
    client->answer = s_answers[client - s_clients];
    client->frame = client->answer + CLI_IPC_ANSWER;
    for (unsigned int at = 0u; at < CLI_IPC_RECV_QUEUE; at += 1u)
    {
        client->recv_queue[at].body = client->frame + CLI_IPC_FRAME + ((unsigned long long)at * CLI_IPC_ENTRY_BODY);
    }
    client->wake = (CliWake)CLI_WAKE_INIT;
    memor.set(&(MemoriaCfg){.dst = &client->turnstiles, .val = 0, .bytes = sizeof(client->turnstiles)});
    // the places of the ring, this client's run of the clients' part of the rings block
    EmbedTicketRingSlot *const slots =
        (EmbedTicketRingSlot *)(void *)(EMBED_CALL(cli_rings.part, CliRingsPartCfg,
                                                   .part = CLI_RINGS_INTERFACE_CLIENTS) +
                                        ((unsigned long long)(client - s_clients) * CLI_IPC_RECV_QUEUE *
                                         sizeof(EmbedTicketRingSlot)));
    memor.set(&(MemoriaCfg){
        .dst = slots, .val = 0, .bytes = (unsigned long long)CLI_IPC_RECV_QUEUE * sizeof(EmbedTicketRingSlot)});
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &client->ring, slots, CLI_IPC_RECV_SHIFT);
    client->ticket = 0u;
    client->taken = 0u;
    EMBED_ATOMIC_STORE(&client->answered, 0u);
    EMBED_ATOMIC_STORE(&client->read_state, 1u);
    char hello[CLI_NAME_MAX_LEN * 2u];
    VerbaLinea request = {hello, sizeof(hello), 0ULL};
    mmgr_line_ch(&request, CLI_IPC_TYPE_JOIN);
    mmgr_line_put(&request, args->key);
    mmgr_line_ch(&request, '\0');
    unsigned long long size = 0ULL;
    int joined = EMBED_CALL(cli_ipc_internal.connect, CliIpcCtx, .address_read = args->address_read,
                            .end = &client->end, .err_msg = args->err_msg) &&
                 EMBED_CALL(cli_ipc_end_internal.frame_write, CliIpcEndCtx, .end = &client->end, .bytes = request.out,
                            .size = request.at, .region = NULL) &&
                 (EMBED_CALL(cli_ipc_err_msg_end_internal.frame_read, CliIpcErrMsgEndCtx, .end = &client->end,
                             .frame = client->frame, .capacity = CLI_IPC_FRAME, .size_pointer = &size,
                             .err_msg = args->err_msg) == CLI_IPC_FRAME_READ) &&
                 (size != 0ULL);
    if (joined && (client->frame[0] == CLI_IPC_TYPE_REFUSED))
    {
        mmgr_line_put_n(args->err_msg, client->frame + 1, size - 1ULL);
        joined = 0;
    }
    VerbaLinea named = {client->name, sizeof(client->name), 0ULL};
    mmgr_line_put_n(&named, client->frame + 1, joined ? (size - 1ULL) : 0ULL);
    (void)mmgr_line_finish(&named);
    client->reader = (CliThread){client_read, client};
    if (!joined || !EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &client->reader))
    {
        EMBED_CALL(cli_ipc_internal.close, CliIpcCtx, .end = &client->end);
        client->answer = NULL;
        cli_ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[place]);
        return NULL;
    }
    return client;
}

const char *cli_ipc_name(const CliIpcCfg *args)
{
    return args->client_read->name;
}

void cli_ipc_leave(const CliIpcClientCfg *args)
{
    EMBED_CALL(cli_ipc_internal.shut, CliIpcCtx, .end = &args->client->end);
    unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->client->wake);
    while (EMBED_ATOMIC_LOAD(&args->client->read_state) != 0u)
    {
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &args->client->wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->client->wake);
    }
    CliIpcEntry *entry = NULL;
    embed_word stamp = 0u;
    while (client_popped(args->client, &entry, &stamp))
    {
        if (entry->has_region)
        {
            EMBED_CALL(cli_transfer_region_bytes.region_close, CliTransferRegionBytesCfg, .region = &entry->region);
        }
        EMBED_CALL(client_released, InterfaceClientCtx, .client = args->client, .stamp = stamp);
    }
    EMBED_CALL(cli_ipc_internal.close, CliIpcCtx, .end = &args->client->end);
    args->client->answer = NULL;
    // the end lies in the table of the ends, at or past its start
    cli_ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[args->client - s_clients]);
}

int cli_ipc_listen(const CliIpcErrMsgCfg *args)
{
    char request[CLI_NAME_MAX_LEN + 8u];
    VerbaLinea out = {request, sizeof(request), 0ULL};
    mmgr_line_ch(&out, CLI_IPC_TYPE_LISTEN);
    mmgr_line_put(&out, args->channel);
    mmgr_line_ch(&out, '\0');
    return EMBED_CALL(client_request, InterfaceClientCtx, .client = args->client, .request = out.out, .size = out.at,
                      .region = NULL, .delivered = NULL, .err_msg = args->err_msg);
}

// What one call of cli_ipc_send works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char request[CLI_TRANSFER_SMALL + CLI_NAME_MAX_LEN * 2u + 64u];
} CliIpcSendCell;

// cli_ipc_send, working in `cell`
static int cli_ipc_send_with(const CliIpcErrMsgCfg *args, CliIpcSendCell *cell)
{
    unsigned long long *delivered = args->delivered;
    CliRegion region;
    const int long_body = (args->size > CLI_TRANSFER_SMALL);
    if (long_body && !EMBED_CALL(cli_transfer_region_bytes.region_with, CliTransferRegionBytesCfg, .region = &region,
                                 .bytes = args->body, .size = args->size, .err_msg = args->err_msg))
    {
        return 0;
    }
    VerbaLinea out = {cell->request, sizeof(cell->request), 0ULL};
    mmgr_line_ch(&out, CLI_IPC_TYPE_SEND);
    mmgr_line_put(&out, args->channel);
    mmgr_line_ch(&out, '\0');
    mmgr_line_ch(&out, long_body ? CLI_IPC_BODY_TRANSFER : CLI_IPC_BODY_INLINE);
    int request = 1;
    if (long_body)
    {
        request = EMBED_CALL(cli_ipc_err_msg_region_internal.dispatch, CliIpcErrMsgRegionCtx, .region = &region,
                             .has_to = 0, .to = 0u, .out = &out, .err_msg = args->err_msg);
    }
    else
    {
        mmgr_line_put_n(&out, args->body, args->size);
    }
    *delivered = 0ULL;
    request = request &&
              EMBED_CALL(client_request, InterfaceClientCtx, .client = args->client, .request = out.out, .size = out.at,
                         .region = long_body ? &region : NULL, .delivered = delivered, .err_msg = args->err_msg);
    if (long_body)
    {
        EMBED_CALL(cli_transfer_region_bytes.region_close, CliTransferRegionBytesCfg, .region = &region);
    }
    return request;
}

int cli_ipc_send(const CliIpcErrMsgCfg *args)
{
    CliIpcSendCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_comms_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_ipc_send_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_comms_owner);
    return done;
}

int cli_ipc_next(const CliIpcClientCfg *args)
{
    const unsigned long long until = cli_clock_milliseconds() + args->wait;
    embed_word stamp = 0u;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &args->client->wake);
        const unsigned long long now = cli_clock_milliseconds();
        if (ticket_order_pushed(&args->client->ring, args->client->taken, &stamp) ||
            (EMBED_ATOMIC_LOAD(&args->client->read_state) == 0u) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &args->client->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    CliIpcEntry *entry = NULL;
    if (!client_popped(args->client, &entry, &stamp))
    {
        return 0;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = args->channel_out,
                      .src = entry->channel,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = entry->channel, .cap = CLI_POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = args->from,
                            .src = entry->from,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = entry->from, .cap = CLI_POOL_BYTES}) + 1u});
    mmgr_line_put_n(args->body_verba_linea_pointer, entry->has_region ? (const char *)entry->region.view : entry->body,
                    entry->size);
    if (entry->has_region)
    {
        EMBED_CALL(cli_transfer_region_bytes.region_close, CliTransferRegionBytesCfg, .region = &entry->region);
    }
    EMBED_CALL(client_released, InterfaceClientCtx, .client = args->client, .stamp = stamp);
    return 1;
}
