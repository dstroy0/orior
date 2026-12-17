// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "tessera.h"
#include "tessera_text.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#endif

#define TESSERA_SELF_ADAPTERS 16u
#define TESSERA_SELF_LOCAL_SEGMENTS 0
#define TESSERA_SELF_CORES 64u
#define TESSERA_SELF_RESERVED_CORES 2ULL

#if !defined(_WIN32)
_Alignas(8) static const char s_self_hex_digits[] = "0123456789abcdef";
#endif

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
    const int read = (kernel != NULL) && (platform_file_text_read(release, sizeof(release), kernel) != NULL);
    if (kernel != NULL)
    {
        platform_file_close(kernel);
    }
    return read &&
           ((EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = release, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "microsoft", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != NULL) ||
            (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = release, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "WSL", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE) != NULL));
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
    library = (library != NULL) ? library : platform_library_opened("/usr/lib/wsl/lib/libdxcore.so");
    if (library == NULL)
    {
        return 0;
    }
    // the address of each symbol is the function that the library exports under that name
    TesseraKmtEnumerate enumerate = NULL;
    TesseraKmtQuery query = NULL;
    *(void **)&enumerate = platform_library_symbol(library, "D3DKMTEnumAdapters2");
    *(void **)&query = platform_library_symbol(library, "D3DKMTQueryVideoMemoryInfo");
    TesseraKmtAdapter adapters[TESSERA_SELF_ADAPTERS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = adapters, .bytes = sizeof(adapters), .val = 0);
    TesseraKmtAdapters listed = {TESSERA_SELF_ADAPTERS, adapters};
    int ok = (enumerate != NULL) && (query != NULL) && (enumerate(&listed) == 0) && (listed.count != 0u);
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
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &memory, .bytes = sizeof(memory), .val = 0);
        memory.process = NULL;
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

// the logical processors of each core as one mask, the first sixty-four processors only. The return is how many cores
// the call read
static unsigned int tessera_self_cores(unsigned long long cores[TESSERA_SELF_CORES])
{
    unsigned int count = 0u;
#if defined(_WIN32)
    DWORD length = 0u;
    GetLogicalProcessorInformationEx(RelationProcessorCore, NULL, &length);
    unsigned char *const bytes =
        (length != 0u) ? (unsigned char *)platform_cell_taken(length, platform_place_g_program_owner, 0) : NULL;
    // the call walks the buffer as the records that filled it, each its own Size long
    if ((bytes == NULL) || !GetLogicalProcessorInformationEx(RelationProcessorCore,
                                                             (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)bytes, &length))
    {
        platform_cell_released(bytes, platform_place_g_program_owner);
        return 0u;
    }
    for (DWORD at = 0u; (at < length) && (count < TESSERA_SELF_CORES);)
    {
        // each record starts where the last one's Size ends
        const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *const core =
            (const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)(bytes + at);
        if (core->Size == 0u)
        {
            break;
        }
        if ((core->Relationship == RelationProcessorCore) && (core->Processor.GroupMask[0].Group == 0u))
        {
            // a group's affinity is the machine word, which an unsigned long long represents whole
            cores[count] = (unsigned long long)core->Processor.GroupMask[0].Mask;
            count += 1u;
        }
        at += core->Size;
    }
    platform_cell_released(bytes, platform_place_g_program_owner);
#else
    for (unsigned int processor = 0u; (processor < TESSERA_SELF_CORES) && (count < TESSERA_SELF_CORES); processor += 1u)
    {
        char path[128];
        {
            VerbaLinea buffer_line = mmgr_line_over(path, sizeof(path));
            mmgr_line_put(&buffer_line, "/sys/devices/system/cpu/cpu");
            mmgr_line_decimal(&buffer_line, processor, 1u);
            mmgr_line_put(&buffer_line, "/topology/thread_siblings");
            (void)mmgr_line_finish(&buffer_line);
        }
        PlatformFile *const siblings = platform_file_open(path, "r");
        if (siblings == NULL)
        {
            continue;
        }
        char line[256];
        const int read = platform_file_text_read(line, sizeof(line), siblings) != NULL;
        platform_file_close(siblings);
        // the mask is hex words split by commas, the highest processors first. A shift drops those past sixty-four
        unsigned long long affinity = 0ULL;
        const char *walk = read ? line : "";
        while (walk[0] != '\0')
        {
            // a comma or the newline carries no part of the mask
            walk += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = s_self_hex_digits);
            const size_t digits = tessera_hex_span(walk, PLATFORM_TEXT_TO_TERMINATOR);
            // the last sixteen digits of a word are all that the mask keeps
            const unsigned int kept = (digits < 16u) ? (unsigned int)digits : 16u;
            const unsigned long long word = (kept != 0u) ? tessera_hex_value(walk + (digits - kept), kept) : 0ULL;
            affinity = ((4u * digits) >= 64u) ? word : ((affinity << (4u * digits)) | word);
            walk += digits;
        }
        int known = affinity == 0ULL;
        for (unsigned int at = 0u; !known && (at < count); at += 1u)
        {
            known = cores[at] == affinity;
        }
        if (!known)
        {
            cores[count] = affinity;
            count += 1u;
        }
    }
#endif
    return count;
}

unsigned long long tessera_self_host_mask(void)
{
    unsigned long long cores[TESSERA_SELF_CORES];
    const unsigned int count = tessera_self_cores(cores);
    if (count == 0u)
    {
        return 0ULL;
    }
    unsigned long long reserved = TESSERA_SELF_RESERVED_CORES;
    char named_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *const named =
        (platform_environment("TESSERA_HOST_RESERVED_CORES", named_text, sizeof(named_text)) != 0ULL) ? named_text
                                                                                                      : NULL;
    if ((named != NULL) && (named[0] != '\0'))
    {
        const char *end = NULL;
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
