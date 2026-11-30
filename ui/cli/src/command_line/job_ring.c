// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// job_ring.c: the claim and job ring of a store that many threads share. A caller pushes its job, then claims the ring
// with one compare-and-swap, or sleeps until the claim goes back. The thread that holds the claim runs the jobs in the
// order of their tickets
#include "job_ring.h"

// the mark of this thread: its address is the word that the claim holds while this thread runs a ring's jobs
static _Thread_local char t_mark;

// whether this thread holds the claim of `ring`
static int job_ring_claimed(CliJobRing *ring)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &ring->claim) ==
           (embed_atomic_word_value)(embed_word)&t_mark;
}

// whether the job of the ticket `ticket` ended: its place released, or given to a later ticket after its release
static int job_ring_done(CliJobRing *ring, embed_u32 ticket)
{
    const embed_u64 current = EMBED_CALL(
        embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg,
        .word = &EMBED_CALL(embed_ticket_ring_slot, EmbedTicketRingSlotCfg, &ring->jobs, (embed_u64)ticket)->stamp);
    return (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) != ticket) ||
           ((current & EMBED_TICKET_RELEASED_BIT) != 0u);
}

// The next job popped in the order of its ticket, run to its end and its place released, by the thread that holds the
// claim. 1, or 0 where no job waits
static int job_ring_one(CliJobRing *ring)
{
    embed_word stamp = 0u;
    if (!cli_ticket_pushed(&ring->jobs, ring->taken, &stamp))
    {
        return 0;
    }
    ring->taken += 1u;
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &ring->turnstiles, address, &ring->jobs,
                     stamp, &popped, &found);
    // Explicit cast reads the job of the place as the job that its caller pushed
    CliRingJob *const job = (CliRingJob *)popped;
    if (job != NULL)
    {
        job->run(job->context);
    }
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &ring->turnstiles, &ring->jobs,
                     stamp, &found);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &ring->wake);
    return 1;
}

void cli_job_ring_run(CliJobRing *ring, void (*run)(void *context), void *context)
{
    if (job_ring_claimed(ring))
    {
        run(context);
        return;
    }
    CliRingJob job = {run, context};
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&ring->ticket, 1u);
    // the place of the ticket a lap back comes free first, which keeps every live ticket within one lap of the ring
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &ring->wake);
        if (cli_ticket_room(&ring->jobs, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &ring->wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, cli_ticket_epoch(), ticket);
    // Explicit cast carries the address of the job as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&job;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &ring->turnstiles, address, &ring->jobs,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &ring->turnstiles, address, &ring->jobs,
                     stamp, &job, &found);
    // The caller claims the ring and runs the jobs, or sleeps until a release or a give of the claim moves the wake
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &ring->wake);
        if (job_ring_done(ring, ticket))
        {
            return;
        }
        embed_atomic_word_value free_claim = 0u;
        if (EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &ring->claim,
                       .expected = &free_claim, .value = (embed_atomic_word_value)(embed_word)&t_mark))
        {
            while (job_ring_one(ring))
            {
            }
            EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &ring->claim, .value = 0u);
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &ring->wake);
            continue;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &ring->wake, .seen = seen);
    }
}
