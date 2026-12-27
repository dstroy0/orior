// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_reach_check.h: the box that a paint of an SVG document reached, against the pixels that it changed. Each paint of
// a check goes through svg_reach_seen, and the end of the check calls svg_reach_checked
#ifndef SVG_REACH_CHECK_H
#define SVG_REACH_CHECK_H
#include "../../../../../../includes/graphics/raster/raster.h"
#include "../../../ui/cli/cli_check.h"

// the box of the paint at hand, the paints with a box, and those that changed a pixel outside of their box
static unsigned int s_reach[4];
static unsigned int s_reach_boxes;
static unsigned int s_reach_missed;

// the pixels of `raster`, all `ground` before the paint, against the box
static void svg_reach_seen(const Raster *raster, Color ground)
{
    unsigned int outside = 0u;
    for (unsigned int y = 0u; y < raster->height; y += 1u)
    {
        for (unsigned int x = 0u; x < raster->width; x += 1u)
        {
            const int inside = (x >= s_reach[0]) && (x < s_reach[2]) && (y >= s_reach[1]) && (y < s_reach[3]);
            outside += (!inside && (raster->pixels[((embed_word)y * raster->width) + x] != ground)) ? 1u : 0u;
        }
    }
    s_reach_boxes += (s_reach[2] != 0u) ? 1u : 0u;
    s_reach_missed += (outside != 0u) ? 1u : 0u;
}

static void svg_reach_checked(void)
{
    cli_check((s_reach_boxes != 0u) && (s_reach_missed == 0u),
              "each paint changes pixels in the box that it gives alone");
}

#endif
