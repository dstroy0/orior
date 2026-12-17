// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_ring.h: the claim and job ring of a store that many threads share. A caller pushes its job under the next ticket
// of a ticket ring of embedded_types. One compare-and-swap on the claim word makes a caller the thread that runs the
// jobs, one at a time in the order of their tickets. A job runs whole, and a job that runs a job of the same store
// runs it at once. Only a job reads and writes the store
#ifndef CLI_JOB_RING_H
#define CLI_JOB_RING_H
#include "../system_calls/system_calls.h"

// the places of the ring of a store's jobs as a shift, also the max jobs in flight
#define CLI_JOB_RING_SHIFT 6u

// One job: what runs and its context, which the caller holds until the job ends
typedef struct
{
    void (*run)(void *context);
    void *context;
} CliRingJob;

// The jobs of one store: the places of its ticket ring, the ring behind its turnstiles, and the next ticket. Then the
// claim word, 0 or the mark of the thread that runs the jobs. The wake moves at each release and each give of the
// claim. The thread that holds the claim alone reads and writes the next ticket that it pops
typedef struct
{
    EmbedTicketRingSlot slots[1u << CLI_JOB_RING_SHIFT];
    EmbedTicketRing jobs;
    EmbedTurnstiles turnstiles;
    embed_atomic_u32 ticket;
    embed_atomic_word claim;
    CliWake wake;
    embed_u32 taken;
} CliJobRing;

// the ring `ring_` of a store, static, its ticket ring over its own places
#define CLI_JOB_RING_INIT(ring_)                                                                                       \
    {.jobs = {.mask = (1u << CLI_JOB_RING_SHIFT) - 1u, .slots = (ring_).slots}, .wake = CLI_WAKE_INIT}

// `run` with `context` run as one job of the store of `ring`, after the jobs pushed before it, and returned from as it
// ends (job_ring.c)
void cli_job_ring_run(CliJobRing *ring, void (*run)(void *context), void *context);

#endif
