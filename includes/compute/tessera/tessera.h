// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef TESSERA_H
#define TESSERA_H

#include "../../base/error_frame/error_frame.h"
#include "../../base/ingest/ingest.h"
#include "../../file_defs/krep/krep_sections.h"

// the client's calls, exported where the engine library builds them in (build_engine.sh); a program that links the
// client's objects itself leaves TESSERA_BUILD_DLL undefined
#if defined(TESSERA_BUILD_DLL) && TESSERA_BUILD_DLL && defined(_WIN32)
#define TESSERA_EXPORT __declspec(dllexport)
#else
#define TESSERA_EXPORT
#endif

#ifdef __cplusplus
extern "C"
{
#endif

#define TESSERA_ERROR (-1L)
#define TESSERA_FRAME_BYTES 128u
#define TESSERA_MAGIC 0x41525353u
// The frames of the system's one daemon. A daemon or a client of another version refuses each frame of this one.
// Version 3 leaves the idle word of the frame blank. The system's daemon sets its own idle time, and no client
// starts it
#define TESSERA_VERSION 3u
#define TESSERA_DEVICE_BYTES 16u
// the name that the service manager of Windows knows the system's daemon by
#define TESSERA_SERVICE_NAME "tessera"

// a device of sixteen zero bytes names the host's processors, which a job declares and reports in thousandths of one
// logical processor
#define TESSERA_HOST_PROCESSOR 1000ULL

// The variable that tessera_run sets for its command: its own job's identity, in decimal. Every process under the
// command inherits it, through any shell. A job that one of them submits names that job as its parent in the submit
// frame's identity, and draws on its room first
#define TESSERA_JOB_VARIABLE "TESSERA_JOB"

    typedef enum
    {
        TESSERA_REQUEST_SUBMIT = 1,
        TESSERA_REQUEST_OVERRIDE = 2,
        TESSERA_REQUEST_RELEASE = 3,
        TESSERA_REQUEST_PRECALC_SAVED = 4,
        TESSERA_REQUEST_MEASURED = 5,
        TESSERA_NOTICE_ADMITTED = 16,
        TESSERA_NOTICE_OVER_BUDGET = 17,
        TESSERA_NOTICE_GREW = 18,
        TESSERA_NOTICE_LOST = 19,
        TESSERA_NOTICE_RELEASED = 20,
        TESSERA_NOTICE_ERROR = 21,
        // the job needs more than the whole device. The frame's bytes are what the job needs, and its measured bytes
        // are the device's capacity less what its process already holds there
        TESSERA_NOTICE_REFUSED = 22
    } TesseraFrameType;

    typedef struct
    {
        unsigned int magic;
        unsigned int version;
        unsigned int type;
        unsigned int override_budget;
        unsigned char device[TESSERA_DEVICE_BYTES];
        EngineSignum signum;
        unsigned long long declared;
        unsigned long long grace_microseconds;
        unsigned long long sweep_microseconds;
        // the word of a client's idle time before version 3, written 0. A frame with any other word there errors
        unsigned long long blank;
        unsigned long long bytes;
        unsigned long long measured;
        unsigned long long identity;
        unsigned long long luid;
    } TesseraFrame;

#if defined(__cplusplus)
    static_assert(EMBED_SIZEOF(TesseraFrame) == TESSERA_FRAME_BYTES, "tessera: a frame is 128 bytes on every platform");
#else
_Static_assert(EMBED_SIZEOF(TesseraFrame) == TESSERA_FRAME_BYTES, "tessera: a frame is 128 bytes on every platform");
#endif

    int tessera_frame_pack(const TesseraFrame *frame, unsigned char bytes[TESSERA_FRAME_BYTES]);

    int tessera_frame_unpack(const unsigned char bytes[TESSERA_FRAME_BYTES], TesseraFrame *frame);

    // The one endpoint of the system's daemon, which gates the host's processors and every GPU. Its service makes it,
    // and no client starts the daemon. A build of a test names its own endpoint (TESSERA_ENDPOINT)
    int tessera_path_endpoint(char *path, unsigned int capacity);

    // The user's own folder of tessera: the work that its lost jobs saved, and the records of tessera_run. The
    // daemon keeps its lock, its history and its tickets in a folder of its own, which its service gives it
    int tessera_path_root(char *path, unsigned int capacity);

    // the folder of one device under `root`: the user's own root, or the daemon's
    int tessera_path_state(const char *root, const unsigned char device[TESSERA_DEVICE_BYTES], char *path,
                           unsigned int capacity);

    // the folder of one lost job of a device under `root`: the user's own root, or the daemon's
    int tessera_path_lost(const char *root, const unsigned char device[TESSERA_DEVICE_BYTES],
                          unsigned long long identity, const EngineSignum *signum, char *path, unsigned int capacity);

    // a paravirtual device (WSL) measures no process from outside it; each job's process measures itself and reports so
    TESSERA_EXPORT int tessera_self_paravirtual(void);

    TESSERA_EXPORT int tessera_self_measure(unsigned long long luid, unsigned long long *used);

    TESSERA_EXPORT int tessera_device_names_host(const unsigned char device[TESSERA_DEVICE_BYTES]);

    // the logical processors that host jobs run on: every one but those of the last cores of the host. Those stay for
    // the desktop (two, or $TESSERA_HOST_RESERVED_CORES, and never every core). The return is 0 where the call could
    // not read the cores of the host
    TESSERA_EXPORT unsigned long long tessera_self_host_mask(void);

    typedef struct
    {
        unsigned char device[TESSERA_DEVICE_BYTES];
        unsigned long long luid;
        EngineSignum signum;
        unsigned long long declared;
        unsigned long long grace_microseconds;
        unsigned long long sweep_microseconds;
        unsigned int override_budget;
        EngineError *error;
        // how long the submit waits for the job to fit the headroom. Past it the submit errs, its connection closes
        // and the daemon drops the job. 0 waits until it fits
        unsigned long long waiting_microseconds;
    } TesseraJobSubmit;

    // `located` is the bytes that the process of the job already allocated on the device as it requested. That is its
    // CUDA context, and whatever it kept from an earlier job. The daemon measured it and counted it with its
    // declaration, and reports it on admission
    typedef struct
    {
        unsigned long long identity;
        unsigned long long granted;
        unsigned long long last_peak;
        unsigned long long grown_to;
        unsigned long long located;
        // the microseconds the submit waited for its answer; a submit that errs with `waited` at or past the request's
        // `waiting_microseconds` found no headroom in time
        unsigned long long waited;
        // Where the daemon refused the job, the bytes that it needs and the room that the device can give it. The
        // daemon refuses a job that needs more than the whole device. Both are 0 where the daemon did not refuse it
        unsigned long long needed;
        unsigned long long room;
        unsigned int over_budget;
        unsigned int lost;
        char lost_path[ENGINE_PATH_CAPACITY];
    } TesseraTicket;

#if defined(__cplusplus)
    static_assert((EMBED_OFFSETOF(TesseraTicket, lost_path) % 8u) == 0u,
                  "tessera: a ticket's lost path is a word-aligned block");
#else
_Static_assert((EMBED_OFFSETOF(TesseraTicket, lost_path) % 8u) == 0u,
               "tessera: a ticket's lost path is a word-aligned block");
#endif

    typedef struct TesseraClient TesseraClient;

    TESSERA_EXPORT long tessera_job_submit(const TesseraJobSubmit *submit, TesseraClient **client,
                                           TesseraTicket *ticket);

    TESSERA_EXPORT long tessera_job_override(TesseraClient *client, TesseraTicket *ticket, EngineError *error);

    TESSERA_EXPORT long tessera_job_wait(TesseraClient *client, TesseraTicket *ticket, EngineError *error);

    TESSERA_EXPORT long tessera_job_precalc_saved(TesseraClient *client, EngineError *error);

    // the own measure of an admitted job, where the daemon reads none from outside (the processors of the host, or a
    // device under WSL). The call reads into the ticket any growth that the daemon reported back
    TESSERA_EXPORT long tessera_job_report(const TesseraClient *client, TesseraTicket *ticket,
                                           unsigned long long measured, EngineError *error);

    TESSERA_EXPORT long tessera_job_release(TesseraClient *client, TesseraTicket *ticket, EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
