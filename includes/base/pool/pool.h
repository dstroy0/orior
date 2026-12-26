// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pool.h: the CLI's memory, the one pool of the platform (platform_pool.h). Every take and release goes through the
// platform's guard. It carries the owner that the cell counts to (platform_places.h). The CLI opens and empties the
// pool for each of its requests. It writes the reports of the cellblock's peaks and of each owner's counts to the
// telemetry (pool.c)
#ifndef POOL_H
#define POOL_H
#include "../../platform/owners.h"
#include "../../platform/platform_pool.h"
#include "locus_carcerum/locus_carcerum.h"
#include "verba_scribo/verba_linea.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the pool that every program is on: the max bytes that its two ends occupy at once, as the cellblock's own peaks read
// them. The call rounds it up to the next 32 MiB. The system gives the bytes as the call first makes the pool
#define POOL_BYTES ((256ULL << 20u) + (32ULL << 20u))
// The bounds of the window's budget for its pool, in MiB, and the setting that holds the budget. The window reads the
// setting as it starts, before the pool is there
#define POOL_BUDGET_LEAST_MIB (POOL_BYTES >> 20u)
#define POOL_BUDGET_MOST_MIB 65536ULL
#define POOL_BUDGET_KEY "memory-budget"

    // The window's pool from the setting POOL_BUDGET_KEY in orior's settings, up to the next 32 MiB. The call reads
    // the settings into a static buffer and takes no cell, as the pool is not there yet. It gives the bytes of the
    // pool whole, the regions of the temporary tier among them. Each program has regions of its own size, and thus the
    // program takes them off. The call gives POOL_BYTES where the settings hold no budget, where the budget is past
    // the bounds, or where the settings are past the buffer
    unsigned long long pool_budget_bytes(void);

    // the pool opened at the first call and emptied for a request of `bytes`, which the pool has to cover. 1, or 0
    // where a cell is still out or the request is past it. Every program empties its pool before its first take
    int pool_made(unsigned long long bytes);

    // the pool's bytes and the cellblock's two peaks, read off its state, each 0 where the build tracks none
    void pool_report(unsigned long long *pool, unsigned long long *persistent, unsigned long long *temporary);
    // the cellblock's own report, `<pool's bytes> <persistent peak> <temporary peak>`, read off its state, written
    // into `out`, each peak 0 where the build tracks none (MMGR_ENABLE_HW_MEM_CAPACITY_CB); and an owner's,
    // `<pool's bytes> <its peak> 0`
    void pool_usage_write(VerbaLinea *out);
    void pool_owner_usage_write(const CellOwner *owner, VerbaLinea *out);
    // every owner of the table, a line each, in the table's order: the audit of who owns what in the cellblock. Each
    // line holds its name, the bytes that it has in use, and the max that it had, with a tab between them
    void pool_owners_write(VerbaLinea *out);
    // a report appended as the record `cells/<name>` to the run this process is a member of, and nothing where it is a
    // member of none
    void pool_reported(const char *name, const VerbaLinea *report);
    // at a command's end: the cellblock's peaks recorded as `cells/pool_cells` and each owner's as `cells/<name>`, to
    // the run this process is a member of
    void pool_peaks_report(void);
    // MMgr's telemetry to the error stream, from the window's main thread on its memory tick. The line is
    // `cells telemetry <pool> <in use> <persistent peak> <temporary peak> <queue> <lane passes>`. Each owner whose
    // in-use count moved since the last line gets `cells owner <name> <in use> <peak>`, and each owner whose passes
    // through the turnstiles moved gets `cells touches <name> <passes>`
    void pool_telemetry_log(void);
    // The movable cells moved down into the free runs below them. The free bytes are then the gap between the tiers,
    // which pool_idle_released gives back. The call can take long, and a worker of a job ring makes it for the window
    void pool_compacted(void);
    // the pages of the cellblock that no cell holds, given back to the system. That is the gap between the tiers and
    // each region's room above its depth. The call cuts them to whole pages, and only where a span holds 64 KiB or
    // more. The working set then reads the live cells, not every page that a take touched. The call waits on
    // the system. Thus a worker of a job ring makes it for the window (gui_memory.c)
    void pool_idle_released(void);

#ifdef __cplusplus
}
#endif

#endif
