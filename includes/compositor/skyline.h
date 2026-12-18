// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skyline.h: the skyline that packs boxes on a page. It is a list of segments across the page, each with the height
// that the boxes under it reach. A box goes where it sits lowest, then furthest left. The glyph atlas of the compositor
// packs its glyphs by it, and the bake of reddo2d packs its frames by it (skyline.c)
#ifndef SKYLINE_H
#define SKYLINE_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct SkylineCfg SkylineCfg;

// The places of each array of a skyline for a page `width_` wide. Each segment is at least a pixel wide. Thus a page
// holds at most `width_` segments. A take puts the new segment in before it takes out the ones it covers, and it needs
// one place more
#define SKYLINE_SLOTS(width_) ((embed_u64)(width_) + 1ULL)

// A skyline. It holds how many segments it has, and the segments, each a left, a height and a width. Each array has the
// room of SKYLINE_SLOTS of the width of the page. The page is `page_width` by `page_height`, each 65535 at most
typedef struct
{
    embed_u32 segments;
    embed_u16 *segment_x;
    embed_u16 *segment_y;
    embed_u16 *segment_width;
    embed_u32 page_width;
    embed_u32 page_height;
} Skyline;

// the skyline made one segment across its page at height 0
void skyline_cleared(const SkylineCfg *args);
// The place on the page where a box `width` by `height` sits lowest, then furthest left, into `x_out` and `y_out`. The
// result is the segment where it starts, or the count of segments where it fits nowhere
embed_u32 skyline_fit(const SkylineCfg *args);
// The box `width` by `height` put on the skyline at the segment `at`, which a fit gives. It starts at the left of that
// segment, and sits at the height in `y_out`. A new segment goes on its top, and the segments under it get shorter or
// go. Segments side by side of one height join
void skyline_taken(const SkylineCfg *args);

struct SkylineCfg
{
    Skyline *skyline;
    const Skyline *skyline_read;
    embed_u32 width;
    embed_u32 height;
    embed_u32 at;
    embed_u32 *x_out;
    embed_u32 *y_out;
};

typedef struct
{
    void (*cleared)(const SkylineCfg *args);
    embed_u32 (*fit)(const SkylineCfg *args);
    void (*taken)(const SkylineCfg *args);
} SkylineNs;
EMBED_TABLE_LAYOUT(SkylineNs, cleared, fit, taken);
EMBED_TABLE_STORAGE SkylineNs compositor_skyline EMBED_UNUSED = {
    .cleared = skyline_cleared,
    .fit = skyline_fit,
    .taken = skyline_taken,
};

#endif
