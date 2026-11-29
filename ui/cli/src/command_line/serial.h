// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// serial.h: a state that one thread owns. A caller of any thread gives the owner a call on a ticket ring of
// embedded_types, behind its turnstiles. The caller then waits for the release of its place. The owner pops the calls in the order
// of their tickets and runs each to its end. So no two calls on one state run at once, and no thread holds a lock.
//
// The owner starts at the first call. A call from the owner itself runs at once, as the owner already holds the state.
// A call can give a part that reads no state back to the thread of its caller (cli_serial_away). The owner runs the
// calls after it while that part runs. The shape copies servers_jobs.c, with one worker
#ifndef CLI_SERIAL_H
#define CLI_SERIAL_H

#include "cli_internal.h"

// the places of the ring of one state as a shift, also the max calls in flight on it
#define CLI_SERIAL_SHIFT 6u

// The states of a part that a call gives back to its caller: none, given to the caller, and run
#define CLI_SERIAL_AWAY_NONE 0u
#define CLI_SERIAL_AWAY_GIVEN 1u
#define CLI_SERIAL_AWAY_RUN 2u

// One call: what runs and its context, which the caller holds until the call ends. Then the part that the call gives
// back to its caller, its context, and the state of the part
typedef struct
{
    void (*run)(void *context);
    void *context;
    void (*away)(void *context);
    void *away_context;
    embed_atomic_u32 away_state;
} CliSerialCall;

// One state's owner: the places and the ring over them, and its turnstiles, zeros at rest. Then the next ticket that a
// caller takes, and 1 once the owner started. The wake that every wait sleeps on, and the thread of the owner. Then the next
// ticket that the owner pops, and the call that it runs now, which the owner alone reads and writes
typedef struct
{
    EmbedTicketRingSlot slots[1u << CLI_SERIAL_SHIFT];
    EmbedTicketRing ring;
    EmbedTurnstiles turnstiles;
    embed_atomic_u32 ticket;
    embed_atomic_u32 started;
    CliWake wake;
    CliThread thread;
    embed_u32 taken;
    CliSerialCall *current;
} CliSerial;

// the owner of a state at rest, a static CliSerial named `name_`
#define CLI_SERIAL_INIT(name_)                                                                                         \
    {.ring = {.mask = (1u << CLI_SERIAL_SHIFT) - 1u, .slots = (name_).slots}, .wake = CLI_WAKE_INIT}

// `run` called with `context` on the thread of the owner of `serial`, after every call of a ticket before it. The call
// returns once `run` returned
void cli_serial_run(CliSerial *serial, void (*run)(void *context), void *context);

// `run` called with `context` on the thread of the caller of the call that the owner of `serial` runs now. The owner
// runs the calls after it until `run` returned. The owner alone calls this, inside a call. `run` reads none
// of the state of the owner. The state can change while `run` runs
void cli_serial_away(CliSerial *serial, void (*run)(void *context), void *context);

#endif
