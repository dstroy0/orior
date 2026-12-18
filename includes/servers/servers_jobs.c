// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_jobs.c: the servers' work done off the thread that requests it. That is a server stopped, a file checked by a
// checker or by orior's own reading, the tree checked whole, and the tree read.
//
// The jobs wait on one ticket ring of embedded_types'. A dispatcher writes the job's bytes into a movable cell of their
// size, and takes a ticket. It waits for room in its place, grants the place, and pushes the cell's token under the
// ticket. The workers take tickets in turn. Each waits for its ticket's push, pops the token, and reads the job into a
// cell of its own call. Then it runs the job, gives both cells back, and releases the place.
//
// Thus the jobs run in the order that the dispatchers took their tickets. The proofs of the ring hold each place to one
// pop, and no take contends with another dispatcher's claim. The workers start as the first jobs come. A dispatcher
// whose place still holds the ticket a lap back waits for its release
#include "../callback_cfg/callback_cfg.h"
#include "../pool/pool.h"
#include "servers_internal.h"

#include "../command_line/rings.h"

// the threads that take the jobs
#define SERVERS_WORKERS 8u

// A job's head as its movable cell holds it, the job's bytes after it: what runs it and its bytes' size
typedef struct
{
    ServersJob run;
    unsigned long long size;
} JobsCell;

// the ring over its entries, the jobs' part of the rings block, put in place as the process starts. Its turnstiles,
// zeros at rest. The next ticket a dispatcher takes, and the next a worker takes. The count of workers that started.
// The wake the waiters sleep on, and the threads with their places
static EmbedTicketRing s_ring = {.mask = (1u << SERVERS_JOBS_RING_SHIFT) - 1u};
static EmbedTurnstiles s_turnstiles;
static embed_atomic_u32 s_ticket;
static embed_atomic_u32 s_taken;
static embed_atomic_u32 s_started;
// the jobs that ran to their end. The queue is idle where this count meets the tickets the dispatchers took
static embed_atomic_u32 s_done;
static Wake s_wake = WAKE_INIT;
static Thread s_thread[SERVERS_WORKERS];
static unsigned int s_worker_index[SERVERS_WORKERS];

// a thread of the servers'. It takes a ticket, waits for its push, and pops its cell's token. It reads the job into a
// cell of this call and runs it. It gives both cells back, frees the ring entry, and takes the next ticket
static void jobs_worker(void *context)
{
    const unsigned int worker = *(const unsigned int *)context;
    // Explicit cast carries the worker's place as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_worker_index[worker];
    for (;;)
    {
        const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_taken, 1u);
        embed_word stamp = 0u;
        for (;;)
        {
            const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
            if (ticket_order_pushed(&s_ring, ticket, &stamp))
            {
                break;
            }
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = seen);
        }
        void *popped = NULL;
        embed_u64 seen_word = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_turnstiles, address, &s_ring, stamp,
                         &popped, &seen_word);
        const CarcerMovableEntry *const cell = popped;
        // No caller waits for a worker. Thus each job holds a pass of the pool from its read to the release of its
        // cells. A worker holds no pass while it sleeps, and the close of the pool drains the jobs that run alone.
        // Where the pool closed first, the process ends, and the worker takes no cell. It still releases the ticket's
        // place and counts the job as done, both static. Thus no dispatcher and no wait for an idle queue waits on it
        PlatformPoolPass pass;
        if (!platform_pool_pass_entered(&pass))
        {
            (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_turnstiles, &s_ring,
                             stamp, &seen_word);
            (void)EMBED_ATOMIC_ADD_32(&s_done, 1u);
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
            return;
        }
        JobsCell job = {NULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &job, .bytes = sizeof(job)});
        char *const bytes =
            g_platform_guard->temporary_buf_alloc((job.size != 0ULL) ? job.size : 1ULL, g_servers_owner);
        if ((bytes != NULL) && (job.size != 0ULL))
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = sizeof(job), .dst = bytes, .bytes = (embed_word)job.size});
        }
        if (bytes != NULL)
        {
            EMBED_CALL(job.run, ServersJobCfg, .job = bytes, .size = job.size);
        }
        g_platform_guard->buf_release(bytes, g_servers_owner);
        (void)g_platform_guard->movable_buf_release(cell, g_servers_owner);
        platform_pool_pass_left(&pass);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_turnstiles, &s_ring, stamp,
                         &seen_word);
        (void)EMBED_ATOMIC_ADD_32(&s_done, 1u);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
    }
}

// a worker started where one of the eight did not start yet. One compare-and-swap on the count claims its place, and
// each place starts once. A thread that could not start leaves its place empty, and the others serve
static void jobs_worker_started(void)
{
    for (;;)
    {
        embed_u32 count = EMBED_ATOMIC_LOAD(&s_started);
        if (count >= SERVERS_WORKERS)
        {
            return;
        }
        if (EMBED_ATOMIC_CAS_32(&s_started, &count, count + 1u))
        {
            s_worker_index[count] = count;
            s_thread[count] = (Thread){jobs_worker, &s_worker_index[count], PLATFORM_PRIORITY_WORK};
            (void)EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_thread[count]);
            return;
        }
    }
}

int servers_later(const ServersRunCtx *args)
{
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(sizeof(JobsCell) + args->size, g_servers_owner);
    if (cell == NULL)
    {
        return 0;
    }
    const JobsCell head = {args->run, args->size};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
    if (args->size != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = cell, .offset = sizeof(head), .src = args->job, .bytes = (embed_word)args->size});
    }
    return EMBED_CALL(servers_run_size_internal.later_dispatch, ServersRunSizeCtx, .run = args->run,
                      .cell = cell, .size = args->size);
}

int servers_later_dispatch(const ServersRunSizeCtx *args)
{
    const CarcerMovableEntry *const cell = args->cell;
    if (cell == NULL)
    {
        return 0;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_ticket, 1u);
    // the ring entry of the ticket a lap back comes free first. That keeps every live ticket within one lap of the
    // ring, as the ring's proofs need. A worker's release wakes the wait
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
        if (ticket_order_room(&s_ring, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the cell's token as the pass's entry, and as the word in the ring entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 seen_word = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_turnstiles, address, &s_ring, stamp,
                     &seen_word);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_turnstiles, address, &s_ring, stamp,
                     (void *)(embed_word)cell, &seen_word);
    jobs_worker_started();
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
    return 1;
}

int servers_jobs_idle(void)
{
    // the count of ends first: a dispatch between the two loads reads as a job still to run
    const embed_u32 done = EMBED_ATOMIC_LOAD(&s_done);
    return done == EMBED_ATOMIC_LOAD(&s_ticket);
}

void servers_jobs_positioned(void)
{
    s_ring.slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_SERVERS_JOBS);
}
