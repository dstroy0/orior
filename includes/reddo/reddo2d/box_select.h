// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// box_select.h: the box that a drag draws round things in a view, and what it selects. A box selects each place inside
// it, and each polygon or path that it touches or covers. Each call reads what its caller gives and holds no state
// (box_select.c)
#ifndef REDDO2D_BOX_SELECT_H
#define REDDO2D_BOX_SELECT_H

#include "../../platform/platform.h"

typedef struct Reddo2dBoxSelectCfg Reddo2dBoxSelectCfg;

// The sides of a box, with `left` at most `right` and `top` at most `bottom`
typedef struct
{
    float left;
    float top;
    float right;
    float bottom;
} Reddo2dSelectBox;

// the box of a drag from the place `from` to the place `to`, in each direction of the drag
Reddo2dSelectBox reddo2d_box_select_dragged(const Reddo2dBoxSelectCfg *args);
// a bit in `picks_out` for each of the `count` places inside `box`, and each other bit stays as it is
void reddo2d_box_select_picked(const Reddo2dBoxSelectCfg *args);
// 1 where the place `from` is inside the polygon of the `count` places
int reddo2d_box_select_inside(const Reddo2dBoxSelectCfg *args);
// 1 where the polygon of the `count` places touches `box`, covers it, or is inside it
int reddo2d_box_select_polygon(const Reddo2dBoxSelectCfg *args);
// 1 where the path of the `count` places touches `box` or is inside it. Each knot has its two handles around it
int reddo2d_box_select_path(const Reddo2dBoxSelectCfg *args);

struct Reddo2dBoxSelectCfg
{
    Reddo2dSelectBox box;
    float from[2];
    float to[2];
    // x and y of each place
    const float *places_read;
    unsigned int count;
    unsigned int closed;
    // a word for each 64 places
    unsigned long long *picks_out;
};

typedef struct
{
    Reddo2dSelectBox (*dragged)(const Reddo2dBoxSelectCfg *args);
    void (*picked)(const Reddo2dBoxSelectCfg *args);
    int (*inside)(const Reddo2dBoxSelectCfg *args);
    int (*polygon)(const Reddo2dBoxSelectCfg *args);
    int (*path)(const Reddo2dBoxSelectCfg *args);
} Reddo2dBoxSelectNs;
EMBED_TABLE_LAYOUT(Reddo2dBoxSelectNs, dragged, picked, inside, polygon, path);
EMBED_TABLE_STORAGE Reddo2dBoxSelectNs reddo2d_box_select EMBED_UNUSED = {
    .dragged = reddo2d_box_select_dragged,
    .picked = reddo2d_box_select_picked,
    .inside = reddo2d_box_select_inside,
    .polygon = reddo2d_box_select_polygon,
    .path = reddo2d_box_select_path,
};

#endif
