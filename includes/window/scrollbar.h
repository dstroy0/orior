// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scrollbar.h: the scrollbar that each part that scrolls draws along its side or its foot, as the stylesheet draws
// one. It has an arrow at each end, a clear track between them, and the thumb in the third text color with round ends.
// The thumb's length is the share of the whole in view and its place the share before the view. A part whose whole is
// in view has no scrollbar, and the scrollbar draws nothing and answers no press there.
//
// The code arranges a scrollbar once for its place, its direction and its scale. The layout makes its two arrows and
// the two round ends of the thumb as masks of coverage, as the code makes a glyph once.
// A frame positions the masks and fills the straight middle of the thumb between its ends. The place of the thumb is
// all that a frame works out (scrollbar.c)
#ifndef WINDOW_SCROLLBAR_H
#define WINDOW_SCROLLBAR_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "palette.h"

typedef struct ScrollbarCfg ScrollbarCfg;

// the scrollbar's thickness, an arrow's length and the thumb's least length, in unscaled pixels. And the max pixels a
// thickness takes at any scale, which bounds the masks' cells
#define SCROLLBAR_WIDTH 10
// the pixels the editor's scrollbar is in from the work's line, past the editor's own padding
#define SCROLLBAR_STANDOFF 2
#define SCROLLBAR_ARROW 10
#define SCROLLBAR_THUMB_MIN 16
#define SCROLLBAR_SIDE_MAX 64u

// what a press lands on: nothing, the arrow before, the arrow after, the thumb, or the track before or after the thumb
#define SCROLLBAR_NONE 0u
#define SCROLLBAR_UP 1u
#define SCROLLBAR_DOWN 2u
#define SCROLLBAR_THUMB 3u
#define SCROLLBAR_ABOVE 4u
#define SCROLLBAR_BELOW 5u

// A scrollbar arranged:
//   - whether it runs across, under what scrolls sideways, and not down beside it.
//   - the scale of its layout, where it is, and its track between the arrows.
//   - the thickness of the thumb, its inset from the sides of the scrollbar, and its least length.
//   - the arrows before and after, and the ends of the thumb before and after, as masks.
//   - the cells that the coverage of the masks lies in.
typedef struct
{
    int across;
    int scale;
    Rect rect;
    Rect track;
    int thickness;
    int inset;
    int least;
    RasterMask arrow_before;
    RasterMask arrow_after;
    RasterMask end_before;
    RasterMask end_after;
    unsigned char arrow_cover[2][SCROLLBAR_SIDE_MAX * SCROLLBAR_SIDE_MAX];
    unsigned char end_cover[2][SCROLLBAR_SIDE_MAX * SCROLLBAR_SIDE_MAX];
} Scrollbar;

// A scrollbar, arranged at `rect`, that runs `across` or down, at `scale`, a percent. Then the lines of the whole
// `total`, the lines in view `displayed`, and the first line in view `first`.
// Then whether the pointer is on the thumb, and a press at x, y. Last, where the first line that a dragged thumb puts
// in view goes
struct ScrollbarCfg
{
    Scrollbar *bar;
    const Scrollbar *bar_read;
    Rect rect;
    int across;
    int scale;
    Raster *raster;
    const Palette *palette;
    unsigned long long total;
    unsigned long long displayed;
    unsigned long long first;
    int pointed;
    int x;
    int y;
    unsigned long long *first_out;
};

// the scrollbar arranged at `rect`, `across` or down, at `scale`: its masks made where its thickness or direction
// changed, else retained
void scrollbar_layout(const ScrollbarCfg *args);
// whether the whole is more than its view, so that a scrollbar is
int scrollbar_needed(const ScrollbarCfg *args);
// the scrollbar drawn, nothing where none is
void scrollbar_draw(const ScrollbarCfg *args);
// where the thumb is, empty where no scrollbar is
Rect scrollbar_thumb(const ScrollbarCfg *args);
// what a press at x, y lands on
unsigned int scrollbar_hit(const ScrollbarCfg *args);
// the first line in view that puts the thumb's start at x, or at y where the scrollbar runs down, into `first_out`
void scrollbar_first_at(const ScrollbarCfg *args);

typedef struct
{
    void (*layout)(const ScrollbarCfg *args);
    int (*needed)(const ScrollbarCfg *args);
    void (*draw)(const ScrollbarCfg *args);
    Rect (*thumb)(const ScrollbarCfg *args);
    unsigned int (*hit)(const ScrollbarCfg *args);
    void (*first_at)(const ScrollbarCfg *args);
} ScrollbarNs;
EMBED_TABLE_LAYOUT(ScrollbarNs, layout, needed, draw, thumb, hit, first_at);
EMBED_TABLE_STORAGE ScrollbarNs window_scrollbar EMBED_UNUSED = {
    .layout = scrollbar_layout,
    .needed = scrollbar_needed,
    .draw = scrollbar_draw,
    .thumb = scrollbar_thumb,
    .hit = scrollbar_hit,
    .first_at = scrollbar_first_at,
};

#endif
