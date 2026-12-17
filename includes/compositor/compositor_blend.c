// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_blend.c: the two-color tint and the blend modes of a region, and the draw of a region into a tile. The
// tint and the modes are those of the runtimes of Spine, on pixels multiplied by their alpha. A row goes four pixels
// at a time in a vector where the target has one, else one at a time. Both ways give the same pixels.
//
// A region draws a row of a tile at a time. A region turned over across reads its row of the image from the end into
// a row of its own, and then blends that row
#include "compositor_internal.h"

typedef struct
{
    embed_u32 *target;
    const embed_u32 *source;
    embed_u32 count;
    embed_u32 light;
    embed_u32 dark;
    embed_u32 mode;
    int tinted;
} BlendCtx;

// the dark color multiplied by the alpha of the light color, with no alpha of its own
EMBED_INLINE embed_u32 blend_dark_lit(embed_u32 dark, embed_u32 light)
{
    const embed_u32 alpha = light >> 24u;
    embed_u32 made = 0u;
    for (embed_u32 shift = 0u; shift < 24u; shift += 8u)
    {
        made |= compositor_scaled((dark >> shift) & 0xffu, alpha) << shift;
    }
    return made;
}

// One pixel through the two-color tint: (t.a - t)·k + t·l on each channel, with k the dark color that the light's
// alpha multiplies. On the alpha the first term is 0. A channel past the alpha of the pixel counts as the alpha
EMBED_INLINE embed_u32 blend_tinted_one(embed_u32 pixel, embed_u32 light, embed_u32 dark_lit)
{
    const embed_u32 alpha = pixel >> 24u;
    embed_u32 made = 0u;
    for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
    {
        const embed_u32 channel = (pixel >> shift) & 0xffu;
        const embed_u32 apart = (alpha > channel) ? (alpha - channel) : 0u;
        made |= compositor_rounded((apart * ((dark_lit >> shift) & 0xffu)) + (channel * ((light >> shift) & 0xffu)))
                << shift;
    }
    return made;
}

// `source` blended over `target` by `mode`, one pixel, each channel at 255 at most
EMBED_INLINE embed_u32 blend_one(embed_u32 target, embed_u32 source, embed_u32 mode)
{
    const embed_u32 retain = 255u - (source >> 24u);
    embed_u32 made = 0u;
    for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
    {
        const embed_u32 put = (source >> shift) & 0xffu;
        const embed_u32 had = (target >> shift) & 0xffu;
        const embed_u32 kept = compositor_scaled(had, retain);
        embed_u32 sum = put + kept;
        if (mode == GUI_COMPOSITOR_ADDITIVE)
        {
            sum = put + had;
        }
        else if (mode == GUI_COMPOSITOR_SCREEN)
        {
            sum = put + compositor_scaled(had, 255u - put);
        }
        else if ((mode == GUI_COMPOSITOR_MULTIPLY) && (shift < 24u))
        {
            sum = compositor_scaled(put, had) + kept;
        }
        made |= ((sum > 255u) ? 255u : sum) << shift;
    }
    return made;
}

#if COMPOSITOR_VECTOR
// a product of two channels in each lane, as a channel of 255, rounded as compositor_rounded rounds it
EMBED_INLINE CompositorWide blend_rounded_four(CompositorWide product)
{
    const CompositorWide lifted = product + 128u;
    return (lifted + (lifted >> 8u)) >> 8u;
}

// the alpha of each of four pixels, in each lane of its pixel
EMBED_INLINE CompositorWide blend_alpha_four(CompositorBytes pixels)
{
    const CompositorBytes alpha =
        __builtin_shufflevector(pixels, pixels, 3, 3, 3, 3, 7, 7, 7, 7, 11, 11, 11, 11, 15, 15, 15, 15);
    return __builtin_convertvector(alpha, CompositorWide);
}

// four pixels through the two-color tint, as blend_tinted_one tints one
EMBED_INLINE CompositorBytes blend_tinted_four(CompositorBytes pixels, CompositorWide light, CompositorWide dark_lit)
{
    const CompositorWide channel = __builtin_convertvector(pixels, CompositorWide);
    const CompositorWide alpha = blend_alpha_four(pixels);
    // a lane past its alpha counts as the alpha. The compare is all ones in a lane below its alpha
    const CompositorWide apart = (alpha - channel) & (CompositorWide)(alpha > channel);
    return __builtin_convertvector(blend_rounded_four((apart * dark_lit) + (channel * light)), CompositorBytes);
}

// four pixels of `source` blended over four of `target` by `mode`, as blend_one blends one
EMBED_INLINE CompositorBytes blend_four(CompositorBytes target, CompositorBytes source, embed_u32 mode)
{
    // the lanes of the alpha of each pixel, all ones, for the alpha of a multiply
    static const CompositorWide s_alpha_lanes = {0u, 0u, 0u, 0xffffu, 0u, 0u, 0u, 0xffffu,
                                                 0u, 0u, 0u, 0xffffu, 0u, 0u, 0u, 0xffffu};
    const CompositorWide put = __builtin_convertvector(source, CompositorWide);
    const CompositorWide had = __builtin_convertvector(target, CompositorWide);
    const CompositorWide kept = blend_rounded_four(had * (255u - blend_alpha_four(source)));
    CompositorWide sum = put + kept;
    if (mode == GUI_COMPOSITOR_ADDITIVE)
    {
        sum = put + had;
    }
    else if (mode == GUI_COMPOSITOR_SCREEN)
    {
        sum = put + blend_rounded_four(had * (255u - put));
    }
    else if (mode == GUI_COMPOSITOR_MULTIPLY)
    {
        const CompositorWide colors = blend_rounded_four(put * had) + kept;
        sum = (colors & ~s_alpha_lanes) | (sum & s_alpha_lanes);
    }
    // a lane past 255 comes down to 255. The compare is all ones in such a lane
    sum = sum - ((CompositorWide)(sum > 255u) & (sum - 255u));
    return __builtin_convertvector(sum, CompositorBytes);
}

// a color in each of four pixels, its bytes widened to lanes
EMBED_INLINE CompositorWide blend_wide_four(embed_u32 color)
{
    const CompositorWords words = {color, color, color, color};
    return __builtin_convertvector((CompositorBytes)words, CompositorWide);
}
#endif

// the pixels from `at` on, one at a time
EMBED_INLINE void blend_rest(const BlendCtx *args, embed_u32 at)
{
    for (; at < args->count; at += 1u)
    {
        const embed_u32 source =
            args->tinted ? blend_tinted_one(args->source[at], args->light, args->dark) : args->source[at];
        args->target[at] = blend_one(args->target[at], source, args->mode);
    }
}

void gui_compositor_blend_row_scalar(const GuiCompositorBlendCfg *args)
{
    const BlendCtx row = {args->target,
                          args->source,
                          args->count,
                          args->light,
                          blend_dark_lit(args->dark, args->light),
                          args->mode,
                          (args->light != GUI_COMPOSITOR_LIGHT_NONE) || ((args->dark & 0x00ffffffu) != 0u)};
    blend_rest(&row, 0u);
}

void gui_compositor_blend_row(const GuiCompositorBlendCfg *args)
{
    const BlendCtx row = {args->target,
                          args->source,
                          args->count,
                          args->light,
                          blend_dark_lit(args->dark, args->light),
                          args->mode,
                          (args->light != GUI_COMPOSITOR_LIGHT_NONE) || ((args->dark & 0x00ffffffu) != 0u)};
    embed_u32 at = 0u;
#if COMPOSITOR_VECTOR
    const CompositorWide light = blend_wide_four(row.light);
    const CompositorWide dark = blend_wide_four(row.dark);
    for (; (at + 4u) <= row.count; at += 4u)
    {
        CompositorBytes target;
        CompositorBytes source;
        __builtin_memcpy(&target, row.target + at, sizeof(target));
        __builtin_memcpy(&source, row.source + at, sizeof(source));
        if (row.tinted)
        {
            source = blend_tinted_four(source, light, dark);
        }
        const CompositorBytes made = blend_four(target, source, row.mode);
        __builtin_memcpy(row.target + at, &made, sizeof(made));
    }
#endif
    blend_rest(&row, at);
}

typedef struct
{
    const GuiCompositorCommand *command;
    const GuiCompositorImage *image;
    embed_u32 source_row;
    embed_u32 across;
    embed_u32 count;
    embed_u32 *turned;
} RegionCtx;

// The `count` pixels of a row of the region in the image, from `across` on, in the order that the region draws them.
// A region turned over across reads its row from the end into `turned`
EMBED_INLINE const embed_u32 *region_row(const RegionCtx *args)
{
    const GuiCompositorCommand *const command = args->command;
    const embed_u32 *const from = args->image->pixels +
                                  ((embed_u64)(command->source_y + args->source_row) * args->image->width) +
                                  command->source_x;
    if ((command->flip & GUI_COMPOSITOR_FLIP_ACROSS) == 0u)
    {
        return from + args->across;
    }
    // the region's width is a whole pixel count, not negative
    const embed_u32 *const end = from + (embed_u32)GUI_COMPOSITOR_PIXEL(command->width) - 1u - args->across;
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        args->turned[at] = *(end - at);
    }
    return args->turned;
}

void gui_compositor_region_draw(const GuiCompositorDrawCfg *args)
{
    const GuiCompositorCommand *const command = args->command;
    const GuiCompositor *const compositor = args->compositor_read;
    const GuiCompositorImage *const image = &compositor->image[command->image];
    if (image->pixels == NULL)
    {
        return;
    }
    // a region with no normal map left to read draws unlit
    const GuiCompositorImage *const normals =
        ((command->normals != 0u) && (compositor->image[command->normals - 1u].pixels != NULL))
            ? &compositor->image[command->normals - 1u]
            : NULL;
    const embed_i32 x = GUI_COMPOSITOR_PIXEL(command->x);
    const embed_i32 y = GUI_COMPOSITOR_PIXEL(command->y);
    const embed_i32 height = GUI_COMPOSITOR_PIXEL(command->height);
    // the part lies inside the region and the tile: its row is a tile's at most, and no place here is negative
    const embed_u32 count = (embed_u32)(args->right - args->left + 1);
    const embed_u32 across = (embed_u32)(args->left - x);
    embed_u32 turned[GUI_COMPOSITOR_TILE];
    embed_u32 turned_normals[GUI_COMPOSITOR_TILE];
    embed_u32 lit[GUI_COMPOSITOR_TILE];
    for (embed_i32 row = args->top; row <= args->bottom; row += 1)
    {
        const embed_u32 down = (embed_u32)(row - y);
        const embed_u32 source_row =
            ((command->flip & GUI_COMPOSITOR_FLIP_DOWN) != 0u) ? ((embed_u32)height - 1u - down) : down;
        const embed_u32 *const source = region_row(&(RegionCtx){.command = command,
                                                                .image = image,
                                                                .source_row = source_row,
                                                                .across = across,
                                                                .count = count,
                                                                .turned = turned});
        embed_u32 *const target = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride) +
                                  (embed_u32)(args->left - args->rect.x);
        if (normals == NULL)
        {
            EMBED_CALL(gui_compositor_blend_row, GuiCompositorBlendCfg, .target = target, .source = source,
                       .count = count, .light = command->color, .dark = command->dark, .mode = command->mode);
            continue;
        }
        // A lit row goes through its tint over a clear row, then through the lights, then blends by its mode. A
        // pixel's place is its center
        __builtin_memset(lit, 0, (embed_u64)count * sizeof(embed_u32));
        EMBED_CALL(gui_compositor_blend_row, GuiCompositorBlendCfg, .target = lit, .source = source, .count = count,
                   .light = command->color, .dark = command->dark, .mode = GUI_COMPOSITOR_NORMAL);
        EMBED_CALL(gui_compositor_light_row, GuiCompositorLightRowCfg, .pixels = lit,
                   .normals = region_row(&(RegionCtx){.command = command,
                                                      .image = normals,
                                                      .source_row = source_row,
                                                      .across = across,
                                                      .count = count,
                                                      .turned = turned_normals}),
                   .count = count, .x = (float)args->left + 0.5f, .y = (float)row + 0.5f, .flip = command->flip,
                   .lights = args->surface_read->light, .light_count = args->surface_read->lights,
                   .ambient = args->surface_read->ambient);
        EMBED_CALL(gui_compositor_blend_row, GuiCompositorBlendCfg, .target = target, .source = lit, .count = count,
                   .light = GUI_COMPOSITOR_LIGHT_NONE, .dark = GUI_COMPOSITOR_DARK_NONE, .mode = command->mode);
    }
}

void gui_compositor_covered_row(const GuiCompositorCoverCfg *args)
{
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        // a cover of 0 to 1 is a share of 255 once scaled and rounded
        const embed_u32 retain = (embed_u32)((args->cover[at] * 255.0f) + 0.5f);
        const embed_u32 pixel = args->target[at];
        embed_u32 kept = 0u;
        for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
        {
            kept |= compositor_scaled((pixel >> shift) & 0xffu, retain) << shift;
        }
        args->target[at] = kept;
    }
}
