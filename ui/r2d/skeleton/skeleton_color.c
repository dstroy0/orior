// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_color.c: the colors of the pickers of the skeleton editor
#include "skeleton_color.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/reddo/reddo2d/statement.h"

#include "verba_scribo/verba_linea.h"

// the turn of the wheel in radians
#define COLOR_TURN 6.28318531f
// the hex digits of a color with its alpha
#define COLOR_DIGITS 8u
// the hex digits of a color with no alpha
#define COLOR_DIGITS_PLAIN 6u

unsigned int r2d_skeleton_color_rgb(const R2dSkeletonColorCfg *args)
{
    // the hue turns through six parts, and each channel is a ramp of it with its own start
    static const float s_starts[3] = {5.0f, 3.0f, 1.0f};
    unsigned int color = 0u;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const float turned = s_starts[at] + (args->pick.hue * 6.0f);
        const float part = turned - (arith_floor_f32(turned / 6.0f) * 6.0f);
        const float ramp = arith_max_f32(arith_min_f32(arith_min_f32(part, 4.0f - part), 1.0f), 0.0f);
        const float share = args->pick.value - (args->pick.value * args->pick.saturation * ramp);
        // a share from 0 to 1 gives a byte
        color = (color << 8u) | (unsigned int)arith_round_f32(share * 255.0f);
    }
    return color;
}

unsigned int r2d_skeleton_color_rgba(const R2dSkeletonColorCfg *args)
{
    return (r2d_skeleton_color_rgb(args) << 8u) | (args->pick.alpha & 0xffu);
}

R2dSkeletonColorPick r2d_skeleton_color_picked(const R2dSkeletonColorCfg *args)
{
    R2dSkeletonColorPick pick = args->pick;
    const unsigned int color = args->color & 0xffffffu;
    if (r2d_skeleton_color_rgb(args) == color)
    {
        return pick;
    }
    // a byte fits a float
    const float red = (float)((color >> 16u) & 0xffu) / 255.0f;
    const float green = (float)((color >> 8u) & 0xffu) / 255.0f;
    const float blue = (float)(color & 0xffu) / 255.0f;
    const float most = arith_max_f32(arith_max_f32(red, green), blue);
    const float range = most - arith_min_f32(arith_min_f32(red, green), blue);
    pick.value = most;
    pick.saturation = (most > 0.0f) ? (range / most) : 0.0f;
    if (range > 0.0f)
    {
        const float late = (most == green) ? (2.0f + ((blue - red) / range)) : (4.0f + ((red - green) / range));
        const float part = (most == red) ? ((green - blue) / range) : late;
        pick.hue = ((part < 0.0f) ? (part + 6.0f) : part) / 6.0f;
    }
    return pick;
}

unsigned int r2d_skeleton_color_packed(const R2dSkeletonColorCfg *args)
{
    unsigned int color = 0u;
    for (unsigned int channel = 0u; channel < args->count; channel += 1u)
    {
        const float kept = arith_clamp_f32(args->channels[channel], 0.0f, 1.0f);
        // a channel from 0 to 1 is a byte from 0 to 255
        color = (color << 8u) | (unsigned int)((kept * 255.0f) + 0.5f);
    }
    return color;
}

// the three numbers of the place `x`, `y` of the area into `numbers`, with `bar` as the number of the channel `field`
static void area_read(const R2dSkeletonColorCfg *args, float bar, float *numbers)
{
    // for each channel, the number that goes across the area and the one that goes up it
    static const unsigned int s_ways[R2D_SKELETON_TINT_CHANNELS][2] = {{1u, 2u}, {0u, 2u}, {0u, 1u},
                                                                       {2u, 1u}, {2u, 0u}, {0u, 1u}};
    const unsigned int own = args->field % R2D_SKELETON_TINT_CHANNELS;
    numbers[own % 3u] = bar;
    if (own != R2D_SKELETON_TINT_BRIGHTNESS)
    {
        numbers[s_ways[own][0]] = args->x;
        numbers[s_ways[own][1]] = 1.0f - args->y;
        return;
    }
    const float across = (2.0f * args->x) - 1.0f;
    const float down = (2.0f * args->y) - 1.0f;
    const float turn = arith_atan2_f32(across, -down) / COLOR_TURN;
    numbers[0] = (turn < 0.0f) ? (turn + 1.0f) : turn;
    numbers[1] = arith_min_f32(arith_hypot_f32(across, down), 1.0f);
}

// `pick` with the three numbers `numbers` of the channel `field`: red, green and blue, or the three of the picker
static R2dSkeletonColorPick area_put(R2dSkeletonColorPick pick, unsigned int field, const float *numbers)
{
    if (field >= R2D_SKELETON_TINT_RED)
    {
        return EMBED_CALL(
            r2d_skeleton_color_picked, R2dSkeletonColorCfg, .pick = pick,
            .color = EMBED_CALL(r2d_skeleton_color_packed, R2dSkeletonColorCfg, .channels = numbers, .count = 3u));
    }
    return (R2dSkeletonColorPick){numbers[0], numbers[1], numbers[2], pick.alpha};
}

unsigned int r2d_skeleton_color_area(const R2dSkeletonColorCfg *args)
{
    float numbers[3];
    area_read(args, args->number, numbers);
    return EMBED_CALL(r2d_skeleton_color_rgb, R2dSkeletonColorCfg,
                      .pick = area_put((R2dSkeletonColorPick){0.0f, 0.0f, 0.0f, 0u}, args->field, numbers));
}

R2dSkeletonColorPick r2d_skeleton_color_dragged(const R2dSkeletonColorCfg *args)
{
    const unsigned int color = r2d_skeleton_color_rgb(args);
    // a byte fits a float
    const float own[R2D_SKELETON_TINT_CHANNELS] = {args->pick.hue,
                                                   args->pick.saturation,
                                                   args->pick.value,
                                                   (float)((color >> 16u) & 0xffu) / 255.0f,
                                                   (float)((color >> 8u) & 0xffu) / 255.0f,
                                                   (float)(color & 0xffu) / 255.0f};
    float numbers[3];
    area_read(args, own[args->field % R2D_SKELETON_TINT_CHANNELS], numbers);
    return area_put(args->pick, args->field, numbers);
}

R2dSkeletonColorPick r2d_skeleton_color_numbered(const R2dSkeletonColorCfg *args)
{
    R2dSkeletonColorPick pick = args->pick;
    // a share from 0 to 1 gives a byte
    const unsigned int byte = (unsigned int)arith_round_f32(args->number * 255.0f);
    pick.hue = (args->field == R2D_SKELETON_TINT_HUE) ? args->number : pick.hue;
    pick.saturation = (args->field == R2D_SKELETON_TINT_SATURATION) ? args->number : pick.saturation;
    pick.value = (args->field == R2D_SKELETON_TINT_BRIGHTNESS) ? args->number : pick.value;
    pick.alpha = (args->field == R2D_SKELETON_TINT_ALPHA) ? byte : pick.alpha;
    if ((args->field < R2D_SKELETON_TINT_RED) || (args->field > R2D_SKELETON_TINT_BLUE))
    {
        return pick;
    }
    const unsigned int shift = 8u * (R2D_SKELETON_TINT_BLUE - args->field);
    return EMBED_CALL(r2d_skeleton_color_picked, R2dSkeletonColorCfg, .pick = pick,
                      .color = (r2d_skeleton_color_rgb(args) & ~(0xffu << shift)) | (byte << shift));
}

float r2d_skeleton_color_most(const R2dSkeletonColorCfg *args)
{
    static const float s_most[R2D_SKELETON_TINT_HEX] = {360.0f, 100.0f, 100.0f, 255.0f, 255.0f, 255.0f, 255.0f};
    return s_most[args->field % R2D_SKELETON_TINT_HEX];
}

void r2d_skeleton_color_texted(const R2dSkeletonColorCfg *args)
{
    VerbaLinea line = mmgr_line_over(args->text_out, R2D_SKELETON_FIELD_BYTES);
    if (args->field >= R2D_SKELETON_TINT_HEX)
    {
        mmgr_line_hex(&line, args->color, COLOR_DIGITS);
        (void)mmgr_line_finish(&line);
        return;
    }
    const float numbers[3] = {args->pick.hue, args->pick.saturation, args->pick.value};
    // The bytes of the color stand in the order of the fields from red to the alpha. A number is from 0 to 360, and a
    // whole turn is the hue 0
    const unsigned int part = (args->field < R2D_SKELETON_TINT_RED)
                                  ? (unsigned int)arith_round_f32(numbers[args->field] * r2d_skeleton_color_most(args))
                                  : ((args->color >> (8u * (R2D_SKELETON_TINT_ALPHA - args->field))) & 0xffu);
    mmgr_line_decimal(&line, (args->field == R2D_SKELETON_TINT_HUE) ? (part % 360u) : part, 1u);
    (void)mmgr_line_finish(&line);
}

R2dSkeletonColorMark r2d_skeleton_color_marked(const R2dSkeletonColorCfg *args)
{
    const R2dSkeletonColorPick *const pick = &args->pick;
    const float *const light = args->channels;
    // the place of each channel across the area and down it, and its place on the bar
    const float marks[R2D_SKELETON_TINT_CHANNELS][3] = {
        {pick->saturation, 1.0f - pick->value, pick->hue},
        {pick->hue, 1.0f - pick->value, pick->saturation},
        {0.5f + (0.5f * pick->saturation * arith_sin_f32(pick->hue * COLOR_TURN)),
         0.5f - (0.5f * pick->saturation * arith_cos_f32(pick->hue * COLOR_TURN)), pick->value},
        {light[2], 1.0f - light[1], light[0]},
        {light[2], 1.0f - light[0], light[1]},
        {light[0], 1.0f - light[1], light[2]}};
    const float *const own = marks[args->field % R2D_SKELETON_TINT_CHANNELS];
    return (R2dSkeletonColorMark){arith_clamp_f32(own[0], 0.0f, 1.0f), arith_clamp_f32(own[1], 0.0f, 1.0f),
                                  arith_clamp_f32(own[2], 0.0f, 1.0f)};
}

void r2d_skeleton_color_digits(const R2dSkeletonColorCfg *args)
{
    VerbaLinea line = mmgr_line_over(args->text_out, R2D_SKELETON_FIELD_BYTES);
    mmgr_line_hex(&line, args->color, args->count);
    (void)mmgr_line_finish(&line);
}

unsigned int r2d_skeleton_color_typed(const R2dSkeletonColorCfg *args)
{
    const int alphas = args->length == COLOR_DIGITS;
    if (!alphas && (args->length != COLOR_DIGITS_PLAIN))
    {
        return 0u;
    }
    // the length is 6 or 8
    const StatementWord word = {.text = args->text, .length = (unsigned int)args->length};
    double number = 0.0;
    if (statement_color(word, word.length, &number) != REDDO2D_READ)
    {
        return 0u;
    }
    // eight hex digits fit an unsigned int
    const unsigned int color = (unsigned int)number;
    *args->color_out = alphas ? color : ((color << 8u) | args->pick.alpha);
    return word.length;
}
