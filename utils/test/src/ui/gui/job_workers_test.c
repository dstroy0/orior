// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_workers_test.c: the check of the workers of a job ring. A ring of four places takes many laps of jobs. Each job
// runs once, and its caller has it back after the wait for its ticket. Then the ring is idle. A second start of the
// same count starts no thread, and a count past the most stops at the most
#include "../../../../../includes/base/job_ring/job_workers.h"
#include "../cli/cli_check.h"

// the places of the ring as a shift, the jobs of a round, and the rounds
#define TEST_SHIFT 2u
#define TEST_JOBS 4u
#define TEST_ROUNDS 2000u

// a job of the check: the times that it ran
typedef struct
{
    embed_u32 ran;
} TestJob;

static EmbedTicketRingSlot s_slots[1u << TEST_SHIFT];

static int job_ran(void *supplied)
{
    // Explicit cast takes the pointer that the push gave as the job of the check
    TestJob *const job = (TestJob *)supplied;
    job->ran += 1u;
    return 1;
}

static JobWorkers s_workers = JOB_WORKERS_INIT(job_ran, s_slots, TEST_SHIFT);

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    cli_check(job_workers_idle(&s_workers), "a ring with no job is idle");
    cli_check(job_workers_started(&s_workers, 3u) == 3u, "three workers start");
    cli_check(job_workers_started(&s_workers, 3u) == 3u, "a second start of the same count starts no thread");
    unsigned int once = 0u;
    for (unsigned int round = 0u; round < TEST_ROUNDS; round += 1u)
    {
        // The jobs are locals of the round. Thus a worker that reads a job after its ticket ended reads another round
        TestJob jobs[TEST_JOBS] = {{0u}};
        embed_u32 ticket[TEST_JOBS];
        for (unsigned int at = 0u; at < TEST_JOBS; at += 1u)
        {
            ticket[at] = job_workers_push(&s_workers, &jobs[at]);
        }
        for (unsigned int at = 0u; at < TEST_JOBS; at += 1u)
        {
            job_workers_waited(&s_workers, ticket[at]);
            once += (jobs[at].ran == 1u) ? 1u : 0u;
        }
    }
    cli_check(once == (TEST_ROUNDS * TEST_JOBS), "each job ran once before the wait for its ticket ended");
    cli_check(job_workers_started(&s_workers, JOB_WORKERS_MOST + 5u) == JOB_WORKERS_MOST,
              "a count past the most stops at the most");
    return cli_on_check();
}
