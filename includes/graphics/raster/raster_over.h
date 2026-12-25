// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_over.h: a premultiplied color over an opaque ground, for the writers of files that hold no alpha
#ifndef RASTER_OVER_H
#define RASTER_OVER_H
#include "raster.h"

// The color `color` over the ground `ground`, opaque. The channels of the color carry its alpha, and each sum stops at
// 255
EMBED_INLINE Color raster_over(Color color, Color ground)
{
    const unsigned int rest = 255u - ALPHA_OF(color);
    const unsigned int red = RED_OF(color) + (((RED_OF(ground) * rest) + 127u) / 255u);
    const unsigned int green = GREEN_OF(color) + (((GREEN_OF(ground) * rest) + 127u) / 255u);
    const unsigned int blue = BLUE_OF(color) + (((BLUE_OF(ground) * rest) + 127u) / 255u);
    return FORMATS_RGB((red > 255u) ? 255u : red, (green > 255u) ? 255u : green, (blue > 255u) ? 255u : blue);
}

#endif
