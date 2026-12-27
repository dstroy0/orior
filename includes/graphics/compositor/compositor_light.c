// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_light.c: the lights of a region and the normal map of a field of heights. The model is the light of the
// beads of the glass (glass/bead.c). A pixel takes the light that falls on its normal, and a glint where its normal
// mirrors a light to the eye. The eye looks straight down at the plane.
//
// The math is in floats. The vector form does four pixels in four lanes with the same steps in the same order as the
// scalar form. Each step rounds as IEEE rounds it. Thus both forms give the same pixels. No step fuses a multiply and
// an add, because a fused step rounds once where the other form rounds twice
#include "compositor_internal.h"

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

// the gate of the root, the max and the min that act on each lane. Where the compiler has none, the root is the root of
// arith
#define LIGHT_ELEMENTWISE COMPOSITOR_ELEMENTWISE
#if !LIGHT_ELEMENTWISE
#include "../../base/arith/arith.h"
#endif
#define LIGHT_VECTOR (COMPOSITOR_VECTOR && LIGHT_ELEMENTWISE)

// The share of a glint in the light of its light. The power of the glint is 16, four squares. The least squared length
// of a way, which keeps a light at a pixel from a divide by 0. The step of a byte of a normal, and of a byte of a color
#define LIGHT_GLINT_LEVEL 0.5f
#define LIGHT_NEAR 1.0e-6f
#define LIGHT_UNIT (1.0f / 127.0f)
#define LIGHT_BYTE (1.0f / 255.0f)

// The lights of a row, each read once: the place, and the color times the strength as a share of 1 on each channel.
// The ambient light on each channel. The signs of the normal across and down, and the bit where the channel of each
// starts, which the flip of the region sets
typedef struct
{
    float x[COMPOSITOR_LIGHTS];
    float y[COMPOSITOR_LIGHTS];
    float z[COMPOSITOR_LIGHTS];
    float red[COMPOSITOR_LIGHTS];
    float green[COMPOSITOR_LIGHTS];
    float blue[COMPOSITOR_LIGHTS];
    embed_u32 count;
    float ambient_red;
    float ambient_green;
    float ambient_blue;
    float sign_x;
    float sign_y;
    embed_u32 shift_x;
    embed_u32 shift_y;
} LightSet;

EMBED_INLINE float light_root(float value)
{
#if LIGHT_ELEMENTWISE
    return __builtin_elementwise_sqrt(value);
#else
    return arith_root_f32(value);
#endif
}

EMBED_INLINE float light_most(float one, float other)
{
#if LIGHT_ELEMENTWISE
    return __builtin_elementwise_max(one, other);
#else
    return (one > other) ? one : other;
#endif
}

EMBED_INLINE float light_least(float one, float other)
{
#if LIGHT_ELEMENTWISE
    return __builtin_elementwise_min(one, other);
#else
    return (one < other) ? one : other;
#endif
}

// the lights of a row read into their set
static void light_set_read(LightSet *set, const CompositorLightRowCfg *args)
{
    set->count = (args->light_count > COMPOSITOR_LIGHTS) ? COMPOSITOR_LIGHTS : args->light_count;
    for (embed_u32 at = 0u; at < set->count; at += 1u)
    {
        const CompositorLight *const light = &args->lights[at];
        set->x[at] = light->x;
        set->y[at] = light->y;
        set->z[at] = light->z;
        // a byte is exact as a float
        set->red[at] = (float)((light->color >> 16u) & 0xffu) * LIGHT_BYTE * light->strength;
        set->green[at] = (float)((light->color >> 8u) & 0xffu) * LIGHT_BYTE * light->strength;
        set->blue[at] = (float)(light->color & 0xffu) * LIGHT_BYTE * light->strength;
    }
    set->ambient_red = (float)((args->ambient >> 16u) & 0xffu) * LIGHT_BYTE;
    set->ambient_green = (float)((args->ambient >> 8u) & 0xffu) * LIGHT_BYTE;
    set->ambient_blue = (float)(args->ambient & 0xffu) * LIGHT_BYTE;
    // Red is the way across the image. Green is the way up the image, and down the surface is the other way. The
    // diagonal gives the way across the surface from green and the way down from red
    const int diagonal = (args->flip & COMPOSITOR_FLIP_DIAGONAL) != 0u;
    const float over_x = ((args->flip & COMPOSITOR_FLIP_ACROSS) != 0u) ? -1.0f : 1.0f;
    const float over_y = ((args->flip & COMPOSITOR_FLIP_DOWN) != 0u) ? -1.0f : 1.0f;
    set->sign_x = diagonal ? -over_x : over_x;
    set->sign_y = diagonal ? over_y : -over_y;
    set->shift_x = diagonal ? 8u : 16u;
    set->shift_y = diagonal ? 16u : 8u;
}

// one pixel lit, at `place_x`, `place_y` of the surface
static embed_u32 light_one(const LightSet *set, embed_u32 pixel, embed_u32 normal, float place_x, float place_y)
{
    const float normal_x = (((float)((normal >> set->shift_x) & 0xffu) - 128.0f) * LIGHT_UNIT) * set->sign_x;
    const float normal_y = (((float)((normal >> set->shift_y) & 0xffu) - 128.0f) * LIGHT_UNIT) * set->sign_y;
    const float normal_z = ((float)(normal & 0xffu) - 128.0f) * LIGHT_UNIT;
    float diffuse_red = set->ambient_red;
    float diffuse_green = set->ambient_green;
    float diffuse_blue = set->ambient_blue;
    float glint_red = 0.0f;
    float glint_green = 0.0f;
    float glint_blue = 0.0f;
    for (embed_u32 at = 0u; at < set->count; at += 1u)
    {
        const float way_x = set->x[at] - place_x;
        const float way_y = set->y[at] - place_y;
        const float way_z = set->z[at];
        const float length =
            1.0f / light_root(light_most(((way_x * way_x) + (way_y * way_y)) + (way_z * way_z), LIGHT_NEAR));
        const float unit_x = way_x * length;
        const float unit_y = way_y * length;
        const float unit_z = way_z * length;
        const float facing = light_most(((normal_x * unit_x) + (normal_y * unit_y)) + (normal_z * unit_z), 0.0f);
        // the half way between the light and the eye
        const float half_z = unit_z + 1.0f;
        const float half_length =
            1.0f / light_root(light_most(((unit_x * unit_x) + (unit_y * unit_y)) + (half_z * half_z), LIGHT_NEAR));
        const float mirror =
            light_most((((normal_x * unit_x) + (normal_y * unit_y)) + (normal_z * half_z)) * half_length, 0.0f);
        const float square = mirror * mirror;
        const float fourth = square * square;
        const float eighth = fourth * fourth;
        const float glint = (eighth * eighth) * LIGHT_GLINT_LEVEL;
        diffuse_red = diffuse_red + (set->red[at] * facing);
        diffuse_green = diffuse_green + (set->green[at] * facing);
        diffuse_blue = diffuse_blue + (set->blue[at] * facing);
        glint_red = glint_red + (set->red[at] * glint);
        glint_green = glint_green + (set->green[at] * glint);
        glint_blue = glint_blue + (set->blue[at] * glint);
    }
    const float alpha = (float)(pixel >> 24u);
    const float red = light_least(((float)((pixel >> 16u) & 0xffu) * diffuse_red) + (alpha * glint_red), alpha);
    const float green = light_least(((float)((pixel >> 8u) & 0xffu) * diffuse_green) + (alpha * glint_green), alpha);
    const float blue = light_least(((float)(pixel & 0xffu) * diffuse_blue) + (alpha * glint_blue), alpha);
    // each channel lies from 0 to its alpha, a byte, and the add of a half rounds it
    return (pixel & 0xff000000u) | ((embed_u32)(red + 0.5f) << 16u) | ((embed_u32)(green + 0.5f) << 8u) |
           (embed_u32)(blue + 0.5f);
}

#if LIGHT_VECTOR
// four floats, one for each of four pixels
typedef float LightFloats EMBED_VECTOR(16);

EMBED_INLINE LightFloats light_splat(float value)
{
    return (LightFloats){value, value, value, value};
}

// one byte of each of four pixels, from the bit `shift` on, as floats
EMBED_INLINE LightFloats light_bytes(CompositorWords pixels, embed_u32 shift)
{
    return __builtin_convertvector((pixels >> shift) & 0xffu, LightFloats);
}

// a channel lit, as light_one lights it, rounded to its byte in the lane of its pixel
EMBED_INLINE CompositorWords light_channel(LightFloats channel, LightFloats diffuse, LightFloats glint,
                                           LightFloats alpha)
{
    const LightFloats lit = __builtin_elementwise_min((channel * diffuse) + (alpha * glint), alpha);
    return __builtin_convertvector(lit + light_splat(0.5f), CompositorWords);
}

// four pixels lit, as light_one lights each of them
static void light_four(const LightSet *set, embed_u32 *pixels, const embed_u32 *normals, LightFloats place_x,
                       float place_y)
{
    CompositorWords colors;
    CompositorWords ways;
    __builtin_memcpy(&colors, pixels, EMBED_SIZEOF(colors));
    __builtin_memcpy(&ways, normals, EMBED_SIZEOF(ways));
    const LightFloats unit = light_splat(LIGHT_UNIT);
    const LightFloats middle = light_splat(128.0f);
    const LightFloats zero = light_splat(0.0f);
    const LightFloats one = light_splat(1.0f);
    const LightFloats near = light_splat(LIGHT_NEAR);
    const LightFloats normal_x = ((light_bytes(ways, set->shift_x) - middle) * unit) * light_splat(set->sign_x);
    const LightFloats normal_y = ((light_bytes(ways, set->shift_y) - middle) * unit) * light_splat(set->sign_y);
    const LightFloats normal_z = (light_bytes(ways, 0u) - middle) * unit;
    LightFloats diffuse_red = light_splat(set->ambient_red);
    LightFloats diffuse_green = light_splat(set->ambient_green);
    LightFloats diffuse_blue = light_splat(set->ambient_blue);
    LightFloats glint_red = zero;
    LightFloats glint_green = zero;
    LightFloats glint_blue = zero;
    for (embed_u32 at = 0u; at < set->count; at += 1u)
    {
        const LightFloats way_x = light_splat(set->x[at]) - place_x;
        const LightFloats way_y = light_splat(set->y[at] - place_y);
        const LightFloats way_z = light_splat(set->z[at]);
        const LightFloats length = one / __builtin_elementwise_sqrt(__builtin_elementwise_max(
                                             ((way_x * way_x) + (way_y * way_y)) + (way_z * way_z), near));
        const LightFloats unit_x = way_x * length;
        const LightFloats unit_y = way_y * length;
        const LightFloats unit_z = way_z * length;
        const LightFloats facing =
            __builtin_elementwise_max(((normal_x * unit_x) + (normal_y * unit_y)) + (normal_z * unit_z), zero);
        const LightFloats half_z = unit_z + one;
        const LightFloats half_length = one / __builtin_elementwise_sqrt(__builtin_elementwise_max(
                                                  ((unit_x * unit_x) + (unit_y * unit_y)) + (half_z * half_z), near));
        const LightFloats mirror = __builtin_elementwise_max(
            (((normal_x * unit_x) + (normal_y * unit_y)) + (normal_z * half_z)) * half_length, zero);
        const LightFloats square = mirror * mirror;
        const LightFloats fourth = square * square;
        const LightFloats eighth = fourth * fourth;
        const LightFloats glint = (eighth * eighth) * light_splat(LIGHT_GLINT_LEVEL);
        diffuse_red = diffuse_red + (light_splat(set->red[at]) * facing);
        diffuse_green = diffuse_green + (light_splat(set->green[at]) * facing);
        diffuse_blue = diffuse_blue + (light_splat(set->blue[at]) * facing);
        glint_red = glint_red + (light_splat(set->red[at]) * glint);
        glint_green = glint_green + (light_splat(set->green[at]) * glint);
        glint_blue = glint_blue + (light_splat(set->blue[at]) * glint);
    }
    const LightFloats alpha = light_bytes(colors, 24u);
    const CompositorWords made = (colors & 0xff000000u) |
                                 (light_channel(light_bytes(colors, 16u), diffuse_red, glint_red, alpha) << 16u) |
                                 (light_channel(light_bytes(colors, 8u), diffuse_green, glint_green, alpha) << 8u) |
                                 light_channel(light_bytes(colors, 0u), diffuse_blue, glint_blue, alpha);
    __builtin_memcpy(pixels, &made, EMBED_SIZEOF(made));
}
#endif

void compositor_light_row_scalar(const CompositorLightRowCfg *args)
{
    LightSet set;
    light_set_read(&set, args);
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        // a place in a row is far below the 2^24 that a float holds whole
        args->pixels[at] = light_one(&set, args->pixels[at], args->normals[at], args->x + (float)at, args->y);
    }
}

void compositor_light_row(const CompositorLightRowCfg *args)
{
    LightSet set;
    light_set_read(&set, args);
    embed_u32 at = 0u;
#if LIGHT_VECTOR
    for (; (at + 4u) <= args->count; at += 4u)
    {
        const CompositorWords places = {at, at + 1u, at + 2u, at + 3u};
        light_four(&set, args->pixels + at, args->normals + at,
                   light_splat(args->x) + __builtin_convertvector(places, LightFloats), args->y);
    }
#endif
    for (; at < args->count; at += 1u)
    {
        args->pixels[at] = light_one(&set, args->pixels[at], args->normals[at], args->x + (float)at, args->y);
    }
}

// the height of the field at `x`, `y` as a share of 1: the alpha of its pixel, 0 past the field
static float light_height(const CompositorNormalsCfg *args, embed_i32 x, embed_i32 y)
{
    // the sides of a field are far inside an int
    if ((x < 0) || (y < 0) || (x >= (embed_i32)args->width) || (y >= (embed_i32)args->height))
    {
        return 0.0f;
    }
    // the place lies in the field: it is not negative
    return (float)(args->heights[((embed_u64)(embed_u32)y * args->stride) + (embed_u32)x] >> 24u) * LIGHT_BYTE;
}

void compositor_normals(const CompositorNormalsCfg *args)
{
    for (embed_u32 y = 0u; y < args->height; y += 1u)
    {
        for (embed_u32 x = 0u; x < args->width; x += 1u)
        {
            // the sides of a field are far inside an int
            const embed_i32 across = (embed_i32)x;
            const embed_i32 down = (embed_i32)y;
            const float slope_x =
                (light_height(args, across + 1, down) - light_height(args, across - 1, down)) * 0.5f * args->depth;
            const float slope_y =
                (light_height(args, across, down + 1) - light_height(args, across, down - 1)) * 0.5f * args->depth;
            const float length = 1.0f / light_root(((slope_x * slope_x) + (slope_y * slope_y)) + 1.0f);
            // the normal leans away from the slope. Green is the way up the image
            const float red = 128.0f + (127.0f * (-slope_x * length));
            const float green = 128.0f + (127.0f * (slope_y * length));
            const float blue = 128.0f + (127.0f * length);
            // each channel lies from 1 to 255, and the add of a half rounds it to its byte
            args->normals[((embed_u64)y * args->stride) + x] = 0xff000000u | ((embed_u32)(red + 0.5f) << 16u) |
                                                               ((embed_u32)(green + 0.5f) << 8u) |
                                                               (embed_u32)(blue + 0.5f);
        }
    }
}
