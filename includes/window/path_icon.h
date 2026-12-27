// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// path_icon.h: the draw of an icon that is one path. A program holds the path and the colors of its icon, and it gives
// them to each call. The icon thus draws at each size (path_icon.c)
#ifndef WINDOW_PATH_ICON_H
#define WINDOW_PATH_ICON_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct PathIconCfg PathIconCfg;

// the most pixels of a side of the icon: the largest side that a file of icons holds
#define PATH_ICON_SIDE 256u

// An icon of a program: one path of SVG with `length` bytes, which the rule evenodd fills. The icon shows a square of
// the units of the path, from `left` in x and in y, `span` units across. `ground` colors the square, and `mark` colors
// the path on it
typedef struct
{
    const char *path;
    embed_word length;
    float left;
    float span;
    Color ground;
    Color mark;
} PathIcon;

// `icon` drawn into the pixels of `raster`, a square. Each pixel is opaque. The call takes its cell from `owner` and
// gives it back before it returns. The answer is 1. It is 0 for a raster that is no square, and for a side of 0 or past
// PATH_ICON_SIDE. It is also 0 for a path that does not read, and where the pool has no cell
int path_icon_drawn(const PathIconCfg *args);
// The two icons that a window gives to the system, `title` and `taskbar`, at the sides that each system takes. Both lie
// in one cell of the temporary tier from `owner`, and it starts at the pixels of `title`. The caller gives it back
// after the system copies the icons. The answer is 1, or 0 with no cell to give back
int path_icon_window(const PathIconCfg *args);

struct PathIconCfg
{
    const PathIcon *icon;
    const Raster *raster;
    Raster *title;
    Raster *taskbar;
    const CellOwner *owner;
};

typedef struct
{
    int (*drawn)(const PathIconCfg *args);
    int (*window)(const PathIconCfg *args);
} PathIconNs;
EMBED_TABLE_LAYOUT(PathIconNs, drawn, window);
EMBED_TABLE_STORAGE PathIconNs path_icon EMBED_UNUSED = {
    .drawn = path_icon_drawn,
    .window = path_icon_window,
};

#endif
