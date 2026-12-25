// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree_rows.h: what each list of a tree draws in its rows. A line comes down from the arrow of each parent. The arrow
// of a row points down for an open row, and to the right for a closed one (tree_rows.c)
#ifndef WINDOW_TREE_ROWS_H
#define WINDOW_TREE_ROWS_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "palette.h"

typedef struct TreeRowsCfg TreeRowsCfg;

// The sizes in the page's pixels. They are the height of a row, its pad at the left, and the width of a step. Then the
// side of the arrow, the width of the arrow's box, and the size of the text
#define TREE_ROW_HEIGHT 22
#define TREE_ROW_PAD 8
#define TREE_ROW_STEP 12
#define TREE_ROW_ARROW 5
#define TREE_ROW_TWISTY 16
#define TREE_ROW_TEXT 13u

// The arrow at `x`, `y` with the side `side` in `color`, which points down where `open` is 1. An arrow that does not
// fit whole in `clip` does not draw
void window_tree_rows_arrow(const TreeRowsCfg *args);
// The lines of the row `rect` of the depth `depth` on `raster`, cut to `clip`. They take the line color of `palette` at
// the share `share` of FIXED_ONE. The call answers with the x after them
int window_tree_rows_guides(const TreeRowsCfg *args);

struct TreeRowsCfg
{
    Raster *raster;
    const Palette *palette;
    int x;
    int y;
    int side;
    int open;
    Color color;
    Rect rect;
    Rect clip;
    unsigned int depth;
    int scale;
    int share;
};

typedef struct
{
    void (*arrow)(const TreeRowsCfg *args);
    int (*guides)(const TreeRowsCfg *args);
} TreeRowsNs;
EMBED_TABLE_LAYOUT(TreeRowsNs, arrow, guides);
EMBED_TABLE_STORAGE TreeRowsNs window_tree_rows EMBED_UNUSED = {
    .arrow = window_tree_rows_arrow,
    .guides = window_tree_rows_guides,
};

#endif
