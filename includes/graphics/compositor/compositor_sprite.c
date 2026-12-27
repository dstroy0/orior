// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_sprite.c: the rectangle of an image through a matrix of 2 by 2, thus with a scale, a mirror and a turn.
// The record keeps the inverse of the matrix, the way back from a pixel to its texel. Each pixel of the box goes back
// by its middle, and a pixel whose texel lies outside the reach stays clear.
//
// The nearest filter takes the texel under the middle. The linear filter blends the four texels about it. A reach past
// the rectangle repeats the rectangle. The record works in doubles and the draw in floats. No step fuses a multiply and
// an add.
//
// The draw goes a row at a time. Along a row, each place in the image only grows or only falls. Thus the pixels inside
// the reach are one run, and two searches by halves find its ends. Inside the run no pixel tests the reach
#include "../../base/arith/arith.h"
#include "compositor_internal.h"

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

// the last pixel of a surface that a box can reach. Thus the side of a box in 16.16 fits an int
#define SPRITE_REACH 32766.0

// the most texels that a sprite covers along a side: a float holds each whole number up to it
#define SPRITE_TEXELS 16777216.0

// 1 where the handle `handle` names an image with the sides of `image`, or where nothing reads it
static int sprite_companion(const Compositor *compositor, const CompositorImage *image, int used, embed_u32 handle)
{
    return !used ||
           ((handle < COMPOSITOR_IMAGES) && (compositor->image[handle].pixels != EMBED_NULL) &&
            (compositor->image[handle].width == image->width) && (compositor->image[handle].height == image->height));
}

// `value` kept from the pixel before the surface to SPRITE_REACH, in 16.16
static embed_i32 sprite_place(double value)
{
    // a place from -1 to SPRITE_REACH fits an int in 16.16
    return (embed_i32)arith_floor(arith_clamp(value, -1.0, SPRITE_REACH) * 65536.0);
}

int compositor_sprite(const CompositorSpriteCfg *args)
{
    if ((args->image >= COMPOSITOR_IMAGES) || (args->compositor->image[args->image].pixels == EMBED_NULL) ||
        (args->mode >= COMPOSITOR_MODES) || (args->filter > COMPOSITOR_FILTER_LINEAR) || (args->source_x > 0xffffu) ||
        (args->source_y > 0xffffu) || (args->width == 0u) || (args->width > 0xffffu) || (args->height == 0u) ||
        (args->height > 0xffffu) || (args->reach_x > SPRITE_TEXELS) || (args->reach_y > SPRITE_TEXELS) ||
        !compositor_shadow_valid(args->shadow, args->cutoff, args->caster_layers))
    {
        return 0;
    }
    const CompositorImage *const image = &args->compositor->image[args->image];
    if (((args->source_x + args->width) > image->width) || ((args->source_y + args->height) > image->height) ||
        !sprite_companion(args->compositor, image, args->lit, args->normals) ||
        !sprite_companion(args->compositor, image, args->masked, args->mask))
    {
        return 0;
    }
    const double *const matrix = args->matrix;
    // The ways of the two sides. The box of a parallelogram goes from the sum of the least ways to the sum of the most
    const double side[2] = {matrix[0] * args->reach_x, matrix[2] * args->reach_x};
    const double rise[2] = {matrix[1] * args->reach_y, matrix[3] * args->reach_y};
    const double left = args->x + arith_min(side[0], 0.0) + arith_min(rise[0], 0.0);
    const double right = args->x + arith_max(side[0], 0.0) + arith_max(rise[0], 0.0);
    const double top = args->y + arith_min(side[1], 0.0) + arith_min(rise[1], 0.0);
    const double bottom = args->y + arith_max(side[1], 0.0) + arith_max(rise[1], 0.0);
    const double turn = (matrix[0] * matrix[3]) - (matrix[1] * matrix[2]);
    // a number that is not a number fails each compare. Thus it draws nothing
    const int area = ((turn > 0.0) || (turn < 0.0)) && (args->reach_x > 0.0) && (args->reach_y > 0.0);
    if (!area || !((right > -1.0) && (bottom > -1.0) && (left < SPRITE_REACH) && (top < SPRITE_REACH)))
    {
        return 1;
    }
    const embed_i32 x = sprite_place(left);
    const embed_i32 y = sprite_place(top);
    const double inverse[4] = {matrix[3] / turn, -matrix[1] / turn, -matrix[2] / turn, matrix[0] / turn};
    const double way_x = (double)COMPOSITOR_PIXEL(x) - args->x;
    const double way_y = (double)COMPOSITOR_PIXEL(y) - args->y;
    // The draw holds each number in a float. The places and the sides of the source fit 16 bits, and so does a handle
    // of the normals plus 1. The mode, the shadow role, the cutoff and the caster layers each fit a byte
    const CompositorCommand command = {
        .type = COMPOSITOR_SPRITE,
        .color = args->light,
        .x = x,
        .y = y,
        .width = sprite_place(right) - x,
        .height = sprite_place(bottom) - y,
        .image = args->image,
        .count = args->filter,
        .dark = args->dark & 0x00ffffffu,
        .source_x = (embed_u16)args->source_x,
        .source_y = (embed_u16)args->source_y,
        .mode = (embed_u8)args->mode,
        .normals = args->lit ? (embed_u16)(args->normals + 1u) : 0u,
        .mask = args->masked ? (args->mask + 1u) : 0u,
        .rendering = args->rendering,
        .shadow = (embed_u8)args->shadow,
        .unlit = (embed_u8)(args->unlit != 0),
        .cutoff = (embed_u8)args->cutoff,
        .caster_layers = (embed_u8)args->caster_layers,
        .inverse = {(float)inverse[0], (float)inverse[1], (float)inverse[2], (float)inverse[3]},
        .from_x = (float)((inverse[0] * way_x) + (inverse[1] * way_y)),
        .from_y = (float)((inverse[2] * way_x) + (inverse[3] * way_y)),
        .reach_x = (float)args->reach_x,
        .reach_y = (float)args->reach_y,
        .source_width = (embed_u16)args->width,
        .source_height = (embed_u16)args->height};
    return compositor_record(args->compositor, args->surface, args->layer, &command);
}

// the place `place` inside a side of `side` texels that repeats. The divide runs only for a place past the side
EMBED_INLINE embed_u32 sprite_repeated(embed_u32 place, embed_u32 side)
{
    return (place < side) ? place : (place % side);
}

// The texel at the whole place `across`, `down` of the texels that the sprite covers. A place past them takes the last
static embed_u32 sprite_at(const CompositorCommand *command, const CompositorImage *image, embed_i32 across,
                           embed_i32 down)
{
    // a reach is above 0 and SPRITE_TEXELS at most
    const embed_i32 last_x = (embed_i32)arith_ceil_f32(command->reach_x) - 1;
    const embed_i32 last_y = (embed_i32)arith_ceil_f32(command->reach_y) - 1;
    const embed_i32 x = (across < 0) ? 0 : ((across > last_x) ? last_x : across);
    const embed_i32 y = (down < 0) ? 0 : ((down > last_y) ? last_y : down);
    // neither place is negative, and the rectangle repeats
    const embed_u32 column = command->source_x + sprite_repeated((embed_u32)x, command->source_width);
    const embed_u32 row = command->source_y + sprite_repeated((embed_u32)y, command->source_height);
    return image->pixels[((embed_u64)row * image->width) + column];
}

// The channels 0 and 16 of `texel` in the two halves of a word of 64 bits. A half has room for a channel times 65536
EMBED_INLINE embed_u64 sprite_parted(embed_u32 texel)
{
    return (embed_u64)(texel & 0xffu) | ((embed_u64)(texel & 0x00ff0000u) << 16u);
}

// Four texels mixed by the shares `across` and `down` of 256. Each channel is the sum of the first texel and of three
// steps from it, rounded to the nearest. A step below 0 borrows from the half over it, and the sum gives it back
EMBED_INLINE embed_u32 sprite_mixed(const embed_u32 texel[4], embed_u32 across, embed_u32 down)
{
    const embed_u64 weight[4] = {0u, across * (256u - down), (256u - across) * down, across * down};
    const embed_u64 first_low = sprite_parted(texel[0]);
    const embed_u64 first_high = sprite_parted(texel[0] >> 8u);
    embed_u64 low = (first_low << 16u) + 0x0000800000008000ULL;
    embed_u64 high = (first_high << 16u) + 0x0000800000008000ULL;
    for (unsigned int at = 1u; at < 4u; at += 1u)
    {
        low += (sprite_parted(texel[at]) - first_low) * weight[at];
        high += (sprite_parted(texel[at] >> 8u) - first_high) * weight[at];
    }
    low = (low >> 16u) & 0x000000ff000000ffULL;
    high = (high >> 16u) & 0x000000ff000000ffULL;
    // each half has one byte, and the word of a color takes the four
    return (embed_u32)(low | (low >> 16u)) | ((embed_u32)(high | (high >> 16u)) << 8u);
}

// The place across the texels of the middle of the pixel at `column` of a row. `from`, `way` and `below` are the place,
// the way across and the way of the row on that axis
EMBED_INLINE float sprite_along(const CompositorCommand *command, embed_i32 column, float from, float way, float below)
{
    const float right = (float)(column - COMPOSITOR_PIXEL(command->x)) + 0.5f;
    return from + ((way * right) + below);
}

// The whole texel at or below the place `place`, which is -0.5 or more. The share of the way to the next texel goes
// into `share`, from 0 to 256
EMBED_INLINE embed_i32 sprite_below(float place, embed_u32 *share)
{
    // the cast cuts toward 0, and thus a place below 0 takes one off. A place of the reach fits an int
    const embed_i32 cut = (embed_i32)place;
    const embed_i32 whole = cut - ((place < (float)cut) ? 1 : 0);
    *share = (embed_u32)((place - (float)whole) * 256.0f);
    return whole;
}

// the four texels about the place `across`, `down` inside the reach, blended by their shares
static embed_u32 sprite_blended(const CompositorCommand *command, const CompositorImage *image, float across,
                                float down)
{
    embed_u32 share_x = 0u;
    embed_u32 share_y = 0u;
    const embed_i32 x = sprite_below(across - 0.5f, &share_x);
    const embed_i32 y = sprite_below(down - 0.5f, &share_y);
    const embed_u32 texel[4] = {sprite_at(command, image, x, y), sprite_at(command, image, x + 1, y),
                                sprite_at(command, image, x, y + 1), sprite_at(command, image, x + 1, y + 1)};
    return sprite_mixed(texel, share_x, share_y);
}

// A row of a sprite: the command, and the ways of the row across and down the texels
typedef struct
{
    const CompositorCommand *command;
    float below_x;
    float below_y;
} SpriteRow;

// the row `row` of the surface through the inverse of the matrix of `command`
EMBED_INLINE SpriteRow sprite_row(const CompositorCommand *command, embed_i32 row)
{
    const float below = (float)(row - COMPOSITOR_PIXEL(command->y)) + 0.5f;
    return (SpriteRow){command, command->inverse[1] * below, command->inverse[3] * below};
}

// 1 where the middle of the pixel at `column` lies inside the reach. A number that is not a number fails each compare
EMBED_INLINE int sprite_inside(const SpriteRow *line, embed_i32 column, float *across, float *down)
{
    const CompositorCommand *const command = line->command;
    *across = sprite_along(command, column, command->from_x, command->inverse[0], line->below_x);
    *down = sprite_along(command, column, command->from_y, command->inverse[2], line->below_y);
    return (*across >= 0.0f) && (*down >= 0.0f) && (*across < command->reach_x) && (*down < command->reach_y);
}

embed_u32 compositor_sprite_texel(const CompositorCommand *command, const CompositorImage *image, embed_i32 column,
                                  embed_i32 row)
{
    const SpriteRow line = sprite_row(command, row);
    float across = 0.0f;
    float down = 0.0f;
    if (!sprite_inside(&line, column, &across, &down))
    {
        return 0u;
    }
    // a place of the reach is not negative, and it fits an int
    return (command->count == COMPOSITOR_FILTER_NEAREST) ? sprite_at(command, image, (embed_i32)across, (embed_i32)down)
                                                         : sprite_blended(command, image, across, down);
}

// The first column from `left` to `past` whose place on one axis is at or past `bound` where the way grows, or below
// it where the way falls. The places on a row only grow or only fall, and thus a search by halves finds the column
static embed_i32 sprite_passed(const CompositorCommand *command, embed_i32 left, embed_i32 past, const float line[3],
                               float bound)
{
    while (left < past)
    {
        const embed_i32 middle = left + ((past - left) / 2);
        const float place = sprite_along(command, middle, line[0], line[1], line[2]);
        const int passed = (line[1] < 0.0f) ? (place < bound) : (place >= bound);
        left = passed ? left : (middle + 1);
        past = passed ? middle : past;
    }
    return left;
}

// The run from `*left` to before `*past` cut to the columns whose place on one axis lies from 0 to before `reach`. The
// three numbers of `line` are the place, the way across and the way of the row on that axis
static void sprite_run_cut(const CompositorCommand *command, const float line[3], float reach, embed_i32 *left,
                           embed_i32 *past)
{
    const int falls = line[1] < 0.0f;
    const embed_i32 first = sprite_passed(command, *left, *past, line, falls ? reach : 0.0f);
    *past = sprite_passed(command, first, *past, line, falls ? 0.0f : reach);
    *left = first;
}

// The `count` texels of the run at `left` of the row `line` into `texels`, with the nearest filter, where the reach
// does not pass the rectangle. The places come first, a loop that the compiler puts in lanes
static void sprite_run_plain(const SpriteRow *line, const CompositorImage *image, embed_i32 left, embed_u32 count,
                             embed_u32 *texels)
{
    const CompositorCommand *const command = line->command;
    embed_i32 columns[COMPOSITOR_TILE];
    embed_i32 rows[COMPOSITOR_TILE];
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        // a place inside the reach is not negative, and it fits an int
        const embed_i32 column = left + (embed_i32)at;
        columns[at] = (embed_i32)sprite_along(command, column, command->from_x, command->inverse[0], line->below_x);
        rows[at] = (embed_i32)sprite_along(command, column, command->from_y, command->inverse[2], line->below_y);
    }
    const embed_u32 *const first = &image->pixels[((embed_u64)command->source_y * image->width) + command->source_x];
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        texels[at] = first[((embed_u64)(embed_u32)rows[at] * image->width) + (embed_u32)columns[at]];
    }
}

// `place` kept from 0 to `last`
EMBED_INLINE embed_u32 sprite_kept(embed_i32 place, embed_i32 last)
{
    // the clamp leaves no place below 0
    return (embed_u32)((place < 0) ? 0 : ((place > last) ? last : place));
}

// The `count` texels of the run at `left` of the row `line` into `texels`, with the linear filter, where the reach
// does not pass the rectangle. The places and the shares come first, a loop that the compiler puts in lanes
static void sprite_run_linear(const SpriteRow *line, const CompositorImage *image, embed_i32 left, embed_u32 count,
                              embed_u32 *texels)
{
    const CompositorCommand *const command = line->command;
    embed_i32 columns[COMPOSITOR_TILE];
    embed_i32 rows[COMPOSITOR_TILE];
    embed_u32 shares_x[COMPOSITOR_TILE];
    embed_u32 shares_y[COMPOSITOR_TILE];
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        const embed_i32 column = left + (embed_i32)at;
        const float across = sprite_along(command, column, command->from_x, command->inverse[0], line->below_x);
        const float down = sprite_along(command, column, command->from_y, command->inverse[2], line->below_y);
        columns[at] = sprite_below(across - 0.5f, &shares_x[at]);
        rows[at] = sprite_below(down - 0.5f, &shares_y[at]);
    }
    // a reach is above 0 and the side of its rectangle at most
    const embed_i32 last_x = (embed_i32)arith_ceil_f32(command->reach_x) - 1;
    const embed_i32 last_y = (embed_i32)arith_ceil_f32(command->reach_y) - 1;
    const embed_u32 *const first = &image->pixels[((embed_u64)command->source_y * image->width) + command->source_x];
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        const embed_u32 *const above = &first[(embed_u64)sprite_kept(rows[at], last_y) * image->width];
        const embed_u32 *const below = &first[(embed_u64)sprite_kept(rows[at] + 1, last_y) * image->width];
        const embed_u32 near = sprite_kept(columns[at], last_x);
        const embed_u32 next = sprite_kept(columns[at] + 1, last_x);
        const embed_u32 texel[4] = {above[near], above[next], below[near], below[next]};
        texels[at] = sprite_mixed(texel, shares_x[at], shares_y[at]);
    }
}

void compositor_sprite_draw(const CompositorDrawCfg *args)
{
    const CompositorCommand *const command = args->command;
    const CompositorImage *const image = &args->compositor_read->image[command->image];
    if (image->pixels == EMBED_NULL)
    {
        return;
    }
    embed_u32 texels[COMPOSITOR_TILE];
    const int repeats =
        (command->reach_x > (float)command->source_width) || (command->reach_y > (float)command->source_height);
    const int nearest = command->count == COMPOSITOR_FILTER_NEAREST;
    for (embed_i32 row = args->top; row <= args->bottom; row += 1)
    {
        const SpriteRow line = sprite_row(command, row);
        embed_i32 left = args->left;
        embed_i32 past = args->right + 1;
        sprite_run_cut(command, (const float[3]){command->from_x, command->inverse[0], line.below_x}, command->reach_x,
                       &left, &past);
        sprite_run_cut(command, (const float[3]){command->from_y, command->inverse[2], line.below_y}, command->reach_y,
                       &left, &past);
        if (left >= past)
        {
            continue;
        }
        // the run lies inside the tile: its count is a tile's side at most, and no place here is negative
        const embed_u32 count = (embed_u32)(past - left);
        if (!repeats && nearest)
        {
            sprite_run_plain(&line, image, left, count, texels);
        }
        if (!repeats && !nearest)
        {
            sprite_run_linear(&line, image, left, count, texels);
        }
        for (embed_u32 at = 0u; repeats && (at < count); at += 1u)
        {
            float across = 0.0f;
            float down = 0.0f;
            const int inside = sprite_inside(&line, left + (embed_i32)at, &across, &down);
            texels[at] = !inside   ? 0u
                         : nearest ? sprite_at(command, image, (embed_i32)across, (embed_i32)down)
                                   : sprite_blended(command, image, across, down);
        }
        embed_u32 *const target = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride) +
                                  (embed_u32)(left - args->rect.x);
        EMBED_CALL(compositor_blend_row, CompositorBlendCfg, .target = target, .source = texels, .count = count,
                   .light = command->color, .dark = command->dark, .mode = command->mode);
    }
}
