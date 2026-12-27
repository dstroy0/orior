// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raster_stretched.c: a rectangle of a raster put into a rectangle of another raster at any size. Each pixel of the
// target reads the place of its middle in the source. It takes the pixel there, or it blends the four pixels round that
// place. The places are whole numbers, and thus a part of a picture gets the same pixels as the whole picture
#include "raster.h"

#include "memoria_operor/memoria_operor.h"

// the bits of a place in the source under its whole pixel: 16 of its 16.16 and 16 more, so that a walk across 32767
// pixels drops no pixel
#define STRETCH_BITS 32
#define STRETCH_HALF ((embed_i64)1 << (STRETCH_BITS - 1))

// the 8 bits under the whole pixel of a place, its share of 256
#define STRETCH_SHARE_BITS (STRETCH_BITS - 8)

// two of the four channels of a pixel, each with 8 free bits over it, and the half that rounds each of them
#define STRETCH_HALF_MASK 0x00ff00ffu
#define STRETCH_ROUND 0x00800080u

// a walk across the source: its start, and the way from the edge of a pixel of the target to its middle
typedef struct
{
    embed_i64 start;
    embed_i64 half_step;
} StretchWalk;

// The walk of `count` pixels of the target over `size` of the source in 16.16 from `from`. The half step rounds up. A
// middle that is on the start of a pixel of the source then reads that pixel, and never the one before it
static StretchWalk stretch_walk(embed_i32 from, embed_i32 size, int count)
{
    const embed_i64 halves = (embed_i64)count * 2;
    return (StretchWalk){.start = (embed_i64)from * 65536,
                         .half_step = (((embed_i64)size * 65536) + halves - 1) / halves};
}

// the place in the source of the middle of the pixel `at` of a walk
static embed_i64 stretch_middle(StretchWalk walk, int at)
{
    return walk.start + (walk.half_step * (((embed_i64)at * 2) + 1));
}

// the pixel `at` moved inside a side of `size` pixels
static unsigned int stretch_inside(embed_i64 at, unsigned int size)
{
    const embed_i64 last = (embed_i64)size - 1;
    // the answer is from 0 to the last pixel of the side
    return (unsigned int)((at < 0) ? 0 : ((at > last) ? last : at));
}

// two pixels blended by `share` of 256 of the second, each channel rounded
static Color stretch_blended(Color one, Color other, unsigned int share)
{
    const unsigned int rest = 256u - share;
    // a channel times 256 at most, with the half that rounds it, stays below 65536
    const unsigned int low =
        (((one & STRETCH_HALF_MASK) * rest) + ((other & STRETCH_HALF_MASK) * share) + STRETCH_ROUND) >> 8u;
    const unsigned int high =
        (((one >> 8u) & STRETCH_HALF_MASK) * rest) + (((other >> 8u) & STRETCH_HALF_MASK) * share) + STRETCH_ROUND;
    return (low & STRETCH_HALF_MASK) | (high & ~STRETCH_HALF_MASK);
}

// the pixels of `cut` in the target, each the pixel of the source that holds the place of its middle
static void stretch_points(const RasterStretchedCfg *args, StretchWalk across, StretchWalk down, Rect cut)
{
    const Raster *const source = args->source;
    for (int line = cut.y; line < (cut.y + cut.height); line += 1)
    {
        const embed_i64 row = stretch_middle(down, line - args->place.y) >> STRETCH_BITS;
        const Color *const from = source->pixels + ((embed_word)stretch_inside(row, source->height) * source->width);
        // the cut is inside the target, and thus no place in it is negative
        Color *const out = args->target->pixels + ((embed_word)(unsigned int)line * args->target->width);
        for (int column = cut.x; column < (cut.x + cut.width); column += 1)
        {
            const embed_i64 at = stretch_middle(across, column - args->place.x) >> STRETCH_BITS;
            out[column] = from[stretch_inside(at, source->width)];
        }
    }
}

// the pixels of `cut` in the target, each a blend of the four pixels of the source round the place of its middle
static void stretch_blends(const RasterStretchedCfg *args, StretchWalk across, StretchWalk down, Rect cut)
{
    const Raster *const source = args->source;
    for (int line = cut.y; line < (cut.y + cut.height); line += 1)
    {
        const embed_i64 row_at = stretch_middle(down, line - args->place.y) - STRETCH_HALF;
        const embed_i64 row = row_at >> STRETCH_BITS;
        const Color *const upper = source->pixels + ((embed_word)stretch_inside(row, source->height) * source->width);
        const Color *const lower =
            source->pixels + ((embed_word)stretch_inside(row + 1, source->height) * source->width);
        // the mask leaves the share of the row below, 0 to 255
        const unsigned int row_share = (unsigned int)((row_at >> STRETCH_SHARE_BITS) & 0xff);
        // the cut is inside the target, and thus no place in it is negative
        Color *const out = args->target->pixels + ((embed_word)(unsigned int)line * args->target->width);
        for (int column = cut.x; column < (cut.x + cut.width); column += 1)
        {
            const embed_i64 at = stretch_middle(across, column - args->place.x) - STRETCH_HALF;
            const unsigned int one = stretch_inside(at >> STRETCH_BITS, source->width);
            const unsigned int other = stretch_inside((at >> STRETCH_BITS) + 1, source->width);
            // the mask leaves the share of the pixel at the right, 0 to 255
            const unsigned int share = (unsigned int)((at >> STRETCH_SHARE_BITS) & 0xff);
            out[column] = stretch_blended(stretch_blended(upper[one], upper[other], share),
                                          stretch_blended(lower[one], lower[other], share), row_share);
        }
    }
}

// 1 where each pixel of `place` has one whole pixel of the source, and the rectangle is inside the source
static unsigned int stretch_whole(const RasterStretchedCfg *args)
{
    const embed_i64 right = (embed_i64)args->from_x + args->from_width;
    const embed_i64 bottom = (embed_i64)args->from_y + args->from_height;
    return ((args->from_width == ((embed_i64)args->place.width * 65536)) &&
            (args->from_height == ((embed_i64)args->place.height * 65536)) && ((args->from_x % 65536) == 0) &&
            ((args->from_y % 65536) == 0) && (args->from_x >= 0) && (args->from_y >= 0) &&
            (right <= ((embed_i64)args->source->width * 65536)) &&
            (bottom <= ((embed_i64)args->source->height * 65536)))
               ? 1u
               : 0u;
}

// the pixels of `cut` in the target copied row by row from a source that goes over pixel for pixel
static void stretch_copied(const RasterStretchedCfg *args, Rect cut)
{
    const Raster *const source = args->source;
    // the caller tested that the rectangle is inside the source and the cut inside the target. No place is negative
    const unsigned int from_x = (unsigned int)((args->from_x / 65536) + (cut.x - args->place.x));
    const unsigned int from_y = (unsigned int)((args->from_y / 65536) + (cut.y - args->place.y));
    const unsigned int rows = (unsigned int)cut.height;
    Color *const first = args->target->pixels + ((embed_word)(unsigned int)cut.y * args->target->width) + cut.x;
    for (unsigned int line = 0u; line < rows; line += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = first + ((embed_word)line * args->target->width),
                                .src = source->pixels + ((embed_word)(from_y + line) * source->width) + from_x,
                                .bytes = (embed_word)(unsigned int)cut.width * EMBED_SIZEOF(Color)});
    }
}

unsigned int raster_stretched(const RasterStretchedCfg *args)
{
    const Raster *const target = args->target;
    const Raster *const source = args->source;
    const Rect place = args->place;
    if ((target->pixels == EMBED_NULL) || (source->pixels == EMBED_NULL) || (source->width == 0u) ||
        (source->height == 0u) || (args->from_width < 1) || (args->from_height < 1) || (place.width < 1) ||
        (place.height < 1))
    {
        return 0u;
    }
    // the sides of a raster are far inside an int
    if ((place.x < 0) || (place.y < 0) || (place.width > ((int)target->width - place.x)) ||
        (place.height > ((int)target->height - place.y)))
    {
        return 0u;
    }
    Rect cut = place;
    if (args->part != EMBED_NULL)
    {
        cut = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = cut, .other = *args->part);
    }
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = target->clip))
    {
        cut = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = cut, .other = target->clip);
    }
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = cut))
    {
        return 1u;
    }
    if (stretch_whole(args) != 0u)
    {
        stretch_copied(args, cut);
        return 1u;
    }
    const StretchWalk across = stretch_walk(args->from_x, args->from_width, place.width);
    const StretchWalk down = stretch_walk(args->from_y, args->from_height, place.height);
    if (args->linear != 0u)
    {
        stretch_blends(args, across, down, cut);
    }
    else
    {
        stretch_points(args, across, down, cut);
    }
    return 1u;
}
