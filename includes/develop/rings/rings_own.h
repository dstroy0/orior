// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings_own.h: the parts of the rings' block that the programs add to those of base (base/rings/rings.h). They are the
// debug console's lines, the Run pane's lines and its reports' places, and the runner's lines. Then come the places of
// the servers' jobs, of the debug adapter's queue and of the check's two rings. Last come the pair answers' places, the
// hover answers' places, the view's events and maps, and the text that the terminal prints
#ifndef RINGS_OWN_H
#define RINGS_OWN_H
#include "base/rings/rings_calls.h"

enum
{
    RINGS_DEBUG_CONSOLE = RINGS_COUNT,
    RINGS_JOB_RUNS,
    RINGS_JOB_RUNS_REPORTS,
    RINGS_RUNNER_LINES,
    RINGS_SERVERS_JOBS,
    RINGS_DAP,
    RINGS_SERVERS_CHECK,
    RINGS_VIEW_PAIRS,
    RINGS_HOVER_ANSWERS,
    RINGS_VIEW,
    RINGS_TERMINAL_PRINTED,
    RINGS_OWN_END
};

#endif
