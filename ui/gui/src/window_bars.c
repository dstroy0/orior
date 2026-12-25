// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_bars.c: the three scrollbars of the main window and the drag of a thumb (window_bars.h)
#include "window_bars.h"

// The scrollbars, each at its number less 1. Then the number of the one that the pointer drags, and the pixels from the
// start of its thumb to the press
static struct
{
    Scrollbar bars[WINDOW_BARS_TABS];
    unsigned int dragged;
    int grab;
} s_bars;

void window_bars_layout(const WindowBarsCfg *args)
{
    EMBED_CALL(window_scrollbar.layout, ScrollbarCfg, .bar = &s_bars.bars[args->bar - 1u], .rect = args->rect,
               .across = args->across, .scale = args->scale);
}

Rect window_bars_rect(const WindowBarsCfg *args)
{
    return s_bars.bars[args->bar - 1u].rect;
}

void window_bars_draw(const WindowBarsCfg *args)
{
    EMBED_CALL(window_scrollbar.draw, ScrollbarCfg, .bar_read = &s_bars.bars[args->bar - 1u], .raster = args->raster,
               .palette = args->palette, .total = args->total, .displayed = args->displayed, .first = args->first,
               .pointed = s_bars.dragged == args->bar);
}

unsigned int window_bars_press(const WindowBarsCfg *args)
{
    const Scrollbar *const bar = &s_bars.bars[args->bar - 1u];
    const unsigned int hit = EMBED_CALL(window_scrollbar.hit, ScrollbarCfg, .bar_read = bar, .total = args->total,
                                        .displayed = args->displayed, .first = args->first, .x = args->x, .y = args->y);
    if (hit == SCROLLBAR_THUMB)
    {
        const Rect thumb = EMBED_CALL(window_scrollbar.thumb, ScrollbarCfg, .bar_read = bar, .total = args->total,
                                      .displayed = args->displayed, .first = args->first);
        s_bars.dragged = args->bar;
        s_bars.grab = bar->across ? (args->x - thumb.x) : (args->y - thumb.y);
    }
    return hit;
}

void window_bars_drag(const WindowBarsCfg *args)
{
    if (s_bars.dragged == WINDOW_BARS_NONE)
    {
        return;
    }
    const Scrollbar *const bar = &s_bars.bars[s_bars.dragged - 1u];
    EMBED_CALL(window_scrollbar.first_at, ScrollbarCfg, .bar_read = bar, .total = args->total,
               .displayed = args->displayed, .x = args->x - (bar->across ? s_bars.grab : 0),
               .y = args->y - (bar->across ? 0 : s_bars.grab), .first_out = args->first_out);
}

unsigned int window_bars_dragged(void)
{
    return s_bars.dragged;
}

int window_bars_release(void)
{
    const int dragged = s_bars.dragged != WINDOW_BARS_NONE;
    s_bars.dragged = WINDOW_BARS_NONE;
    return dragged;
}
