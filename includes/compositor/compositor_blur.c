// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_blur.c: the blur of a field of pixels, and the shadow of a sprite. Three boxes in turn come near to a
// Gaussian, as the central limit says. The widths of the boxes come from the sigma (Kovesi, "Fast Almost-Gaussian
// Filtering"). A box keeps a running sum. Thus each pixel is one add and one subtract, whatever the width.
//
// The boxes go across each row first. The last box across writes each row as a column of the work. The boxes down then
// read each column as a row of the work. The vector form holds the four channels of a pixel in four lanes. Both
// forms take the same sums and give the same pixels
#include "compositor_internal.h"

#include "../arith/arith.h"

// The boxes of a blur. The divide of a sum by the width of a box is a multiply by `scale`, its reciprocal in 16.16, and
// a shift. For a box of 255 at most, it gives each channel of 255 at most
typedef struct
{
    embed_u32 width[3];
} BlurBoxes;

typedef struct
{
    const embed_u32 *from;
    embed_u32 *to;
    embed_u32 count;
    embed_u32 to_step;
    embed_u32 width;
} BoxCtx;

#if COMPOSITOR_VECTOR
// the four channels of one pixel
typedef unsigned char BlurPixel EMBED_VECTOR(4);

EMBED_INLINE CompositorWords blur_spread(embed_u32 pixel)
{
    BlurPixel bytes;
    __builtin_memcpy(&bytes, &pixel, sizeof(bytes));
    return __builtin_convertvector(bytes, CompositorWords);
}

// a box of the line in the vector form: the sum of a pixel in four lanes
EMBED_INLINE void blur_box_four(const BoxCtx *args)
{
    const embed_u32 reach = args->width >> 1u;
    const embed_u32 scale = (65536u + reach) / args->width;
    CompositorWords sum = {0u, 0u, 0u, 0u};
    for (embed_u32 at = 0u; (at <= reach) && (at < args->count); at += 1u)
    {
        sum += blur_spread(args->from[at]);
    }
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        const BlurPixel made = __builtin_convertvector(((sum * scale) + 32768u) >> 16u, BlurPixel);
        __builtin_memcpy(&args->to[(embed_u64)at * args->to_step], &made, sizeof(made));
        if ((at + reach + 1u) < args->count)
        {
            sum += blur_spread(args->from[at + reach + 1u]);
        }
        if (at >= reach)
        {
            sum -= blur_spread(args->from[at - reach]);
        }
    }
}
#endif

// A box of `width` over `count` pixels of a line, into `to` at `to_step` apart. Each pixel is the mean of the `width`
// pixels round it, the pixels past the ends clear. The sum of each channel is 65025 at most
EMBED_INLINE void blur_box(const BoxCtx *args)
{
    const embed_u32 reach = args->width >> 1u;
    const embed_u32 scale = (65536u + reach) / args->width;
    embed_u32 sum[4] = {0u, 0u, 0u, 0u};
    for (embed_u32 at = 0u; (at <= reach) && (at < args->count); at += 1u)
    {
        for (embed_u32 channel = 0u; channel < 4u; channel += 1u)
        {
            sum[channel] += (args->from[at] >> (channel * 8u)) & 0xffu;
        }
    }
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        embed_u32 made = 0u;
        for (embed_u32 channel = 0u; channel < 4u; channel += 1u)
        {
            made |= (((sum[channel] * scale) + 32768u) >> 16u) << (channel * 8u);
        }
        args->to[(embed_u64)at * args->to_step] = made;
        for (embed_u32 channel = 0u; channel < 4u; channel += 1u)
        {
            const embed_u32 shift = channel * 8u;
            sum[channel] += ((at + reach + 1u) < args->count) ? ((args->from[at + reach + 1u] >> shift) & 0xffu) : 0u;
            sum[channel] -= (at >= reach) ? ((args->from[at - reach] >> shift) & 0xffu) : 0u;
        }
    }
}

// The widths of the three boxes for `sigma`, each odd: 1 where the sigma is 0 or below. The result is 1, or 0 where a
// box passes GUI_COMPOSITOR_BOX_WIDEST
static int blur_boxes(BlurBoxes *boxes, float sigma)
{
    boxes->width[0] = 1u;
    boxes->width[1] = 1u;
    boxes->width[2] = 1u;
    if (!(sigma > 0.0f))
    {
        return 1;
    }
    const double variance = 12.0 * (double)sigma * (double)sigma;
    const double ideal = arith_root((variance / 3.0) + 1.0);
    if (ideal > (double)GUI_COMPOSITOR_BOX_WIDEST)
    {
        return 0;
    }
    // the ideal width is 1 at least and below the widest, and its whole part is an odd width or one past it
    embed_u32 lower = (embed_u32)ideal;
    lower -= ((lower & 1u) == 0u) ? 1u : 0u;
    const double wide = (double)lower;
    const double share = (variance - (3.0 * wide * wide) - (12.0 * wide) - 9.0) / ((-4.0 * wide) - 4.0);
    // the count of the narrow boxes is the share rounded, from 0 to 3
    const embed_u32 narrow = (share <= 0.0) ? 0u : ((share >= 3.0) ? 3u : (embed_u32)(share + 0.5));
    for (embed_u32 at = 0u; at < 3u; at += 1u)
    {
        boxes->width[at] = (at < narrow) ? lower : (lower + 2u);
    }
    return boxes->width[2] <= GUI_COMPOSITOR_BOX_WIDEST;
}

embed_u64 gui_compositor_blur_bytes(const GuiCompositorBlurCfg *args)
{
    const embed_u64 longest = (args->width > args->height) ? args->width : args->height;
    return (((embed_u64)args->width * args->height) + (2ULL * longest)) * sizeof(embed_u32);
}

// The blur of the field, in the vector form where `vector` is 1
static int blur_run(const GuiCompositorBlurCfg *args, int vector)
{
    // the boxes across, and the boxes down
    BlurBoxes ways[2];
    if ((args->width == 0u) || (args->height == 0u) || (args->stride < args->width) || (args->work == NULL) ||
        (args->work_bytes < gui_compositor_blur_bytes(args)) || !blur_boxes(&ways[0], args->sigma) ||
        !blur_boxes(&ways[1], (args->apart == 1u) ? args->sigma_down : args->sigma))
    {
        return 0;
    }
    // a box of 1 copies each pixel, and a way of such boxes only turns the field
    if ((ways[0].width[2] == 1u) && (ways[1].width[2] == 1u))
    {
        return 1;
    }
    const embed_u32 longest = (args->width > args->height) ? args->width : args->height;
    embed_u32 *const turned = args->work;
    embed_u32 *const first = turned + ((embed_u64)args->width * args->height);
    embed_u32 *const second = first + longest;
    // one pass for each way: from the field, and from the turned work
    for (embed_u32 way = 0u; way < 2u; way += 1u)
    {
        const embed_u32 lines = (way == 0u) ? args->height : args->width;
        const embed_u32 count = (way == 0u) ? args->width : args->height;
        const BlurBoxes boxes = ways[way];
        for (embed_u32 line = 0u; line < lines; line += 1u)
        {
            const BoxCtx box[3] = {
                {.from = (way == 0u) ? (args->pixels + ((embed_u64)line * args->stride))
                                     : (turned + ((embed_u64)line * args->height)),
                 .to = first,
                 .count = count,
                 .to_step = 1u,
                 .width = boxes.width[0]},
                {.from = first, .to = second, .count = count, .to_step = 1u, .width = boxes.width[1]},
                {.from = second,
                 .to = (way == 0u) ? (turned + line) : (args->pixels + line),
                 .count = count,
                 .to_step = (way == 0u) ? args->height : args->stride,
                 .width = boxes.width[2]},
            };
            for (embed_u32 at = 0u; at < 3u; at += 1u)
            {
#if COMPOSITOR_VECTOR
                if (vector)
                {
                    blur_box_four(&box[at]);
                    continue;
                }
#endif
                blur_box(&box[at]);
            }
        }
    }
    (void)vector;
    return 1;
}

int gui_compositor_blur(const GuiCompositorBlurCfg *args)
{
    return blur_run(args, 1);
}

int gui_compositor_blur_scalar(const GuiCompositorBlurCfg *args)
{
    return blur_run(args, 0);
}

int gui_compositor_shadow(const GuiCompositorShadowCfg *args)
{
    BlurBoxes boxes;
    const GuiCompositorBlurCfg blur = {.pixels = args->target,
                                       .width = args->width,
                                       .height = args->height,
                                       .stride = args->stride,
                                       .work = args->work,
                                       .work_bytes = args->work_bytes,
                                       .sigma = args->sigma};
    if ((args->width == 0u) || (args->height == 0u) || (args->stride < args->width) || (args->work == NULL) ||
        (args->work_bytes < gui_compositor_blur_bytes(&blur)) || !blur_boxes(&boxes, args->sigma))
    {
        return 0;
    }
    for (embed_u32 y = 0u; y < args->height; y += 1u)
    {
        for (embed_u32 x = 0u; x < args->width; x += 1u)
        {
            const embed_u64 at = ((embed_u64)y * args->stride) + x;
            const embed_u32 alpha = args->source[at] >> 24u;
            embed_u32 made = 0u;
            for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
            {
                made |= compositor_scaled((args->color >> shift) & 0xffu, alpha) << shift;
            }
            args->target[at] = made;
        }
    }
    return gui_compositor_blur(&blur);
}
