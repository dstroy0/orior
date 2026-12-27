// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ninepatch.c: the read of the lines of a ninepatch. A line from the pixel `first` up to the pixel `end`, both counted
// with the edge, leaves `first - 1` pixels before it. It leaves `side - 1 - end` pixels after it. With no line, a split
// stretches the whole side, and a pad is -1
#include "ninepatch.h"
#include "memoria_operor/memoria_operor.h"

// the pixel of a line
#define NINEPATCH_BLACK 0xff000000u
// the number of a side with no pad
#define NINEPATCH_NONE (-1)

// a side of the edge: the pixels, the step from one of them to the next, and their count, the two corners among them
typedef struct
{
    const Color *pixels;
    embed_word step;
    unsigned int count;
} NinepatchSide;

// The line of `side` into `first` and `end`, both 0 for no line. 1, or 0 for a second line or a wrong pixel
static int ninepatch_line(const NinepatchSide *side, unsigned int *first, unsigned int *end)
{
    unsigned int starts = 0u;
    int before = 0;
    int right = 1;
    *first = 0u;
    *end = 0u;
    for (unsigned int at = 1u; at < (side->count - 1u); at += 1u)
    {
        const Color pixel = side->pixels[at * side->step];
        const int black = pixel == NINEPATCH_BLACK;
        right = right && (black || (ALPHA_OF(pixel) == 0u));
        starts += (black && !before) ? 1u : 0u;
        *first = (black && (*first == 0u)) ? at : *first;
        *end = black ? (at + 1u) : *end;
        before = black;
    }
    return right && (starts <= 1u);
}

// The numbers of the line of `side` into `numbers`: before it and after it, both `none` for no line. 1 where a line is
// there
static int ninepatch_numbers(const NinepatchSide *side, unsigned int first, unsigned int end, embed_i32 none,
                             embed_i32 *numbers)
{
    // a side of an image is far inside an int
    numbers[0] = (end != 0u) ? (embed_i32)(first - 1u) : none;
    numbers[1] = (end != 0u) ? (embed_i32)(side->count - 1u - end) : none;
    return end != 0u;
}

unsigned int reddo2d_ninepatch_read(const Reddo2dNinepatchCfg *args)
{
    const Raster *const raster = args->raster_read;
    Reddo2dAtlasImage *const image = args->image;
    if ((raster->width < 3u) || (raster->height < 3u))
    {
        return REDDO2D_UNREAD;
    }
    const embed_word stride = raster->width;
    // the top and the left for the split, then the foot and the right for the pad
    const NinepatchSide sides[4] = {{raster->pixels, 1u, raster->width},
                                    {raster->pixels, stride, raster->height},
                                    {raster->pixels + ((raster->height - 1u) * stride), 1u, raster->width},
                                    {raster->pixels + (stride - 1u), stride, raster->height}};
    embed_i32 numbers[4][2];
    int lines[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        unsigned int first = 0u;
        unsigned int end = 0u;
        if (!ninepatch_line(&sides[at], &first, &end))
        {
            return REDDO2D_UNREAD;
        }
        lines[at] = ninepatch_numbers(&sides[at], first, end, (at < 2u) ? 0 : NINEPATCH_NONE, numbers[at]);
    }
    image->has_split = (lines[0] || lines[1]) ? 1u : 0u;
    image->has_pad = (lines[2] || lines[3]) ? 1u : 0u;
    unsigned int same = 0u;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        image->split[at] = numbers[at / 2u][at % 2u];
        image->pad[at] = numbers[2u + (at / 2u)][at % 2u];
        same += (image->split[at] == image->pad[at]) ? 1u : 0u;
    }
    image->has_pad = ((image->has_split != 0u) && (same == 4u)) ? 0u : image->has_pad;
    return REDDO2D_READ;
}

// The line of the numbers `numbers` drawn on the `count` pixels at `pixels`, `step` apart. A number below 0 has no line
static void ninepatch_line_drawn(Color *pixels, embed_word step, unsigned int count, const embed_i32 *numbers)
{
    const int there = (numbers[0] >= 0) && (numbers[1] >= 0);
    // a side of an image is far inside an int, and a line past it has no pixel
    const embed_i32 end = (embed_i32)count - 1 - numbers[1];
    for (embed_i32 at = numbers[0] + 1; there && (at < end); at += 1)
    {
        pixels[(embed_word)at * step] = NINEPATCH_BLACK;
    }
}

void reddo2d_ninepatch_drawn(const Reddo2dNinepatchCfg *args)
{
    const Raster *const raster = args->raster;
    const Reddo2dAtlasImage *const image = args->image;
    const embed_word stride = raster->width;
    if (image->has_split != 0u)
    {
        ninepatch_line_drawn(raster->pixels, 1u, raster->width, image->split);
        ninepatch_line_drawn(raster->pixels, stride, raster->height, image->split + 2);
    }
    if (image->has_pad != 0u)
    {
        ninepatch_line_drawn(raster->pixels + ((raster->height - 1u) * stride), 1u, raster->width, image->pad);
        ninepatch_line_drawn(raster->pixels + (stride - 1u), stride, raster->height, image->pad + 2);
    }
}

void reddo2d_ninepatch_stripped(const Reddo2dNinepatchCfg *args)
{
    Raster *const raster = args->raster;
    const embed_word stride = raster->width;
    const unsigned int width = raster->width - 2u;
    const unsigned int height = raster->height - 2u;
    for (unsigned int line = 0u; line < height; line += 1u)
    {
        // each row goes to a place before its own, and the rows go from the first to the last
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = raster->pixels + ((embed_word)line * width),
                   .src = raster->pixels + ((line + 1u) * stride) + 1u, .bytes = width * EMBED_SIZEOF(Color));
    }
    raster->width = width;
    raster->height = height;
}
