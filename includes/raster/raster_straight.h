// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_straight.h: the two forms of a color. A premultiplied color carries its alpha in its channels, as the
// compositor takes it. A straight color does not, as a PNG file holds it
#ifndef RASTER_STRAIGHT_H
#define RASTER_STRAIGHT_H
#include "raster.h"

// The premultiplied color `color` as a straight color: each channel over the alpha, rounded and 255 at most. A color
// with an alpha of 0 is 0
EMBED_INLINE Color raster_straight(Color color)
{
    const unsigned int alpha = ALPHA_OF(color);
    // an alpha of 0 divides by 1, and its channels are 0
    const unsigned int by = alpha + ((alpha == 0u) ? 1u : 0u);
    const unsigned int red = ((RED_OF(color) * 255u) + (by / 2u)) / by;
    const unsigned int green = ((GREEN_OF(color) * 255u) + (by / 2u)) / by;
    const unsigned int blue = ((BLUE_OF(color) * 255u) + (by / 2u)) / by;
    const unsigned int kept_red = (red > 255u) ? 255u : red;
    const unsigned int kept_green = (green > 255u) ? 255u : green;
    const unsigned int kept_blue = (blue > 255u) ? 255u : blue;
    return (alpha == 0u) ? 0u : ((alpha << 24u) | (kept_red << 16u) | (kept_green << 8u) | kept_blue);
}

// the straight color `color` with its channels times its alpha, rounded
EMBED_INLINE Color raster_premultiplied(Color color)
{
    const unsigned int alpha = ALPHA_OF(color);
    const unsigned int red = ((RED_OF(color) * alpha) + 127u) / 255u;
    const unsigned int green = ((GREEN_OF(color) * alpha) + 127u) / 255u;
    const unsigned int blue = ((BLUE_OF(color) * alpha) + 127u) / 255u;
    return (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
}

#endif
