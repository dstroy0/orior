// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pack_rects.h: boxes put on pages by the settings of the texture packer of Spine. The pack tries many orders of the
// boxes and many widths of a page, and it keeps the smallest page that holds each box. Where no page holds each box,
// it keeps the page with the most pixels of boxes, and the other boxes go on the next pages.
// Polygons gives a box a mask of the pixels that its image takes. Two boxes can then lie one over the other where their
// masks and their padding stay apart. The pack tries the masks after the boxes, and it keeps the better page.
//
// The settings give the least and the most size of a page, the padding between two boxes, and the padding at the edges.
// They give whether a box can turn, and whether a side is a power of two, a multiple of 4 or equal to the other side.
// The places depend on the sizes alone, and thus the pages are the same on each host (pack_rects.c)
#ifndef REDDO2D_PACK_RECTS_H
#define REDDO2D_PACK_RECTS_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "locus_carcerum/locus_carcerum.h"
#include "pack_settings.h"
#include "reddo2d.h"

typedef struct Reddo2dPackRectsCfg Reddo2dPackRectsCfg;

// the most pixels of a padding
#define REDDO2D_PACK_PADDING_MOST 1024u

// A box: its size, and 1 in `upright` where it does not turn. `mask` has the pixels that its image takes, and
// `turned_mask` has them for the turned box (pack_ground.h). Both are EMBED_NULL for an image that takes each pixel.
// Then come the page of the box and its place there. `turned` is 1 where the box stands turned by 90 degrees, and it
// then takes `height` pixels across and `width` pixels down
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int upright;
    const embed_u64 *mask;
    const embed_u64 *turned_mask;
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int turned;
} Reddo2dPackRect;

// the size of a page
typedef struct
{
    unsigned int width;
    unsigned int height;
} Reddo2dPackPage;

// The `count` boxes at `rects` put on pages by `settings_read`. The table `pages` has room for `count` pages, and the
// count of the pages goes into `pages_out`. With `fast` of the settings at 1, the pack tries one order and two widths.
//
// The call takes its cell from `owner` and gives it back before it returns. The answer is REDDO2D_READ, or one of these
// refusals:
// - REDDO2D_RANGE for a box with a side of 0, a most side past REDDO2D_PNG_SIDE, or a padding past
//   REDDO2D_PACK_PADDING_MOST. It is also for a most side that is below the least side under the rules of the sides.
// - REDDO2D_TOO_LARGE for a box that does not fit on a page of the most size, with its place in `refused_out`.
// - REDDO2D_NO_CELL.
unsigned int reddo2d_pack_rects_put(const Reddo2dPackRectsCfg *args);

struct Reddo2dPackRectsCfg
{
    const Reddo2dPackSettings *settings_read;
    Reddo2dPackRect *rects;
    unsigned int count;
    Reddo2dPackPage *pages;
    unsigned int *pages_out;
    unsigned int *refused_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*put)(const Reddo2dPackRectsCfg *args);
} Reddo2dPackRectsNs;
EMBED_TABLE_LAYOUT(Reddo2dPackRectsNs, put);
EMBED_TABLE_STORAGE Reddo2dPackRectsNs reddo2d_pack_rects EMBED_UNUSED = {
    .put = reddo2d_pack_rects_put,
};

#endif
