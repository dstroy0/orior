// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The ledger of the host daemon. Each decision comes from tessera_ledger_core.h, the source that the tessera of the
// device runs too. The arrays of the ledger lie in the room of its caller, each at its bound. A decision that would
// pass a bound gets the answer full from the core.
#include "tessera_ledger.h"
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_ledger_core.h"

int tessera_ledger_open(TesseraLedger *ledger, TesseraLedgerRoom *room)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ledger, .bytes = EMBED_SIZEOF(*ledger), .val = 0);
    if (room == EMBED_NULL)
    {
        return 0;
    }
    ledger->jobs = room->jobs;
    ledger->job_capacity = TESSERA_LEDGER_JOBS;
    ledger->history = room->history;
    ledger->history_capacity = TESSERA_LEDGER_HISTORY;
    ledger->heap = room->heap;
    ledger->heap_capacity = TESSERA_LEDGER_DEADLINES;
    ledger->next_identity = 1ULL;
    return 1;
}

void tessera_ledger_close(TesseraLedger *ledger)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ledger, .bytes = EMBED_SIZEOF(*ledger), .val = 0);
}

void tessera_ledger_device(TesseraLedger *ledger, unsigned int device, unsigned long long capacity,
                           unsigned long long in_use)
{
    tessera_core_device(ledger, device, capacity, in_use);
}

long long tessera_ledger_headroom(const TesseraLedger *ledger, unsigned int device)
{
    return tessera_core_headroom(ledger, device);
}

const TesseraJob *tessera_ledger_job(const TesseraLedger *ledger, unsigned long long identity)
{
    return tessera_core_find(ledger, identity);
}

const TesseraHistory *tessera_ledger_history(const TesseraLedger *ledger, const EngineSignum *owner,
                                             const EngineSignum *signum)
{
    return tessera_core_history(ledger, owner, signum);
}

unsigned long long tessera_ledger_wants(const TesseraLedger *ledger, const TesseraJob *job)
{
    return tessera_core_wants(ledger, job);
}

int tessera_ledger_submit(TesseraLedger *ledger, const TesseraJobRequest *request, unsigned long long now,
                          unsigned long long *identity, TesseraEvent *event)
{
    return tessera_core_submit(ledger, request, now, identity, event);
}

int tessera_ledger_override(TesseraLedger *ledger, unsigned long long identity, unsigned long long now)
{
    return tessera_core_override(ledger, identity, now);
}

int tessera_ledger_measure(const TesseraLedger *ledger, unsigned long long identity, unsigned long long used,
                           TesseraEvent *event)
{
    return tessera_core_measure(ledger, identity, used, event);
}

int tessera_ledger_remember(TesseraLedger *ledger, const TesseraHistory *entry)
{
    return tessera_core_remember(ledger, entry);
}

int tessera_ledger_release(TesseraLedger *ledger, unsigned long long identity, unsigned long long now, int finished)
{
    return tessera_core_release(ledger, identity, now, finished);
}

int tessera_ledger_idle(TesseraLedger *ledger, unsigned long long now, unsigned long long idle_microseconds)
{
    return tessera_core_idle(ledger, now, idle_microseconds);
}

unsigned long long tessera_ledger_admit(TesseraLedger *ledger, unsigned long long now, TesseraEvent *events,
                                        unsigned long long start_limit)
{
    return tessera_core_admit(ledger, now, events, start_limit);
}

int tessera_ledger_next(const TesseraLedger *ledger, TesseraDeadline *root)
{
    return tessera_core_next(ledger, root);
}

int tessera_ledger_fire(TesseraLedger *ledger, unsigned long long now, TesseraEvent *event)
{
    return tessera_core_fire(ledger, now, event);
}

void tessera_ledger_call(TesseraLedger *ledger, const TesseraCall *call, TesseraAnswer *answer)
{
    tessera_core_call(ledger, call, answer);
}
