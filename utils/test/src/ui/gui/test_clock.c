// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_clock.c: the clock the window's modules read under the checks
#include "test_clock.h"

#undef clock_milliseconds
unsigned long long clock_milliseconds(void);
unsigned long long test_clock_milliseconds(void);

static unsigned long long s_test_clock_ms = GUI_TEST_CLOCK_MACHINE;

void test_clock_set(unsigned long long ms)
{
    s_test_clock_ms = ms;
}

unsigned long long test_clock_given(void)
{
    return s_test_clock_ms;
}

unsigned long long test_clock_milliseconds(void)
{
    return (s_test_clock_ms != GUI_TEST_CLOCK_MACHINE) ? s_test_clock_ms : clock_milliseconds();
}
