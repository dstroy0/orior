// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reddo_icon.h: the icon of reddo, a prism that splits a beam into three. The windows of the editor and of the games
// show it. reddo.ico holds it for the programs on Windows. Its shape is one path, and thus it draws at each size
// (reddo_icon.c)
#ifndef REDDO_ICON_H
#define REDDO_ICON_H
#include "../../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct ReddoIconCfg ReddoIconCfg;

// the most pixels of a side of the icon: the largest side that a file of icons holds
#define REDDO_ICON_SIDE 256u
// the ground of the icon, and the prism on it
#define REDDO_ICON_GROUND FORMATS_RGB(41u, 48u, 120u)
#define REDDO_ICON_MARK FORMATS_RGB(221u, 228u, 255u)

// The icon drawn into the pixels of `raster`, a square. Each pixel is opaque. The call takes its cell from `owner` and
// gives it back before it returns. The answer is 1. It is 0 where the raster is no square, where its side is 0 or past
// REDDO_ICON_SIDE, or where the pool has no cell
int reddo_icon_drawn(const ReddoIconCfg *args);
// The two icons that a window gives to the system, `title` and `taskbar`, at the sides that each system takes. Both lie
// in one cell of the temporary tier from `owner`, and it starts at the pixels of `title`. The caller gives it back
// after the system copies the icons. The answer is 1, or 0 with no cell to give back
int reddo_icon_window(const ReddoIconCfg *args);

struct ReddoIconCfg
{
    const Raster *raster;
    Raster *title;
    Raster *taskbar;
    const CellOwner *owner;
};

typedef struct
{
    int (*drawn)(const ReddoIconCfg *args);
    int (*window)(const ReddoIconCfg *args);
} ReddoIconNs;
EMBED_TABLE_LAYOUT(ReddoIconNs, drawn, window);
EMBED_TABLE_STORAGE ReddoIconNs reddo_icon EMBED_UNUSED = {
    .drawn = reddo_icon_drawn,
    .window = reddo_icon_window,
};

#endif
