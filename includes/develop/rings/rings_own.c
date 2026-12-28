// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings_own.c: the block of the rings that the programs add to those of base, one static cell of the linker's
// (rings_own.h)
#include "rings_own.h"
#include "../debug/dap_internal.h"
#include "../debug/debug_pane_internal.h"
#include "../editor/view.h"
#include "../runner/job_runs_internal.h"
#include "../servers/servers_internal.h"
#include "../terminal/terminal_tabs.h"
#include "base/rings/rings.h"
#include "window/window_calls.h"
#include "window/window_thread/window_thread_calls.h"

#define RINGS_OWN_COUNT (RINGS_OWN_END - RINGS_COUNT)

// each part's bytes, in the parts' order
static const unsigned long long s_bytes[RINGS_OWN_COUNT] = {
    DEBUG_CONSOLE_RING_BYTES,    JOB_RUNS_RING_BYTES,
    JOB_RUNS_REPORTS_RING_BYTES, RUNNER_LINES_RING_BYTES,
    SERVERS_JOBS_RING_BYTES,     DAP_RING_BYTES,
    SERVERS_CHECK_RING_BYTES,    VIEW_PAIR_RING_BYTES,
    PANELS_HOVER_RING_BYTES,     VIEW_RING_BYTES(WINDOW_HIT_CLIENTS),
    TERMINAL_PRINTED_RING_BYTES,
};

// the block, every part's bytes rounded to the boundary, one after another in the parts' order
#define RINGS_OWN_BLOCK_BYTES                                                                                          \
    (RINGS_ALIGNED(DEBUG_CONSOLE_RING_BYTES) + RINGS_ALIGNED(JOB_RUNS_RING_BYTES) +                                    \
     RINGS_ALIGNED(JOB_RUNS_REPORTS_RING_BYTES) + RINGS_ALIGNED(RUNNER_LINES_RING_BYTES) +                             \
     RINGS_ALIGNED(SERVERS_JOBS_RING_BYTES) + RINGS_ALIGNED(DAP_RING_BYTES) +                                          \
     RINGS_ALIGNED(SERVERS_CHECK_RING_BYTES) + RINGS_ALIGNED(VIEW_PAIR_RING_BYTES) +                                   \
     RINGS_ALIGNED(PANELS_HOVER_RING_BYTES) + RINGS_ALIGNED(VIEW_RING_BYTES(WINDOW_HIT_CLIENTS)) +                     \
     RINGS_ALIGNED(TERMINAL_PRINTED_RING_BYTES))
EMBED_ALIGN(RINGS_ALIGN) static unsigned char s_block[RINGS_OWN_BLOCK_BYTES];

unsigned char *rings_own_part(const RingsPartCfg *args)
{
    if (args->part >= RINGS_OWN_END)
    {
        return EMBED_NULL;
    }
    unsigned long long at = 0ULL;
    for (unsigned int part = RINGS_COUNT; part < args->part; part += 1u)
    {
        at += RINGS_ALIGNED(s_bytes[part - RINGS_COUNT]);
    }
    return s_block + at;
}

unsigned long long rings_own_bytes(const RingsPartCfg *args)
{
    return (args->part < RINGS_OWN_END) ? s_bytes[args->part - RINGS_COUNT] : 0ULL;
}

void rings_own_positioned(void)
{
    servers_jobs_positioned();
}
