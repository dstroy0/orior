// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// job.c: each launch of the carrier is a job on the tessera daemon of the part. The daemon admits the job against the
// measured room of the part. Thus the daemon decides which launch of which process goes to the part, and when. The
// job declares the cases, the answers and the container of its launch. The daemon counts with it the room that the
// process already holds.
//
// The signum of the job is the hash of its container. The shape copies src/sims/cu/sim_job.cu
#include "cubin_run_internal.h"

#include "../../../../engine/runtime/daemon/tessera.h"
#include "../../../../engine/runtime/obsignatio/obsignatio.h"
#include "memoria_operor/memoria_operor.h"

// the grace of a reservation, the sweep of the measure, and the idle time of the daemon, as a sim takes them
#define CUBIN_RUN_JOB_GRACE_MICROSECONDS 2000000ULL
#define CUBIN_RUN_JOB_SWEEP_MICROSECONDS 20000ULL
#define CUBIN_RUN_JOB_IDLE_MICROSECONDS 5000000ULL

// the job of the launch under way, NULL between two launches
static TesseraClient *s_job;

int cubin_run_job_admitted(const unsigned char *container, unsigned long long container_size,
                           unsigned long long declared)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = sizeof(submit), .val = 0);
    char daemon[ENGINE_PATH_CAPACITY];
    PlatformDeviceIdentity identity;
    const ObsignatioSignumRequest signum = {
        container, container_size, NULL, OBSIGNATIO_MODE_HASH, submit.signum.bytes, ENGINE_SIGNUM_BYTES, &error};
    if (!tessera_path_daemon(daemon, sizeof(daemon)) || !platform_device_identity_read(&identity) ||
        (obsignatio_signum(&signum) != 0L))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = submit.device, .src = identity.uuid, .bytes = TESSERA_DEVICE_BYTES);
#if defined(_WIN32)
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &submit.luid, .src = identity.luid, .bytes = sizeof(submit.luid));
#endif
    submit.declared = declared;
    submit.grace_microseconds = CUBIN_RUN_JOB_GRACE_MICROSECONDS;
    submit.sweep_microseconds = CUBIN_RUN_JOB_SWEEP_MICROSECONDS;
    submit.idle_microseconds = CUBIN_RUN_JOB_IDLE_MICROSECONDS;
    char override_text[PLATFORM_ENVIRONMENT_BYTES];
    submit.override_budget =
        (platform_environment("TESSERA_OVERRIDE", override_text, sizeof(override_text)) != 0ULL) ? 1u : 0u;
    submit.daemon_path = daemon;
    submit.error = &error;
    // the submit waits until the job fits the room of the part. A job over its recorded peak waits for the override
    TesseraTicket ticket;
    TesseraClient *client = NULL;
    const int submitted = tessera_job_submit(&submit, &client, &ticket) == 0L;
    int admitted = submitted;
    if (submitted && (ticket.over_budget != 0u))
    {
        admitted = (tessera_job_wait(client, &ticket, &error) == 0L) && (ticket.lost == 0u);
    }
    if (!admitted)
    {
        // a job that the daemon took and never admitted goes back, and a submit that failed holds no job
        if (submitted)
        {
            (void)tessera_job_release(client, &ticket, &error);
        }
        return 0;
    }
    s_job = client;
    return 1;
}

void cubin_run_job_released(void)
{
    if (s_job == NULL)
    {
        return;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    TesseraTicket ticket;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ticket, .bytes = sizeof(ticket), .val = 0);
    (void)tessera_job_release(s_job, &ticket, &error);
    s_job = NULL;
}
