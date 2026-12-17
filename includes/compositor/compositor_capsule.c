// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_capsule.c: the line with round ends, as the round pen draws one. The share of a pixel is the distance
// from its middle to the edge of the capsule, from 0 to 1. Thus the edge is smooth at each place in 16.16.
//
// A row of a tile goes over the columns that the capsule can reach on that row alone. The shares of those columns go
// into a row of colors, and the blend row puts that row over the target. The math is in floats. The vector form does
// four pixels in four lanes with the same steps in the same order as the scalar form. Thus both forms give the same
// pixels. No step fuses a multiply and an add
#include "../arith/arith.h"
#include "compositor_internal.h"

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

#define CAPSULE_VECTOR (COMPOSITOR_VECTOR && COMPOSITOR_ELEMENTWISE)

// the share of a pixel as a share of 256, and the half that rounds it
#define CAPSULE_SHARE 256.0f
#define CAPSULE_HALF 0.5f
// a pixel in 16.16, as a float
#define CAPSULE_PIXEL 65536.0f

// The capsule of a row: its first end and the way to its second end. Then come the share of that way that a unit of a
// place goes, and its radius plus half a pixel
typedef struct
{
    float from_x;
    float from_y;
    float way_x;
    float way_y;
    float share;
    float reach;
} CapsuleLine;

EMBED_INLINE float capsule_root(float value)
{
#if COMPOSITOR_ELEMENTWISE
    return __builtin_elementwise_sqrt(value);
#else
    return arith_root_f32(value);
#endif
}

EMBED_INLINE float capsule_most(float one, float other)
{
#if COMPOSITOR_ELEMENTWISE
    return __builtin_elementwise_max(one, other);
#else
    return (one > other) ? one : other;
#endif
}

EMBED_INLINE float capsule_least(float one, float other)
{
#if COMPOSITOR_ELEMENTWISE
    return __builtin_elementwise_min(one, other);
#else
    return (one < other) ? one : other;
#endif
}

// the capsule of a row from the ends and the radius of the call
static CapsuleLine capsule_line(const GuiCompositorCapsuleRowCfg *args)
{
    const float way_x = args->to_x - args->from_x;
    const float way_y = args->to_y - args->from_y;
    const float length = (way_x * way_x) + (way_y * way_y);
    return (CapsuleLine){.from_x = args->from_x,
                         .from_y = args->from_y,
                         .way_x = way_x,
                         .way_y = way_y,
                         .share = (length > 0.0f) ? (1.0f / length) : 0.0f,
                         .reach = args->radius + CAPSULE_HALF};
}

// The share of 256 of the pixel whose middle is at `x`, `y` across from the first end. The nearest place of the line
// is the share of the way along it, kept from 0 to 1
EMBED_INLINE embed_u32 capsule_share_one(const CapsuleLine *line, float x, float y)
{
    const float along = capsule_least(capsule_most(((x * line->way_x) + (y * line->way_y)) * line->share, 0.0f), 1.0f);
    const float apart_x = x - (along * line->way_x);
    const float apart_y = y - (along * line->way_y);
    const float distance = capsule_root((apart_x * apart_x) + (apart_y * apart_y));
    const float covered = capsule_least(capsule_most(line->reach - distance, 0.0f), 1.0f);
    // a share of 0 to 1 times 256 fits a share of 256
    return (embed_u32)((covered * CAPSULE_SHARE) + CAPSULE_HALF);
}

// the pixels from `at` on, one at a time, with the place across of the first pixel from the first end
EMBED_INLINE void capsule_rest(const GuiCompositorCapsuleRowCfg *args, const CapsuleLine *line, embed_u32 at)
{
    const float y = args->y - line->from_y;
    for (; at < args->count; at += 1u)
    {
        const float x = (args->x - line->from_x) + (float)at;
        args->pixels[at] = compositor_covered(args->color, capsule_share_one(line, x, y));
    }
}

void gui_compositor_capsule_row_scalar(const GuiCompositorCapsuleRowCfg *args)
{
    const CapsuleLine line = capsule_line(args);
    capsule_rest(args, &line, 0u);
}

#if CAPSULE_VECTOR
// four floats, and four whole numbers
typedef float CapsuleFloats EMBED_VECTOR(16);

EMBED_INLINE CapsuleFloats capsule_splat(float value)
{
    return (CapsuleFloats){value, value, value, value};
}

// the shares of 256 of four pixels in a row, as capsule_share_one gives one
EMBED_INLINE CompositorWords capsule_share_four(const CapsuleLine *line, CapsuleFloats x, float y)
{
    const CapsuleFloats zero = capsule_splat(0.0f);
    const CapsuleFloats one = capsule_splat(1.0f);
    const CapsuleFloats way_x = capsule_splat(line->way_x);
    const CapsuleFloats way_y = capsule_splat(line->way_y);
    const CapsuleFloats down = capsule_splat(y);
    const CapsuleFloats along = __builtin_elementwise_min(
        __builtin_elementwise_max(((x * way_x) + (down * way_y)) * capsule_splat(line->share), zero), one);
    const CapsuleFloats apart_x = x - (along * way_x);
    const CapsuleFloats apart_y = down - (along * way_y);
    const CapsuleFloats distance = __builtin_elementwise_sqrt((apart_x * apart_x) + (apart_y * apart_y));
    const CapsuleFloats covered =
        __builtin_elementwise_min(__builtin_elementwise_max(capsule_splat(line->reach) - distance, zero), one);
    return __builtin_convertvector((covered * capsule_splat(CAPSULE_SHARE)) + capsule_splat(CAPSULE_HALF),
                                   CompositorWords);
}
#endif

void gui_compositor_capsule_row(const GuiCompositorCapsuleRowCfg *args)
{
    const CapsuleLine line = capsule_line(args);
    embed_u32 at = 0u;
#if CAPSULE_VECTOR
    const float start = args->x - line.from_x;
    const float y = args->y - line.from_y;
    for (; (at + 4u) <= args->count; at += 4u)
    {
        const float first = start + (float)at;
        const CapsuleFloats x = {first, start + (float)(at + 1u), start + (float)(at + 2u), start + (float)(at + 3u)};
        const CompositorWords shares = capsule_share_four(&line, x, y);
        for (embed_u32 lane = 0u; lane < 4u; lane += 1u)
        {
            args->pixels[at + lane] = compositor_covered(args->color, shares[lane]);
        }
    }
#endif
    capsule_rest(args, &line, at);
}

// The first and the last column that the capsule can reach on the row whose middle is `y`, into `span`. The reach of a
// row is the part of the line within the radius plus half a pixel of `y`, widened by that much across. The answer is 0
// where the row has no such part
static int capsule_span(const CapsuleLine *line, float y, embed_i32 span[2])
{
    const float low = (y - line->reach) - line->from_y;
    const float high = (y + line->reach) - line->from_y;
    const int level = (line->way_y == 0.0f);
    const float step = level ? 1.0f : (1.0f / line->way_y);
    const float one_end = level ? (((low <= 0.0f) && (high >= 0.0f)) ? 0.0f : 2.0f) : (low * step);
    const float other_end = level ? (((low <= 0.0f) && (high >= 0.0f)) ? 1.0f : -1.0f) : (high * step);
    const float start = capsule_most(capsule_least(one_end, other_end), 0.0f);
    const float end = capsule_least(capsule_most(one_end, other_end), 1.0f);
    if (start > end)
    {
        return 0;
    }
    const float first = line->from_x + (start * line->way_x);
    const float last = line->from_x + (end * line->way_x);
    const float left = capsule_least(first, last) - line->reach;
    const float right = capsule_most(first, last) + line->reach;
    // a place of a capsule lies inside 32767 pixels: its whole part fits an int
    span[0] = (embed_i32)arith_ceil_f32(left - CAPSULE_HALF);
    span[1] = (embed_i32)arith_floor_f32(right - CAPSULE_HALF);
    return 1;
}

void gui_compositor_capsule_draw(const GuiCompositorDrawCfg *args)
{
    const GuiCompositorCommand *const command = args->command;
    const embed_i32 inset = (embed_i32)command->count + 32768;
    const int turned = (command->flip & GUI_COMPOSITOR_FLIP_ACROSS) != 0u;
    const embed_i32 left = command->x + inset;
    const embed_i32 right = command->x + command->width - inset;
    // the ends of the line in pixels, from the box and the radius
    const float from_x = (float)(turned ? right : left) / CAPSULE_PIXEL;
    const float from_y = (float)(command->y + inset) / CAPSULE_PIXEL;
    const float to_x = (float)(turned ? left : right) / CAPSULE_PIXEL;
    const float to_y = (float)(command->y + command->height - inset) / CAPSULE_PIXEL;
    const float radius = (float)command->count / CAPSULE_PIXEL;
    const CapsuleLine line = capsule_line(&(GuiCompositorCapsuleRowCfg){
        .from_x = from_x, .from_y = from_y, .to_x = to_x, .to_y = to_y, .radius = radius});
    embed_u32 colors[GUI_COMPOSITOR_TILE];
    for (embed_i32 row = args->top; row <= args->bottom; row += 1)
    {
        const float y = (float)row + CAPSULE_HALF;
        embed_i32 span[2];
        if (!capsule_span(&line, y, span))
        {
            continue;
        }
        const embed_i32 first = (span[0] > args->left) ? span[0] : args->left;
        const embed_i32 last = (span[1] < args->right) ? span[1] : args->right;
        if (last < first)
        {
            continue;
        }
        // the part lies inside the tile: its row is a tile's at most, and no place here is negative
        const embed_u32 count = (embed_u32)(last - first + 1);
        EMBED_CALL(gui_compositor_capsule_row, GuiCompositorCapsuleRowCfg, .pixels = colors, .count = count,
                   .x = (float)first + CAPSULE_HALF, .y = y, .from_x = from_x, .from_y = from_y, .to_x = to_x,
                   .to_y = to_y, .radius = radius, .color = command->color);
        embed_u32 *const target = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride) +
                                  (embed_u32)(first - args->rect.x);
        EMBED_CALL(gui_compositor_blend_row, GuiCompositorBlendCfg, .target = target, .source = colors, .count = count,
                   .light = GUI_COMPOSITOR_LIGHT_NONE, .dark = GUI_COMPOSITOR_DARK_NONE, .mode = GUI_COMPOSITOR_NORMAL);
    }
}
