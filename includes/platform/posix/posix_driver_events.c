// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_driver_events.c: the errors of the display driver in the log of the system on Linux and macOS
// (transpiler_driver_events_calls.h). Neither system records such a log, and no subscription is ever ready
#include "../../compute/transpiler/transpiler_driver_events/transpiler_driver_events_calls.h"

#if (!defined(_WIN32))
#include <stddef.h>

int driver_events_subscribed(void)
{
    return 0;
}

unsigned int driver_events_read(DriverEventHeard heard, void *context)
{
    (void)heard;
    (void)context;
    return 0u;
}
#endif
