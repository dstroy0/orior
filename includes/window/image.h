// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// image.h: an image drawn into a place on a raster: a rectangle of a page, whose rows a call of the caller reads. Tab
// and r2d both draw through it (image.c)
#ifndef WINDOW_IMAGE_H
#define WINDOW_IMAGE_H
#include "../raster/raster.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"

// The source of an image: its page, and the place and the size of its rectangle on the page. They are in the pixels of
// the page. The draw takes the pixel nearest to each pixel of the place. Each pixel of a page holds its colors
// multiplied by its alpha
typedef struct
{
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
} WindowImage;

// The `width` pixels of the row `y` of the page `page`, from the pixel `x`, that a call of a row copies into `out`
typedef struct
{
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int width;
    embed_u32 *out;
} WindowImageRowCfg;

typedef struct WindowImageCfg WindowImageCfg;

// The image `source` drawn into `place`, no further than `clip` and the clip of the raster. The call `row` reads each
// row of the source, and gives 1, or 0 where the page has no such row. Each pixel takes the nearest pixel of its
// source. It goes over the raster as the compositor puts a pixel with its colors multiplied by its alpha. A row of the
// source reads once for each row that it gives, and the rows that it gives share one sample.
//
// `smoothing` is a word of RASTER_SMOOTHED (raster_smooth.h), and 0 is the nearest pixel. With `means`, a smaller place
// takes the mean of the pixels that each pixel covers. With `keeps_edges`, a pixel that is not whole stays the nearest
// one
void window_image_draw(const WindowImageCfg *args);
// the draw of an image with Smoothing or with the mean, into the part `shown` of its place (image_smooth.c)
void window_image_smoothed(const WindowImageCfg *args, Rect shown);
struct WindowImageCfg
{
    Raster *raster;
    Rect place;
    Rect clip;
    WindowImage source;
    int (*row)(const WindowImageRowCfg *args);
    unsigned int smoothing;
    int means;
    int keeps_edges;
};

typedef struct
{
    void (*draw)(const WindowImageCfg *args);
} WindowImageNs;
EMBED_TABLE_LAYOUT(WindowImageNs, draw);
EMBED_TABLE_STORAGE WindowImageNs window_image EMBED_UNUSED = {
    .draw = window_image_draw,
};

#endif
