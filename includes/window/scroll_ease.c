// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scroll_ease.c: the steps of an eased scroll (scroll_ease.h)
#include "scroll_ease.h"

#include "../base/arith/arith.h"

double window_scroll_ease_share(const ScrollEaseCfg *args)
{
    // the time is WINDOW_SCROLL_STEP_MAX_MS at most, and a double holds it whole
    const double span =
        (double)((args->since_ms < WINDOW_SCROLL_STEP_MAX_MS) ? args->since_ms : WINDOW_SCROLL_STEP_MAX_MS);
    return 1.0 - arith_exp(-span / WINDOW_SCROLL_EASE_MS);
}

int window_scroll_ease_toward(const ScrollEaseCfg *args)
{
    *args->position += (args->to - *args->position) * args->share;
    if (arith_abs(args->to - *args->position) < WINDOW_SCROLL_STILL)
    {
        *args->position = args->to;
        return 0;
    }
    return 1;
}
