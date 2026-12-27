// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_driver_events.c: the errors of the display driver in the System log of Windows
// (transpiler_driver_events_calls.h). The file reaches the event log reader of the system by name and by its own entry
// points, as the carrier reaches the driver. It subscribes once, and pulls from the subscription with no wait. A pull
// with nothing written costs nothing, where a query of the log would cost most of the time of a launch
#include "../../compute/transpiler/transpiler_driver_events/transpiler_driver_events_calls.h"
#include "../platform.h"

#if (defined(_WIN32))
#define NOMINMAX
#include <windows.h>

// a subscription to the events that the system writes to a channel from now on, and an event rendered as its XML
#define DRIVER_EVENTS_FUTURE 1UL
#define DRIVER_EVENTS_XML 1UL

// the events that one pull takes at most
#define DRIVER_EVENTS_PULL 16UL

// the entry points of the event log reader
typedef struct
{
    void *(WINAPI *subscribe)(void *, void *, const wchar_t *, const wchar_t *, void *, void *, void *, unsigned long);
    int(WINAPI *next)(void *, unsigned long, void **, unsigned long, unsigned long, unsigned long *);
    int(WINAPI *render)(void *, void *, unsigned long, unsigned long, void *, unsigned long *, unsigned long *);
    int(WINAPI *close)(void *);
} DriverEvents;

static DriverEvents s_events;

// the subscription, pulled and never waited on, or NULL where none is ready
static void *s_events_subscription = NULL;

int driver_events_subscribed(void)
{
    void *const library = platform_library_opened("wevtapi.dll");
    if (library == NULL)
    {
        return 0;
    }
    *(void **)&s_events.subscribe = platform_library_symbol(library, "EvtSubscribe");
    *(void **)&s_events.next = platform_library_symbol(library, "EvtNext");
    *(void **)&s_events.render = platform_library_symbol(library, "EvtRender");
    *(void **)&s_events.close = platform_library_symbol(library, "EvtClose");
    if ((s_events.subscribe == NULL) || (s_events.next == NULL) || (s_events.render == NULL) ||
        (s_events.close == NULL))
    {
        return 0;
    }
    // the subscription, pulled and never waited on. The reader sets a signal when the driver writes an error. A pull
    // with no callback needs only that signal
    void *const signal = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (signal == NULL)
    {
        return 0;
    }
    s_events_subscription =
        s_events.subscribe(NULL, signal, L"System", L"*[System[Provider[@Name='nvlddmkm'] and (Level=1 or Level=2)]]",
                           NULL, NULL, NULL, DRIVER_EVENTS_FUTURE);
    return s_events_subscription != NULL;
}

// `event` rendered as its XML into `xml`, which has room for `room`: 1, or 0 where it could not be
static int driver_event_xml(void *event, char *xml, embed_word room)
{
    static wchar_t s_wide[16384];
    unsigned long used = 0UL;
    unsigned long properties = 0UL;
    if (!s_events.render(NULL, event, DRIVER_EVENTS_XML, (unsigned long)sizeof(s_wide), s_wide, &used, &properties))
    {
        return 0;
    }
    // the room is far below what an int counts
    return WideCharToMultiByte(CP_UTF8, 0u, s_wide, -1, xml, (int)room, NULL, NULL) > 0;
}

unsigned int driver_events_read(DriverEventHeard heard, void *context)
{
    if (s_events_subscription == NULL)
    {
        return 0u;
    }
    static char s_xml[32768];
    void *event[DRIVER_EVENTS_PULL];
    unsigned long returned = 0UL;
    unsigned int read = 0u;
    while (s_events.next(s_events_subscription, DRIVER_EVENTS_PULL, event, 0UL, 0UL, &returned) && (returned != 0UL))
    {
        for (unsigned long at = 0UL; at < returned; at += 1UL)
        {
            if ((heard != NULL) && driver_event_xml(event[at], s_xml, sizeof(s_xml)))
            {
                heard(s_xml, context);
            }
            s_events.close(event[at]);
            read += 1u;
        }
    }
    return read;
}
#endif
