// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_smooth.h: the color of an image between its pixels, by the Smoothing of Spine. Smoothing goes from 0 to 11. 0
// gives the nearest pixel. 1 to 10 give a tenth to all of the mix of the four nearest pixels, and the rest from the
// nearest one. 11 gives the cubic of Catmull and Rom through the 16 nearest pixels
#ifndef RASTER_SMOOTH_H
#define RASTER_SMOOTH_H
#include "../../base/arith/arith.h"
#include "raster.h"

// The word of a call for the Smoothing `step_`. A word of 0 is a call with no Smoothing, which takes the whole mix
#define RASTER_SMOOTHED(step_) ((step_) + 1u)
#define RASTER_SMOOTH_NEAREST 1u
#define RASTER_SMOOTH_CUBIC 12u
#define RASTER_SMOOTH_TENTHS 10.0f

// the column or the row `whole` of a side of `size` pixels, where a place past an edge takes the pixel at that edge
EMBED_INLINE embed_word raster_smooth_kept(int whole, unsigned int size)
{
    const int above = (whole < 0) ? 0 : whole;
    // the place is 0 or more after the first bound, and the side of an image fits an int
    return (embed_word)((above < (int)size) ? above : ((int)size - 1));
}

EMBED_INLINE int raster_smooth_floor(float place)
{
    const int whole = (int)place;
    return whole - ((place < (float)whole) ? 1 : 0);
}

// The pixel of `image` at the column `column` and the row `row`, times `share`, added to the four channels at `sums`.
// Its colors take their alpha first where `premultiplied` is 0
EMBED_INLINE void raster_smooth_added(const Raster *image, int column, int row, int premultiplied, float share,
                                      float *sums)
{
    const embed_word place =
        (raster_smooth_kept(row, image->height) * image->width) + raster_smooth_kept(column, image->width);
    const Color color = image->pixels[place];
    const float alpha = (float)ALPHA_OF(color);
    const float each = share * ((premultiplied != 0) ? 1.0f : (alpha / 255.0f));
    sums[0] += (float)BLUE_OF(color) * each;
    sums[1] += (float)GREEN_OF(color) * each;
    sums[2] += (float)RED_OF(color) * each;
    sums[3] += alpha * share;
}

// the shares of the four pixels round a place `part` past the second of them, by the cubic of Catmull and Rom
EMBED_INLINE void raster_smooth_cubic(float part, float *shares)
{
    const float square = part * part;
    const float cube = square * part;
    shares[0] = 0.5f * ((2.0f * square) - cube - part);
    shares[1] = 0.5f * ((3.0f * cube) - (5.0f * square) + 2.0f);
    shares[2] = 0.5f * ((4.0f * square) - (3.0f * cube) + part);
    shares[3] = 0.5f * (cube - square);
}

// The color of `image` at the place `across`, `down` in its pixels, multiplied by its alpha, by the word `smoothing` of
// RASTER_SMOOTHED. `premultiplied` is 1 where the pixels carry their alpha
EMBED_INLINE Color raster_smooth(const Raster *image, float across, float down, int premultiplied,
                                 unsigned int smoothing)
{
    float sums[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const int cubic = smoothing == RASTER_SMOOTH_CUBIC;
    const float tenths = (float)(smoothing - RASTER_SMOOTH_NEAREST);
    const float mixed = cubic ? 1.0f : (tenths / RASTER_SMOOTH_TENTHS);
    const float left = across - 0.5f;
    const float top = down - 0.5f;
    const int column = raster_smooth_floor(left);
    const int row = raster_smooth_floor(top);
    const float part_x = left - (float)column;
    const float part_y = top - (float)row;
    // the four pixels of a mix are the two in the middle of those of a cubic
    float shares_x[4] = {0.0f, 1.0f - part_x, part_x, 0.0f};
    float shares_y[4] = {0.0f, 1.0f - part_y, part_y, 0.0f};
    if (cubic)
    {
        raster_smooth_cubic(part_x, shares_x);
        raster_smooth_cubic(part_y, shares_y);
    }
    else
    {
        raster_smooth_added(image, raster_smooth_floor(across), raster_smooth_floor(down), premultiplied, 1.0f - mixed,
                            sums);
    }
    for (int at = 0; at < 16; at += 1)
    {
        raster_smooth_added(image, (column - 1) + (at & 3), (row - 1) + (at >> 2), premultiplied,
                            mixed * shares_x[at & 3] * shares_y[at >> 2], sums);
    }
    // A cubic can pass the ends of a byte. A channel stays at its alpha at most, as each pixel that carries its alpha
    const float alpha = arith_clamp_f32(sums[3], 0.0f, 255.0f);
    // each kept value and its half are inside a byte
    const Color blue = (Color)(arith_clamp_f32(sums[0], 0.0f, alpha) + 0.5f);
    const Color green = (Color)(arith_clamp_f32(sums[1], 0.0f, alpha) + 0.5f);
    const Color red = (Color)(arith_clamp_f32(sums[2], 0.0f, alpha) + 0.5f);
    return ((Color)(alpha + 0.5f) << 24u) | (red << 16u) | (green << 8u) | blue;
}

#endif
