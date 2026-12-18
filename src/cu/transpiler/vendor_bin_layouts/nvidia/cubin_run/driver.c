// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// driver.c: the fault telemetry of the part. The file opens the management library and the event log of the system
// by name through the platform. It drains them before a launch, and reads them after it for a fault.
#include "../../../../../../includes/error_frame/error_note.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/transpiler/transpiler_driver_events/transpiler_driver_events_calls.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "cubin_run_internal.h"
#include "memoria_operor/memoria_operor.h"

// The fault telemetry of the part, the management layer of the driver (NVML). The program reaches it by name and by its
// own entry points, as it reaches the driver. It compiles against nothing of the vendor toolchain. Rule 8 of cubin_safe
// reads it after each launch: the Xid critical errors that the part stamps against the device
typedef struct
{
    int (*init)(void);
    int (*shutdown)(void);
    int (*device_get)(unsigned int, void **);
    int (*set_create)(void **);
    int (*register_events)(void *, unsigned long long, void *);
    int (*set_wait)(void *, void *, unsigned int);
    int (*set_free)(void *);
} CubinRunTelemetry;

// the event that a wait fills: the handle of the part, the type stamped and its datum. Room past them holds the fields
// that a newer management layer adds, and an older layer reads its shorter event into that same space
typedef struct
{
    void *device;
    unsigned long long event_type;
    unsigned long long event_data;
    unsigned int gpu_instance;
    unsigned int compute_instance;
    unsigned char room[32];
} CubinRunXidEvent;

// The fault telemetry of the part as the own log of the system records it, beside the management layer. It is every
// error that the display driver, the provider nvlddmkm, writes to the System log (transpiler_driver_events_calls.h).
//
// The driver writes each Xid there, whether the program reaches its management layer. The ID of the event is
// its Xid, and its text is what the part did, as
// `Graphics SM Warp Exception on (GPC 1, TPC 0, SM 0): Out Of Range Register`.
//
// The program subscribes to the log once, as the carrier opens. Each launch pulls from the subscription what the
// driver wrote since. Only an error written past the last pull counts against the next launch
static CubinRunTelemetry s_telemetry;
static void *s_telemetry_device = NULL;
static void *s_telemetry_set = NULL;
int s_telemetry_ready = 0;
int s_events_ready = 0;

unsigned long long s_xid_data[CUBIN_RUN_XID_MAX];
char s_xid_text[CUBIN_RUN_XID_MAX][CUBIN_RUN_XID_TEXT];
unsigned int s_xid_count = 0u;

// an Xid and the text that the driver wrote of it, recorded against the last launch. The call writes a `;` of the text
// as `,`, because the account of the listener ends in clauses after one
static void cubin_run_xid_stored(unsigned long long xid, const char *text)
{
    if (s_xid_count < CUBIN_RUN_XID_MAX)
    {
        s_xid_data[s_xid_count] = xid;
        {
            VerbaLinea buffer_line = mmgr_line_over(s_xid_text[s_xid_count], sizeof(s_xid_text[s_xid_count]));
            mmgr_line_put(&buffer_line, text);
            (void)mmgr_line_finish(&buffer_line);
        }
        char *const stored = s_xid_text[s_xid_count];
        for (const char *semicolon = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = stored,
                                                .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ';');
             semicolon != NULL; semicolon = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = semicolon,
                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ';'))
        {
            // the search gives a place in the stored text, which the call writes at the same offset
            stored[semicolon - stored] = ',';
        }
    }
    s_xid_count += 1u;
}

// the number `xml` contains in the tag `tag`, past its attributes, or 0 where it contains no such tag
static unsigned long long cubin_run_event_number(const char *xml, const char *tag)
{
    const char *const opened = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = xml, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                          .other = tag, .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    const char *const closed = (opened != NULL) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = opened,
                                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '>')
                                                : NULL;
    return (closed != NULL) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = closed + 1, .end = NULL, .base = 10)
                            : 0ULL;
}

// the text of the error of the driver in `xml`, into `text`, which has room for `room`. It is its second datum, as the
// first is the device, or its first where it holds one alone
static void cubin_run_event_text(const char *xml, char *text, size_t room)
{
    const char *datum = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = xml, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "<Data>", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE);
    const char *const second =
        (datum != NULL) ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = datum + 6, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = "<Data>", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
                        : NULL;
    datum = (second != NULL) ? second : datum;
    const char *const end =
        (datum != NULL) ? EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = datum, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                     .other = "</Data>", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .ci = EMBED_FALSE)
                        : NULL;
    // a datum is far below what an int counts
    {
        VerbaLinea buffer_line = mmgr_line_over(text, room);
        mmgr_line_put_max(&buffer_line, (datum != NULL) ? datum + 6 : "",
                          (size_t)((end != NULL) ? (int)(end - datum - 6) : 0));
        (void)mmgr_line_finish(&buffer_line);
    }
}

// An error of the driver that the log of the system gave as its XML, recorded against the launch
// (cubin_run_xid_stored). Its ID is its Xid, and its text is the datum of the error
static void cubin_run_event_heard(const char *xml, void *context)
{
    (void)context;
    char text[CUBIN_RUN_XID_TEXT];
    cubin_run_event_text(xml, text, sizeof(text));
    cubin_run_xid_stored(cubin_run_event_number(xml, "<EventID"), text);
}

// The management layer of the part, opened, with its Xid critical errors registered on device 0, the device that the
// carrier runs. The return is 1 where it is ready to read. It is 0 where its library, an entry point, or the
// registration is not there. A part that reports no such error still opens, and the wait then only comes back empty
static int cubin_run_management_open(void)
{
#if defined(_WIN32)
    void *const library = platform_library_opened("nvml.dll");
#else
    void *const library = platform_library_opened("libnvidia-ml.so.1");
#endif
    if (library == NULL)
    {
        return 0;
    }
    *(void **)&s_telemetry.init = platform_library_symbol(library, "nvmlInit_v2");
    *(void **)&s_telemetry.shutdown = platform_library_symbol(library, "nvmlShutdown");
    *(void **)&s_telemetry.device_get = platform_library_symbol(library, "nvmlDeviceGetHandleByIndex_v2");
    *(void **)&s_telemetry.set_create = platform_library_symbol(library, "nvmlEventSetCreate");
    *(void **)&s_telemetry.register_events = platform_library_symbol(library, "nvmlDeviceRegisterEvents");
    *(void **)&s_telemetry.set_wait = platform_library_symbol(library, "nvmlEventSetWait_v2");
    *(void **)&s_telemetry.set_free = platform_library_symbol(library, "nvmlEventSetFree");
    if ((s_telemetry.init == NULL) || (s_telemetry.device_get == NULL) || (s_telemetry.set_create == NULL) ||
        (s_telemetry.register_events == NULL) || (s_telemetry.set_wait == NULL))
    {
        return 0;
    }
    if ((s_telemetry.init() != 0) || (s_telemetry.device_get(0u, &s_telemetry_device) != 0) ||
        (s_telemetry.set_create(&s_telemetry_set) != 0) ||
        (s_telemetry.register_events(s_telemetry_device, CUBIN_RUN_XID, s_telemetry_set) != 0))
    {
        return 0;
    }
    s_telemetry_ready = 1;
    return 1;
}

// The part's fault telemetry opened: the management layer's Xid critical errors, and the driver's errors in the
// system's log where the system records one. 1 where either is ready to read, 0 with a warning where neither is
int cubin_run_telemetry_open(void)
{
    const int management = cubin_run_management_open();
    s_events_ready = driver_events_subscribed();
    const int events = s_events_ready;
    if (!management && !events)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "the part's fault telemetry was not reached: rule 8 does not guard this run");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 0;
    }
    return 1;
}

// Every fault already stamped or written read off and thrown away: only one stamped or written after this counts
// against the launch to come. Nothing where the telemetry is not ready
void cubin_run_telemetry_drain(void)
{
    CubinRunXidEvent event;
    s_xid_count = 0u;
    while (s_telemetry_ready)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &event, .bytes = sizeof(event), .val = 0);
        if (s_telemetry.set_wait(s_telemetry_set, &event, 0u) != 0)
        {
            break;
        }
    }
    if (s_events_ready)
    {
        (void)driver_events_read(NULL, NULL);
    }
}

// 1 where the part stamped an Xid critical error, or the driver wrote an error of it to the log of the system. The call
// reads each one with no wait, and records it: the launch that the carrier just carried faulted the part. A launch
// that the driver answered with `status` other than 0 waits for the error of the driver, up to
// CUBIN_RUN_EVENTS_WAIT_MILLISECONDS. The driver writes it as the fault comes back. The return is 0 where the part
// stamped none and the driver wrote none, or the telemetry is not ready
int cubin_run_telemetry_faulted(CubinRunStatus status)
{
    const unsigned int before = s_xid_count;
    CubinRunXidEvent event;
    while (s_telemetry_ready)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &event, .bytes = sizeof(event), .val = 0);
        if (s_telemetry.set_wait(s_telemetry_set, &event, 0u) != 0)
        {
            break;
        }
        if ((event.event_type & CUBIN_RUN_XID) != 0ULL)
        {
            cubin_run_xid_stored(event.event_data, "");
        }
    }
    const unsigned int stamped = s_xid_count;
    for (unsigned int waited = 0u; s_events_ready; waited += 25u)
    {
        (void)driver_events_read(cubin_run_event_heard, NULL);
        if ((s_xid_count != stamped) || (status == 0) || (waited >= CUBIN_RUN_EVENTS_WAIT_MILLISECONDS))
        {
            break;
        }
        platform_paused(25ULL);
    }
    return s_xid_count != before;
}
