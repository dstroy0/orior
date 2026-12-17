// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings_calls.h: the part of rings.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef RINGS_CALLS_H
#define RINGS_CALLS_H
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

// the boundary each part starts on, and `bytes` rounded up to it
#define CLI_RINGS_ALIGN 64ULL
#define CLI_RINGS_ALIGNED(bytes_)                                                                                      \
    ((((unsigned long long)(bytes_)) + CLI_RINGS_ALIGN - 1ULL) & ~(CLI_RINGS_ALIGN - 1ULL))

// the parts:
//
// - the notices' list, the comms channels' last messages, and the debug console's lines.
// - the run's kept errors, the Run pane's lines and its reports' places, and the runner's lines.
// - the servers' jobs places, the interface's client and joined places, and the debug adapter's queue places.
// - the reach interface's places, and the check's two rings' places.
// - the pair answers' places, the hover answers' places, and the view's events, orders, maps and map places.
// - the places of the text that the terminal prints.
#define CLI_RINGS_PARTS(part_)                                                                                         \
    part_(NOTICES) part_(COMMS) part_(DEBUG_CONSOLE) part_(REPORT_ERRORS) part_(JOB_RUNS) part_(JOB_RUNS_REPORTS)      \
        part_(RUNNER_LINES) part_(SERVERS_JOBS) part_(INTERFACE_CLIENTS) part_(INTERFACE_JOINED) part_(DAP)            \
            part_(REACH) part_(SERVERS_CHECK) part_(VIEW_PAIRS) part_(HOVER_ANSWERS) part_(VIEW)                       \
                part_(TERMINAL_PRINTED)
#define CLI_RINGS_PART_NAMED(name_) CLI_RINGS_##name_,
enum
{
    CLI_RINGS_PARTS(CLI_RINGS_PART_NAMED) CLI_RINGS_COUNT
};

#endif
