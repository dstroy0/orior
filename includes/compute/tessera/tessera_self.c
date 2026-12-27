// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera.h"

#define TESSERA_SELF_ADAPTERS 16u
#define TESSERA_SELF_LOCAL_SEGMENTS 0
#define TESSERA_SELF_CORES 64u
#define TESSERA_SELF_RESERVED_CORES 2ULL

// dxcore's kernel-mode thunks, arranged as d3dkmthk.h positions them out
typedef struct
{
    unsigned int low;
    int high;
} TesseraKmtLuid;

typedef struct
{
    unsigned int adapter;
    TesseraKmtLuid luid;
    unsigned int sources;
    int precise_present_regions;
} TesseraKmtAdapter;

typedef struct
{
    unsigned int count;
    TesseraKmtAdapter *adapters;
} TesseraKmtAdapters;

typedef struct
{
    void *process;
    unsigned int adapter;
    int segment_group;
    unsigned long long budget;
    unsigned long long usage;
    unsigned long long reservation;
    unsigned long long available;
    unsigned int physical_adapter;
} TesseraKmtVideoMemory;

typedef int (*TesseraKmtEnumerate)(TesseraKmtAdapters *adapters);
typedef int (*TesseraKmtQuery)(TesseraKmtVideoMemory *memory);

int tessera_self_paravirtual(void)
{
#if defined(_WIN32)
    return 0;
#else
    // WSL runs the device through the Windows driver: its NVML lists no process's memory, and its dxg driver answers
    // a process only about itself
    char release[256];
    PlatformFile *const kernel = platform_file_open("/proc/sys/kernel/osrelease", "r");
    const int read =
        (kernel != EMBED_NULL) && (platform_file_text_read(release, EMBED_SIZEOF(release), kernel) != EMBED_NULL);
    if (kernel != EMBED_NULL)
    {
        platform_file_close(kernel);
    }
    return read &&
           ((EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = release, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "microsoft", .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .ci = EMBED_FALSE) != EMBED_NULL) ||
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = release, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "WSL", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != EMBED_NULL));
#endif
}

int tessera_self_measure(unsigned long long luid, unsigned long long *used)
{
    *used = 0ULL;
#if defined(_WIN32)
    (void)luid;
    return 0;
#else
    // the dedicated bytes of this process on the adapter: the adapter whose LUID the caller gives, or the only adapter
    // there is
    void *library = platform_library_opened("libdxcore.so");
    library = (library != EMBED_NULL) ? library : platform_library_opened("/usr/lib/wsl/lib/libdxcore.so");
    if (library == EMBED_NULL)
    {
        return 0;
    }
    // the address of each symbol is the function that the library exports under that name
    TesseraKmtEnumerate enumerate = EMBED_NULL;
    TesseraKmtQuery query = EMBED_NULL;
    *(void **)&enumerate = platform_library_symbol(library, "D3DKMTEnumAdapters2");
    *(void **)&query = platform_library_symbol(library, "D3DKMTQueryVideoMemoryInfo");
    TesseraKmtAdapter adapters[TESSERA_SELF_ADAPTERS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = adapters, .bytes = EMBED_SIZEOF(adapters), .val = 0);
    TesseraKmtAdapters listed = {TESSERA_SELF_ADAPTERS, adapters};
    int ok = (enumerate != EMBED_NULL) && (query != EMBED_NULL) && (enumerate(&listed) == 0) && (listed.count != 0u);
    int chosen = -1;
    for (unsigned int at = 0u; ok && (at < listed.count); at += 1u)
    {
        // the LUID's high part is a signed long whose bits form the upper word
        const unsigned long long named =
            ((unsigned long long)(unsigned int)adapters[at].luid.high << 32u) | adapters[at].luid.low;
        // an adapter index below sixteen fits an int
        chosen = ((luid != 0ULL) && (named == luid)) ? (int)at : chosen;
    }
    chosen = ((chosen < 0) && (luid == 0ULL) && (listed.count == 1u)) ? 0 : chosen;
    ok = ok && (chosen >= 0);
    if (ok)
    {
        TesseraKmtVideoMemory memory;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &memory, .bytes = EMBED_SIZEOF(memory), .val = 0);
        memory.process = EMBED_NULL;
        memory.adapter = adapters[chosen].adapter;
        memory.segment_group = TESSERA_SELF_LOCAL_SEGMENTS;
        ok = query(&memory) == 0;
        *used = ok ? memory.usage : 0ULL;
    }
    platform_library_closed(library);
    return ok;
#endif
}

int tessera_device_names_host(const unsigned char device[TESSERA_DEVICE_BYTES])
{
    return EMBED_CALL(memor.run, MemoriaCfg, .src = device, .bytes = TESSERA_DEVICE_BYTES, .val = 0u) ==
           TESSERA_DEVICE_BYTES;
}

unsigned long long tessera_self_host_mask(void)
{
    unsigned long long cores[TESSERA_SELF_CORES];
    const unsigned int count = platform_processor_cores(cores, TESSERA_SELF_CORES);
    if (count == 0u)
    {
        return 0ULL;
    }
    unsigned long long reserved = TESSERA_SELF_RESERVED_CORES;
    char named_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const named =
        (platform_environment("TESSERA_HOST_RESERVED_CORES", named_text, EMBED_SIZEOF(named_text)) != 0ULL)
            ? named_text
            : EMBED_NULL;
    if ((named != EMBED_NULL) && (named[0] != '\0'))
    {
        const char *end = EMBED_NULL;
        const unsigned long long value =
            EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = named, .end = &end, .base = 10);
        reserved = (*end == '\0') ? value : reserved;
    }
    // one core at least is always left to the jobs
    reserved = (reserved < count) ? reserved : (count - 1u);
    unsigned long long affinity = 0ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        affinity |= cores[at];
    }
    // the reserved cores are the last ones, by their lowest logical processor
    for (unsigned long long taken = 0ULL; taken < reserved; taken += 1ULL)
    {
        unsigned int last = 0u;
        unsigned long long last_lowest = 0ULL;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned long long lowest = cores[at] & (~cores[at] + 1ULL);
            if (lowest > last_lowest)
            {
                last = at;
                last_lowest = lowest;
            }
        }
        affinity &= ~cores[last];
        cores[last] = 0ULL;
    }
    return affinity;
}
