// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_internal.h: what the sources of the compositor share. That is the gate of the vector blend and the
// vectors of four pixels, and the draw of a region into a tile. The compositor's own sources alone include this
// (compositor.c, compositor_blend.c, compositor_capsule.c, compositor_sprite.c, compositor_lamp.c)
#ifndef COMPOSITOR_INTERNAL_H
#define COMPOSITOR_INTERNAL_H
#include "compositor.h"

#include "embed_compiler_directives.h"

// the pixels of a tile
#define COMPOSITOR_TILE_PIXELS (COMPOSITOR_TILE * COMPOSITOR_TILE)

// The side of the work of a lit tile: the tile and the reach of a texel of the light on each side of it. A light render
// scale of 1/16 or more puts less than 32 pixels between two texel centers. The pixels of that work follow
#define COMPOSITOR_LAMP_WORK (COMPOSITOR_TILE * 2u)
#define COMPOSITOR_LAMP_WORK_PIXELS (COMPOSITOR_LAMP_WORK * COMPOSITOR_LAMP_WORK)

// The side of the texels of the light that a tile reads, and their count. A tile of 64 pixels blends 65 texels at
// most along a side, at a scale below 1
#define COMPOSITOR_LAMP_TEXELS (COMPOSITOR_TILE + 2u)
#define COMPOSITOR_LAMP_TEXELS_ALL (COMPOSITOR_LAMP_TEXELS * COMPOSITOR_LAMP_TEXELS)

// The lamps of a tile of a layer that can keep their light, and the floats of a light tile. A light tile holds three
// floats for each pixel of a tile, or for each texel that a tile reads, the greater count
#define COMPOSITOR_KEPT_LAMPS 8u
#define COMPOSITOR_KEPT_FLOATS (COMPOSITOR_LAMP_TEXELS_ALL * 3ULL)

// the `count` bytes at `bytes` that a digest takes, and the digest that it goes on from
typedef struct
{
    embed_u64 seed;
    const void *bytes;
    embed_u64 count;
} CompositorDigestCfg;

// The light at the place `place` of the table, for the digest `digest`. `empty_out` takes 1 where the light tile is new
// and all 0. The caller then adds the light of the lamp to it
typedef struct
{
    Compositor *compositor;
    embed_u32 place;
    embed_u64 digest;
    int *empty_out;
} CompositorKeptCfg;

// a digest of 64 bits of the bytes given (compositor_kept.c)
embed_u64 compositor_kept_digest(const CompositorDigestCfg *args);
// the first place of the lamps of the tile `rect` of `surface`, on the layer `layer`
embed_u32 compositor_kept_place(const Compositor *compositor, const CompositorSurface *surface,
                                const CompositorRect *rect, embed_u32 layer);
// The light tile that keeps the light of the digest, or EMBED_NULL where the lamp lights the tile straight. A digest
// new to the place gives EMBED_NULL, and a pool with no light tile left does too
float *compositor_kept_light(const CompositorKeptCfg *args);

// The texels of the light along a side of `side` pixels at the light render scale `scale`. Unity sizes a light texture
// so: the whole part of the product, and 1 at least
EMBED_INLINE embed_u32 compositor_lamp_texels(embed_u32 side, float scale)
{
    // a side is below the limits and the scale is 1 at most. The product is far inside a word, and not negative
    const embed_u32 texels = (embed_u32)((float)side * scale);
    return (texels == 0u) ? 1u : texels;
}

// The most pixels from a pixel to the center of a texel whose light it blends. The side has `side` pixels, and the
// light render scale is `scale`. It is 0 where the scale is 1, and the light is whole
EMBED_INLINE embed_i32 compositor_lamp_reach(embed_u32 side, float scale)
{
    if (scale >= 1.0f)
    {
        return 0;
    }
    const embed_u32 texels = compositor_lamp_texels(side, scale);
    // the pixels of a texel, rounded up, are below 32 for a scale of 1/16 or more
    return (embed_i32)((side + texels - 1u) / texels);
}

// whether the build has the vector blend: the target has vectors and the compiler has the builtins that turn and widen
// them
#if EMBED_HAS_VECTOR_SIZE && EMBED_HAS_BUILTIN(__builtin_shufflevector) && EMBED_HAS_BUILTIN(__builtin_convertvector)
#define COMPOSITOR_VECTOR 1
#else
#define COMPOSITOR_VECTOR 0
#endif

// whether the compiler has the square root, the max and the min that act on each lane of a vector and on a scalar
#if EMBED_HAS_BUILTIN(__builtin_elementwise_sqrt) && EMBED_HAS_BUILTIN(__builtin_elementwise_max) &&                   \
    EMBED_HAS_BUILTIN(__builtin_elementwise_min)
#define COMPOSITOR_ELEMENTWISE 1
#else
#define COMPOSITOR_ELEMENTWISE 0
#endif

#if COMPOSITOR_VECTOR
// four pixels as sixteen bytes, and as sixteen lanes of 16 bits for the products
typedef unsigned char CompositorBytes EMBED_VECTOR(16);
typedef unsigned short CompositorWide EMBED_VECTOR(32);
typedef embed_u32 CompositorWords EMBED_VECTOR(16);
#endif

// A product of two channels of 255, 65025 at most, as a channel of 255: rounded to the nearest, as a divide by 255
// rounds it. The add of 128 and the shifts give the exact quotient for each product in that range (Blinn, "Three Wrongs
// Make a Right")
EMBED_INLINE embed_u32 compositor_rounded(embed_u32 product)
{
    const embed_u32 lifted = product + 128u;
    return (lifted + (lifted >> 8u)) >> 8u;
}

// one channel of `target` kept by `retain` of 255, rounded, as the vector rounds it
EMBED_INLINE embed_u32 compositor_scaled(embed_u32 value, embed_u32 retain)
{
    return compositor_rounded(value * retain);
}

// The channels of `pixel` each kept by `retain` of 255, as compositor_scaled keeps one, in two lanes of 16 bits at
// once. A lane holds 255 times 255 and the round at most, and no lane carries into the next
EMBED_INLINE embed_u32 compositor_scaled_all(embed_u32 pixel, embed_u32 retain)
{
    embed_u32 red_blue = ((pixel & 0x00ff00ffu) * retain) + 0x00800080u;
    embed_u32 alpha_green = (((pixel >> 8u) & 0x00ff00ffu) * retain) + 0x00800080u;
    red_blue = ((red_blue + ((red_blue >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu;
    alpha_green = (alpha_green + ((alpha_green >> 8u) & 0x00ff00ffu)) & 0xff00ff00u;
    return red_blue | alpha_green;
}

// `color` with each channel scaled by `cover` of 256
EMBED_INLINE embed_u32 compositor_covered(embed_u32 color, embed_u32 cover)
{
    if (cover >= 256u)
    {
        return color;
    }
    const embed_u32 red_blue = (((color & 0x00ff00ffu) * cover) >> 8u) & 0x00ff00ffu;
    const embed_u32 alpha_green = ((((color >> 8u) & 0x00ff00ffu) * cover) >> 8u) & 0x00ff00ffu;
    return red_blue | (alpha_green << 8u);
}

// `source` put over `target`, one pixel: each channel the source's plus the target's kept by what the source's alpha
// leaves, clamped to 255
EMBED_INLINE embed_u32 compositor_over_one(embed_u32 target, embed_u32 source)
{
    const embed_u32 retain = 255u - (source >> 24u);
    embed_u32 made = 0u;
    for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
    {
        const embed_u32 sum = compositor_scaled((target >> shift) & 0xffu, retain) + ((source >> shift) & 0xffu);
        made |= ((sum > 255u) ? 255u : sum) << shift;
    }
    return made;
}

// 1 where a shadow role, a cutoff and caster layers each lie inside their tables
EMBED_INLINE int compositor_shadow_valid(embed_u32 shadow, embed_u32 cutoff, embed_u32 caster_layers)
{
    return (shadow <= COMPOSITOR_SHADOW_SELF) && (cutoff <= 0xffu) && (caster_layers < (1u << COMPOSITOR_LAYERS));
}

typedef struct CompositorDrawCfg CompositorDrawCfg;
typedef struct CompositorPartCfg CompositorPartCfg;

// The region `command` drawn into the target. The pixels `left` to `right` across and `top` to `bottom` down are the
// part that it draws, both ends in. The top left of the target is the pixel at the x and y of `rect`, `stride` pixels
// a row. A row of the part is a tile's at most. Where `lamps` is 1, the lamps light the region later, and the lights
// of the surface do not light it
void compositor_region_draw(const CompositorDrawCfg *args);
// The capsule `command` drawn into the target, its part `left` to `right` and `top` to `bottom`, as a region draws
// (compositor_capsule.c)
void compositor_capsule_draw(const CompositorDrawCfg *args);
// The sprite `command` drawn into the target, its part `left` to `right` and `top` to `bottom`, as a region draws. The
// lights of the surface do not light it (compositor_sprite.c)
void compositor_sprite_draw(const CompositorDrawCfg *args);
// The texel of the image `image` under the pixel `column`, `row` of the sprite `command`, through its matrix and its
// filter. The image has the layout of the image of the sprite. The answer is 0 for a pixel outside the reach of the
// sprite (compositor_sprite.c)
embed_u32 compositor_sprite_texel(const CompositorCommand *command, const CompositorImage *image, embed_i32 column,
                                  embed_i32 row);
// The command, put last on the recorded list of the layer, with its tiles found from its place and size in 16.16. The
// result is 1, or 0 where the layer does not record or its list is full. A command off the surface records nothing
// and is 1 (compositor.c)
int compositor_record(Compositor *compositor, embed_u32 surface_index, embed_u32 layer_index,
                      const CompositorCommand *command);
// The command `command` of the layer `layer_read` drawn into the target, cut to the tile `rect`, as a compose draws it.
// `part_out` takes the pixels that it covers, both ends in. The result is 1, or 0 where it misses the tile and draws
// nothing (compositor.c)
int compositor_part_draw(const CompositorPartCfg *args);
// The COMPOSITOR_STYLES blend styles of `styles` put in `style`. Where `styles` is EMBED_NULL, the styles are those of
// a new 2D renderer of Unity. They are multiply, additive, and each of the two with the red mask (compositor_lamp.c)
void compositor_lamp_styles(CompositorStyle *style, const CompositorStyle *styles);
// The layer `layer` of `surface_read` drawn over the tile `rect` of the target in the light of the lamps of the
// surface. Then each lamp whose top layer it is adds its light in empty space. The call works in the lane `lane`
// (compositor_lamp.c)
void compositor_lamp_layer(const CompositorPartCfg *args);

struct CompositorDrawCfg
{
    const Compositor *compositor_read;
    const CompositorSurface *surface_read;
    const CompositorCommand *command;
    embed_u32 *target;
    embed_u32 stride;
    CompositorRect rect;
    embed_i32 left;
    embed_i32 top;
    embed_i32 right;
    embed_i32 bottom;
    int lamps;
};

struct CompositorPartCfg
{
    Compositor *compositor;
    const CompositorSurface *surface_read;
    const CompositorLayer *layer_read;
    CompositorLane *lane;
    embed_u32 layer;
    const CompositorCommand *command;
    embed_u32 *target;
    embed_u32 stride;
    CompositorRect rect;
    int lamps;
    CompositorRect *part_out;
};

// The read of a row of a region. It holds the command and the image that it reads. `source_row` is the row of the
// rectangle that it reads, or the column of the rectangle for a region that turns across its diagonal. Then come the
// first pixel of the part from the left of the region, and how many pixels. A region that turns over across or across
// its diagonal reads into `turned`
typedef struct
{
    const CompositorCommand *command;
    const CompositorImage *image;
    embed_u32 source_row;
    embed_u32 across;
    embed_u32 count;
    embed_u32 *turned;
} RegionCtx;

// The `count` pixels of a row of the region in the image, from `across` on, in the order that the region draws them.
// A region turned over across reads its row from the end into `turned`. A region that turns across its diagonal reads a
// column of its rectangle into `turned`
EMBED_INLINE const embed_u32 *region_row(const RegionCtx *args)
{
    const CompositorCommand *const command = args->command;
    // the region's width is a whole pixel count, not negative
    const embed_u32 wide = (embed_u32)COMPOSITOR_PIXEL(command->width);
    const int over = (command->flip & COMPOSITOR_FLIP_ACROSS) != 0u;
    if ((command->flip & COMPOSITOR_FLIP_DIAGONAL) != 0u)
    {
        const embed_u32 *const column = args->image->pixels + ((embed_u64)command->source_y * args->image->width) +
                                        command->source_x + args->source_row;
        for (embed_u32 at = 0u; at < args->count; at += 1u)
        {
            const embed_u32 step = args->across + at;
            const embed_u32 down = over ? (wide - 1u - step) : step;
            args->turned[at] = column[(embed_u64)down * args->image->width];
        }
        return args->turned;
    }
    const embed_u32 *const from = args->image->pixels +
                                  ((embed_u64)(command->source_y + args->source_row) * args->image->width) +
                                  command->source_x;
    if (!over)
    {
        return from + args->across;
    }
    const embed_u32 *const end = from + wide - 1u - args->across;
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        args->turned[at] = *(end - at);
    }
    return args->turned;
}

#endif
