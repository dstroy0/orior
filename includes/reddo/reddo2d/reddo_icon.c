// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// reddo_icon.c: the draw of the icon of reddo. The path of the prism goes into an outline of lines, and a transform
// moves the outline into the pixels of the square. A fill gives the cover of each pixel. A pixel takes the color of
// the prism by its cover, and the color of the ground by the rest
#include "reddo_icon.h"
#include "../../platform/platform_pool.h"
#include "../../vector/vector.h"
#include "../../window_thread/window_thread_calls.h"

// the room of the outline: the corners of the path with the first corner of each contour again, and its contours
#define ICON_POINTS 40u
#define ICON_CONTOURS 4u

// The prism on a square of 1024 units: its outer edge with the four beams, then its three hollows. The rule evenodd
// leaves the hollows clear
static const char s_mark[] =
    "M511.9 255L633.7 460.6L857.7 376.6L857.6 434.9L647.4 483.9L656.8 499.6L857.7 483.4L857.6 540.9L672.8 526.3"
    "L686.9 549.8L857.6 589.5L857.7 647.2L709.5 589L816.1 768.8L207.9 768.8L335.5 553L166.4 622.3L166.4 586"
    "L363.7 505.2z"
    "M512 318.6L403.7 501L598.9 465.3z"
    "M610.1 483.6L418 519L653.9 557.7z"
    "M384.3 534L264.4 736.6L759.5 736.6L667 580.4z";
// the part of that square that the icon shows, a square round the prism: its left and top, and its side
#define ICON_LEFT 128.0f
#define ICON_SPAN 768.0f

// `ground` and `mark` mixed in the byte at `shift` of a color, by `cover` of 255
static Color icon_mixed(unsigned int cover, unsigned int shift)
{
    const unsigned int ground = (REDDO_ICON_GROUND >> shift) & 0xffu;
    const unsigned int mark = (REDDO_ICON_MARK >> shift) & 0xffu;
    // the sum is at most 255 by 255, and the 127 rounds the share to its nearest byte
    return (((ground * (255u - cover)) + (mark * cover) + 127u) / 255u) << shift;
}

int reddo_icon_drawn(const ReddoIconCfg *args)
{
    const unsigned int side = args->raster->width;
    if ((side == 0u) || (side > REDDO_ICON_SIDE) || (args->raster->height != side))
    {
        return 0;
    }
    const size_t pixels = (size_t)side * side;
    // the covers of the pixels, then the counts of a row
    float *const cover = (float *)g_platform_guard->temporary_buf_alloc((pixels * sizeof(float)) + side, args->owner);
    if (cover == NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = cover, .val = 0, .bytes = pixels * sizeof(float)});
    VectorPoint points[ICON_POINTS];
    unsigned int ends[ICON_CONTOURS];
    unsigned char closed[ICON_CONTOURS];
    VectorCrossing crossings[ICON_POINTS];
    VectorCrossing scratch[ICON_POINTS];
    VectorOutline outline = {points, ICON_POINTS, 0u, ends, closed, ICON_CONTOURS, 0u};
    // a side of 256 pixels at most is exact in a float
    const float scale = (float)side / ICON_SPAN;
    const VectorTransform place = {scale, 0.0f, 0.0f, scale, -(ICON_LEFT * scale), -(ICON_LEFT * scale)};
    const unsigned int answer = EMBED_CALL(vector_path.read, VectorCfg, .text = s_mark, .length = sizeof(s_mark) - 1u,
                                           .pixels = scale, .outline = &outline);
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline, .transform = place);
    EMBED_CALL(vector_cover.fill, VectorCfg, .outline_read = &outline, .rule = VECTOR_EVENODD, .cover = cover,
               .width = side, .height = side, .counts = (unsigned char *)(cover + pixels), .crossings = crossings,
               .scratch = scratch);
    for (size_t at = 0u; at < pixels; at += 1u)
    {
        // a cover from 0 to 1 by 255, rounded, is a byte
        const unsigned int share = (unsigned int)((cover[at] * 255.0f) + 0.5f);
        args->raster->pixels[at] =
            RGBA(0u, 0u, 0u, 255u) | icon_mixed(share, 16u) | icon_mixed(share, 8u) | icon_mixed(share, 0u);
    }
    g_platform_guard->buf_release(cover, args->owner);
    return answer == VECTOR_READ;
}

int reddo_icon_window(const ReddoIconCfg *args)
{
    const size_t title = (size_t)THREAD_ICON_SMALL * THREAD_ICON_SMALL;
    const size_t taskbar = (size_t)ICON_LARGE * ICON_LARGE;
    Color *const pixels =
        (Color *)g_platform_guard->temporary_buf_alloc((title + taskbar) * sizeof(Color), args->owner);
    if (pixels == NULL)
    {
        return 0;
    }
    *args->title = (Raster){.width = THREAD_ICON_SMALL, .height = THREAD_ICON_SMALL, .pixels = pixels};
    *args->taskbar = (Raster){.width = ICON_LARGE, .height = ICON_LARGE, .pixels = pixels + title};
    if (EMBED_CALL(reddo_icon_drawn, ReddoIconCfg, .raster = args->title, .owner = args->owner) &&
        EMBED_CALL(reddo_icon_drawn, ReddoIconCfg, .raster = args->taskbar, .owner = args->owner))
    {
        return 1;
    }
    g_platform_guard->buf_release(pixels, args->owner);
    args->title->pixels = NULL;
    args->taskbar->pixels = NULL;
    return 0;
}
