// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// docks.c: a panel's arrival, a slide of the way still to go, from all of it to none over DOCKS_ARRIVING_MS
// on the ease-out
#include "docks.h"

void docks_init(const DocksCfg *args)
{
    args->docks->arrive = (Slide){0, 0, 0ULL};
}

void docks_show(const DocksCfg *args)
{
    args->docks->arrive = args->still ? (Slide){0, 0, 0ULL} : (Slide){FIXED_ONE, 0, args->time_ms};
}

int docks_away(const DocksCfg *args)
{
    return EMBED_CALL(autohide_slide.slide_at, AutohideSlideCfg, .slide = &args->docks_read->arrive,
                      .time_ms = args->time_ms, .lasts_ms = DOCKS_ARRIVING_MS, .curve = CURVE_EASE_OUT);
}

unsigned long long docks_arrive_end_ms(const DocksCfg *args)
{
    return EMBED_CALL(autohide_slide.slide_end_ms, AutohideSlideCfg, .slide = &args->docks_read->arrive,
                      .time_ms = args->time_ms, .lasts_ms = DOCKS_ARRIVING_MS);
}
