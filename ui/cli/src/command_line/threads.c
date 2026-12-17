// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// threads.c: the command line's wakes and threads on every system. A thread sleeps on a word's address through
// embed_word_wait until the word moves, and embed_word_wake wakes it (the files of the platform). A thread starts on
// the platform's start and runs at its priority
#include "cli_internal.h"
#include "../../../../includes/pool/pool.h"

typedef struct
{
    CliWake *wake;
    embed_atomic_word_value seen;
    unsigned long long milliseconds;
} ThreadsSleepCtx;

// a sleep of `milliseconds` on the wake's word, ended early where the word moves off `seen`: 1 where it moved
static int wake_sleep(const ThreadsSleepCtx *args)
{
    // the word's wait takes nanoseconds, and a sleep past what they count sleeps with no end
    return EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &args->wake->generation, .old_value = args->seen,
                      .nanoseconds = (args->milliseconds < (EMBED_WAIT_INFINITE / 1000000ULL))
                                         ? (embed_u64)args->milliseconds * 1000000ULL
                                         : EMBED_WAIT_INFINITE);
}

int cli_wake_wait_for(const CliWakeCtx *args)
{
    return EMBED_CALL(
        wake_sleep, ThreadsSleepCtx, .wake = args->wake,
        .seen = EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &args->wake->generation),
        .milliseconds = args->milliseconds_u64);
}

int cli_wake_wait_seen_for(const CliWakeCtx *args)
{
    return EMBED_CALL(wake_sleep, ThreadsSleepCtx, .wake = args->wake, .seen = args->seen,
                      .milliseconds = args->milliseconds_u64);
}

unsigned int cli_wake_read(const CliWakeCtx *args)
{
    return (unsigned int)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                    .word = &args->wake->generation);
}

void cli_wake_wait_seen(const CliWakeCtx *args)
{
    // The word's wait compares the word with seen before it sleeps. Thus a wake that lands first ends it at once. The
    // sleep ends only when the word moves, and thus no timer checks it again.
    while (!EMBED_CALL(wake_sleep, ThreadsSleepCtx, .wake = args->wake, .seen = args->seen,
                       .milliseconds = EMBED_WAIT_INFINITE))
    {
        // a sleep that ends with the word still at seen sleeps again
    }
}

void cli_wake_all(const CliWakeCtx *args)
{
    (void)EMBED_CALL(embed_atomic_word_table.fetch_add, EmbedAtomicWordFetchAddCfg, .word = &args->wake->generation,
                     .value = 1u);
    EMBED_CALL(embed_word_wake, EmbedWordWakeCfg, .word = &args->wake->generation);
}

// what the platform's thread runs: the thread put at its priority, its call, and its place of the pool given back
static void cli_thread_entered(void *supplied)
{
    // Explicit cast takes the context that the starter gave as the thread that it retains for the thread's life
    const CliThread *const thread = (const CliThread *)supplied;
    EMBED_CALL(cli_words_err_msg_internal.priority_own, CliWordsErrMsgCtx, .priority = thread->priority);
    thread->run(thread->context);
    platform_thread_place_released();
}

void cli_priority_own(const CliWordsErrMsgCtx *args)
{
    platform_thread_priority(args->priority);
}

int cli_thread_start(const CliThreadCtx *args)
{
    args->thread->started = (PlatformThread){cli_thread_entered, args->thread};
    return platform_thread_let_go(&args->thread->started);
}

// The ring of the bounded jobs that run on threads of their own, as a shift: 2^8 places, the jobs in flight at most.
// A job holds its place from its start to its end. A start whose place still holds the job a lap back waits for it
#define CLI_THREAD_JOBS_SHIFT 8u

// The places and the ring of the jobs, their turnstiles, the next ticket, and the wake that each release moves. All of
// it is static. Thus a waiter reads no word of a job's state, which its caller gives back after the wait
static EmbedTicketRingSlot s_job_slots[1u << CLI_THREAD_JOBS_SHIFT];
static EmbedTicketRing s_jobs = {.mask = (1u << CLI_THREAD_JOBS_SHIFT) - 1u, .slots = s_job_slots};
static EmbedTurnstiles s_job_turnstiles;
static embed_atomic_u32 s_job_ticket;
static CliWake s_job_wake = CLI_WAKE_INIT;

// The place of `ticket` popped and released by the thread that calls. The release, and the wake of the static word
// after it, are the last acts of the job, and they touch nothing of its state.
//
// The stamp comes from the place, as the starter pushed it, and not from the clock again. The epoch of a stamp is the
// clock's at the grant. A thread that made it again later could read the next epoch. Then its pop and its release
// would find no match, and the job's wait would never end
static void cli_thread_job_released(embed_u32 ticket, void (*run)(CliThread *thread))
{
    // the starter pushed the place before it started the thread, and so the place carries the ticket, pushed
    embed_word stamp = 0u;
    (void)ticket_order_pushed(&s_jobs, ticket, &stamp);
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_job_turnstiles, address, &s_jobs, stamp,
                     &popped, &found);
    // Explicit cast reads the job of the place as the thread record that its starter pushed
    CliThread *const thread = (CliThread *)popped;
    if ((thread != NULL) && (run != NULL))
    {
        run(thread);
    }
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_job_turnstiles, &s_jobs, stamp,
                     &found);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_job_wake);
}

// the job of a thread record run as its thread's own: its priority, its call, and its place of the pool given back
static void cli_thread_job_ran(CliThread *thread)
{
    EMBED_CALL(cli_words_err_msg_internal.priority_own, CliWordsErrMsgCtx, .priority = thread->priority);
    thread->run(thread->context);
    platform_thread_place_released();
}

// what the platform's thread of a job runs. It reads the ticket from the record before the release, and the starter
// holds the record until the release
static void cli_thread_job_entered(void *supplied)
{
    // Explicit cast takes the context that the starter gave as the record that it holds until the job's end
    const CliThread *const thread = (const CliThread *)supplied;
    cli_thread_job_released(thread->ticket, cli_thread_job_ran);
}

int cli_thread_job_start(const CliThreadCtx *args)
{
    CliThread *const thread = args->thread;
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_job_ticket, 1u);
    thread->ticket = ticket;
    // the place of the ticket a lap back comes free first, which keeps every live ticket within one lap of the ring
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_job_wake);
        if (ticket_order_room(&s_jobs, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_job_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the record as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)thread;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_job_turnstiles, address, &s_jobs,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_job_turnstiles, address, &s_jobs,
                     stamp, thread, &found);
    thread->started = (PlatformThread){cli_thread_job_entered, thread};
    if (platform_thread_let_go(&thread->started))
    {
        return 1;
    }
    // a thread that the system refused leaves the place pushed. The caller frees it here, and runs the job itself
    cli_thread_job_released(ticket, NULL);
    return 0;
}

void cli_thread_job_waited(const CliThreadCtx *args)
{
    const embed_u32 ticket = args->thread->ticket;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_job_wake);
        if (ticket_order_done(&s_jobs, ticket))
        {
            return;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_job_wake, .seen = seen);
    }
}
