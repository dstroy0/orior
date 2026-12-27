// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// blend_mode_test.c: the check of the mix of two colors by a blend mode. A mix of two colors of bytes gives the numbers
// of the formulas of the W3C and of Aseprite, in bytes. The three modes of Aseprite stay from 0 to 1, and a divide by 0
// has a value. The modes from hue to luminosity keep the light that they take. A number past the last mode mixes as
// normal does
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/reddo/reddo2d/blend_mode.h"
#include "../../../ui/cli/cli_check.h"

// a mix of two colors in bytes, and what it gives
typedef struct
{
    unsigned int mode;
    unsigned int under[3];
    unsigned int over[3];
    unsigned int made[3];
    const char *what;
} CheckMix;

static const CheckMix s_mixes[] = {
    {REDDO2D_BLEND_NORMAL, {200u, 100u, 50u}, {100u, 200u, 100u}, {100u, 200u, 100u}, "normal gives the source"},
    {REDDO2D_BLEND_MULTIPLY, {200u, 100u, 50u}, {100u, 200u, 100u}, {78u, 78u, 20u}, "multiply gives the product"},
    {REDDO2D_BLEND_SCREEN,
     {200u, 100u, 50u},
     {100u, 200u, 100u},
     {222u, 222u, 130u},
     "screen gives the sum less the product"},
    {REDDO2D_BLEND_DIFFERENCE, {200u, 100u, 50u}, {100u, 200u, 100u}, {100u, 100u, 50u}, "difference is not below 0"},
    {REDDO2D_BLEND_ADDITION, {200u, 100u, 0u}, {100u, 100u, 7u}, {255u, 200u, 7u}, "addition stops at 1"},
    {REDDO2D_BLEND_SUBTRACT, {200u, 100u, 7u}, {100u, 200u, 0u}, {100u, 0u, 7u}, "subtract stops at 0"},
    {REDDO2D_BLEND_DIVIDE, {51u, 200u, 0u}, {102u, 100u, 0u}, {128u, 255u, 0u}, "divide stops at 1, and 0 stays 0"},
    {REDDO2D_BLEND_DIVIDE, {7u, 0u, 9u}, {0u, 9u, 9u}, {255u, 0u, 255u}, "a divide by 0 gives 1"},
    {REDDO2D_BLEND_COLOR, {90u, 90u, 90u}, {80u, 80u, 80u}, {90u, 90u, 90u}, "color keeps the light of the backdrop"},
    {REDDO2D_BLEND_LUMINOSITY,
     {90u, 90u, 90u},
     {80u, 80u, 80u},
     {80u, 80u, 80u},
     "luminosity takes the light of the source"},
    {REDDO2D_BLEND_MODES,
     {200u, 100u, 50u},
     {100u, 200u, 100u},
     {100u, 200u, 100u},
     "a number past the modes mixes as normal"},
};

// the mix of one channel of the mode `mode`
static float channel_mixed(unsigned int mode, float under, float over)
{
    const float below[3] = {under, under, under};
    const float above[3] = {over, over, over};
    float made[3] = {-1.0f, -1.0f, -1.0f};
    EMBED_CALL(reddo2d_blend.mixed, Reddo2dBlendCfg, .mode = mode, .under = below, .over = above, .made = made);
    return made[1];
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    // the mixes are a few rows, and so their count fits an unsigned int
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(s_mixes) / EMBED_SIZEOF(s_mixes[0])); at += 1u)
    {
        const CheckMix *const mix = &s_mixes[at];
        float under[3];
        float over[3];
        float made[3] = {-1.0f, -1.0f, -1.0f};
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            under[channel] = (float)mix->under[channel] / 255.0f;
            over[channel] = (float)mix->over[channel] / 255.0f;
        }
        EMBED_CALL(reddo2d_blend.mixed, Reddo2dBlendCfg, .mode = mix->mode, .under = under, .over = over, .made = made);
        int same = 1;
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            same = same && (arith_round_whole_f32(made[channel] * 255.0f) == (long long)mix->made[channel]);
        }
        cli_check(same, mix->what);
    }
    cli_check((channel_mixed(REDDO2D_BLEND_DIVIDE, 0.5f, 0.25f) == 1.0f) &&
                  (channel_mixed(REDDO2D_BLEND_DIVIDE, 0.25f, 0.5f) == 0.5f) &&
                  (channel_mixed(REDDO2D_BLEND_DIVIDE, 0.0f, 0.0f) == 0.0f),
              "divide gives 1, a half and 0");
    // the least and the most mix of each mode over a grid of colors
    unsigned int inside = 0u;
    for (unsigned int at = 0u; at < (REDDO2D_BLEND_MODES * 25u); at += 1u)
    {
        const float made = channel_mixed(at / 25u, (float)((at % 25u) / 5u) / 4.0f, (float)((at % 25u) % 5u) / 4.0f);
        inside += ((made >= -0.0001f) && (made <= 1.0001f)) ? 1u : 0u;
    }
    cli_check(inside == (REDDO2D_BLEND_MODES * 25u), "each mode gives a color from 0 to 1");
    return cli_on_check();
}
