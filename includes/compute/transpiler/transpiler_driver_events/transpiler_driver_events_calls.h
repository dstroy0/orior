// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transpiler_driver_events_calls.h: the errors that the display driver writes to the log of the system, which the
// platform reads in windows/windows_driver_events.c and posix/posix_driver_events.c. The provider nvlddmkm writes each
// error to the System log of Windows. Linux and macOS record no such log, and their calls find no event
#ifndef TRANSPILER_DRIVER_EVENTS_CALLS_H
#define TRANSPILER_DRIVER_EVENTS_CALLS_H

#ifdef __cplusplus
extern "C"
{
#endif

    // what the read of one event gives: its XML as UTF-8, and the context of the call that read it
    typedef void (*DriverEventHeard)(const char *xml, void *context);

    // A subscription to the log of the system for the errors of the driver, the errors written from now on. The program
    // subscribes once, and each read pulls what the driver wrote since. The return is 1 where it is ready to pull. It
    // is 0 where the reader of the log or an entry point of it is not there, or the system records no such log
    int driver_events_subscribed(void);

    // The errors that the driver wrote since the last read, pulled from the subscription in the order written. Where
    // `heard` is not EMBED_NULL, it hears the XML of each. The return is the count read, and 0 where no subscription is
    // ready
    unsigned int driver_events_read(DriverEventHeard heard, void *context);

#ifdef __cplusplus
}
#endif

#endif
