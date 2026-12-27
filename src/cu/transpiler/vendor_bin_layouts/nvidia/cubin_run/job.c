// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job.c: the carrier is one job on the tessera daemon of the part, from its first question to the end of the process.
// The daemon admits the job against the measured room of the part. The process takes its device storage before it
// submits, and the daemon counts that storage as located. Thus the job declares 0 on top. The sweeps measure the
// module that the driver loads for each question, and the recorded peak keeps it.
//
// The daemon refuses at once a job that needs more than the whole part. A job that other memory blocks waits, and the
// daemon measures the part again at each sweep of the job.
//
// The signum of the job is the hash of the name of the carrier. The shape copies src/sims/cu/sim_job.cu
#include "cubin_run_internal.h"

#include "../../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../../includes/codecs/obsignatio/obsignatio.h"
#include "../../../../../../includes/compute/tessera/tessera.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the grace of a reservation and the sweep of the measure, as a sim takes them
#define CUBIN_RUN_JOB_GRACE_MICROSECONDS 2000000ULL
#define CUBIN_RUN_JOB_SWEEP_MICROSECONDS 20000ULL
// the max wait of a carrier on standby for the room of the part. The daemon admits a job that fits at its submit. A
// carrier on standby that finds no room in this wait holds no job and ends
#define CUBIN_RUN_STANDBY_WAIT_MICROSECONDS 1000000ULL

// the text that the signum of the job hashes. Each process of the carrier is the same job
static const unsigned char s_job_name[] = "cubin_run";

// the job of the process, EMBED_NULL before its first question and after the release
static TesseraClient *s_job;

// The note of a job that the daemon did not admit. A refusal gives the bytes that the job needs and the room that the
// device can give it. A job over its budget gives the peak of its signum, and whether its grace ended. Any other
// failure gives the type of the error, its module and its line, and the time that the submit waited
static void cubin_run_job_noted(const TesseraTicket *ticket, const EngineError *error)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    if (ticket->needed != 0ULL)
    {
        mmgr_line_put(&engine_note.line, "the tessera daemon refused the job: it needs ");
        mmgr_line_decimal(&engine_note.line, ticket->needed, 1u);
        mmgr_line_put(&engine_note.line, " bytes, and the device can give ");
        mmgr_line_decimal(&engine_note.line, ticket->room, 1u);
    }
    else if (ticket->over_budget != 0u)
    {
        mmgr_line_put(&engine_note.line, "the tessera daemon held the job over the peak of its signum, ");
        mmgr_line_decimal(&engine_note.line, ticket->last_peak, 1u);
        mmgr_line_put(&engine_note.line, (ticket->lost != 0u) ? " bytes, and its grace ended" : " bytes");
    }
    else
    {
        mmgr_line_put(&engine_note.line, "the tessera daemon did not admit the job: error ");
        mmgr_line_decimal(&engine_note.line, (unsigned long long)error->type, 0u);
        mmgr_line_put(&engine_note.line, " of module ");
        mmgr_line_decimal(&engine_note.line, (unsigned long long)error->module, 0u);
        mmgr_line_put(&engine_note.line, " at line ");
        mmgr_line_decimal(&engine_note.line, (unsigned long long)error->site, 0u);
        mmgr_line_put(&engine_note.line, ", status ");
        mmgr_line_decimal_signed(&engine_note.line, (embed_i64)error->status);
        mmgr_line_put(&engine_note.line, ", after ");
        mmgr_line_decimal(&engine_note.line, ticket->waited, 1u);
        mmgr_line_put(&engine_note.line, " us");
    }
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

int cubin_run_job_admitted(int standby)
{
    if (s_job != EMBED_NULL)
    {
        return 1;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    TesseraJobSubmit submit;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &submit, .bytes = EMBED_SIZEOF(submit), .val = 0);
    TesseraTicket ticket;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ticket, .bytes = EMBED_SIZEOF(ticket), .val = 0);
    PlatformDeviceIdentity identity;
    const ObsignatioSignumRequest signum = {
        s_job_name,          EMBED_SIZEOF(s_job_name) - 1u, EMBED_NULL, OBSIGNATIO_MODE_HASH,
        submit.signum.bytes, ENGINE_SIGNUM_BYTES,           &error};
    if (!platform_device_identity_read(&identity) || (obsignatio_signum(&signum) != 0L))
    {
        cubin_run_job_noted(&ticket, &error);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = submit.device, .src = identity.uuid, .bytes = TESSERA_DEVICE_BYTES);
#if defined(_WIN32)
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &submit.luid, .src = identity.luid, .bytes = EMBED_SIZEOF(submit.luid));
#endif
    submit.declared = 0ULL;
    submit.grace_microseconds = CUBIN_RUN_JOB_GRACE_MICROSECONDS;
    submit.sweep_microseconds = CUBIN_RUN_JOB_SWEEP_MICROSECONDS;
    char override_text[PLATFORM_ENVIRONMENT_BYTES];
    submit.override_budget =
        (platform_environment("TESSERA_OVERRIDE", override_text, EMBED_SIZEOF(override_text)) != 0ULL) ? 1u : 0u;
    submit.error = &error;
    submit.waiting_microseconds = standby ? CUBIN_RUN_STANDBY_WAIT_MICROSECONDS : 0ULL;
    // the submit waits until the job fits the room of the part. A job over its recorded peak waits for the override. A
    // carrier on standby waits for neither: it holds no place that the carrier which follows the list waits behind
    TesseraClient *client = EMBED_NULL;
    const int submitted = tessera_job_submit(&submit, &client, &ticket) == 0L;
    int admitted = submitted && (!standby || (ticket.over_budget == 0u));
    if (submitted && !standby && (ticket.over_budget != 0u))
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
        cubin_run_job_noted(&ticket, &error);
        return 0;
    }
    s_job = client;
    return 1;
}

void cubin_run_job_released(void)
{
    if (s_job == EMBED_NULL)
    {
        return;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    TesseraTicket ticket;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &ticket, .bytes = EMBED_SIZEOF(ticket), .val = 0);
    (void)tessera_job_release(s_job, &ticket, &error);
    s_job = EMBED_NULL;
}
