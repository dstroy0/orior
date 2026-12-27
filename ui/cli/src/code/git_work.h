// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_work.h: the work that waits for git, on workers of the job ring. The thread of the window begins a work and goes
// on. The worker wakes the window at the end, and a later step takes the result (git_work.c)
#ifndef CLI_GIT_WORK_H
#define CLI_GIT_WORK_H
#include "../../../../includes/base/job_ring/job_workers.h"
#include "embed_atomic.h"

// One work, static in the module that owns it:
//
// - `run` with `context`: what the worker runs. It reads and writes the record at `context` alone, and no claim that
//   the owner can hold while it waits
// - `woken`: what the worker calls at the end, EMBED_NULL for nothing
// - `going`: 1 from the begin until the owner takes the end. The owner alone reads and writes it
// - `ran`: 1 as the run ended
// - `ticket`: the place of the work in the ring
typedef struct
{
    void (*run)(void *context);
    void *context;
    void (*woken)(void);
    int going;
    embed_atomic_u32 ran;
    embed_u32 ticket;
} CliGitWork;

// `work` given to a worker, where it does not go on already. 1, or 0 where no worker runs, and the caller then runs the
// work itself
int cli_git_work_begin(CliGitWork *work);
// 1 once as the run of `work` ended, and its record is then the owner's again
int cli_git_work_ended(CliGitWork *work);
// the wait for the end of `work`, where it goes on. 1 where it did, and its record is then the owner's again
int cli_git_work_waited(CliGitWork *work);

#endif
