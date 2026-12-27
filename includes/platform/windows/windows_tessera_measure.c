// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_tessera_measure.c: the calls of tessera's measure on Windows. A process watched through a handle of it, and
// the device memory of each process from the performance counters of GPU process memory
#include "../../compute/engine/engine_tessera_measure/engine_tessera_measure_calls.h"
#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if (defined(_WIN32))
#define NOMINMAX
#include <pdh.h>
#include <pdhmsg.h>
#include <windows.h>

struct TesseraProcess
{
    unsigned long long pid;
    HANDLE handle;
};

struct TesseraCounters
{
    PDH_HQUERY query;
    PDH_HCOUNTER counter;
};

TesseraProcess *tessera_process_open(unsigned long long pid)
{
    // The daemon watches a process across many calls until tessera_process_release, and no call holds that life. The
    // record thus goes on the persistent tier
    TesseraProcess *const process = (TesseraProcess *)platform_cell_cleared(
        1u, EMBED_SIZEOF(TesseraProcess), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (process == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    process->pid = pid;
    // a process id fits the 32 bits Windows gives it
    process->handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, (DWORD)pid);
    if (process->handle == EMBED_NULL)
    {
        platform_cell_released(process, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return process;
}

int tessera_process_lives(const TesseraProcess *process)
{
    return WaitForSingleObject(process->handle, 0u) == WAIT_TIMEOUT;
}

void tessera_process_release(TesseraProcess *process)
{
    if (process == EMBED_NULL)
    {
        return;
    }
    CloseHandle(process->handle);
    platform_cell_released(process, platform_place_g_program_owner);
}

TesseraCounters *tessera_counters_open(void)
{
    // The daemon reads its counters across many calls until tessera_counters_close, and no call holds that life. The
    // counters thus go on the persistent tier
    TesseraCounters *const counters = (TesseraCounters *)platform_cell_cleared(
        1u, EMBED_SIZEOF(TesseraCounters), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (counters == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const int ok = (PdhOpenQueryA(EMBED_NULL, 0u, &counters->query) == ERROR_SUCCESS) &&
                   (PdhAddEnglishCounterA(counters->query, "\\GPU Process Memory(*)\\Dedicated Usage", 0u,
                                          &counters->counter) == ERROR_SUCCESS);
    if (!ok)
    {
        tessera_counters_close(counters);
        return EMBED_NULL;
    }
    return counters;
}

void tessera_counters_close(TesseraCounters *counters)
{
    if (counters == EMBED_NULL)
    {
        return;
    }
    if (counters->query != EMBED_NULL)
    {
        PdhCloseQuery(counters->query);
    }
    platform_cell_released(counters, platform_place_g_program_owner);
}

// The number after `label` in the name of a counter's instance, in decimal or after 0x in hex, into `value`. 1, or 0
// where the name holds no such label or no digit after it
static int tessera_instance_field(const char *name, const char *label, unsigned long long *value)
{
    const char *const found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = label, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if (found == EMBED_NULL)
    {
        return 0;
    }
    const char *const start =
        found + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = label, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const int hexadecimal = (start[0] == '0') && ((start[1] == 'x') || (start[1] == 'X'));
    const char *end = EMBED_NULL;
    *value = EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = hexadecimal ? (start + 2) : start, .end = &end,
                        .base = hexadecimal ? 16 : 10);
    return end != (hexadecimal ? (start + 2) : start);
}

// The adapter's LUID in the name of a counter's instance, as luid_0xHIGH_0xLOW, into `luid`: 1, or 0 where the name
// holds none
static int tessera_instance_luid(const char *name, unsigned long long *luid)
{
    const char *const found = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                         .other = "luid_", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    unsigned long long high = 0ULL;
    unsigned long long low = 0ULL;
    if ((found == EMBED_NULL) || !tessera_instance_field(found, "luid_", &high))
    {
        return 0;
    }
    const char *const second =
        EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = found + 5, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "_0x",
                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    if ((second == EMBED_NULL) || !tessera_instance_field(second, "_", &low))
    {
        return 0;
    }
    *luid = (high << 32u) | (low & 0xFFFFFFFFULL);
    return 1;
}

int tessera_counters_read(TesseraCounters *counters, unsigned long long pid, unsigned long long luid,
                          unsigned long long *used)
{
    if (PdhCollectQueryData(counters->query) != ERROR_SUCCESS)
    {
        return 0;
    }
    DWORD bytes = 0u;
    DWORD count = 0u;
    PDH_STATUS status = PdhGetFormattedCounterArrayA(counters->counter, PDH_FMT_LARGE, &bytes, &count, EMBED_NULL);
    if (status != (PDH_STATUS)PDH_MORE_DATA)
    {
        return status == ERROR_SUCCESS;
    }
    PDH_FMT_COUNTERVALUE_ITEM_A *const items = (PDH_FMT_COUNTERVALUE_ITEM_A *)platform_cell_taken(
        (unsigned long long)(bytes), (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (items == EMBED_NULL)
    {
        return 0;
    }
    status = PdhGetFormattedCounterArrayA(counters->counter, PDH_FMT_LARGE, &bytes, &count, items);
    int ok = status == ERROR_SUCCESS;
    for (DWORD at = 0u; ok && (at < count); at += 1u)
    {
        unsigned long long owner = 0ULL;
        unsigned long long named_luid = 0ULL;
        const int named = tessera_instance_field(items[at].szName, "pid_", &owner) &&
                          tessera_instance_luid(items[at].szName, &named_luid);
        if (named && (owner == pid) && (named_luid == luid) && (items[at].FmtValue.largeValue > 0))
        {
            // a positive byte count read as a signed large value is exact unsigned
            *used += (unsigned long long)items[at].FmtValue.largeValue;
        }
    }
    platform_cell_released(items, (unsigned int)platform_place_g_engine_owner);
    return ok;
}
#endif
