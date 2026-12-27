// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_workers.c: the workers of a job ring. Each worker waits for the push of its ticket, pops the job and runs it.
// Then it releases the place and takes the next ticket.
//
// Thus the jobs start in the order that the callers took their tickets. The proofs of the ring hold each place to one
// pop, and no take contends with the claim of another caller
#include "job_workers.h"

// a worker: the job of each ticket that it takes, run and released
static void job_worker(void *context)
{
    // Explicit cast takes the context that the start gave as the workers that this thread is one of
    JobWorkers *const workers = (JobWorkers *)context;
    embed_word stamp = 0u;
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    int more = 1;
    while (more)
    {
        const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&workers->taken, 1u);
        for (;;)
        {
            const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &workers->wake);
            if (ticket_order_pushed(&workers->jobs, ticket, &stamp))
            {
                break;
            }
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &workers->wake, .seen = seen);
        }
        void *job = EMBED_NULL;
        embed_u64 found = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &workers->turnstiles, address,
                         &workers->jobs, stamp, &job, &found);
        more = (job == EMBED_NULL) || workers->run(job);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &workers->turnstiles,
                         &workers->jobs, stamp, &found);
        (void)EMBED_ATOMIC_ADD_32(&workers->ended, 1u);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &workers->wake);
    }
}

embed_u32 job_workers_started(JobWorkers *workers, embed_u32 count)
{
    const embed_u32 most = (count < JOB_WORKERS_MOST) ? count : JOB_WORKERS_MOST;
    embed_u32 claimed = EMBED_ATOMIC_LOAD(&workers->claimed);
    // One compare-and-swap on the count claims the record of a worker, and thus each record starts one thread
    while (claimed < most)
    {
        if (EMBED_ATOMIC_CAS_32(&workers->claimed, &claimed, claimed + 1u))
        {
            Thread *const thread = &workers->thread[claimed];
            *thread = (Thread){job_worker, workers, PLATFORM_PRIORITY_WORK};
            if (EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = thread))
            {
                (void)EMBED_ATOMIC_ADD_32(&workers->running, 1u);
            }
            claimed += 1u;
        }
    }
    return EMBED_ATOMIC_LOAD(&workers->running);
}

embed_u32 job_workers_push(JobWorkers *workers, void *job)
{
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&workers->ticket, 1u);
    // The place of the ticket a lap back comes free first. That keeps each live ticket within one lap of the ring, as
    // the proofs of the ring need. The release of a worker wakes the wait
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &workers->wake);
        if (ticket_order_room(&workers->jobs, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &workers->wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the job as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)job;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &workers->turnstiles, address,
                     &workers->jobs, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &workers->turnstiles, address,
                     &workers->jobs, stamp, job, &found);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &workers->wake);
    return ticket;
}

void job_workers_waited(JobWorkers *workers, embed_u32 ticket)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &workers->wake);
        if (ticket_order_done(&workers->jobs, ticket))
        {
            return;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &workers->wake, .seen = seen);
    }
}

int job_workers_idle(const JobWorkers *workers)
{
    // the count of ends first: a push between the two loads reads as a job still to run
    const embed_u32 ended = EMBED_ATOMIC_LOAD(&workers->ended);
    return ended == EMBED_ATOMIC_LOAD(&workers->ticket);
}
