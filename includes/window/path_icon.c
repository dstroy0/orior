// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// path_icon.c: the draw of an icon of one path. The path goes into an outline of lines, and a transform moves the
// outline into the pixels of the square. A fill gives the cover of each pixel. A pixel takes the color of the path by
// its cover, and the color of the ground by the rest
#include "path_icon.h"
#include "../graphics/vector/vector.h"
#include "../platform/platform_pool.h"
#include "window_thread/window_thread_calls.h"

// the room of the outline: the corners of the path with the first corner of each contour again, and its contours
#define ICON_POINTS 40u
#define ICON_CONTOURS 4u

// `ground` and `mark` mixed in the byte at `shift` of a color, by `cover` of 255
static Color icon_mixed(const PathIcon *icon, unsigned int cover, unsigned int shift)
{
    const unsigned int ground = (icon->ground >> shift) & 0xffu;
    const unsigned int mark = (icon->mark >> shift) & 0xffu;
    // the sum is at most 255 by 255, and the 127 rounds the share to its nearest byte
    return (((ground * (255u - cover)) + (mark * cover) + 127u) / 255u) << shift;
}

int path_icon_drawn(const PathIconCfg *args)
{
    const PathIcon *const icon = args->icon;
    const unsigned int side = args->raster->width;
    if ((side == 0u) || (side > PATH_ICON_SIDE) || (args->raster->height != side))
    {
        return 0;
    }
    const embed_word pixels = (embed_word)side * side;
    // the covers of the pixels, then the counts of a row
    float *const cover =
        (float *)g_platform_guard->temporary_buf_alloc((pixels * EMBED_SIZEOF(float)) + side, args->owner);
    if (cover == EMBED_NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = cover, .val = 0, .bytes = pixels * EMBED_SIZEOF(float)});
    VectorPoint points[ICON_POINTS];
    unsigned int ends[ICON_CONTOURS];
    unsigned char closed[ICON_CONTOURS];
    VectorFillWork work[ICON_POINTS];
    VectorFillWork scratch[ICON_POINTS];
    VectorOutline outline = {points, ICON_POINTS, 0u, ends, closed, ICON_CONTOURS, 0u};
    // a side of 256 pixels at most is exact in a float
    const float scale = (float)side / icon->span;
    const VectorTransform place = {scale, 0.0f, 0.0f, scale, -(icon->left * scale), -(icon->left * scale)};
    // the path of an icon is a few hundred bytes, far inside an unsigned int
    const unsigned int answer = EMBED_CALL(vector_path.read, VectorCfg, .text = icon->path,
                                           .length = (unsigned int)icon->length, .pixels = scale, .outline = &outline);
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline, .transform = place);
    EMBED_CALL(vector_cover.fill, VectorCfg, .outline_read = &outline, .rule = VECTOR_EVENODD, .cover = cover,
               .width = side, .height = side, .counts = (unsigned char *)(cover + pixels), .work = work,
               .scratch = scratch);
    for (embed_word at = 0u; at < pixels; at += 1u)
    {
        // a cover from 0 to 1 by 255, rounded, is a byte
        const unsigned int share = (unsigned int)((cover[at] * 255.0f) + 0.5f);
        args->raster->pixels[at] = RGBA(0u, 0u, 0u, 255u) | icon_mixed(icon, share, 16u) | icon_mixed(icon, share, 8u) |
                                   icon_mixed(icon, share, 0u);
    }
    g_platform_guard->buf_release(cover, args->owner);
    return answer == VECTOR_READ;
}

int path_icon_window(const PathIconCfg *args)
{
    const embed_word title = (embed_word)THREAD_ICON_SMALL * THREAD_ICON_SMALL;
    const embed_word taskbar = (embed_word)ICON_LARGE * ICON_LARGE;
    Color *const pixels =
        (Color *)g_platform_guard->temporary_buf_alloc((title + taskbar) * EMBED_SIZEOF(Color), args->owner);
    if (pixels == EMBED_NULL)
    {
        return 0;
    }
    *args->title = (Raster){.width = THREAD_ICON_SMALL, .height = THREAD_ICON_SMALL, .pixels = pixels};
    *args->taskbar = (Raster){.width = ICON_LARGE, .height = ICON_LARGE, .pixels = pixels + title};
    if (EMBED_CALL(path_icon_drawn, PathIconCfg, .icon = args->icon, .raster = args->title, .owner = args->owner) &&
        EMBED_CALL(path_icon_drawn, PathIconCfg, .icon = args->icon, .raster = args->taskbar, .owner = args->owner))
    {
        return 1;
    }
    g_platform_guard->buf_release(pixels, args->owner);
    args->title->pixels = EMBED_NULL;
    args->taskbar->pixels = EMBED_NULL;
    return 0;
}
