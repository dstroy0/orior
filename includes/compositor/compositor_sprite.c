// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_sprite.c: the rectangle of an image through a matrix of 2 by 2, thus with a scale, a mirror and a turn.
// The record keeps the inverse of the matrix, the way back from a pixel to its texel. Each pixel of the box goes back
// by its middle, and a pixel whose texel lies outside the reach stays clear.
//
// The nearest filter takes the texel under the middle. The linear filter blends the four texels about it. A reach past
// the rectangle repeats the rectangle. The record works in doubles and the draw in floats. No step fuses a multiply and
// an add
#include "../arith/arith.h"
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
           ((handle < COMPOSITOR_IMAGES) && (compositor->image[handle].pixels != NULL) &&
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
    if ((args->image >= COMPOSITOR_IMAGES) || (args->compositor->image[args->image].pixels == NULL) ||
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
    const embed_u32 column = command->source_x + ((embed_u32)x % command->source_width);
    const embed_u32 row = command->source_y + ((embed_u32)y % command->source_height);
    return image->pixels[((embed_u64)row * image->width) + column];
}

// the channel at `shift` of four texels, by the shares `across` and `down` of 256
static embed_u32 sprite_mixed(const embed_u32 texel[4], embed_u32 across, embed_u32 down, unsigned int shift)
{
    const embed_u32 rest = 256u - across;
    const embed_u32 above = (((texel[0] >> shift) & 0xffu) * rest) + (((texel[1] >> shift) & 0xffu) * across);
    const embed_u32 below = (((texel[2] >> shift) & 0xffu) * rest) + (((texel[3] >> shift) & 0xffu) * across);
    return (((above * (256u - down)) + (below * down) + 32768u) >> 16u) << shift;
}

embed_u32 compositor_sprite_texel(const CompositorCommand *command, const CompositorImage *image, embed_i32 column,
                                  embed_i32 row)
{
    const float right = (float)(column - COMPOSITOR_PIXEL(command->x)) + 0.5f;
    const float below = (float)(row - COMPOSITOR_PIXEL(command->y)) + 0.5f;
    const float across = command->from_x + ((command->inverse[0] * right) + (command->inverse[1] * below));
    const float down = command->from_y + ((command->inverse[2] * right) + (command->inverse[3] * below));
    // a number that is not a number fails each compare, and its pixel stays clear
    if (!((across >= 0.0f) && (down >= 0.0f) && (across < command->reach_x) && (down < command->reach_y)))
    {
        return 0u;
    }
    if (command->count == COMPOSITOR_FILTER_NEAREST)
    {
        // a place of the reach is not negative, and it fits an int
        return sprite_at(command, image, (embed_i32)across, (embed_i32)down);
    }
    const float first_x = arith_floor_f32(across - 0.5f);
    const float first_y = arith_floor_f32(down - 0.5f);
    const embed_i32 x = (embed_i32)first_x;
    const embed_i32 y = (embed_i32)first_y;
    const embed_u32 texel[4] = {sprite_at(command, image, x, y), sprite_at(command, image, x + 1, y),
                                sprite_at(command, image, x, y + 1), sprite_at(command, image, x + 1, y + 1)};
    // a share from 0 to 1 is from 0 to 256
    const embed_u32 share_x = (embed_u32)(((across - 0.5f) - first_x) * 256.0f);
    const embed_u32 share_y = (embed_u32)(((down - 0.5f) - first_y) * 256.0f);
    return sprite_mixed(texel, share_x, share_y, 0u) | sprite_mixed(texel, share_x, share_y, 8u) |
           sprite_mixed(texel, share_x, share_y, 16u) | sprite_mixed(texel, share_x, share_y, 24u);
}

void compositor_sprite_draw(const CompositorDrawCfg *args)
{
    const CompositorCommand *const command = args->command;
    const CompositorImage *const image = &args->compositor_read->image[command->image];
    if (image->pixels == NULL)
    {
        return;
    }
    embed_u32 texels[COMPOSITOR_TILE];
    // the part lies inside the tile: its row is a tile's at most, and no place here is negative
    const embed_u32 count = (embed_u32)(args->right - args->left + 1);
    for (embed_i32 row = args->top; row <= args->bottom; row += 1)
    {
        for (embed_u32 at = 0u; at < count; at += 1u)
        {
            texels[at] = compositor_sprite_texel(command, image, args->left + (embed_i32)at, row);
        }
        embed_u32 *const target = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride) +
                                  (embed_u32)(args->left - args->rect.x);
        EMBED_CALL(compositor_blend_row, CompositorBlendCfg, .target = target, .source = texels, .count = count,
                   .light = command->color, .dark = command->dark, .mode = command->mode);
    }
}
