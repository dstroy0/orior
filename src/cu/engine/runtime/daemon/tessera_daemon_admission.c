// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_daemon_admission.c: frames, admission, the handler and the deadlines. Each runs on the daemon's thread
// the internal header comes first, since it sets the macros of the system before any header
#include "tessera_daemon_internal.h"

#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

_Alignas(8) static const char s_daemon_precalc[] = "precalc saved\n";
_Alignas(8) static const char s_daemon_reason_grace[] = "reserved past its grace time over its signum's last peak";
_Alignas(8) static const char s_daemon_reason_ended[] = "its process ended";

void daemon_frame_start(TesseraFrame *frame, const TesseraDaemonDevice *device, unsigned int type,
                        unsigned long long identity)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .bytes = sizeof(*frame), .val = 0);
    frame->magic = TESSERA_MAGIC;
    frame->version = TESSERA_VERSION;
    frame->type = type;
    if (device != NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = frame->device, .src = device->device, .bytes = TESSERA_DEVICE_BYTES);
        frame->luid = device->luid;
    }
    frame->identity = identity;
}

// the device of the system that `device` names, or NULL where the daemon gates none of that name
static TesseraDaemonDevice *daemon_device_of(const unsigned char device[TESSERA_DEVICE_BYTES])
{
    for (unsigned int at = 0u; at < g_daemon.device_count; at += 1u)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = g_daemon.devices[at].device, .other = device,
                       .bytes = TESSERA_DEVICE_BYTES) == 0)
        {
            return &g_daemon.devices[at];
        }
    }
    return NULL;
}

// the index of `device` in the ledger
static unsigned int daemon_device_index(const TesseraDaemonDevice *device)
{
    // the device points into the table, and its distance from the start is its index
    return (unsigned int)(device - g_daemon.devices);
}

// The peer's decisive notice. The delivery copies the frame into the peer's ring at once. This call therefore sets
// every field of the frame before the delivery
static void daemon_decided(TesseraPeer *peer, unsigned int type, unsigned long long identity, unsigned long long bytes,
                           unsigned long long measured, unsigned long long declared)
{
    daemon_frame_start(&peer->decisive, peer->device, type, identity);
    peer->decisive.signum = peer->signum;
    peer->decisive.bytes = bytes;
    peer->decisive.measured = measured;
    peer->decisive.declared = declared;
    peer->has_decisive = 1;
    daemon_peer_delivered(peer);
}

static void daemon_post(TesseraPeer *peer, unsigned int type, unsigned long long identity, unsigned long long bytes,
                        unsigned long long measured)
{
    daemon_decided(peer, type, identity, bytes, measured, 0ULL);
}

static TesseraPeer *daemon_peer_of(unsigned long long identity)
{
    for (TesseraPeer *peer = g_daemon.peers; peer != NULL; peer = peer->next)
    {
        if ((identity != 0ULL) && (peer->identity == identity))
        {
            return peer;
        }
    }
    return NULL;
}

void daemon_devices_read(void)
{
    for (unsigned int index = 0u; index < g_daemon.device_count; index += 1u)
    {
        TesseraMeasure *const measure = g_daemon.devices[index].measure;
        unsigned long long capacity = 0ULL;
        unsigned long long in_use = 0ULL;
        if (!tessera_measure_device(measure, &capacity, &in_use))
        {
            continue;
        }
        // the jobs that run on the host's processors use them, as each reports. The desktop's own work runs on the
        // cores that the jobs do not get, and the ledger does not count it
        for (unsigned long long at = 0ULL; tessera_measure_host(measure) && (at < g_daemon.ledger.job_count); at += 1ULL)
        {
            const TesseraJob *const job = &g_daemon.ledger.jobs[at];
            in_use += ((job->state == TESSERA_JOB_RUNNING) && (job->request.device == index)) ? job->used : 0ULL;
        }
        tessera_ledger_device(&g_daemon.ledger, index, capacity, in_use);
    }
}

static void daemon_admit(unsigned long long now)
{
    daemon_devices_read();
    const unsigned long long start_limit = g_daemon.ledger.job_count;
    if (start_limit == 0ULL)
    {
        return;
    }
    TesseraEvent *const events = (TesseraEvent *)platform_cell_cleared((unsigned long long)((size_t)start_limit),
                                                                       (unsigned long long)(sizeof(TesseraEvent)),
                                                                       (unsigned int)platform_place_g_engine_owner, 0);
    if (events == NULL)
    {
        return;
    }
    const unsigned long long made = tessera_ledger_admit(&g_daemon.ledger, now, events, start_limit);
    for (unsigned long long at = 0ULL; at < made; at += 1ULL)
    {
        TesseraPeer *const peer = daemon_peer_of(events[at].identity);
        if ((peer != NULL) && (events[at].type == TESSERA_EVENT_REFUSED))
        {
            // the ledger dropped the job, and its client errs with the bytes that it needs and the device's room
            daemon_post(peer, TESSERA_NOTICE_REFUSED, events[at].identity, events[at].bytes, events[at].measured);
            peer->identity = 0ULL;
            continue;
        }
        if (peer != NULL)
        {
            // An admission gives the job its whole declaration as the daemon records it. That is the bytes that its
            // process allocated as it requested, and the bytes that it declared on top
            daemon_decided(peer, TESSERA_NOTICE_ADMITTED, events[at].identity, events[at].bytes, events[at].measured,
                           peer->located + peer->declared);
        }
    }
    platform_cell_released(events, (unsigned int)platform_place_g_engine_owner);
}

void daemon_job_dropped(TesseraPeer *peer, unsigned long long now, const char *reason)
{
    const TesseraJob *const job = tessera_ledger_job(&g_daemon.ledger, peer->identity);
    if (job == NULL)
    {
        return;
    }
    daemon_ticket_write(peer->identity, peer, job->peak, job->used, reason);
    tessera_ledger_release(&g_daemon.ledger, peer->identity, now, 0);
    peer->identity = 0ULL;
    daemon_admit(now);
}

void daemon_handle(TesseraPeer *peer, const TesseraFrame *frame)
{
    const unsigned long long now = daemon_now();
    if (frame->type == TESSERA_REQUEST_SUBMIT)
    {
        // a job names a device of the system, whose LUID the first job on it reports and every later one repeats
        TesseraDaemonDevice *const device = daemon_device_of(frame->device);
        const int known = (device != NULL) && (!device->luid_known || (frame->luid == device->luid));
        // once the system asks the daemon to stop, it admits no new job, and the job's client errs. A declaration of 0
        // is a job whose process already holds all that it needs
        const int acceptable = !daemon_stopping() && (peer->identity == 0ULL) && (peer->lost_identity == 0ULL) &&
                               known && (frame->sweep_microseconds != 0ULL);
        if (acceptable && !device->luid_known)
        {
            device->luid = frame->luid;
            device->luid_known = 1;
            tessera_measure_luid_set(device->measure, frame->luid);
        }
        peer->device = acceptable ? device : peer->device;
        TesseraJobRequest request;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0);
        request.signum = frame->signum;
        request.owner = peer->owner;
        request.declared = frame->declared;
        request.grace_microseconds = frame->grace_microseconds;
        request.sweep_microseconds = frame->sweep_microseconds;
        request.override_budget = frame->override_budget;
        request.device = acceptable ? daemon_device_index(device) : TESSERA_LEDGER_DEVICES;
        // The job that the submit's process runs inside, as tessera_run passes it down. The ledger lends that job's
        // room where it runs on the same device
        request.parent = acceptable ? frame->identity : 0ULL;
        // The bytes that the job's process already allocated as it requests. They hold its context and what it kept
        // from an earlier job. The daemon reads them by its pid, or takes its own report where it reads no pid
        if (acceptable && tessera_measure_reported(device->measure))
        {
            request.located = frame->measured;
        }
        else if (acceptable && !tessera_measure_process(device->measure, peer->pid, &request.located))
        {
            request.located = 0ULL;
        }
        unsigned long long identity = 0ULL;
        TesseraEvent event;
        if (!acceptable || !tessera_ledger_submit(&g_daemon.ledger, &request, now, &identity, &event))
        {
            daemon_post(peer, TESSERA_NOTICE_ERROR, 0ULL, frame->declared, 0ULL);
            return;
        }
        peer->identity = identity;
        peer->signum = frame->signum;
        peer->declared = frame->declared;
        peer->located = request.located;
        peer->grace_microseconds = frame->grace_microseconds;
        peer->sweep_microseconds = frame->sweep_microseconds;
        if (event.type == TESSERA_EVENT_OVER_BUDGET)
        {
            daemon_post(peer, TESSERA_NOTICE_OVER_BUDGET, identity, event.bytes, event.measured);
        }
        daemon_admit(now);
        return;
    }
    if ((frame->type == TESSERA_REQUEST_OVERRIDE) && (frame->identity == peer->identity) &&
        tessera_ledger_override(&g_daemon.ledger, peer->identity, now))
    {
        daemon_admit(now);
        return;
    }
    if ((frame->type == TESSERA_REQUEST_RELEASE) && (frame->identity == peer->identity) && (peer->identity != 0ULL))
    {
        const TesseraJob *const job = tessera_ledger_job(&g_daemon.ledger, peer->identity);
        const unsigned long long reservation = (job != NULL) ? job->reservation : 0ULL;
        const unsigned long long peak = (job != NULL) ? job->peak : 0ULL;
        if ((job != NULL) && tessera_ledger_release(&g_daemon.ledger, peer->identity, now, 1))
        {
            (void)daemon_history_save();
            daemon_post(peer, TESSERA_NOTICE_RELEASED, peer->identity, reservation, peak);
            peer->identity = 0ULL;
            daemon_admit(now);
            return;
        }
    }
    if (frame->type == TESSERA_REQUEST_MEASURED)
    {
        // a process's own report is its measure only where the daemon reads no pid; it gets no answer
        TesseraEvent grew;
        if ((peer->device != NULL) && tessera_measure_reported(peer->device->measure) &&
            (frame->identity == peer->identity) && (peer->identity != 0ULL) &&
            tessera_ledger_measure(&g_daemon.ledger, peer->identity, frame->measured, &grew) &&
            (grew.type == TESSERA_EVENT_GREW))
        {
            peer->grew_to = grew.measured;
            peer->has_grew = 1;
            daemon_peer_delivered(peer);
        }
        daemon_admit(now);
        return;
    }
    if ((frame->type == TESSERA_REQUEST_PRECALC_SAVED) && (peer->lost_identity != 0ULL) &&
        daemon_ticket_note(peer->lost_identity, peer, s_daemon_precalc))
    {
        daemon_post(peer, TESSERA_NOTICE_RELEASED, peer->lost_identity, 0ULL, 0ULL);
        peer->lost_identity = 0ULL;
        return;
    }
    daemon_post(peer, TESSERA_NOTICE_ERROR, frame->identity, 0ULL, 0ULL);
}

void daemon_ended(void)
{
    (void)daemon_history_save();
#if !defined(_WIN32)
    KernelFacts endpoint;
    const int ours = !g_daemon.socket_activated && (kernel_stat(g_daemon.endpoint, &endpoint) == 0) &&
                     (endpoint.st_dev == g_daemon.endpoint_device) && (endpoint.st_ino == g_daemon.endpoint_inode);
    if (ours)
    {
        kernel_unlink(g_daemon.endpoint);
    }
#else
    daemon_service_status_set(SERVICE_STOPPED);
#endif
    platform_process_ended(0);
}

static void daemon_fired(const TesseraEvent *event, unsigned long long now)
{
    if (event->type == TESSERA_EVENT_IDLE)
    {
        if (g_daemon.peer_count == 0ULL)
        {
            daemon_ended();
        }
        return;
    }
    TesseraPeer *const peer = daemon_peer_of(event->identity);
    if (peer == NULL)
    {
        return;
    }
    if (event->type == TESSERA_EVENT_LOST)
    {
        const TesseraHistory *const previous = tessera_ledger_history(&g_daemon.ledger, &peer->owner, &peer->signum);
        const unsigned long long last_peak = (previous != NULL) ? previous->peak : 0ULL;
        daemon_ticket_write(peer->identity, peer, last_peak, 0ULL, s_daemon_reason_grace);
        daemon_post(peer, TESSERA_NOTICE_LOST, peer->identity, peer->declared, last_peak);
        peer->lost_identity = peer->identity;
        peer->identity = 0ULL;
        daemon_admit(now);
        return;
    }
    if (event->type == TESSERA_EVENT_SWEEP)
    {
        if (!tessera_process_lives(peer->process))
        {
            daemon_job_dropped(peer, now, s_daemon_reason_ended);
            return;
        }
        unsigned long long used = 0ULL;
        TesseraEvent grew;
        if ((peer->device != NULL) && tessera_measure_process(peer->device->measure, peer->pid, &used) &&
            tessera_ledger_measure(&g_daemon.ledger, peer->identity, used, &grew) && (grew.type == TESSERA_EVENT_GREW))
        {
            peer->grew_to = grew.measured;
            peer->has_grew = 1;
            daemon_peer_delivered(peer);
        }
        daemon_admit(now);
    }
}

void daemon_deadlines_fired(unsigned long long *when)
{
    const unsigned long long now = daemon_now();
    TesseraEvent event;
    while (tessera_ledger_fire(&g_daemon.ledger, now, &event))
    {
        daemon_fired(&event, now);
    }
    TesseraDeadline root;
    *when = tessera_ledger_next(&g_daemon.ledger, &root) ? root.when : TESSERA_DAEMON_FOREVER;
}
