// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_workers.h: the workers of a job ring. A caller pushes its job under the next ticket of a ticket ring of
// embedded_types. The workers take the tickets in turn, and each runs the job of its ticket. The workers live as long
// as the process, and they sleep where no job waits
#ifndef JOB_WORKERS_H
#define JOB_WORKERS_H
#include "../system_calls/system_calls.h"

// the most workers of one ring
#define JOB_WORKERS_MOST 16u

// The ring of the jobs over the places of its owner, behind its turnstiles. Then the next ticket that a caller takes,
// and the next that a worker takes. `ended` counts the jobs that ran to their end. `claimed` counts the workers whose
// start began, and `running` counts those that the system started. The wake moves at each push and each release.
//
// `run` runs one job. Its answer is 1, or 0 where the process ends and the worker takes no more jobs
typedef struct
{
    EmbedTicketRing jobs;
    EmbedTurnstiles turnstiles;
    embed_atomic_u32 ticket;
    embed_atomic_u32 taken;
    embed_atomic_u32 ended;
    embed_atomic_u32 claimed;
    embed_atomic_u32 running;
    Wake wake;
    int (*run)(void *job);
    Thread thread[JOB_WORKERS_MOST];
} JobWorkers;

// static workers that run `run_`, their ring over the 2^shift_ places at `slots_`
#define JOB_WORKERS_INIT(run_, slots_, shift_)                                                                         \
    {.jobs = {.mask = (1u << (shift_)) - 1u, .slots = (slots_)}, .wake = WAKE_INIT, .run = (run_)}

// The workers started until `count` of them began, JOB_WORKERS_MOST at most. The answer is the count that runs. It is
// less than `count` where the system refused a thread (job_workers.c)
embed_u32 job_workers_started(JobWorkers *workers, embed_u32 count);

// `job` pushed under the next ticket, which the call returns. The call waits where the ring holds a lap of jobs. A
// worker must run, or no thread takes the job
embed_u32 job_workers_push(JobWorkers *workers, void *job);

// The wait for the job of `ticket` to end. The worker reads nothing of the job after that, and the caller has it back
void job_workers_waited(JobWorkers *workers, embed_u32 ticket);

// whether each job that a caller pushed ran to its end
int job_workers_idle(const JobWorkers *workers);

#endif
