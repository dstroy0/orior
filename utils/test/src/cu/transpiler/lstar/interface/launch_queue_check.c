// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// launch_queue_check.c: the interface's launch queue checked: every child process of the tree starts through it, at
// max INTERFACE_LAUNCHES_AT_ONCE at a time and INTERFACE_LAUNCH_SPACING_MILLISECONDS apart
//
//   places    eight starts requested at once occupy at max INTERFACE_LAUNCHES_AT_ONCE places at any moment
//   spacing   each start follows the one before it by the spacing at least
//   given     every place taken is given back, and the next eight starts go through
//
//     launch_queue_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/interface/interface.h"
#include "embed_atomic.h"

#include <pthread.h>

#if defined(_WIN32)
#include <windows.h>
#else

#endif

#define CHECK_STARTS 8u

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

// the places occupied at this moment, and the max occupied at any moment
static embed_atomic_u32 s_in_flight;
static embed_atomic_u32 s_max_in_flight;

// the moment each start went, in milliseconds
static unsigned long long s_started_at[CHECK_STARTS];

static unsigned long long check_now_milliseconds(void)
{
    // the milliseconds of the monotonic clock of the platform
    return platform_clock_ns() / 1000000ULL;
}

static void check_paused(unsigned int milliseconds)
{
    platform_paused((unsigned long long)milliseconds);
}

// one start: a place taken, the start stamped and counted, a child's length of work, and the place given back
static void *check_started(void *argument)
{
    unsigned long long *const stamp = (unsigned long long *)argument;
    interface_launch_taken();
    const unsigned int in_flight =
        EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_in_flight, 1u) + 1u;
    // the highest count in flight raised to this one, where this one is higher
    (void)EMBED_CALL(embed_atomic_u32_raise, EmbedAtomicU32RaiseCfg, &s_max_in_flight, in_flight);
    *stamp = check_now_milliseconds();
    interface_launch_started();
    check_paused(120u);
    (void)EMBED_CALL(embed_atomic_u32_fetch_sub, EmbedAtomicU32FetchSubCfg, &s_in_flight, 1u);
    interface_launch_given();
    return NULL;
}

// the eight starts requested at once from threads, and the bounds they met
static void check_round(const char *round)
{
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_in_flight, 0u);
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_max_in_flight, 0u);
    pthread_t thread[CHECK_STARTS];
    for (unsigned int at = 0u; at < CHECK_STARTS; at += 1u)
    {
        pthread_create(&thread[at], NULL, check_started, &s_started_at[at]);
    }
    for (unsigned int at = 0u; at < CHECK_STARTS; at += 1u)
    {
        pthread_join(thread[at], NULL);
    }
    char what[160];
    {
        VerbaLinea buffer_line = mmgr_line_over(what, sizeof(what));
        mmgr_line_put(&buffer_line, round);
        mmgr_line_put(&buffer_line, ": at max ");
        mmgr_line_decimal(&buffer_line, INTERFACE_LAUNCHES_AT_ONCE, 1u);
        mmgr_line_put(&buffer_line, " places occupied at once (");
        mmgr_line_decimal(&buffer_line, EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_max_in_flight), 1u);
        mmgr_line_put(&buffer_line, " were)");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_max_in_flight) <= INTERFACE_LAUNCHES_AT_ONCE,
               what);
    // the stamps in order, and the least gap between one and the next
    for (unsigned int at = 1u; at < CHECK_STARTS; at += 1u)
    {
        for (unsigned int back = at; (back > 0u) && (s_started_at[back - 1u] > s_started_at[back]); back -= 1u)
        {
            const unsigned long long swapped = s_started_at[back];
            s_started_at[back] = s_started_at[back - 1u];
            s_started_at[back - 1u] = swapped;
        }
    }
    unsigned long long least_gap = ~0ull;
    for (unsigned int at = 1u; at < CHECK_STARTS; at += 1u)
    {
        const unsigned long long gap = s_started_at[at] - s_started_at[at - 1u];
        least_gap = (gap < least_gap) ? gap : least_gap;
    }
    // the clock reads a start a few milliseconds early or late, within a tenth of the spacing
    const unsigned long long allowed =
        INTERFACE_LAUNCH_SPACING_MILLISECONDS - (INTERFACE_LAUNCH_SPACING_MILLISECONDS / 10u);
    {
        VerbaLinea buffer_line = mmgr_line_over(what, sizeof(what));
        mmgr_line_put(&buffer_line, round);
        mmgr_line_put(&buffer_line, ": each start follows the one before by ");
        mmgr_line_decimal(&buffer_line, INTERFACE_LAUNCH_SPACING_MILLISECONDS, 1u);
        mmgr_line_put(&buffer_line, " ms at least (the least gap ");
        mmgr_line_decimal(&buffer_line, least_gap, 1u);
        mmgr_line_put(&buffer_line, " ms)");
        (void)mmgr_line_finish(&buffer_line);
    }
    check_that(least_gap >= allowed, what);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_round("the first eight");
    check_round("the next eight");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "launch_queue_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
