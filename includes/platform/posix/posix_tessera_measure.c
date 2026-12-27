// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_tessera_measure.c: the calls of tessera's measure on Linux and macOS. A process watched through a descriptor
// of it where the kernel gives one, and its start time from /proc. The system gives no counters of device memory here,
// and NVML lists each process instead
#include "../../compute/engine/engine_tessera_measure/engine_tessera_measure_calls.h"
#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if (!defined(_WIN32))
#include "posix_kernel.h"

struct TesseraProcess
{
    unsigned long long pid;
    int descriptor;
    unsigned long long started;
};

// the start time of the process `pid`, the twenty-second field of its stat file, or 0 where it has none
static unsigned long long tessera_started(unsigned long long pid)
{
    char path[PLATFORM_ENVIRONMENT_PATH_BYTES];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, "/proc/");
        mmgr_line_decimal(&buffer_line, pid, 1u);
        mmgr_line_put(&buffer_line, "/stat");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const stat = platform_file_open(path, "r");
    if (stat == EMBED_NULL)
    {
        return 0ULL;
    }
    char line[PLATFORM_ENVIRONMENT_PATH_BYTES];
    const int read = platform_file_text_read(line, EMBED_SIZEOF(line), stat) != EMBED_NULL;
    platform_file_close(stat);
    const char *const after_name = read ? EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line,
                                                     .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ')')
                                        : EMBED_NULL;
    if (after_name == EMBED_NULL)
    {
        return 0ULL;
    }
    const char *field = after_name + 2;
    for (unsigned int skipped = 0u; (field != EMBED_NULL) && (skipped < 19u); skipped += 1u)
    {
        field = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ');
        field = (field != EMBED_NULL) ? (field + 1) : EMBED_NULL;
    }
    return (field != EMBED_NULL)
               ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = field, .end = EMBED_NULL, .base = 10)
               : 0ULL;
}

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
#if defined(SYS_pidfd_open)
    // a process id fits the kernel_pid the kernel gives it
    process->descriptor = (int)syscall(SYS_pidfd_open, (kernel_pid)pid, 0u);
#else
    process->descriptor = -1;
#endif
    process->started = tessera_started(pid);
    if ((process->descriptor < 0) && (process->started == 0ULL))
    {
        platform_cell_released(process, platform_place_g_program_owner);
        return EMBED_NULL;
    }
    return process;
}

int tessera_process_lives(const TesseraProcess *process)
{
    if (process->descriptor >= 0)
    {
        KernelWait watch;
        watch.fd = process->descriptor;
        watch.events = KERNEL_POLLIN;
        watch.revents = 0;
        return kernel_poll(&watch, 1u, 0) == 0;
    }
    return tessera_started(process->pid) == process->started;
}

void tessera_process_release(TesseraProcess *process)
{
    if (process == EMBED_NULL)
    {
        return;
    }
    if (process->descriptor >= 0)
    {
        kernel_close(process->descriptor);
    }
    platform_cell_released(process, platform_place_g_program_owner);
}

TesseraCounters *tessera_counters_open(void)
{
    return EMBED_NULL;
}

int tessera_counters_read(TesseraCounters *counters, unsigned long long pid, unsigned long long luid,
                          unsigned long long *used)
{
    (void)counters;
    (void)pid;
    (void)luid;
    (void)used;
    return 0;
}

void tessera_counters_close(TesseraCounters *counters)
{
    (void)counters;
}
#endif
