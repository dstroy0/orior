// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_daemon_peers.c: the daemon's thread, the peers' threads, and the rings between them.
//
// The daemon's thread alone reads and writes the state of the daemon. The accept and each peer's
// thread give it messages on one ticket ring of embedded_types behind its turnstiles. A sender takes a ticket, waits
// for the room of its place, grants the place and pushes its message. The daemon's thread pops the tickets in order,
// handles each message and releases its place. A message is a record of its peer, and a peer sends its next frame after
// the daemon's thread released the last.
//
// The daemon's thread gives each peer its frames on a ring of the peer, and the peer's thread pops them in order and
// writes them. The daemon's thread pushes where the ring has room, and keeps a notice that waits for the next room. It
// never waits on a peer.
//
// Every wait sleeps on one generation word. Each push, each release and each pop moves it, and wakes the threads that
// sleep on it.
//
// the internal header comes first, since it sets the macros of the system before any header
#include "tessera_daemon_internal.h"

#include "../../engine_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

_Alignas(8) static const char s_daemon_reason_closed[] = "its connection closed";

// the places of the ring of the messages as a shift, also the max messages in flight
#define TESSERA_DAEMON_MESSAGES_SHIFT 10u

// The ring of the messages over its places, its turnstiles, zeros at rest, and the next ticket that a sender takes. The
// generation word that every wait sleeps on
static EmbedTicketRingSlot s_message_slots[1u << TESSERA_DAEMON_MESSAGES_SHIFT];
static EmbedTicketRing s_messages = {.mask = (1u << TESSERA_DAEMON_MESSAGES_SHIFT) - 1u, .slots = s_message_slots};
static EmbedTurnstiles s_message_turnstiles;
static embed_atomic_u32 s_message_ticket;
static embed_atomic_word s_daemon_wake;
// 0 until the system asks the daemon to stop, then 1 for the rest of its life
static embed_atomic_word s_daemon_stop;

// the epoch of a stamp: the clock in steps of about a second, in the sixteen bits of the stamp
static embed_u16 daemon_ticket_epoch(void)
{
    // Explicit cast keeps the low sixteen bits of the steps of the clock
    return (embed_u16)(embed_clock_ns() >> 30u);
}

// the stamp in the place of the ticket `ticket` of `ring`
static embed_word daemon_slot_stamp(const EmbedTicketRing *ring, embed_u32 ticket)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                      .word = &EMBED_CALL(embed_ticket_ring_slot, EmbedTicketRingSlotCfg, ring, (embed_word)ticket)
                                   ->stamp);
}

// Whether the place of the ticket `ticket` carries that ticket, with its push landed and no pop yet. Its stamp, with
// the flag bits clear, goes into `stamp_out`
static int daemon_ticket_pushed(const EmbedTicketRing *ring, embed_u32 ticket, embed_word *stamp_out)
{
    const embed_word current = daemon_slot_stamp(ring, ticket);
    *stamp_out = EMBED_CALL(embed_ticket_fields_of_stamp, EmbedTicketFieldsOfStampCfg, current);
    return (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) == ticket) &&
           ((current & EMBED_TICKET_PUSHED_BIT) != 0u) && ((current & EMBED_TICKET_POPPED_BIT) == 0u);
}

// Whether the place of the ticket `ticket` is ready for its grant. That is a zero word on the first lap of the ring,
// else the released word of the ticket one lap before. Each live ticket then lies within one lap, as the proofs of the ring need
static int daemon_ticket_room(const EmbedTicketRing *ring, embed_u32 ticket)
{
    const embed_word current = daemon_slot_stamp(ring, ticket);
    // Explicit cast narrows the place count, at max 2^31, to the width of the ticket
    const embed_u32 lap = (embed_u32)(ring->mask + 1u);
    return ((current == 0u) && (ticket < lap)) ||
           (((current & EMBED_TICKET_RELEASED_BIT) != 0u) &&
            (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) == ticket - lap));
}

// Whether the daemon's thread ended the message of the ticket `ticket`: its place released, or given to a later
// ticket after its release
static int daemon_ticket_done(const EmbedTicketRing *ring, embed_u32 ticket)
{
    const embed_word current = daemon_slot_stamp(ring, ticket);
    return (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) != ticket) ||
           ((current & EMBED_TICKET_RELEASED_BIT) != 0u);
}

// the generation word read, before a test that a sleep follows
static embed_atomic_word_value daemon_wake_read(void)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_daemon_wake);
}

// the generation word moved, and each thread that sleeps on it woken
static void daemon_wake_all(void)
{
    (void)EMBED_CALL(embed_atomic_word_table.fetch_add, EmbedAtomicWordFetchAddCfg, .word = &s_daemon_wake,
                     .value = 1u);
    EMBED_CALL(embed_word_wake, EmbedWordWakeCfg, .word = &s_daemon_wake);
}

// A sleep while the generation word holds `seen`, for at max `nanoseconds`. The wait compares the word before it
// sleeps. A wake that lands first ends it at once
static void daemon_wake_waited(embed_atomic_word_value seen, embed_word nanoseconds)
{
    (void)EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &s_daemon_wake, .old_value = seen,
                     .nanoseconds = nanoseconds);
}

// The message pushed on the ring of the daemon's thread under a ticket of the caller, and the ticket. The call waits
// while the place of the ticket holds the ticket of one lap before
static embed_u32 daemon_message_sent(TesseraMessage *message)
{
    const embed_u32 ticket =
        EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_message_ticket, 1u);
    for (;;)
    {
        const embed_atomic_word_value seen = daemon_wake_read();
        if (daemon_ticket_room(&s_messages, ticket))
        {
            break;
        }
        daemon_wake_waited(seen, EMBED_WAIT_INFINITE);
    }
    const embed_word stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, daemon_ticket_epoch(), ticket);
    // Explicit cast carries the address of the message as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)message;
    embed_word found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_message_turnstiles, address,
                     &s_messages, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_message_turnstiles, address,
                     &s_messages, stamp, message, &found);
    daemon_wake_all();
    return ticket;
}

static int daemon_write(TesseraPeer *peer, const TesseraFrame *frame)
{
    unsigned char bytes[TESSERA_FRAME_BYTES];
    if (!tessera_frame_pack(frame, bytes))
    {
        return 0;
    }
#if defined(_WIN32)
    OVERLAPPED writing;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writing, .bytes = sizeof(writing), .val = 0);
    writing.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (writing.hEvent == NULL)
    {
        return 0;
    }
    DWORD moved = 0u;
    const int started =
        WriteFile(peer->pipe, bytes, TESSERA_FRAME_BYTES, NULL, &writing) || (GetLastError() == ERROR_IO_PENDING);
    const int done =
        started && GetOverlappedResult(peer->pipe, &writing, &moved, TRUE) && (moved == TESSERA_FRAME_BYTES);
    CloseHandle(writing.hEvent);
    return done;
#else
    unsigned int sent = 0u;
    while (sent < TESSERA_FRAME_BYTES)
    {
        const kernel_ssize moved =
            kernel_send(peer->socket_descriptor, bytes + sent, TESSERA_FRAME_BYTES - sent, KERNEL_MSG_NOSIGNAL);
        if ((moved < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (moved <= 0)
        {
            return 0;
        }
        // a count of bytes moved is positive and at max one frame
        sent += (unsigned int)moved;
    }
    return 1;
#endif
}

// the thread of `peer` woken, which then writes the frames on its ring
static void daemon_peer_wake(TesseraPeer *peer)
{
#if defined(_WIN32)
    SetEvent(peer->wake);
#else
    const char byte = 1;
    const kernel_ssize woken = kernel_write(peer->wake[1], &byte, 1u);
    (void)woken;
#endif
}

// The frame pushed on the ring of `peer` by the daemon's thread: 1, or 0 where the ring has no room. The frame goes
// into the record of its place, which the peer's thread reads until it releases the place
static int daemon_peer_frame_pushed(TesseraPeer *peer, const TesseraFrame *frame)
{
    const embed_u32 ticket = peer->out_ticket;
    if (!daemon_ticket_room(&peer->out, ticket))
    {
        return 0;
    }
    TesseraFrame *const retained = &peer->out_frames[ticket & (TESSERA_PEER_OUT_SLOTS - 1u)];
    *retained = *frame;
    const embed_word stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, daemon_ticket_epoch(), ticket);
    // Explicit cast carries the address of the record as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)retained;
    embed_word found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &peer->out_turnstiles, address,
                     &peer->out, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &peer->out_turnstiles, address,
                     &peer->out, stamp, retained, &found);
    peer->out_ticket = ticket + 1u;
    return 1;
}

void daemon_peer_delivered(TesseraPeer *peer)
{
    // the growth goes before the decisive notice, as the peer reads them in that order
    int pushed = 0;
    if (peer->has_grew)
    {
        TesseraFrame grew;
        daemon_frame_start(&grew, peer->device, TESSERA_NOTICE_GREW, peer->identity);
        grew.signum = peer->signum;
        grew.bytes = peer->declared;
        grew.measured = peer->grew_to;
        if (daemon_peer_frame_pushed(peer, &grew))
        {
            peer->has_grew = 0;
            pushed = 1;
        }
    }
    if (!peer->has_grew && peer->has_decisive && daemon_peer_frame_pushed(peer, &peer->decisive))
    {
        peer->has_decisive = 0;
        pushed = 1;
    }
    if (pushed)
    {
        daemon_peer_wake(peer);
    }
}

// The thread of `peer` writes each frame on its ring in order and releases its place: 1, or 0 where a write failed
static int daemon_peer_written(TesseraPeer *peer)
{
    for (;;)
    {
        embed_word stamp = 0u;
        if (!daemon_ticket_pushed(&peer->out, peer->out_taken, &stamp))
        {
            return 1;
        }
        // Explicit cast carries the address of a local of this thread as the place that the passes enter at
        const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
        void *popped = NULL;
        embed_word found = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &peer->out_turnstiles, address,
                         &peer->out, stamp, &popped, &found);
        const int written = (popped == NULL) || daemon_write(peer, (const TesseraFrame *)popped);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &peer->out_turnstiles,
                         &peer->out, stamp, &found);
        peer->out_taken += 1u;
        // the daemon's thread pushes the notices that waited for the room
        daemon_wake_all();
        if (!written)
        {
            return 0;
        }
    }
}

// the arrival of `peer`, on the daemon's thread: the peer joins the list
static void daemon_peer_arrived(TesseraPeer *peer)
{
    peer->next = g_daemon.peers;
    g_daemon.peers = peer;
    g_daemon.peer_count += 1ULL;
}

// The end of `peer`, on the daemon's thread: its job dropped, the peer off the list, and its thread joined. The thread
// sent this message as its last act, and so the join waits only for its return
static void daemon_peer_gone(TesseraPeer *peer)
{
    const unsigned long long now = daemon_now();
    if (peer->identity != 0ULL)
    {
        daemon_job_dropped(peer, now, s_daemon_reason_closed);
    }
    TesseraPeer **link = &g_daemon.peers;
    while ((*link != NULL) && (*link != peer))
    {
        link = &(*link)->next;
    }
    if (*link == peer)
    {
        *link = peer->next;
    }
    g_daemon.peer_count -= 1ULL;
    if ((g_daemon.peer_count == 0ULL) && (g_daemon.ledger.job_count == 0ULL))
    {
        tessera_ledger_idle(&g_daemon.ledger, now, g_daemon.ledger.idle_microseconds);
    }
    platform_worker_joined(&peer->worker);
    tessera_process_release(peer->process);
#if defined(_WIN32)
    DisconnectNamedPipe(peer->pipe);
    CloseHandle(peer->pipe);
    CloseHandle(peer->wake);
#else
    kernel_close(peer->socket_descriptor);
    kernel_close(peer->wake[0]);
    kernel_close(peer->wake[1]);
#endif
    platform_cell_released(peer, platform_place_g_program_owner);
}

// The message of the ticket `ticket` popped and handled on the daemon's thread, and its place released: 1, or 0 where
// no message waits under the ticket
static int daemon_message_received(embed_u32 ticket)
{
    embed_word stamp = 0u;
    if (!daemon_ticket_pushed(&s_messages, ticket, &stamp))
    {
        return 0;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_word found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_message_turnstiles, address,
                     &s_messages, stamp, &popped, &found);
    // Explicit cast reads the job of the place as the message that its sender pushed
    TesseraMessage *const message = (TesseraMessage *)popped;
    if (message != NULL)
    {
        switch (message->type)
        {
        case TESSERA_MESSAGE_ARRIVED:
            daemon_peer_arrived(message->peer);
            break;
        case TESSERA_MESSAGE_FRAME:
            daemon_handle(message->peer, &message->frame);
            break;
        case TESSERA_MESSAGE_GONE:
            daemon_peer_gone(message->peer);
            break;
        default:
            break;
        }
    }
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_message_turnstiles,
                     &s_messages, stamp, &found);
    // the senders that wait for room, and the peer that waits for the release of its frame
    daemon_wake_all();
    return 1;
}

void daemon_stop_asked(void)
{
    // a store and a wake, each of which a handler of a signal may make
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_daemon_stop, .value = 1u);
    daemon_wake_all();
}

int daemon_stopping(void)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_daemon_stop) != 0u;
}

// Whether a peer that holds no job has nothing left to read. No notice waits for it, and its thread wrote every frame
// that the daemon's thread pushed to it. A peer that released its job then holds its last answer
static int daemon_peer_settled(const TesseraPeer *peer)
{
    return (peer->identity == 0ULL) && (peer->lost_identity == 0ULL) && !peer->has_decisive && !peer->has_grew &&
           ((peer->out_ticket == 0u) || daemon_ticket_done(&peer->out, peer->out_ticket - 1u));
}

// A step of the stop. The first says how many jobs the daemon waits for. The daemon ends once it holds no job and
// each peer left has had its last answer. A peer that keeps its connection with no job does not hold the stop
static void daemon_stop_stepped(int *heard)
{
    if (!*heard)
    {
        *heard = 1;
        EngineNote engine_note;
        engine_note_begun(&engine_note);
        mmgr_line_put(&engine_note.line, "  tessera daemon: asked to stop, with jobs held: ");
        mmgr_line_decimal(&engine_note.line, g_daemon.ledger.job_count, 0u);
        mmgr_line_put(&engine_note.line, ". It admits no new job, and ends once they end");
        mmgr_line_ch(&engine_note.line, '\n');
        engine_note_written(&engine_note);
    }
#if defined(_WIN32)
    daemon_service_status_set(SERVICE_STOP_PENDING);
#endif
    int settled = (g_daemon.ledger.job_count == 0ULL);
    for (const TesseraPeer *peer = g_daemon.peers; settled && (peer != NULL); peer = peer->next)
    {
        settled = daemon_peer_settled(peer);
    }
    if (settled)
    {
        daemon_ended();
    }
}

void daemon_thread_run(void *unused)
{
    (void)unused;
    embed_u32 taken = 0u;
    int stop_heard = 0;
    // the daemon's life: the idle teardown in daemon_fired ends the process from inside this loop
    while (g_daemon.living)
    {
        const embed_atomic_word_value seen = daemon_wake_read();
        while (daemon_message_received(taken))
        {
            taken += 1u;
        }
        unsigned long long when = TESSERA_DAEMON_FOREVER;
        daemon_deadlines_fired(&when);
        for (TesseraPeer *peer = g_daemon.peers; peer != NULL; peer = peer->next)
        {
            if (peer->has_grew || peer->has_decisive)
            {
                daemon_peer_delivered(peer);
            }
        }
        const unsigned long long now = daemon_now();
        if (daemon_stopping())
        {
            daemon_stop_stepped(&stop_heard);
            // the daemon looks at the stop again on each beat, and a service manager that waits hears from it
            when = (when > (now + TESSERA_DAEMON_STOP_BEAT)) ? (now + TESSERA_DAEMON_STOP_BEAT) : when;
        }
        if ((when != TESSERA_DAEMON_FOREVER) && (when <= now))
        {
            continue;
        }
        // Explicit cast carries the microseconds to the next event as nanoseconds, below the width of a word of 64 bits
        daemon_wake_waited(seen, (when == TESSERA_DAEMON_FOREVER) ? EMBED_WAIT_INFINITE
                                                                  : (embed_word)((when - now) * 1000ULL));
    }
}

// The frame in `bytes` sent to the daemon's thread. The record of the frame of `peer` is free once the daemon's thread
// released the frame before, whose ticket is in `*last` where `*sent` is 1
static void daemon_frame_arrived(TesseraPeer *peer, const unsigned char bytes[TESSERA_FRAME_BYTES], int *open,
                                 embed_u32 *last, int *sent)
{
    TesseraFrame frame;
    if (!tessera_frame_unpack(bytes, &frame))
    {
        *open = 0;
        return;
    }
    for (;;)
    {
        const embed_atomic_word_value seen = daemon_wake_read();
        if (!*sent || daemon_ticket_done(&s_messages, *last))
        {
            break;
        }
        daemon_wake_waited(seen, EMBED_WAIT_INFINITE);
    }
    peer->received.frame = frame;
    *last = daemon_message_sent(&peer->received);
    *sent = 1;
}

#if defined(_WIN32)
static void daemon_peer(void *argument)
{
    // Explicit cast reads the context that the start gave as the peer of this thread
    TesseraPeer *const peer = (TesseraPeer *)argument;
    OVERLAPPED measurement;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &measurement, .bytes = sizeof(measurement), .val = 0);
    measurement.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    unsigned char bytes[TESSERA_FRAME_BYTES];
    unsigned int got = 0u;
    int pending = 0;
    int open = measurement.hEvent != NULL;
    embed_u32 last = 0u;
    int sent = 0;
    int owned = 0;
    while (open)
    {
        if (!pending)
        {
            ResetEvent(measurement.hEvent);
            const int started = ReadFile(peer->pipe, bytes + got, TESSERA_FRAME_BYTES - got, NULL, &measurement) ||
                                (GetLastError() == ERROR_IO_PENDING);
            if (!started)
            {
                break;
            }
            pending = 1;
        }
        const HANDLE waits[2] = {measurement.hEvent, peer->wake};
        const DWORD which = WaitForMultipleObjects(2u, waits, FALSE, INFINITE);
        if (which == (WAIT_OBJECT_0 + 1u))
        {
            open = daemon_peer_written(peer);
            continue;
        }
        DWORD moved = 0u;
        if ((which != WAIT_OBJECT_0) || !GetOverlappedResult(peer->pipe, &measurement, &moved, FALSE) || (moved == 0u))
        {
            break;
        }
        pending = 0;
        got += moved;
        // The thread reads the user of the peer after its first read. Windows lets the daemon act as the pipe's client
        // only after a read. The daemon's thread reads the user only for a frame, which comes after
        if (!owned && !daemon_pipe_owner(peer->pipe, &peer->owner))
        {
            break;
        }
        owned = 1;
        if (got == TESSERA_FRAME_BYTES)
        {
            got = 0u;
            daemon_frame_arrived(peer, bytes, &open, &last, &sent);
        }
    }
    if (pending)
    {
        CancelIoEx(peer->pipe, &measurement);
        DWORD moved = 0u;
        GetOverlappedResult(peer->pipe, &measurement, &moved, TRUE);
    }
    if (measurement.hEvent != NULL)
    {
        CloseHandle(measurement.hEvent);
    }
    (void)daemon_message_sent(&peer->gone);
}
#else
static void daemon_peer(void *argument)
{
    // Explicit cast reads the context that the start gave as the peer of this thread
    TesseraPeer *const peer = (TesseraPeer *)argument;
    unsigned char bytes[TESSERA_FRAME_BYTES];
    unsigned int got = 0u;
    int open = 1;
    embed_u32 last = 0u;
    int sent = 0;
    while (open)
    {
        KernelWait watch[2];
        watch[0].fd = peer->socket_descriptor;
        watch[0].events = KERNEL_POLLIN;
        watch[0].revents = 0;
        watch[1].fd = peer->wake[0];
        watch[1].events = KERNEL_POLLIN;
        watch[1].revents = 0;
        if (kernel_poll(watch, 2u, -1) < 0)
        {
            open = kernel_error_last() == KERNEL_EINTR;
            continue;
        }
        if (watch[1].revents != 0)
        {
            char drained[TESSERA_FRAME_BYTES];
            while (kernel_read(peer->wake[0], drained, sizeof(drained)) > 0)
            {
                // each read drops the wakes that wait, and the loop ends at the first read that finds none
            }
            open = daemon_peer_written(peer);
        }
        if (open && (watch[0].revents != 0))
        {
            const kernel_ssize moved = kernel_read(peer->socket_descriptor, bytes + got, TESSERA_FRAME_BYTES - got);
            if (moved <= 0)
            {
                open = (moved < 0) && (kernel_error_last() == KERNEL_EINTR);
                continue;
            }
            // a count of bytes moved is positive and at max one frame
            got += (unsigned int)moved;
            if (got == TESSERA_FRAME_BYTES)
            {
                got = 0u;
                daemon_frame_arrived(peer, bytes, &open, &last, &sent);
            }
        }
    }
    (void)daemon_message_sent(&peer->gone);
}
#endif

int daemon_peer_start(TesseraPeer *peer, unsigned long long pid)
{
    peer->pid = pid;
    peer->process = tessera_process_open(pid);
    if (peer->process == NULL)
    {
        return 0;
    }
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &peer->out, peer->out_slots, TESSERA_PEER_OUT_SHIFT);
    peer->arrived.type = TESSERA_MESSAGE_ARRIVED;
    peer->arrived.peer = peer;
    peer->received.type = TESSERA_MESSAGE_FRAME;
    peer->received.peer = peer;
    peer->gone.type = TESSERA_MESSAGE_GONE;
    peer->gone.peer = peer;
    (void)daemon_message_sent(&peer->arrived);
    // A peer whose thread did not start goes at once. The daemon's thread then ends it as it ends any peer, and so the
    // daemon holds the peer from here on
    if (!platform_worker_started(&peer->worker, daemon_peer, peer))
    {
        (void)daemon_message_sent(&peer->gone);
    }
    return 1;
}

int daemon_arguments(int count, char **arguments, unsigned long long *idle, char *root)
{
    const char *end = NULL;
    if ((count != 5) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "--idle", .ci = EMBED_FALSE) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[3], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = "--state", .ci = EMBED_FALSE))
    {
        return 0;
    }
    // `never` keeps the daemon to the end of the process: a service that no socket starts again holds its idle so
    const int never = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[2], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                 .other = "never", .ci = EMBED_FALSE);
    *idle = never ? TESSERA_DAEMON_FOREVER
                  : EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[2], .end = &end, .base = 10);
    end = never ? (arguments[2] + 5) : end;
    // the daemon's own folder, which its service names: its lock, its history and its tickets
    VerbaLinea line = mmgr_line_over(root, ENGINE_PATH_CAPACITY);
    mmgr_line_put(&line, arguments[4]);
    return (end != arguments[2]) && (*end == '\0') && (arguments[4][0] != '\0') && (mmgr_line_finish(&line) != 0ULL);
}

int daemon_error(void)
{
#if !defined(_WIN32)
    // The connections that made the service manager start this daemon wait on its socket. The call closes each with no
    // answer. Its client gives an error, and the manager has none left to start the daemon again for
    if (g_daemon.socket_activated)
    {
        const int flags = kernel_fcntl(g_daemon.listening, KERNEL_F_GETFL, 0L);
        kernel_fcntl(g_daemon.listening, KERNEL_F_SETFL, flags | KERNEL_O_NONBLOCK);
        for (int waiting = kernel_accept(g_daemon.listening, NULL, NULL); waiting >= 0;
             waiting = kernel_accept(g_daemon.listening, NULL, NULL))
        {
            kernel_close(waiting);
        }
    }
#endif
    return 1;
}
