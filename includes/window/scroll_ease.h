// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scroll_ease.h: the ease of a scroll, for the editor of tabvla and the lists of r2d. At each frame a scroll goes a
// share of the way that it still has (scroll_ease.c)
#ifndef WINDOW_SCROLL_EASE_H
#define WINDOW_SCROLL_EASE_H
#include "../callback_cfg/callback_cfg.h"

typedef struct ScrollEaseCfg ScrollEaseCfg;

// The milliseconds in which an eased scroll covers all but a share of 1/e of its way. Then the max milliseconds one
// step counts, and a late frame does not jump. Last, the part of a pixel within which a scroll stops
#define WINDOW_SCROLL_EASE_MS 70.0
#define WINDOW_SCROLL_STEP_MAX_MS 40ULL
#define WINDOW_SCROLL_STILL 0.25

// the share of its way that a scroll goes in `since_ms` milliseconds, WINDOW_SCROLL_STEP_MAX_MS at most
double window_scroll_ease_share(const ScrollEaseCfg *args);
// The scroll at `position` stepped by the share `share` of its way to `to`. It stops once it is within
// WINDOW_SCROLL_STILL of a pixel of that place. 1 where it still moves
int window_scroll_ease_toward(const ScrollEaseCfg *args);

struct ScrollEaseCfg
{
    double *position;
    double to;
    double share;
    unsigned long long since_ms;
};

typedef struct
{
    double (*share)(const ScrollEaseCfg *args);
    int (*toward)(const ScrollEaseCfg *args);
} ScrollEaseNs;
EMBED_TABLE_LAYOUT(ScrollEaseNs, share, toward);
EMBED_TABLE_STORAGE ScrollEaseNs window_scroll_ease EMBED_UNUSED = {
    .share = window_scroll_ease_share,
    .toward = window_scroll_ease_toward,
};

#endif
