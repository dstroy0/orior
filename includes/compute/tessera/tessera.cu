// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// The tessera of the device (tessera_device.h): the decisions of the ledger, made on the device by one thread. They
// come from the source that the ledger of the host daemon uses for them (tessera_ledger_core.h).
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_device.h"
#include "tessera_job.h"
#include "tessera_ledger_core.h"

#include "../../platform/platform_device.h"
// the owner that the cells of the device's ledger in the pool of the device count to
#define TESSERA_DEVICE_PLACE ((unsigned int)platform_place_g_engine_owner)

// the calls from `first`, made in order by one thread, each answered, until one that the arrays of the ledger cannot
// take. `stopped` is that call, or `count` where the thread made every call
PLATFORM_DEVICE_KERNEL(tessera_device_run, TesseraLedger *ledger, const TesseraCall *calls, unsigned long long first,
                       unsigned long long count, TesseraAnswer *answers, unsigned long long *stopped)
#if defined(__CUDACC__)
{
    unsigned long long at = first;
    while (at < count)
    {
        tessera_core_call(ledger, &calls[at], &answers[at]);
        if (answers[at].full != 0)
        {
            break;
        }
        at += 1ULL;
    }
    *stopped = at;
}
#endif

// One array of the ledger on the device. It is a persistent cell of the device pool, which the device keeps until it
// closes. The call takes it once, at its count
static int tessera_device_array_taken(void **items, unsigned long long *held, unsigned long long count, embed_word size)
{
    if (!tessera_job_persistent_taken(count * size, TESSERA_DEVICE_PLACE, items))
    {
        return 0;
    }
    *held = count;
    return 1;
}

TesseraCapacity tessera_device_capacity(const TesseraCall *calls, unsigned long long count)
{
    // A ledger of the host makes the same calls. Before each call, the count of each array is what the call can add
    // to it. An empty array is not a null pointer, and so each count is 1 at least
    TesseraCapacity most = {1ULL, 1ULL, 1ULL};
    // the arrays of the ledger of the replay, each at its bound, which the replay holds for its one ledger
    static TesseraLedgerRoom s_replay_room;
    TesseraLedger ledger;
    (void)tessera_ledger_open(&ledger, &s_replay_room);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const TesseraCapacity needed = tessera_core_capacity(&ledger, calls[at].type);
        most.jobs = (needed.jobs > most.jobs) ? needed.jobs : most.jobs;
        most.history = (needed.history > most.history) ? needed.history : most.history;
        most.heap = (needed.heap > most.heap) ? needed.heap : most.heap;
        TesseraAnswer answer;
        tessera_ledger_call(&ledger, &calls[at], &answer);
    }
    tessera_ledger_close(&ledger);
    return most;
}

int tessera_device_open(TesseraDevice *device, const TesseraCapacity *capacity)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
    TesseraLedger *const host_ledger = &device->host_ledger;
    host_ledger->next_identity = 1ULL;
    const int ok =
        tessera_device_array_taken((void **)&host_ledger->jobs, &host_ledger->job_capacity, capacity->jobs,
                                   EMBED_SIZEOF(TesseraJob)) &&
        tessera_device_array_taken((void **)&host_ledger->history, &host_ledger->history_capacity, capacity->history,
                                   EMBED_SIZEOF(TesseraHistory)) &&
        tessera_device_array_taken((void **)&host_ledger->heap, &host_ledger->heap_capacity, capacity->heap,
                                   EMBED_SIZEOF(TesseraDeadline)) &&
        tessera_job_persistent_taken(EMBED_SIZEOF(TesseraLedger), TESSERA_DEVICE_PLACE, (void **)&device->ledger) &&
        tessera_job_crossed_into(device->ledger, host_ledger, EMBED_SIZEOF(TesseraLedger));
    if (!ok)
    {
        tessera_device_close(device);
    }
    return ok;
}

void tessera_device_close(TesseraDevice *device)
{
    tessera_job_given(device->ledger, TESSERA_DEVICE_PLACE);
    tessera_job_given(device->host_ledger.heap, TESSERA_DEVICE_PLACE);
    tessera_job_given(device->host_ledger.history, TESSERA_DEVICE_PLACE);
    tessera_job_given(device->host_ledger.jobs, TESSERA_DEVICE_PLACE);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
}

int tessera_device_calls(TesseraDevice *device, const TesseraCall *calls, unsigned long long count,
                         TesseraAnswer *answers)
{
    if (count == 0ULL)
    {
        return 1;
    }
    // The calls cross in. The answers and the call that stopped are temporary cells of the pool of the device. The call
    // gives them back last first before it returns
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, TESSERA_DEVICE_PLACE);
    void *cell[3] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    int ok = tessera_job_cells_in(&cells, calls, count * EMBED_SIZEOF(TesseraCall), &cell[0]) &&
             tessera_job_cells_room(&cells, count * EMBED_SIZEOF(TesseraAnswer), &cell[1]) &&
             tessera_job_cells_room(&cells, EMBED_SIZEOF(unsigned long long), &cell[2]);
    // Explicit casts read each cell as the records that it holds
    const TesseraCall *const device_calls = (const TesseraCall *)cell[0];
    TesseraAnswer *const device_answers = (TesseraAnswer *)cell[1];
    unsigned long long *const stopped = (unsigned long long *)cell[2];
    unsigned long long reached = 0ULL;
    if (ok)
    {
        PLATFORM_DEVICE_LAUNCH(tessera_device_run, 1, 1, 0u, device->ledger, device_calls, 0ULL, count, device_answers,
                               stopped);
        ok = (platform_device_waited()) && tessera_job_crossed_out(&reached, stopped, EMBED_SIZEOF(reached)) &&
             tessera_job_crossed_out(&device->host_ledger, device->ledger, EMBED_SIZEOF(TesseraLedger));
    }
    // a call that passes the arrays, which tessera_device_open took at their count, is a refusal
    ok = ok && (reached == count) &&
         tessera_job_crossed_out(answers, device_answers, count * EMBED_SIZEOF(TesseraAnswer));
    tessera_job_cells_given(&cells);
    return ok;
}

unsigned long long tessera_device_bytes(const TesseraCapacity *capacity, unsigned long long count)
{
    unsigned long long bytes = platform_cell_bytes(capacity->jobs * EMBED_SIZEOF(TesseraJob)) +
                               platform_cell_bytes(capacity->history * EMBED_SIZEOF(TesseraHistory)) +
                               platform_cell_bytes(capacity->heap * EMBED_SIZEOF(TesseraDeadline)) +
                               platform_cell_bytes(EMBED_SIZEOF(TesseraLedger));
    if (count != 0ULL)
    {
        bytes += platform_cell_bytes(count * EMBED_SIZEOF(TesseraCall)) +
                 platform_cell_bytes(count * EMBED_SIZEOF(TesseraAnswer)) +
                 platform_cell_bytes(EMBED_SIZEOF(unsigned long long));
    }
    return bytes;
}

int tessera_device_read(const TesseraDevice *device, TesseraLedger *copy)
{
    TesseraLedger host_ledger;
    if (!tessera_job_crossed_out(&host_ledger, device->ledger, EMBED_SIZEOF(host_ledger)))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = copy, .bytes = EMBED_SIZEOF(*copy), .val = 0);
        return 0;
    }
    *copy = host_ledger;
    // one more of each than it contains, and an empty array is not a null pointer
    copy->job_capacity = host_ledger.job_count + 1ULL;
    copy->history_capacity = host_ledger.history_count + 1ULL;
    copy->heap_capacity = host_ledger.heap_count + 1ULL;
    // The copy lasts past this call until tessera_ledger_close. No call below the caller holds that life: the
    // persistent tier
    copy->jobs = (TesseraJob *)platform_cell_taken((embed_word)copy->job_capacity * EMBED_SIZEOF(TesseraJob),
                                                   platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    copy->history =
        (TesseraHistory *)platform_cell_taken((embed_word)copy->history_capacity * EMBED_SIZEOF(TesseraHistory),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    copy->heap = (TesseraDeadline *)platform_cell_taken((embed_word)copy->heap_capacity * EMBED_SIZEOF(TesseraDeadline),
                                                        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    const int read =
        (copy->jobs != EMBED_NULL) && (copy->history != EMBED_NULL) && (copy->heap != EMBED_NULL) &&
        tessera_job_crossed_out(copy->jobs, host_ledger.jobs, host_ledger.job_count * EMBED_SIZEOF(TesseraJob)) &&
        tessera_job_crossed_out(copy->history, host_ledger.history,
                                host_ledger.history_count * EMBED_SIZEOF(TesseraHistory)) &&
        tessera_job_crossed_out(copy->heap, host_ledger.heap, host_ledger.heap_count * EMBED_SIZEOF(TesseraDeadline));
    if (!read)
    {
        platform_cell_released(copy->jobs, platform_place_g_program_owner);
        platform_cell_released(copy->history, platform_place_g_program_owner);
        platform_cell_released(copy->heap, platform_place_g_program_owner);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = copy, .bytes = EMBED_SIZEOF(*copy), .val = 0);
    }
    return read;
}
