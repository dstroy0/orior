// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_work.c: the workers that wait for git, and the ring of their works (git_work.h)
#include "git_work.h"

#include "../../../../includes/platform/platform.h"

// The workers. The second one reads a list while the first one waits for a remote. Then the works in flight as a shift.
// Each module has at most one work of a type in flight, and thus the ring holds them all
#define GIT_WORK_WORKERS 2u
#define GIT_WORK_SHIFT 4u

// A work run to its end. Where the pool closed first, the process ends, and the worker ends too
static int git_work_ran(void *job)
{
    // Explicit cast reads the job as the work that the push gave
    CliGitWork *const work = (CliGitWork *)job;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    // the owner can begin the work again as soon as `ran` is 1, and thus the wake comes out of the record first
    void (*const woken)(void) = work->woken;
    work->run(work->context);
    platform_pool_pass_left(&pass);
    EMBED_ATOMIC_STORE(&work->ran, 1u);
    if (woken != EMBED_NULL)
    {
        woken();
    }
    return 1;
}

static EmbedTicketRingSlot s_git_work_jobs[1u << GIT_WORK_SHIFT];
static JobWorkers s_git_workers = JOB_WORKERS_INIT(git_work_ran, s_git_work_jobs, GIT_WORK_SHIFT);

int cli_git_work_begin(CliGitWork *work)
{
    if (work->going)
    {
        return 1;
    }
    if (job_workers_started(&s_git_workers, GIT_WORK_WORKERS) == 0u)
    {
        return 0;
    }
    EMBED_ATOMIC_STORE(&work->ran, 0u);
    work->going = 1;
    work->ticket = job_workers_push(&s_git_workers, work);
    return 1;
}

int cli_git_work_waited(CliGitWork *work)
{
    if (!work->going)
    {
        return 0;
    }
    job_workers_waited(&s_git_workers, work->ticket);
    work->going = 0;
    return 1;
}

int cli_git_work_ended(CliGitWork *work)
{
    return work->going && (EMBED_ATOMIC_LOAD(&work->ran) != 0u) && cli_git_work_waited(work);
}
