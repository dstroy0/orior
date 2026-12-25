// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_resampled.h: a whole picture at another size, by one of the ways that image programs name. Nearest takes the
// pixel at a place, and Bilinear blends 4 pixels round it. Bicubic blends 16 pixels round it with the cubic of -0.5.
//
// Auto takes the mean of the pixels that each pixel of a smaller picture covers, and Bicubic for a larger picture. The
// colors carry their alpha (raster_resampled.c)
#ifndef RASTER_RESAMPLED_H
#define RASTER_RESAMPLED_H
#include "embed_dispatch_layout.h"
#include "raster.h"

typedef struct RasterResampledCfg RasterResampledCfg;

#define RASTER_RESAMPLED_AUTO 0u
#define RASTER_RESAMPLED_NEAREST 1u
#define RASTER_RESAMPLED_BILINEAR 2u
#define RASTER_RESAMPLED_BICUBIC 3u

// The picture `source` put over the whole of `target` by the way `way`. The call takes no cell. The answer is 1, or 0
// where a raster has no pixels, a side is past 32767, or `way` is none of the four
unsigned int raster_resampled(const RasterResampledCfg *args);

struct RasterResampledCfg
{
    Raster *target;
    const Raster *source;
    unsigned int way;
};

typedef struct
{
    unsigned int (*put)(const RasterResampledCfg *args);
} RasterResampledNs;
EMBED_TABLE_LAYOUT(RasterResampledNs, put);
EMBED_TABLE_STORAGE RasterResampledNs raster_resample EMBED_UNUSED = {
    .put = raster_resampled,
};

#endif
