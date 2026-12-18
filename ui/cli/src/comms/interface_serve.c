// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// interface_serve.c: the interface's container side. That is the processes that join, each in a place of its own. Each
// has a thread that reads what it asks and a thread that sends it what it gets. The messages on its channels go in a
// queue between them. A body past the capacity of a queued message goes in a region of the transfer layer
#include "../../../../includes/comms/interface_serve.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/command_line/rings.h"
#include "../../../../includes/comms/comms_internal.h"

#include "../../../../includes/messages/messages.h"
#include "../../../../includes/container/container.h"

IpcServed g_ipc_served = {0};

// The stamp of each place's grant, which the holder of the place alone reads and writes. Then the places as a ticket
// ring of embedded_types, one place for each joined process, behind its turnstiles, and the next ticket
static embed_word s_stamps[IPC_JOINED];
EMBED_STATIC_ASSERT((IPC_JOINED & (IPC_JOINED - 1u)) == 0u, "IPC_JOINED must be a power of two");
static EmbedTicketRingSlot s_place_slots[IPC_JOINED];
static EmbedTicketRing s_place_ring = {.mask = IPC_JOINED - 1u, .slots = s_place_slots};
static EmbedTurnstiles s_place_turnstiles;
static embed_atomic_u32 s_place_ticket;

// the listener that the interface joins through
static IpcListener s_listener;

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
// an answer passed to the writer of the process's end, once the one before it went: 1, or 0 where its end is broken
EMBED_INLINE int serve_answer(const InterfaceServeCtx *args)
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
EMBED_INLINE int serve_reject(const InterfaceServeCtx *args)
{
    char answer[ERR_MSG_MAX_LEN + 8u];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    mmgr_line_ch(&out, IPC_TYPE_REFUSED);
    mmgr_line_put_n(&out, args->why, args->size);
    return EMBED_CALL(serve_answer, InterfaceServeCtx, .joined = args->joined, .bytes = out.out, .size = out.at);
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
EMBED_INLINE int serve_send(const InterfaceServeCtx *args)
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
        EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end,
                   .bytes_read = prefix.out, .size = prefix.at, .region = NULL) &&
        (!inline_body || EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &args->joined->end,
                                    .bytes_read = body, .size = args->entry->size, .region = NULL));
    if (sent && !inline_body)
    {
        EMBED_CALL(comms_channel_bytes.transfer, CommsChannelBytesCfg, .channel = args->entry->channel,
                   .bytes = args->entry->size);
    }
    return sent;
}

// a thread's end in the process's place: the last of the two lets the end go and gives the place back
EMBED_INLINE void serve_thread_end(const InterfaceServeCtx *args)
{
    const int last = (EMBED_ATOMIC_ADD_32(&args->joined->going, (embed_u32)-1) == 1u);
    if (!last)
    {
        return;
    }
    EMBED_CALL(ipc_internal.close, IpcCtx, .end = &args->joined->end);
    ticket_place_given(&s_place_ring, &s_place_turnstiles, s_stamps[args->joined->place]);
}

// the end of the process, which takes no more messages: the code lets its reader go, and writes no more
EMBED_INLINE void serve_end_broken(const InterfaceServeCtx *args)
{
    EMBED_ATOMIC_STORE(&args->joined->sending, 0u);
    EMBED_ATOMIC_STORE(&args->joined->read_state, 0u);
    EMBED_CALL(ipc_internal.shut, IpcCtx, .end = &args->joined->end);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &args->joined->queue_wake);
}

// the end's one writer. It sends the answer that waits and the queued messages to the process, one at a time. That goes
// on until the process no longer exists and nothing waits. What does not go ends the send, and the code lets go what
// waits after it
static void serve_drain(void *context)
{
    IpcJoined *const joined = (IpcJoined *)context;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &joined->queue_wake);
        if (EMBED_ATOMIC_LOAD(&joined->answer_waits) != 0u)
        {
            if ((EMBED_ATOMIC_LOAD(&joined->sending) != 0u) &&
                !EMBED_CALL(ipc_end_internal.frame_write, IpcEndCtx, .end = &joined->end,
                            .bytes = joined->answer, .size = joined->answer_size, .region = NULL))
            {
                EMBED_CALL(serve_end_broken, InterfaceServeCtx, .joined = joined);
            }
            EMBED_ATOMIC_STORE(&joined->answer_waits, 0u);
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
            continue;
        }
        // The code pops the next entry in the order of the tickets and sends it. Then it releases the position
        embed_word stamp = 0u;
        void *job = NULL;
        embed_word found = 0u;
        if (ticket_order_pushed(&joined->ring, joined->taken, &stamp) &&
            // Explicit cast carries the place's address as the pass's entry
            EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &joined->turnstiles,
                       (embed_atomic_uptr_value)(embed_word)joined, &joined->ring, stamp, &job, &found))
        {
            IpcEntry *const entry = job;
            if ((EMBED_ATOMIC_LOAD(&joined->sending) != 0u) &&
                !EMBED_CALL(serve_send, InterfaceServeCtx, .joined = joined, .entry = entry))
            {
                EMBED_CALL(serve_end_broken, InterfaceServeCtx, .joined = joined);
            }
            if (entry->has_region)
            {
                EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &entry->region);
            }
            (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &joined->turnstiles,
                             &joined->ring, stamp, &found);
            joined->taken += 1u;
            // a thread that reads and waits for room in the position wakes
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
            continue;
        }
        if ((EMBED_ATOMIC_LOAD(&joined->read_state) == 0u) && (EMBED_ATOMIC_LOAD(&joined->claimed) == joined->taken))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &joined->queue_wake, .seen = seen);
    }
    EMBED_CALL(serve_thread_end, InterfaceServeCtx, .joined = joined);
}

// whether the process at the other end may take the key's part. That is a persistent part's key from any process, else
// only the process that the key went to or one under it. The code refuses it where it may not
EMBED_INLINE int serve_may_join(const InterfaceServeCtx *args)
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
        (void)EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = args->joined, .why = err_msg.out,
                         .size = err_msg.at);
        return 0;
    }
    unsigned int count = 0u;
    Process *const parents =
        EMBED_CALL(container_container.processes_alloc, ContainerCfg, .owner = g_ipc_owner, .count_pointer = &count);
    const int under =
        args->joined->has_peer && ((args->joined->peer == supplied) ||
                                   EMBED_CALL(container_root_id.under, ContainerRootIdCfg, .root = supplied,
                                              .id = args->joined->peer, .parents = parents, .count = count));
    g_platform_guard->buf_release(parents, g_ipc_owner);
    if (!under)
    {
        command_line_message_put(&(MessageCfg){.id = "interface-serve.key-given-another-process",
                                         .out = &err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){args->name},
                                         .count = 1u});
        (void)EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = args->joined, .why = err_msg.out,
                         .size = err_msg.at);
    }
    return under;
}

// A joined process served. Its first frame names its key, and each frame after asks to listen or to send, until its end
// breaks. The code lets its channels go and drains its queue as it goes.
//
// No caller waits for the reader. Thus the join holds a pass of the pool, and the let-go of the channels holds
// another. The reader holds none while it reads into its static frame. Where the pool refuses a pass, the process
// ends, and the reader ends with its static end signal
static void serve_read(void *context)
{
    IpcJoined *const joined = (IpcJoined *)context;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long size = 0ULL;
    PlatformPoolPass pass;
    int held = 0;
    if ((EMBED_CALL(ipc_err_msg_end_internal.frame_read, IpcErrMsgEndCtx, .end = &joined->end,
                    .frame = joined->frame, .capacity = IPC_FRAME, .size_pointer = &size,
                    .err_msg = &err_msg) == IPC_FRAME_READ) &&
        platform_pool_pass_entered(&pass))
    {
        held = 1;
        joined->key[0] = '\0';
        if ((size != 0ULL) && (joined->frame[0] == IPC_TYPE_JOIN) &&
            (ipc_field_end(&(IpcFrameCfg){.frame = joined->frame, .size = size, .at = 1ULL}) != 0ULL))
        {
            VerbaLinea key = {joined->key, sizeof(joined->key), 0ULL};
            mmgr_line_put(&key, joined->frame + 1);
            (void)mmgr_line_finish(&key);
        }
        char name[NAME_MAX_LEN];
        if (!EMBED_CALL(comms_key.name_get, CommsKeyCfg, .key = joined->key, .name_out = name))
        {
            const char *const unknown = command_line_message("interface-serve.unknown-key");
            (void)EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = joined, .why = unknown,
                             .size = cellul.len(&(CatenaFinitaCfg){.src = unknown, .cap = ERR_MSG_MAX_LEN}));
        }
        else if (EMBED_CALL(serve_may_join, InterfaceServeCtx, .joined = joined, .key = joined->key, .name = name))
        {
            char answer[NAME_MAX_LEN + 8u];
            VerbaLinea out = {answer, sizeof(answer), 0ULL};
            mmgr_line_ch(&out, IPC_TYPE_ANSWER);
            mmgr_line_put(&out, name);
            if (EMBED_CALL(serve_answer, InterfaceServeCtx, .joined = joined, .bytes = out.out, .size = out.at))
            {
                // the requests take a pass of their own for each frame, and none while they read
                platform_pool_pass_left(&pass);
                EMBED_CALL(ipc_serve.ipc_requests_serve, IpcServeCfg, .joined = joined);
                held = platform_pool_pass_entered(&pass);
            }
        }
        if (held)
        {
            platform_pool_pass_left(&pass);
        }
    }
    if (platform_pool_pass_entered(&pass))
    {
        for (unsigned int at = 0u; at < joined->listens; at += 1u)
        {
            EMBED_CALL(comms_listener.unlisten, CommsListenerCfg, .listener_value = joined->listeners[at]);
        }
        platform_pool_pass_left(&pass);
    }
    EMBED_ATOMIC_STORE(&joined->read_state, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &joined->queue_wake);
    EMBED_CALL(serve_thread_end, InterfaceServeCtx, .joined = joined);
}

// the processes that join, taken each into a place of its own, a cell, with its two threads. The code refuses one where
// every place is in use or the cellblock cannot meet one
static void serve_accept(void *context)
{
    (void)context;
    for (;;)
    {
        IpcEnd end;
        int has_peer = 0;
        unsigned int peer = 0u;
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (!EMBED_CALL(ipc_listener_internal.accept, IpcListenerCtx, .listener = &s_listener, .end = &end,
                        .has_peer = &has_peer, .peer = &peer, .err_msg = &err_msg))
        {
            EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 100u);
            continue;
        }
        // a joined process's record, frame, queued bodies and answer are the buffers of its two threads. Thus they
        // stand fixed outside the pool, one set for each place, where they punch no hole in the persistent tier. The
        // grant of a place's place guards its set
        static IpcJoined s_places[IPC_JOINED];
        static char s_bytes[IPC_JOINED]
                           [IPC_FRAME + (IPC_ENTRIES * IPC_ENTRY_BODY) + IPC_SERVE_ANSWER];
        embed_word stamp = 0u;
        const unsigned int place = ticket_place_taken(&s_place_ring, &s_place_turnstiles, &s_place_ticket,
                                                          (unsigned char *)s_places, sizeof(s_places[0]), &stamp);
        IpcJoined *const joined = (place < IPC_JOINED) ? &s_places[place] : NULL;
        if (joined != NULL)
        {
            s_stamps[place] = stamp;
        }
        if (joined != NULL)
        {
            memor.set(&(MemoriaCfg){.dst = joined, .val = 0, .bytes = sizeof(*joined)});
            joined->frame = s_bytes[place];
            for (unsigned int at = 0u; at < IPC_ENTRIES; at += 1u)
            {
                joined->entries[at].body =
                    joined->frame + IPC_FRAME + ((unsigned long long)at * IPC_ENTRY_BODY);
            }
            memor.set(&(MemoriaCfg){.dst = &joined->turnstiles, .val = 0, .bytes = sizeof(joined->turnstiles)});
            // the positions of the ring: the run of this place in the joined part of the rings block
            EmbedTicketRingSlot *const slots =
                (EmbedTicketRingSlot *)(void *)(EMBED_CALL(command_line_rings.part, RingsPartCfg,
                                                           .part = RINGS_INTERFACE_JOINED) +
                                                ((unsigned long long)place * IPC_ENTRIES *
                                                 sizeof(EmbedTicketRingSlot)));
            memor.set(&(MemoriaCfg){
                .dst = slots, .val = 0, .bytes = (unsigned long long)IPC_ENTRIES * sizeof(EmbedTicketRingSlot)});
            EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &joined->ring, slots, IPC_ENTRIES_SHIFT);
            joined->answer = joined->frame + IPC_FRAME + ((unsigned long long)IPC_ENTRIES * IPC_ENTRY_BODY);
            joined->place = place;
            EMBED_ATOMIC_STORE(&joined->going, 2u);
        }
        if (joined == NULL)
        {
            char full[ERR_MSG_MAX_LEN + 8u];
            VerbaLinea full_line = {full, sizeof(full), 0ULL};
            mmgr_line_ch(&full_line, IPC_TYPE_REFUSED);
            mmgr_line_put(&full_line, command_line_message("interface-serve.process-limit"));
            (void)EMBED_CALL(ipc_end_internal.frame_write, IpcEndCtx, .end = &end, .bytes = full,
                             .size = full_line.at, .region = NULL);
            EMBED_CALL(ipc_internal.close, IpcCtx, .end = &end);
            continue;
        }
        joined->end = end;
        joined->has_peer = has_peer;
        joined->peer = peer;
        joined->queue_wake = (Wake)WAKE_INIT;
        EMBED_ATOMIC_STORE(&joined->claimed, 0u);
        joined->taken = 0u;
        EMBED_ATOMIC_STORE(&joined->answer_waits, 0u);
        joined->listens = 0u;
        EMBED_ATOMIC_STORE(&joined->read_state, 1u);
        EMBED_ATOMIC_STORE(&joined->sending, 1u);
        joined->reader = (Thread){serve_read, joined};
        joined->reporter = (Thread){serve_drain, joined};
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &joined->reporter))
        {
            EMBED_ATOMIC_STORE(&joined->sending, 0u);
            EMBED_CALL(serve_thread_end, InterfaceServeCtx, .joined = joined);
        }
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &joined->reader))
        {
            serve_read(joined);
        }
    }
}

static int cli_ipc_open_run(const IpcAddressCfg *args)
{
    if (g_ipc_served.open)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->address,
            .src = g_ipc_served.address,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = g_ipc_served.address, .cap = POOL_BYTES}) + 1u});
        return 1;
    }
    if (!EMBED_CALL(ipc_listener_address_internal.listening, IpcListenerAddressCtx, .listener = &s_listener,
                    .address = g_ipc_served.address, .err_msg = args->err_msg))
    {
        return 0;
    }
    g_ipc_served.accepter = (Thread){serve_accept, NULL};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &g_ipc_served.accepter))
    {
        mmgr_line_put(args->err_msg, command_line_message("interface-serve.interface-s-thread-did"));
        return 0;
    }
    g_ipc_served.open = 1;
    memor.cpy(&(MemoriaCfg){
        .dst = args->address,
        .src = g_ipc_served.address,
        .bytes = cellul.len(&(CatenaFinitaCfg){.src = g_ipc_served.address, .cap = POOL_BYTES}) + 1u});
    return 1;
}

// One ipc_open as a job: what the caller asks, and what the job gives back
typedef struct
{
    const IpcAddressCfg *args;
    int out;
} CliIpcOpenJob;

static void cli_ipc_open_job(void *context)
{
    CliIpcOpenJob *const job = context;
    job->out = cli_ipc_open_run(job->args);
}

int ipc_open(const IpcAddressCfg *args)
{
    CliIpcOpenJob job = {args, 0};
    comms_run(cli_ipc_open_job, &job);
    return job.out;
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
    if (!EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = args->joined->key, .channel = channel,
                    .queued = 1, .recv = serve_recv, .context = args->joined, .listener = &listener,
                    .err_msg = err_msg))
    {
        return 0;
    }
    args->joined->listeners[args->joined->listens] = listener;
    args->joined->listens += 1u;
    return 1;
}

int comms_ipc_reject(const IpcServeErrorCfg *args)
{
    return EMBED_CALL(serve_reject, InterfaceServeCtx, .joined = args->joined, .why = args->why, .size = args->size);
}

int comms_ipc_answer(const IpcServeCfg *args)
{
    return EMBED_CALL(serve_answer, InterfaceServeCtx, .joined = args->joined, .bytes = args->bytes,
                      .size = args->size);
}
