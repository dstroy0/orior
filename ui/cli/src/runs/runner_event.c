// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_event.c: what a run reports written as the page reads it, each field by its name
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/runner/runner.h"

typedef struct
{
    const char *text;
    VerbaLinea *out;
} RunnerEventCtx;
