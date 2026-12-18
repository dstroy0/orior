// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// backdrop.c: an image behind a part of the window. The image covers its place, and each pixel of the place mixes
// the four pixels of the image about it. The mix then goes over the ground at the share
#include "backdrop.h"

// two colors to mix, and the 256ths of the second in the mix. Then the part of the raster to draw
typedef struct
{
    Color from;
    Color to;
    unsigned int share;
    const BackdropCfg *backdrop;
    Rect part;
} BackdropCtx;

// the colors `from` and `to` mixed by `share` 256ths of `to`, each of the four bytes apart
EMBED_INLINE Color backdrop_mix(const BackdropCtx *args)
{
    // each byte times at most 256 stays inside its two bytes
    const Color kept = 256u - args->share;
    const Color red_blue =
        ((((args->from & 0x00ff00ffu) * kept) + ((args->to & 0x00ff00ffu) * args->share)) >> 8u) & 0x00ff00ffu;
    const Color alpha_green =
        ((((args->from >> 8u) & 0x00ff00ffu) * kept) + (((args->to >> 8u) & 0x00ff00ffu) * args->share)) & 0xff00ff00u;
    return red_blue | alpha_green;
}

// The image over the part `part` of the raster, inside the place of the backdrop. The image covers the whole place
// with its own shape, about the middle of each
EMBED_INLINE void backdrop_put(const BackdropCtx *args)
{
    const Raster *const image = args->backdrop->image;
    Raster *const raster = args->backdrop->raster;
    const Rect place = args->backdrop->place;
    const Rect part = args->part;
    // the part of the image that shows: one whole side, and the middle of the other side at the shape of the place
    const unsigned long long image_width = image->width;
    const unsigned long long image_height = image->height;
    // the place's sides are not negative
    const unsigned long long place_width = (unsigned long long)place.width;
    const unsigned long long place_height = (unsigned long long)place.height;
    const int wide = (image_width * place_height) > (image_height * place_width);
    unsigned long long shown_width = wide ? ((image_height * place_width) / place_height) : image_width;
    unsigned long long shown_height = wide ? image_height : ((image_width * place_height) / place_width);
    shown_width = (shown_width == 0ULL) ? 1ULL : shown_width;
    shown_height = (shown_height == 0ULL) ? 1ULL : shown_height;
    // The image's steps for each pixel of the place, and the place of the first pixel's middle in the image. Each is in
    // 65536ths of a pixel of the image. The sides of the image are far inside what a long long holds at that scale
    const long long across = (long long)((shown_width << 16u) / place_width);
    const long long down = (long long)((shown_height << 16u) / place_height);
    const long long left = (long long)(((image_width - shown_width) << 16u) / 2ULL) + (across / 2) - 32768;
    const long long top = (long long)(((image_height - shown_height) << 16u) / 2ULL) + (down / 2) - 32768;
    const long long right_edge = (long long)((image_width - 1ULL) << 16u);
    const long long bottom_edge = (long long)((image_height - 1ULL) << 16u);
    const unsigned int share = ((args->backdrop->percent * 256u) + 50u) / 100u;
    for (int y = part.y; y < part.y + part.height; y += 1)
    {
        long long at_y = top + ((long long)(y - place.y) * down);
        at_y = (at_y < 0) ? 0 : ((at_y > bottom_edge) ? bottom_edge : at_y);
        // the rows are inside the image, and the fraction is a byte
        const unsigned long long row = (unsigned long long)at_y >> 16u;
        const unsigned long long below = (row + 1ULL < image_height) ? (row + 1ULL) : row;
        const unsigned int down_part = (unsigned int)((at_y >> 8) & 0xff);
        const Color *const upper = &image->pixels[row * image_width];
        const Color *const lower = &image->pixels[below * image_width];
        // the part is inside the raster
        Color *const out = &raster->pixels[((unsigned long long)y * raster->width) + (unsigned long long)part.x];
        for (int x = 0; x < part.width; x += 1)
        {
            long long at_x = left + ((long long)((part.x + x) - place.x) * across);
            at_x = (at_x < 0) ? 0 : ((at_x > right_edge) ? right_edge : at_x);
            // the columns are inside the image, and the fraction is a byte
            const unsigned long long column = (unsigned long long)at_x >> 16u;
            const unsigned long long beside = (column + 1ULL < image_width) ? (column + 1ULL) : column;
            const unsigned int across_part = (unsigned int)((at_x >> 8) & 0xff);
            const Color color = EMBED_CALL(backdrop_mix, BackdropCtx,
                                              .from = EMBED_CALL(backdrop_mix, BackdropCtx, .from = upper[column],
                                                                 .to = upper[beside], .share = across_part),
                                              .to = EMBED_CALL(backdrop_mix, BackdropCtx, .from = lower[column],
                                                               .to = lower[beside], .share = across_part),
                                              .share = down_part);
            const Color ground = out[x];
            const Color mixed = EMBED_CALL(backdrop_mix, BackdropCtx, .from = ground, .to = color,
                                              .share = (share * ALPHA_OF(color)) / 255u);
            out[x] = (mixed & 0x00ffffffu) | (ground & 0xff000000u);
        }
    }
}

void backdrop_draw(const BackdropCfg *args)
{
    const Raster *const raster = args->raster;
    const Raster *const image = args->image;
    if ((args->percent == 0u) || (image->pixels == NULL) || (image->width == 0u) || (image->height == 0u) ||
        (args->place.width <= 0) || (args->place.height <= 0))
    {
        return;
    }
    // the raster's sides are far inside what an int represents
    Rect whole = {0, 0, (int)raster->width, (int)raster->height};
    if ((raster->clip.width > 0) && (raster->clip.height > 0))
    {
        whole = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = whole, .other = raster->clip);
    }
    const Rect part = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->place, .other = whole);
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = part))
    {
        EMBED_CALL(backdrop_put, BackdropCtx, .backdrop = args, .part = part);
    }
}
