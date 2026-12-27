// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_jobs.c: the servers' work done off the thread that requests it. That is a server stopped, a file checked by a
// checker or by orior's own reading, the tree checked whole, and the tree read.
//
// The jobs wait on the ring of the workers of includes/base/job_ring. A dispatcher writes the bytes of the job into a
// movable cell of their size, and pushes the token of the cell. A worker reads the job into a cell of its own call.
// Then it runs the job and gives both cells back. The workers start as the first jobs come
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/job_ring/job_workers.h"
#include "../../base/pool/pool.h"
#include "servers_internal.h"

#include "../../program/command_line/rings.h"

// the threads that take the jobs
#define SERVERS_WORKERS 8u

// A job's head as its movable cell holds it, the job's bytes after it: what runs it and its bytes' size
typedef struct
{
    ServersJob run;
    unsigned long long size;
} JobsCell;

// A job run from its cell, which a worker popped. No caller waits for a worker. Thus each job holds a pass of the pool
// from its read to the release of its cells. A worker holds no pass while it sleeps, and the close of the pool drains
// the jobs that run alone. Where the pool closed first, the process ends. The answer is then 0, and the worker ends
static int jobs_ran(void *popped)
{
    const CarcerMovableEntry *const cell = popped;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    JobsCell job = {EMBED_NULL, 0ULL};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &job, .bytes = EMBED_SIZEOF(job)});
    char *const bytes = g_platform_guard->temporary_buf_alloc((job.size != 0ULL) ? job.size : 1ULL, g_servers_owner);
    if ((bytes != EMBED_NULL) && (job.size != 0ULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = cell, .offset = EMBED_SIZEOF(job), .dst = bytes, .bytes = (embed_word)job.size});
    }
    if (bytes != EMBED_NULL)
    {
        EMBED_CALL(job.run, ServersJobCfg, .job = bytes, .size = job.size);
    }
    g_platform_guard->buf_release(bytes, g_servers_owner);
    (void)g_platform_guard->movable_buf_release(cell, g_servers_owner);
    platform_pool_pass_left(&pass);
    return 1;
}

// the workers of the jobs, their ring over the part of the jobs in the rings block, put in place as the process starts
static JobWorkers s_workers = JOB_WORKERS_INIT(jobs_ran, EMBED_NULL, SERVERS_JOBS_RING_SHIFT);

int servers_later(const ServersRunCtx *args)
{
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(JobsCell) + args->size, g_servers_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    const JobsCell head = {args->run, args->size};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)});
    if (args->size != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = cell, .offset = EMBED_SIZEOF(head), .src = args->job, .bytes = (embed_word)args->size});
    }
    return EMBED_CALL(servers_run_size_internal.later_dispatch, ServersRunSizeCtx, .run = args->run, .cell = cell,
                      .size = args->size);
}

int servers_later_dispatch(const ServersRunSizeCtx *args)
{
    const CarcerMovableEntry *const cell = args->cell;
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // Explicit cast gives the token of the cell to the ring, which carries it to the worker unread
    const embed_u32 ticket = job_workers_push(&s_workers, (void *)(embed_word)cell);
    // one worker more for each of the first jobs. A thread that could not start leaves the jobs to the others
    (void)job_workers_started(&s_workers, (ticket < SERVERS_WORKERS) ? (ticket + 1u) : SERVERS_WORKERS);
    return 1;
}

int servers_jobs_idle(void)
{
    return job_workers_idle(&s_workers);
}

void servers_jobs_positioned(void)
{
    s_workers.jobs.slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_SERVERS_JOBS);
}
