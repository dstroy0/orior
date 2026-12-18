// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_clock.c: the command line's monotonic clock, in microseconds and in milliseconds. Each reads the one clock of the
// platform, embed_clock_ns (the files of the platform)
#include "../command_line/cli_internal.h"

unsigned long long cli_clock_microseconds(void)
{
    return (unsigned long long)embed_clock_ns() / 1000ULL;
}

unsigned long long cli_clock_milliseconds(void)
{
    return (unsigned long long)embed_clock_ns() / 1000000ULL;
}
