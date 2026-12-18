// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The ledger of the host daemon. Each decision comes from tessera_ledger_core.h, the source that the tessera of the
// device runs too. Before a decision that can add a job, a tracked peak or a deadline, the ledger grows each array. It
// grows it to the max that the decision can add. The ledger leaves an array that does not grow to the core, which gives
// an error where it needs the array.
#include "tessera_ledger.h"
#include "../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_ledger_core.h"

// `items` grown to contain `wanted` of `size` bytes each, its capacity doubled until it does
static int tessera_grow(void **items, unsigned long long *capacity, unsigned long long wanted, size_t size)
{
    if (wanted <= *capacity)
    {
        return 1;
    }
    unsigned long long grown_capacity = (*capacity == 0ULL) ? 1ULL : *capacity;
    while (grown_capacity < wanted)
    {
        grown_capacity *= 2ULL;
    }
    // The array grows across the calls of the daemon and lasts until the ledger ends. The temporary tier would leave a
    // hole at each growth: the persistent tier
    void *const grown = platform_cell_grown(*items, (size_t)*capacity * size, (size_t)grown_capacity * size,
                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (grown == NULL)
    {
        return 0;
    }
    *items = grown;
    *capacity = grown_capacity;
    return 1;
}

// each of the ledger's arrays grown to the max a call of `type` can add
static int tessera_reserve(TesseraLedger *ledger, TesseraCallType type)
{
    const TesseraCapacity needed = tessera_core_capacity(ledger, type);
    const int jobs = tessera_grow((void **)&ledger->jobs, &ledger->job_capacity, needed.jobs, sizeof(TesseraJob));
    const int history =
        tessera_grow((void **)&ledger->history, &ledger->history_capacity, needed.history, sizeof(TesseraHistory));
    const int heap = tessera_grow((void **)&ledger->heap, &ledger->heap_capacity, needed.heap, sizeof(TesseraDeadline));
    return jobs && history && heap;
}

int tessera_ledger_open(TesseraLedger *ledger)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ledger, .bytes = sizeof(*ledger), .val = 0);
    ledger->next_identity = 1ULL;
    return 1;
}

void tessera_ledger_close(TesseraLedger *ledger)
{
    platform_cell_released(ledger->jobs, platform_place_g_program_owner);
    platform_cell_released(ledger->history, platform_place_g_program_owner);
    platform_cell_released(ledger->heap, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ledger, .bytes = sizeof(*ledger), .val = 0);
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
    (void)tessera_reserve(ledger, TESSERA_CALL_SUBMIT);
    return tessera_core_submit(ledger, request, now, identity, event);
}

int tessera_ledger_override(TesseraLedger *ledger, unsigned long long identity, unsigned long long now)
{
    (void)tessera_reserve(ledger, TESSERA_CALL_OVERRIDE);
    return tessera_core_override(ledger, identity, now);
}

int tessera_ledger_measure(const TesseraLedger *ledger, unsigned long long identity, unsigned long long used,
                           TesseraEvent *event)
{
    return tessera_core_measure(ledger, identity, used, event);
}

int tessera_ledger_remember(TesseraLedger *ledger, const TesseraHistory *entry)
{
    (void)tessera_reserve(ledger, TESSERA_CALL_REMEMBER);
    return tessera_core_remember(ledger, entry);
}

int tessera_ledger_release(TesseraLedger *ledger, unsigned long long identity, unsigned long long now, int finished)
{
    (void)tessera_reserve(ledger, TESSERA_CALL_RELEASE);
    return tessera_core_release(ledger, identity, now, finished);
}

int tessera_ledger_idle(TesseraLedger *ledger, unsigned long long now, unsigned long long idle_microseconds)
{
    (void)tessera_reserve(ledger, TESSERA_CALL_IDLE);
    return tessera_core_idle(ledger, now, idle_microseconds);
}

unsigned long long tessera_ledger_admit(TesseraLedger *ledger, unsigned long long now, TesseraEvent *events,
                                        unsigned long long start_limit)
{
    (void)tessera_reserve(ledger, TESSERA_CALL_ADMIT);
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
    (void)tessera_reserve(ledger, call->type);
    tessera_core_call(ledger, call, answer);
}
