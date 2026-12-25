// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// backdrop.h: an image behind a part of the window. The image covers its place with its own shape, about the middle
// of each, and goes over the ground at a share in percent. The ground keeps its alpha (backdrop.c)
#ifndef WINDOW_BACKDROP_H
#define WINDOW_BACKDROP_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct BackdropCfg BackdropCfg;

// The image `image` over the place `place` of `raster`, inside the raster's clip where it has one. Each pixel mixes
// the four pixels of the image about its place. It then goes over the ground by `percent`, times its own alpha
void backdrop_draw(const BackdropCfg *args);

struct BackdropCfg
{
    Raster *raster;
    const Raster *image;
    Rect place;
    unsigned int percent;
};

typedef struct
{
    void (*draw)(const BackdropCfg *args);
} BackdropNs;
EMBED_TABLE_LAYOUT(BackdropNs, draw);
EMBED_TABLE_STORAGE BackdropNs window_backdrop EMBED_UNUSED = {
    .draw = backdrop_draw,
};

#endif
