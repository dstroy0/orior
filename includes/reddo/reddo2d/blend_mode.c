// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// blend_mode.c: the mix of two colors by a blend mode. The modes up to exclusion, and the three of Aseprite, mix each
// channel alone. The modes from hue to luminosity mix the light and the saturation of the two colors
#include "blend_mode.h"
#include "../../base/arith/arith.h"

// the light of a color, red, green and blue, as the compositing of the W3C weighs it
EMBED_INLINE float blend_light(const float *color)
{
    return (0.3f * color[0]) + (0.59f * color[1]) + (0.11f * color[2]);
}

// the color moved to the light `light`, with each channel brought back inside 0 to 1 round its light
static void blend_light_set(float *color, float light)
{
    const float step = light - blend_light(color);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        color[at] += step;
    }
    const float own = blend_light(color);
    const float least = arith_min_f32(arith_min_f32(color[0], color[1]), color[2]);
    const float most = arith_max_f32(arith_max_f32(color[0], color[1]), color[2]);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        color[at] = (least < 0.0f) ? (own + (((color[at] - own) * own) / (own - least))) : color[at];
        color[at] = (most > 1.0f) ? (own + (((color[at] - own) * (1.0f - own)) / (most - own))) : color[at];
    }
}

// the color with the saturation `saturation`: its least channel 0, its most `saturation`, and its middle in step
static void blend_saturation_set(float *color, float saturation)
{
    const float least = arith_min_f32(arith_min_f32(color[0], color[1]), color[2]);
    const float most = arith_max_f32(arith_max_f32(color[0], color[1]), color[2]);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        color[at] = (most > least) ? (((color[at] - least) * saturation) / (most - least)) : 0.0f;
    }
}

// the saturation of a color: its most channel less its least
EMBED_INLINE float blend_saturation(const float *color)
{
    return arith_max_f32(arith_max_f32(color[0], color[1]), color[2]) -
           arith_min_f32(arith_min_f32(color[0], color[1]), color[2]);
}

// the mix of one channel of a mode that mixes each channel alone, `under` the backdrop and `over` the source
static float blend_channel(unsigned int mode, float under, float over)
{
    const float doubled = 2.0f * over;
    const float hard = (over <= 0.5f) ? (under * doubled) : (under + (doubled - 1.0f) - (under * (doubled - 1.0f)));
    const float dark = (under <= 0.25f) ? ((((16.0f * under) - 12.0f) * under) + 4.0f) * under : arith_root_f32(under);
    switch (mode)
    {
    case REDDO2D_BLEND_MULTIPLY:
        return under * over;
    case REDDO2D_BLEND_SCREEN:
        return under + over - (under * over);
    case REDDO2D_BLEND_OVERLAY:
        return (under <= 0.5f) ? (over * 2.0f * under)
                               : (over + ((2.0f * under) - 1.0f) - (over * ((2.0f * under) - 1.0f)));
    case REDDO2D_BLEND_DARKEN:
        return arith_min_f32(under, over);
    case REDDO2D_BLEND_LIGHTEN:
        return arith_max_f32(under, over);
    case REDDO2D_BLEND_DODGE:
        return (under <= 0.0f) ? 0.0f : ((over >= 1.0f) ? 1.0f : arith_min_f32(1.0f, under / (1.0f - over)));
    case REDDO2D_BLEND_BURN:
        return (under >= 1.0f) ? 1.0f : ((over <= 0.0f) ? 0.0f : (1.0f - arith_min_f32(1.0f, (1.0f - under) / over)));
    case REDDO2D_BLEND_HARD:
        return hard;
    case REDDO2D_BLEND_SOFT:
        return (over <= 0.5f) ? (under - ((1.0f - doubled) * under * (1.0f - under)))
                              : (under + ((doubled - 1.0f) * (dark - under)));
    case REDDO2D_BLEND_DIFFERENCE:
        return (under > over) ? (under - over) : (over - under);
    case REDDO2D_BLEND_EXCLUSION:
        return under + over - (2.0f * under * over);
    case REDDO2D_BLEND_ADDITION:
        return arith_min_f32(under + over, 1.0f);
    case REDDO2D_BLEND_SUBTRACT:
        return arith_max_f32(under - over, 0.0f);
    case REDDO2D_BLEND_DIVIDE:
        return (under <= 0.0f) ? 0.0f : ((under >= over) ? 1.0f : (under / over));
    default:
        return over;
    }
}

void reddo2d_blend_mixed(const Reddo2dBlendCfg *args)
{
    const unsigned int mode = args->mode;
    const float *const under = args->under;
    const float *const over = args->over;
    float *const made = args->made;
    // the modes from hue to luminosity mix the three channels together
    const int whole = (mode >= REDDO2D_BLEND_HUE) && (mode <= REDDO2D_BLEND_LUMINOSITY);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        made[at] = whole ? over[at] : blend_channel(mode, under[at], over[at]);
    }
    if ((mode == REDDO2D_BLEND_HUE) || (mode == REDDO2D_BLEND_SATURATION))
    {
        made[0] = (mode == REDDO2D_BLEND_HUE) ? over[0] : under[0];
        made[1] = (mode == REDDO2D_BLEND_HUE) ? over[1] : under[1];
        made[2] = (mode == REDDO2D_BLEND_HUE) ? over[2] : under[2];
        blend_saturation_set(made, blend_saturation((mode == REDDO2D_BLEND_HUE) ? under : over));
    }
    if (mode == REDDO2D_BLEND_LUMINOSITY)
    {
        made[0] = under[0];
        made[1] = under[1];
        made[2] = under[2];
    }
    if (whole)
    {
        blend_light_set(made, blend_light((mode == REDDO2D_BLEND_LUMINOSITY) ? over : under));
    }
}
