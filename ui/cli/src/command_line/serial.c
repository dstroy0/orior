// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// serial.c: the owner of a state and the calls that it runs (serial.h)
#include "serial.h"

// the state that this thread owns, or NULL on a thread that owns none
static _Thread_local CliSerial *t_owned;

// Whether the owner ended the call of the ticket `ticket`: its place released, or given to a later ticket after its
// release
static int cli_serial_done(const EmbedTicketRing *ring, embed_u32 ticket)
{
    const embed_u64 current =
        EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg,
                   .word = &EMBED_CALL(embed_ticket_ring_slot, EmbedTicketRingSlotCfg, ring, (embed_u64)ticket)->stamp);
    return (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) != ticket) ||
           ((current & EMBED_TICKET_RELEASED_BIT) != 0u);
}

// The next call popped in the order of its ticket, run to its end and its place released, on the thread of the owner.
// 1, or 0 where no call waits. A call that runs while another gives a part away runs inside it. The owner keeps which
// call runs now across the two
static int cli_serial_one(CliSerial *serial)
{
    embed_word stamp = 0u;
    if (!cli_ticket_pushed(&serial->ring, serial->taken, &stamp))
    {
        return 0;
    }
    // the next ticket moves on before the call runs, as a call that gives a part away pops the tickets after it
    serial->taken += 1u;
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &serial->turnstiles, address,
                     &serial->ring, stamp, &popped, &found);
    // Explicit cast reads the job of the place as the call that its caller pushed
    CliSerialCall *const call = (CliSerialCall *)popped;
    if (call != NULL)
    {
        CliSerialCall *const before = serial->current;
        serial->current = call;
        call->run(call->context);
        serial->current = before;
    }
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &serial->turnstiles,
                     &serial->ring, stamp, &found);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &serial->wake);
    return 1;
}

// the thread of the owner: each call run in the order of its ticket, and a wait while no caller pushed one
static void cli_serial_owned(void *context)
{
    // Explicit cast reads the context that the start gave as the owner of this thread
    CliSerial *const serial = (CliSerial *)context;
    t_owned = serial;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &serial->wake);
        if (!cli_serial_one(serial))
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &serial->wake, .seen = seen);
        }
    }
}

// The owner of `serial` started where it has not started. One compare-and-swap claims the start. A start that the
// system refused gives the claim back, and the next wait tries again
static void cli_serial_started(CliSerial *serial)
{
    embed_u32 none = 0u;
    if (!EMBED_ATOMIC_CAS_32(&serial->started, &none, 1u))
    {
        return;
    }
    serial->thread = (CliThread){cli_serial_owned, serial, PLATFORM_PRIORITY_WORK};
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &serial->thread))
    {
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &serial->started, 0u);
    }
}

void cli_serial_run(CliSerial *serial, void (*run)(void *context), void *context)
{
    if (t_owned == serial)
    {
        run(context);
        return;
    }
    CliSerialCall call = {run, context, NULL, NULL, EMBED_ATOMIC_INIT(CLI_SERIAL_AWAY_NONE)};
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&serial->ticket, 1u);
    // the place of the ticket a lap back comes free first, which keeps every live ticket within one lap of the ring
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &serial->wake);
        if (cli_ticket_room(&serial->ring, ticket))
        {
            break;
        }
        cli_serial_started(serial);
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &serial->wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, cli_ticket_epoch(), ticket);
    // Explicit cast carries the address of the call as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&call;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &serial->turnstiles, address,
                     &serial->ring, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &serial->turnstiles, address,
                     &serial->ring, stamp, &call, &found);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &serial->wake);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &serial->wake);
        if (cli_serial_done(&serial->ring, ticket))
        {
            return;
        }
        // a part that the call gave back runs here, and the owner learns of its end by the wake
        if (EMBED_ATOMIC_LOAD(&call.away_state) == CLI_SERIAL_AWAY_GIVEN)
        {
            call.away(call.away_context);
            EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &call.away_state, CLI_SERIAL_AWAY_RUN);
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &serial->wake);
            continue;
        }
        cli_serial_started(serial);
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &serial->wake, .seen = seen);
    }
}

void cli_serial_away(CliSerial *serial, void (*run)(void *context), void *context)
{
    CliSerialCall *const call = serial->current;
    if (call == NULL)
    {
        // a call that runs at once on the owner has no caller that waits, and the part runs here
        run(context);
        return;
    }
    call->away = run;
    call->away_context = context;
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &call->away_state, CLI_SERIAL_AWAY_GIVEN);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &serial->wake);
    // the calls after this one run while the caller runs the part
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &serial->wake);
        if (EMBED_ATOMIC_LOAD(&call->away_state) == CLI_SERIAL_AWAY_RUN)
        {
            break;
        }
        if (!cli_serial_one(serial))
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &serial->wake, .seen = seen);
        }
    }
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &call->away_state, CLI_SERIAL_AWAY_NONE);
}
