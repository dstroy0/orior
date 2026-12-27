// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "tessera_measure.h"
#include "../../base/exact_types/integers/exact_word.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera_text.h"

#define TESSERA_NVML_SUCCESS 0
#define TESSERA_NVML_INSUFFICIENT_SIZE 7
#define TESSERA_NVML_NOT_AVAILABLE 0xFFFFFFFFFFFFFFFFULL
#define TESSERA_UUID_TEXT 41u

typedef struct
{
    unsigned long long total;
    unsigned long long free;
    unsigned long long used;
} TesseraNvmlMemory;

typedef struct
{
    unsigned int pid;
    unsigned long long used;
    unsigned int gpu_instance;
    unsigned int compute_instance;
} TesseraNvmlProcess;

// the bytes of a UUID's text as NVML writes it, its terminator among them
#define TESSERA_NVML_UUID_BYTES 96u

typedef int (*TesseraNvmlInit)(void);
typedef int (*TesseraNvmlShutdown)(void);
typedef int (*TesseraNvmlHandle)(const char *uuid, void **device);
typedef int (*TesseraNvmlCount)(unsigned int *count);
typedef int (*TesseraNvmlHandleIndex)(unsigned int index, void **device);
typedef int (*TesseraNvmlUuid)(void *device, char *uuid, unsigned int length);
typedef int (*TesseraNvmlMemoryInfo)(void *device, TesseraNvmlMemory *memory);
typedef int (*TesseraNvmlProcesses)(void *device, unsigned int *count, TesseraNvmlProcess *processes);

struct TesseraMeasure
{
    void *library;
    void *device;
    unsigned long long luid;
    TesseraNvmlShutdown shutdown;
    TesseraNvmlMemoryInfo memory_info;
    TesseraNvmlProcesses processes;
    int reported;
    int host;
    unsigned long long host_capacity;
    TesseraCounters *counters;
};

static void *tessera_symbol(void *library, const char *name)
{
    return platform_library_symbol(library, name);
}

// The UUID's five groups of bytes, which a dash divides in its text
#define TESSERA_UUID_GROUPS 5u
static const unsigned int s_tessera_uuid_groups[TESSERA_UUID_GROUPS] = {4u, 2u, 2u, 2u, 6u};

static void tessera_uuid_text(const unsigned char device[TESSERA_DEVICE_BYTES], char text[TESSERA_UUID_TEXT])
{
    VerbaLinea line = mmgr_line_over(text, TESSERA_UUID_TEXT);
    mmgr_line_put(&line, "GPU");
    unsigned int at = 0u;
    for (unsigned int group = 0u; group < TESSERA_UUID_GROUPS; group += 1u)
    {
        mmgr_line_ch(&line, '-');
        tessera_bytes_hex(&line, &device[at], s_tessera_uuid_groups[group]);
        at += s_tessera_uuid_groups[group];
    }
    (void)mmgr_line_finish(&line);
}

// the sixteen bytes of the UUID text `text`, as `GPU-70fc945b-d257-...`, into `device`: 1, or 0 where the text holds
// no thirty-two hex digits after its prefix. A dash can come before each group of the digits
static int tessera_uuid_bytes(const char *text, unsigned char device[TESSERA_DEVICE_BYTES])
{
    const char *walk = text + 4;
    unsigned int at = 0u;
    for (unsigned int group = 0u; group < TESSERA_UUID_GROUPS; group += 1u)
    {
        walk = (walk[0] == '-') ? (walk + 1) : walk;
        if (!tessera_hex_bytes(walk, &device[at], s_tessera_uuid_groups[group]))
        {
            return 0;
        }
        walk += 2u * s_tessera_uuid_groups[group];
        at += s_tessera_uuid_groups[group];
    }
    return 1;
}

unsigned int tessera_measure_devices(unsigned char (*devices)[TESSERA_DEVICE_BYTES], unsigned int capacity)
{
    void *const library = platform_library_opened(TESSERA_NVML_LIBRARY);
    if (library == EMBED_NULL)
    {
        return 0u;
    }
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlInit init = (TesseraNvmlInit)tessera_symbol(library, "nvmlInit_v2");
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlShutdown shutdown = (TesseraNvmlShutdown)tessera_symbol(library, "nvmlShutdown");
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlCount count_read = (TesseraNvmlCount)tessera_symbol(library, "nvmlDeviceGetCount_v2");
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlHandleIndex handle =
        (TesseraNvmlHandleIndex)tessera_symbol(library, "nvmlDeviceGetHandleByIndex_v2");
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlUuid uuid_read = (TesseraNvmlUuid)tessera_symbol(library, "nvmlDeviceGetUUID");
    unsigned int count = 0u;
    const int listed = (init != EMBED_NULL) && (shutdown != EMBED_NULL) && (count_read != EMBED_NULL) &&
                       (handle != EMBED_NULL) && (uuid_read != EMBED_NULL) && (init() == TESSERA_NVML_SUCCESS);
    unsigned int found = 0u;
    if (listed && (count_read(&count) == TESSERA_NVML_SUCCESS))
    {
        for (unsigned int index = 0u; (index < count) && (found < capacity); index += 1u)
        {
            void *device = EMBED_NULL;
            char uuid[TESSERA_NVML_UUID_BYTES];
            if ((handle(index, &device) == TESSERA_NVML_SUCCESS) &&
                (uuid_read(device, uuid, TESSERA_NVML_UUID_BYTES) == TESSERA_NVML_SUCCESS) &&
                tessera_uuid_bytes(uuid, devices[found]))
            {
                found += 1u;
            }
        }
    }
    if (listed)
    {
        shutdown();
    }
    platform_library_closed(library);
    return found;
}

void tessera_measure_luid_set(TesseraMeasure *measure, unsigned long long luid)
{
    measure->luid = luid;
}

int tessera_measure_reported(const TesseraMeasure *measure)
{
    return measure->reported;
}

int tessera_measure_host(const TesseraMeasure *measure)
{
    return measure->host;
}

TesseraMeasure *tessera_measure_open(const unsigned char device[TESSERA_DEVICE_BYTES], unsigned long long luid)
{
    // The measure lasts past this call until tessera_measure_close. No call below the caller holds that life: the
    // persistent tier
    TesseraMeasure *const measure = (TesseraMeasure *)platform_cell_cleared(
        1u, EMBED_SIZEOF(TesseraMeasure), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (measure == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    measure->luid = luid;
    // the host's processors: no library reads them, and each job's process reports its own use
    if (tessera_device_names_host(device))
    {
        const unsigned long long affinity = tessera_self_host_mask();
        measure->host = 1;
        measure->reported = 1;
        // a processor count is at max sixty-four. It converts exactly
        measure->host_capacity = (unsigned long long)exact_word_population(affinity) * TESSERA_HOST_PROCESSOR;
        if (affinity == 0ULL)
        {
            tessera_measure_close(measure);
            return EMBED_NULL;
        }
        return measure;
    }
    // under WSL NVML still reads the device whole, but each job's process reports its own bytes
    measure->reported = tessera_self_paravirtual();
    measure->library = platform_library_opened(TESSERA_NVML_LIBRARY);
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlInit init = (TesseraNvmlInit)tessera_symbol(measure->library, "nvmlInit_v2");
    // the code converts each symbol back to the type that the library exports it with
    const TesseraNvmlHandle handle = (TesseraNvmlHandle)tessera_symbol(measure->library, "nvmlDeviceGetHandleByUUID");
    // the code converts each symbol back to the type that the library exports it with
    measure->shutdown = (TesseraNvmlShutdown)tessera_symbol(measure->library, "nvmlShutdown");
    // the code converts each symbol back to the type that the library exports it with
    measure->memory_info = (TesseraNvmlMemoryInfo)tessera_symbol(measure->library, "nvmlDeviceGetMemoryInfo");
    // the code converts each symbol back to the type that the library exports it with
    measure->processes =
        (TesseraNvmlProcesses)tessera_symbol(measure->library, "nvmlDeviceGetComputeRunningProcesses_v3");
    char uuid[TESSERA_UUID_TEXT];
    tessera_uuid_text(device, uuid);
    int ok = (measure->library != EMBED_NULL) && (init != EMBED_NULL) && (handle != EMBED_NULL) &&
             (measure->shutdown != EMBED_NULL) && (measure->memory_info != EMBED_NULL) &&
             (measure->processes != EMBED_NULL) && (init() == TESSERA_NVML_SUCCESS) &&
             (handle(uuid, &measure->device) == TESSERA_NVML_SUCCESS);
#if defined(_WIN32)
    // Windows counts each process's device memory, and NVML lists no process under WDDM
    measure->counters = ok ? tessera_counters_open() : EMBED_NULL;
    ok = ok && (measure->counters != EMBED_NULL);
#endif
    if (!ok)
    {
        tessera_measure_close(measure);
        return EMBED_NULL;
    }
    return measure;
}

void tessera_measure_close(TesseraMeasure *measure)
{
    if (measure == EMBED_NULL)
    {
        return;
    }
    tessera_counters_close(measure->counters);
    if ((measure->device != EMBED_NULL) && (measure->shutdown != EMBED_NULL))
    {
        measure->shutdown();
    }
    if (measure->library != EMBED_NULL)
    {
        platform_library_closed(measure->library);
    }
    platform_cell_released(measure, platform_place_g_program_owner);
}

int tessera_measure_device(TesseraMeasure *measure, unsigned long long *capacity, unsigned long long *in_use)
{
    if (measure->host)
    {
        *capacity = measure->host_capacity;
        *in_use = 0ULL;
        return 1;
    }
    TesseraNvmlMemory memory;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &memory, .bytes = EMBED_SIZEOF(memory), .val = 0);
    if (measure->memory_info(measure->device, &memory) != TESSERA_NVML_SUCCESS)
    {
        return 0;
    }
    *capacity = memory.total;
    *in_use = memory.used;
    return 1;
}

int tessera_measure_process(TesseraMeasure *measure, unsigned long long pid, unsigned long long *used)
{
    *used = 0ULL;
    // a reported measure reads no pid from outside: that process's own report is for it
    if (measure->reported)
    {
        return 0;
    }
#if defined(_WIN32)
    return tessera_counters_read(measure->counters, pid, measure->luid, used);
#else
    unsigned int count = 0u;
    int status = measure->processes(measure->device, &count, EMBED_NULL);
    if (status == TESSERA_NVML_SUCCESS)
    {
        return 1;
    }
    if (status != TESSERA_NVML_INSUFFICIENT_SIZE)
    {
        return 0;
    }
    TesseraNvmlProcess *const list = (TesseraNvmlProcess *)platform_cell_cleared(
        (unsigned long long)((embed_word)count + 1u), (unsigned long long)(EMBED_SIZEOF(TesseraNvmlProcess)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    if (list == EMBED_NULL)
    {
        return 0;
    }
    count += 1u;
    status = measure->processes(measure->device, &count, list);
    int ok = status == TESSERA_NVML_SUCCESS;
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        if (list[at].pid == pid)
        {
            ok = list[at].used != TESSERA_NVML_NOT_AVAILABLE;
            *used += ok ? list[at].used : 0ULL;
        }
    }
    platform_cell_released(list, (unsigned int)platform_place_g_engine_owner);
    return ok;
#endif
}
