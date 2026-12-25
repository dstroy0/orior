// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_event.c: what a run reports written as the page reads it, each field by its name
#include "../../../../includes/develop/runner/runner.h"
#include "../../../../includes/text/json_tree/json_tree.h"

typedef struct
{
    const char *text;
    VerbaLinea *out;
} RunnerEventCtx;
