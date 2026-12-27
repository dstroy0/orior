// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// hull.h: the convex hull of a polygon, one corner after the other. A clip with `convex` or `inverse` cuts with the
// hull of its polygon, as Spine 4.3 does. The calls hold no state (hull.c)
#ifndef REDDO2D_HULL_H
#define REDDO2D_HULL_H
#include "reddo2d.h"

typedef struct Reddo2dHullCfg Reddo2dHullCfg;

// The first corner of the hull of the `count` places at `places_read`, x and y of each. It is the least one across, and
// the least one down among those
unsigned int reddo2d_hull_first(const Reddo2dHullCfg *args);
// The corner of the hull after the corner `at`. The corners go round one way, and the walk from the first corner comes
// back to it after `count` steps at most. A place on a side of the hull is no corner
unsigned int reddo2d_hull_next(const Reddo2dHullCfg *args);

struct Reddo2dHullCfg
{
    const float *places_read;
    unsigned int count;
    unsigned int at;
};

typedef struct
{
    unsigned int (*first)(const Reddo2dHullCfg *args);
    unsigned int (*next)(const Reddo2dHullCfg *args);
} Reddo2dHullNs;
EMBED_TABLE_LAYOUT(Reddo2dHullNs, first, next);
EMBED_TABLE_STORAGE Reddo2dHullNs reddo2d_hull EMBED_UNUSED = {
    .first = reddo2d_hull_first,
    .next = reddo2d_hull_next,
};

#endif
