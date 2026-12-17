// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// backdrop.h: an image behind a part of the window. The image covers its place with its own shape, about the middle
// of each, and goes over the ground at a share in percent. The ground keeps its alpha (backdrop.c)
#ifndef GUI_WINDOW_BACKDROP_H
#define GUI_WINDOW_BACKDROP_H
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct GuiBackdropCfg GuiBackdropCfg;

// The image `image` over the place `place` of `raster`, inside the raster's clip where it has one. Each pixel mixes
// the four pixels of the image about its place. It then goes over the ground by `percent`, times its own alpha
void gui_backdrop_draw(const GuiBackdropCfg *args);

struct GuiBackdropCfg
{
    GuiRaster *raster;
    const GuiRaster *image;
    GuiRect place;
    unsigned int percent;
};

typedef struct
{
    void (*draw)(const GuiBackdropCfg *args);
} GuiBackdropNs;
EMBED_TABLE_LAYOUT(GuiBackdropNs, draw);
EMBED_TABLE_STORAGE GuiBackdropNs gui_backdrop EMBED_UNUSED = {
    .draw = gui_backdrop_draw,
};

#endif
