// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_memory.c: the working set of the program and the release of the free pages (gui_memory.h)
#include "gui_memory.h"
#include "../../../includes/base/job_ring/job_workers.h"
#include "window_texts.h"

// The bytes of the working set at the last read, and the time of the next release at the earliest. Then the least
// working set after the last release, and the time of the last input. Last, whether a worker has a release that the
// window did not see end yet
static struct
{
    unsigned long long bytes;
    unsigned long long due_ms;
    unsigned long long released_bytes;
    unsigned long long input_ms;
    int releasing;
} s_memory;

// The release of the free pages, as the one job of a worker. The worker compacts the pool first, because the holes
// between the cells go back only as part of the gap. The system can take seconds over the pages. Where the pool closed
// first, the process ends. The answer is then 0, and the worker ends
static int gui_memory_release_ran(void *job)
{
    (void)job;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    pool_compacted();
    pool_idle_released();
    platform_pool_pass_left(&pass);
    return 1;
}

// the worker of the release and the places of its ring, of which one job at most is in flight
#define GUI_MEMORY_JOBS_SHIFT 1u
static EmbedTicketRingSlot s_release_jobs[1u << GUI_MEMORY_JOBS_SHIFT];
static JobWorkers s_release_worker = JOB_WORKERS_INIT(gui_memory_release_ran, s_release_jobs, GUI_MEMORY_JOBS_SHIFT);

// the bytes of the working set now, 0 where the system does not give them
static unsigned long long gui_memory_measured(void)
{
    ProcessMemory measured;
    return EMBED_CALL(pid_internal.process_memory, PidCtx, .pid = process_own(), .memory = &measured) ? measured.working
                                                                                                      : 0ULL;
}

unsigned long long gui_memory_bytes(void)
{
    return s_memory.bytes;
}

void gui_memory_input(void)
{
    s_memory.input_ms = clock_milliseconds();
}

int gui_memory_read(void)
{
    const unsigned long long was = s_memory.bytes;
    s_memory.bytes = gui_memory_measured();
    if (s_memory.releasing && job_workers_idle(&s_release_worker))
    {
        s_memory.releasing = 0;
        s_memory.released_bytes = s_memory.bytes;
    }
    s_memory.released_bytes = (s_memory.bytes < s_memory.released_bytes) ? s_memory.bytes : s_memory.released_bytes;
    return (s_memory.bytes / MEMORY_TENTH) != (was / MEMORY_TENTH);
}

void gui_memory_release(const GuiMemoryCfg *args)
{
    if (args->now_ms < s_memory.due_ms)
    {
        return;
    }
    if (cli_door_commands_telemetry())
    {
        pool_telemetry_log();
    }
    if (!s_memory.releasing && (args->now_ms >= s_memory.input_ms + MEMORY_MS) &&
        (s_memory.bytes >= s_memory.released_bytes + MEMORY_GROWN) &&
        (job_workers_started(&s_release_worker, 1u) != 0u))
    {
        s_memory.releasing = 1;
        (void)job_workers_push(&s_release_worker, &s_memory);
    }
    s_memory.due_ms = args->now_ms + MEMORY_MS;
}
