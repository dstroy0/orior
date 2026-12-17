// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_client_jobs.c: self reports, and the submit, wait and release of jobs
//
// the internal header comes first, since it sets the macros of the system before any header
#include "tessera_client_internal.h"

#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)
static int tessera_self_report(const TesseraClient *client)
{
    unsigned long long used = 0ULL;
    if (!tessera_self_measure(client->luid, &used))
    {
        return 0;
    }
    TesseraFrame frame;
    tessera_frame_start(client, &frame, TESSERA_REQUEST_MEASURED);
    frame.measured = used;
    return tessera_send(client, &frame);
}

static void tessera_self_run(void *argument)
{
    TesseraClient *const client = (TesseraClient *)argument;
    for (;;)
    {
        tessera_self_report(client);
        const unsigned long long until = platform_clock_ns() + (client->sweep_microseconds * 1000ULL);
        for (;;)
        {
            if (EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &client->stopping) != 0u)
            {
                return;
            }
            const unsigned long long now = platform_clock_ns();
            if (now >= until)
            {
                break;
            }
            // Explicit cast carries a span below the sweep as the nanoseconds of the wait
            (void)EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = &client->stopping, .old_value = 0u,
                             .nanoseconds = (embed_word)(until - now));
        }
    }
}
#endif

static void tessera_self_begin(TesseraClient *client, const TesseraTicket *ticket)
{
#if defined(_WIN32)
    (void)client;
    (void)ticket;
#else
    // an admitted job on a paravirtual device reports its own bytes from now until its release. A host job reports its
    // processors itself (tessera_job_report)
    if ((ticket->over_budget == 0u) && (ticket->lost == 0u) && !client->measuring &&
        !tessera_device_names_host(client->device) && tessera_self_paravirtual())
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &client->stopping, .value = 0u);
        client->measuring = platform_worker_started(&client->measurer, tessera_self_run, client);
    }
#endif
}

static void tessera_self_end(TesseraClient *client)
{
#if defined(_WIN32)
    (void)client;
#else
    if (!client->measuring)
    {
        return;
    }
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &client->stopping, .value = 1u);
    EMBED_CALL(embed_word_wake, EmbedWordWakeCfg, .word = &client->stopping);
    platform_worker_joined(&client->measurer);
    client->measuring = 0;
    // the last reading goes in before the release: the peak tracked covers the whole run
    tessera_self_report(client);
#endif
}

static void tessera_client_end(TesseraClient *client)
{
    if (client == NULL)
    {
        return;
    }
    tessera_self_end(client);
#if defined(_WIN32)
    if (client->pipe != INVALID_HANDLE_VALUE)
    {
        CloseHandle(client->pipe);
    }
#else
    if (client->socket_descriptor >= 0)
    {
        kernel_close(client->socket_descriptor);
    }
#endif
    platform_cell_released(client, platform_place_g_program_owner);
}

// the daemon's answer, waited for until `deadline` where it is not 0
static long tessera_decided(TesseraClient *client, TesseraTicket *ticket, unsigned long long deadline,
                            EngineError *error)
{
    for (;;)
    {
        TesseraFrame frame;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &frame, .bytes = sizeof(frame), .val = 0);
        if (!TESSERA_CHECK((tessera_readable(client, deadline) == 1) && tessera_receive(client, &frame), client, error,
                           ENGINE_ERROR_RESOURCE))
        {
            return TESSERA_ERROR;
        }
        if (frame.type == TESSERA_NOTICE_GREW)
        {
            ticket->grown_to = (frame.measured > ticket->grown_to) ? frame.measured : ticket->grown_to;
            continue;
        }
        if (frame.type == TESSERA_NOTICE_REFUSED)
        {
            // the daemon dropped the job: it needs more than the whole device
            ticket->needed = frame.bytes;
            ticket->room = frame.measured;
            TESSERA_CHECK(0, &frame, error, ENGINE_ERROR_RESOURCE);
            return TESSERA_ERROR;
        }
        client->identity = frame.identity;
        ticket->identity = frame.identity;
        ticket->last_peak = frame.measured;
        if (frame.type == TESSERA_NOTICE_ADMITTED)
        {
            ticket->over_budget = 0u;
            ticket->granted = frame.bytes;
            // the admission names the whole declaration: the bytes the process allocated as it requested, then the
            // job's own
            ticket->located = (frame.declared > client->declared) ? (frame.declared - client->declared) : 0ULL;
            return 0L;
        }
        if (frame.type == TESSERA_NOTICE_OVER_BUDGET)
        {
            ticket->over_budget = 1u;
            return 0L;
        }
        if (frame.type == TESSERA_NOTICE_LOST)
        {
            ticket->over_budget = 0u;
            ticket->lost = 1u;
            // The job saves its work in the user's own folder of tessera, which the daemon never writes. The client
            // makes it, open to the user alone
            char root[ENGINE_PATH_CAPACITY];
            const int named = tessera_path_root(root, sizeof(root)) &&
                              tessera_path_lost(root, client->device, frame.identity, &client->signum,
                                                ticket->lost_path, ENGINE_PATH_CAPACITY) &&
                              platform_folders_made(ticket->lost_path, 0700u);
            return TESSERA_CHECK(named, ticket, error, ENGINE_ERROR_REQUEST) ? 0L : TESSERA_ERROR;
        }
        TESSERA_CHECK(0, &frame, error, ENGINE_ERROR_REQUEST);
        return TESSERA_ERROR;
    }
}

long tessera_job_submit(const TesseraJobSubmit *submit, TesseraClient **client, TesseraTicket *ticket)
{
    *client = NULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ticket, .bytes = sizeof(*ticket), .val = 0);
    // a declaration of 0 is a job whose process already holds all that it needs
    if (!TESSERA_CHECK((submit->sweep_microseconds != 0ULL) && (submit->override_budget <= 1u), submit, submit->error,
                       ENGINE_ERROR_REQUEST))
    {
        return TESSERA_ERROR;
    }
    TesseraClient *const made =
        (TesseraClient *)platform_cell_cleared(1u, sizeof(TesseraClient), platform_place_g_program_owner, 0);
    if (!TESSERA_CHECK(made != NULL, submit, submit->error, ENGINE_ERROR_RESOURCE))
    {
        return TESSERA_ERROR;
    }
#if defined(_WIN32)
    made->pipe = INVALID_HANDLE_VALUE;
#else
    made->socket_descriptor = -1;
#endif
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = made->device, .src = submit->device, .bytes = TESSERA_DEVICE_BYTES);
    made->luid = submit->luid;
    made->signum = submit->signum;
    made->declared = submit->declared;
    made->sweep_microseconds = submit->sweep_microseconds;
    _Alignas(8) char endpoint[ENGINE_PATH_CAPACITY];
    if (!TESSERA_CHECK(tessera_path_endpoint(endpoint, ENGINE_PATH_CAPACITY), submit, submit->error,
                       ENGINE_ERROR_REQUEST))
    {
        tessera_client_end(made);
        return TESSERA_ERROR;
    }
    // The system's daemon answers at its endpoint, which its service makes, and no client starts one. The client
    // sends a frame only to the daemon that it trusts
    const int connected =
        (tessera_connect(made, endpoint) == TESSERA_CONNECT_MADE) && tessera_daemon_trusted(made, endpoint);
    if (!TESSERA_CHECK(connected, endpoint, submit->error, ENGINE_ERROR_RESOURCE))
    {
        tessera_client_end(made);
        return TESSERA_ERROR;
    }
    TesseraFrame frame;
    tessera_frame_start(made, &frame, TESSERA_REQUEST_SUBMIT);
    // a submit's identity names the job that this process runs inside, which tessera_run passes down, 0 for none
    char parent_text[PLATFORM_ENVIRONMENT_BYTES];
    const char *parent_end = NULL;
    frame.identity =
        (platform_environment(TESSERA_JOB_VARIABLE, parent_text, sizeof(parent_text)) != 0ULL)
            ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = parent_text, .end = &parent_end, .base = 10)
            : 0ULL;
    frame.override_budget = submit->override_budget;
    frame.declared = submit->declared;
    frame.grace_microseconds = submit->grace_microseconds;
    frame.sweep_microseconds = submit->sweep_microseconds;
    // where no one measures a pid from outside, the process reports the bytes that it already allocated as it
    // requests. A host job is on nothing, because the processors that it uses count only after it runs
    unsigned long long located = 0ULL;
    if (!tessera_device_names_host(submit->device) && tessera_self_paravirtual() &&
        tessera_self_measure(submit->luid, &located))
    {
        frame.measured = located;
    }
    const unsigned long long submitted_at = tessera_client_now();
    const unsigned long long deadline =
        (submit->waiting_microseconds != 0ULL) ? (submitted_at + submit->waiting_microseconds) : 0ULL;
    const int sent = TESSERA_CHECK(tessera_send(made, &frame), made, submit->error, ENGINE_ERROR_RESOURCE);
    const long decided = sent ? tessera_decided(made, ticket, deadline, submit->error) : TESSERA_ERROR;
    ticket->waited = tessera_client_now() - submitted_at;
    if (decided == TESSERA_ERROR)
    {
        tessera_client_end(made);
        return TESSERA_ERROR;
    }
    tessera_self_begin(made, ticket);
    *client = made;
    return 0L;
}

long tessera_job_override(TesseraClient *client, TesseraTicket *ticket, EngineError *error)
{
    if (!TESSERA_CHECK(ticket->over_budget != 0u, ticket, error, ENGINE_ERROR_REQUEST))
    {
        return TESSERA_ERROR;
    }
    TesseraFrame frame;
    tessera_frame_start(client, &frame, TESSERA_REQUEST_OVERRIDE);
    frame.override_budget = 1u;
    if (!TESSERA_CHECK(tessera_send(client, &frame), client, error, ENGINE_ERROR_RESOURCE))
    {
        return TESSERA_ERROR;
    }
    const long decided = tessera_decided(client, ticket, 0ULL, error);
    if (decided == 0L)
    {
        tessera_self_begin(client, ticket);
    }
    return decided;
}

long tessera_job_wait(TesseraClient *client, TesseraTicket *ticket, EngineError *error)
{
    if (!TESSERA_CHECK(ticket->over_budget != 0u, ticket, error, ENGINE_ERROR_REQUEST))
    {
        return TESSERA_ERROR;
    }
    const long decided = tessera_decided(client, ticket, 0ULL, error);
    if (decided == 0L)
    {
        tessera_self_begin(client, ticket);
    }
    return decided;
}

long tessera_job_precalc_saved(TesseraClient *client, EngineError *error)
{
    TesseraFrame frame;
    tessera_frame_start(client, &frame, TESSERA_REQUEST_PRECALC_SAVED);
    const int sent = TESSERA_CHECK(tessera_send(client, &frame), client, error, ENGINE_ERROR_RESOURCE);
    const int answered = sent && TESSERA_CHECK(tessera_receive(client, &frame), client, error, ENGINE_ERROR_RESOURCE) &&
                         TESSERA_CHECK(frame.type == TESSERA_NOTICE_RELEASED, &frame, error, ENGINE_ERROR_REQUEST);
    tessera_client_end(client);
    return answered ? 0L : TESSERA_ERROR;
}

// 1 when a whole frame from the daemon waits for a read, read with no block
static int tessera_waiting(const TesseraClient *client)
{
#if defined(_WIN32)
    DWORD available = 0u;
    return PeekNamedPipe(client->pipe, NULL, 0u, NULL, &available, NULL) && (available >= TESSERA_FRAME_BYTES);
#else
    KernelWait watch;
    watch.fd = client->socket_descriptor;
    watch.events = KERNEL_POLLIN;
    watch.revents = 0;
    return kernel_poll(&watch, 1u, 0) > 0;
#endif
}

long tessera_job_report(const TesseraClient *client, TesseraTicket *ticket, unsigned long long measured,
                        EngineError *error)
{
    TesseraFrame frame;
    tessera_frame_start(client, &frame, TESSERA_REQUEST_MEASURED);
    frame.measured = measured;
    if (!TESSERA_CHECK(tessera_send(client, &frame), client, error, ENGINE_ERROR_RESOURCE))
    {
        return TESSERA_ERROR;
    }
    // a report gets no answer, but the daemon reports back the growth that it shows. The call reads each report as it
    // waits, and leaves none to fill the pipe while the daemon waits to write the next
    while (tessera_waiting(client))
    {
        if (!TESSERA_CHECK(tessera_receive(client, &frame), client, error, ENGINE_ERROR_RESOURCE) ||
            !TESSERA_CHECK(frame.type == TESSERA_NOTICE_GREW, &frame, error, ENGINE_ERROR_REQUEST))
        {
            return TESSERA_ERROR;
        }
        ticket->grown_to = (frame.measured > ticket->grown_to) ? frame.measured : ticket->grown_to;
    }
    return 0L;
}

long tessera_job_release(TesseraClient *client, TesseraTicket *ticket, EngineError *error)
{
    tessera_self_end(client);
    TesseraFrame frame;
    tessera_frame_start(client, &frame, TESSERA_REQUEST_RELEASE);
    int ok = TESSERA_CHECK(tessera_send(client, &frame), client, error, ENGINE_ERROR_RESOURCE);
    while (ok)
    {
        ok = TESSERA_CHECK(tessera_receive(client, &frame), client, error, ENGINE_ERROR_RESOURCE);
        if (ok && (frame.type == TESSERA_NOTICE_GREW))
        {
            ticket->grown_to = (frame.measured > ticket->grown_to) ? frame.measured : ticket->grown_to;
            continue;
        }
        ok = ok && TESSERA_CHECK(frame.type == TESSERA_NOTICE_RELEASED, &frame, error, ENGINE_ERROR_REQUEST);
        if (ok)
        {
            ticket->granted = frame.bytes;
            ticket->last_peak = frame.measured;
            break;
        }
    }
    tessera_client_end(client);
    return ok ? 0L : TESSERA_ERROR;
}
