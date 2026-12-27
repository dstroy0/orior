// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings.c: the one aligned block that every ring of the process puts its bytes in. Each part's bytes are the sum that
// its module's header gives, and each part is on the block's boundary
#include "../../base/rings/rings.h"

#include "../../develop/debug/dap_internal.h"
#include "../../develop/debug/debug_pane_internal.h"
#include "../../develop/editor/view.h"
#include "../../develop/runner/job_runs_internal.h"
#include "../../develop/servers/servers_internal.h"
#include "../../develop/terminal/terminal_tabs.h"
#include "../../network/comms/comms_internal.h"
#include "../../network/comms/interface_internal.h"
#include "../../network/comms/interface_serve.h"
#include "../../window/window_calls.h"
#include "../../window/window_thread/window_thread_calls.h"
#include "../machine/reach.h"
#include "../machine/report.h"
#include "notices_internal.h"

// each part's bytes, in the parts' order
static const unsigned long long s_bytes[RINGS_COUNT] = {
    NOTICES_PART_BYTES,
    COMMS_RING_BYTES,
    DEBUG_CONSOLE_RING_BYTES,
    REPORT_ERRORS_RING_BYTES,
    JOB_RUNS_RING_BYTES,
    JOB_RUNS_REPORTS_RING_BYTES,
    RUNNER_LINES_RING_BYTES,
    SERVERS_JOBS_RING_BYTES,
    INTERFACE_CLIENTS_RING_BYTES,
    INTERFACE_JOINED_RING_BYTES,
    DAP_RING_BYTES,
    REACH_RING_BYTES,
    SERVERS_CHECK_RING_BYTES,
    VIEW_PAIR_RING_BYTES,
    PANELS_HOVER_RING_BYTES,
    VIEW_RING_BYTES(WINDOW_HIT_CLIENTS),
    TERMINAL_PRINTED_RING_BYTES,
};

// the block, every part's bytes rounded to the boundary, one after another in the parts' order
#define RINGS_BLOCK_BYTES                                                                                              \
    (RINGS_ALIGNED(NOTICES_PART_BYTES) + RINGS_ALIGNED(COMMS_RING_BYTES) + RINGS_ALIGNED(DEBUG_CONSOLE_RING_BYTES) +   \
     RINGS_ALIGNED(REPORT_ERRORS_RING_BYTES) + RINGS_ALIGNED(JOB_RUNS_RING_BYTES) +                                    \
     RINGS_ALIGNED(JOB_RUNS_REPORTS_RING_BYTES) + RINGS_ALIGNED(RUNNER_LINES_RING_BYTES) +                             \
     RINGS_ALIGNED(SERVERS_JOBS_RING_BYTES) + RINGS_ALIGNED(INTERFACE_CLIENTS_RING_BYTES) +                            \
     RINGS_ALIGNED(INTERFACE_JOINED_RING_BYTES) + RINGS_ALIGNED(DAP_RING_BYTES) + RINGS_ALIGNED(REACH_RING_BYTES) +    \
     RINGS_ALIGNED(SERVERS_CHECK_RING_BYTES) + RINGS_ALIGNED(VIEW_PAIR_RING_BYTES) +                                   \
     RINGS_ALIGNED(PANELS_HOVER_RING_BYTES) + RINGS_ALIGNED(VIEW_RING_BYTES(WINDOW_HIT_CLIENTS)) +                     \
     RINGS_ALIGNED(TERMINAL_PRINTED_RING_BYTES))
EMBED_ALIGN(RINGS_ALIGN) static unsigned char s_block[RINGS_BLOCK_BYTES];

unsigned char *rings_part(const RingsPartCfg *args)
{
    if (args->part >= RINGS_COUNT)
    {
        return EMBED_NULL;
    }
    unsigned long long at = 0ULL;
    for (unsigned int part = 0u; part < args->part; part += 1u)
    {
        at += RINGS_ALIGNED(s_bytes[part]);
    }
    return s_block + at;
}

unsigned long long rings_bytes(const RingsPartCfg *args)
{
    return (args->part < RINGS_COUNT) ? s_bytes[args->part] : 0ULL;
}

void rings_positioned(void)
{
    servers_jobs_positioned();
}
