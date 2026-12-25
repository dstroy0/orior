// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_color_test.c: the check of the colors of the pickers, with no editor
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_color.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// 1 where `text` is `other`
static int text_is(const char *text, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = text, .other = other, .cap = R2D_SKELETON_FIELD_BYTES) !=
           EMBED_FALSE;
}

// a picker at a full red, with half an alpha
static const R2dSkeletonColorPick s_red = {.hue = 0.0f, .saturation = 1.0f, .value = 1.0f, .alpha = 0x80u};

// the color 0xRRGGBB of `pick`
static unsigned int rgb(R2dSkeletonColorPick pick)
{
    return EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg, .pick = pick);
}

// `pick` with the number `number` in the field `field`
static R2dSkeletonColorPick numbered(R2dSkeletonColorPick pick, unsigned int field, float number)
{
    return EMBED_CALL(r2d_skeleton_color.numbered, R2dSkeletonColorCfg, .pick = pick, .field = field, .number = number);
}

// 1 where the text of the field `field` of the color `color` is `text`
static int texted(unsigned int color, unsigned int field, const char *text)
{
    char made[R2D_SKELETON_FIELD_BYTES];
    const R2dSkeletonColorPick pick =
        EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = s_red, .color = color >> 8u);
    EMBED_CALL(r2d_skeleton_color.texted, R2dSkeletonColorCfg, .pick = pick, .color = color, .field = field,
               .text_out = made);
    return text_is(made, text);
}

static void picks_checked(void)
{
    cli_check((rgb(s_red) == 0xff0000u) &&
                  (EMBED_CALL(r2d_skeleton_color.rgba, R2dSkeletonColorCfg, .pick = s_red) == 0xff000080u),
              "a full red has its bytes, and the alpha comes after them");
    int same = 1;
    for (unsigned int color = 0u; color < 0x1000000u; color += 0x00fedcu)
    {
        same =
            same &&
            (rgb(EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = s_red, .color = color)) == color);
    }
    cli_check(same, "a color that the picker takes comes back the same");
    const R2dSkeletonColorPick blue =
        EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = s_red, .color = 0x0000ffu);
    const R2dSkeletonColorPick gray =
        EMBED_CALL(r2d_skeleton_color.picked, R2dSkeletonColorCfg, .pick = blue, .color = 0x808080u);
    cli_check((gray.hue == blue.hue) && (gray.saturation == 0.0f) && (gray.alpha == 0x80u),
              "a gray keeps the hue, and the picker keeps its alpha");
    const float channels[4] = {-1.0f, 0.5f, 2.0f, 1.0f};
    cli_check(EMBED_CALL(r2d_skeleton_color.packed, R2dSkeletonColorCfg, .channels = channels, .count = 4u) ==
                  0x0080ffffu,
              "the channels stay between 0 and 1 in the bytes");
}

static void fields_checked(void)
{
    cli_check((rgb(numbered(s_red, R2D_SKELETON_TINT_GREEN, 1.0f)) == 0xffff00u) &&
                  (rgb(numbered(s_red, R2D_SKELETON_TINT_BLUE, 1.0f)) == 0xff00ffu) &&
                  (rgb(numbered(s_red, R2D_SKELETON_TINT_SATURATION, 0.0f)) == 0xffffffu),
              "a number in a field keeps the other numbers of its kind");
    const R2dSkeletonColorPick clear = numbered(s_red, R2D_SKELETON_TINT_ALPHA, 0.0f);
    cli_check((clear.alpha == 0u) && (rgb(clear) == 0xff0000u), "the alpha leaves the color");
    cli_check(texted(0x00ff0040u, R2D_SKELETON_TINT_HUE, "120") &&
                  texted(0x00ff0040u, R2D_SKELETON_TINT_GREEN, "255") &&
                  texted(0x00ff0040u, R2D_SKELETON_TINT_ALPHA, "64") &&
                  texted(0x00ff0040u, R2D_SKELETON_TINT_HEX, "00ff0040"),
              "each field has the text of its number, and the last one has the hex digits");
}

static void areas_checked(void)
{
    // the middle of the wheel is white, and its right side is the hue at a quarter of a turn
    cli_check((EMBED_CALL(r2d_skeleton_color.area, R2dSkeletonColorCfg, .field = R2D_SKELETON_TINT_BRIGHTNESS,
                          .x = 0.5f, .y = 0.5f, .number = 1.0f) == 0xffffffu) &&
                  (EMBED_CALL(r2d_skeleton_color.area, R2dSkeletonColorCfg, .field = R2D_SKELETON_TINT_BRIGHTNESS,
                              .x = 1.0f, .y = 0.5f, .number = 1.0f) == 0x80ff00u),
              "the area of the brightness is a wheel");
    cli_check(EMBED_CALL(r2d_skeleton_color.area, R2dSkeletonColorCfg, .field = R2D_SKELETON_TINT_RED, .x = 1.0f,
                         .y = 1.0f, .number = 0.0f) == 0x0000ffu,
              "the area of the red has the blue across it and the green up it");
    int same = 1;
    for (unsigned int channel = 0u; channel < R2D_SKELETON_TINT_CHANNELS; channel += 1u)
    {
        const R2dSkeletonColorPick pick = {.hue = 0.3f, .saturation = 0.6f, .value = 0.8f, .alpha = 9u};
        const unsigned int color = rgb(pick);
        // a byte fits a float
        const float light[3] = {(float)(color >> 16u) / 255.0f, (float)((color >> 8u) & 0xffu) / 255.0f,
                                (float)(color & 0xffu) / 255.0f};
        const R2dSkeletonColorMark mark = EMBED_CALL(r2d_skeleton_color.marked, R2dSkeletonColorCfg, .pick = pick,
                                                     .field = channel, .channels = light);
        const R2dSkeletonColorPick next = EMBED_CALL(r2d_skeleton_color.dragged, R2dSkeletonColorCfg, .pick = pick,
                                                     .field = channel, .x = mark.across, .y = mark.down);
        same = same && (rgb(next) == color) && (next.alpha == 9u);
    }
    cli_check(same, "a drag to the mark of a color gives that color for each channel");
}

// the color of the `length` digits at `text`, 0 where they are no color
static unsigned int typed(const char *text, unsigned long long length)
{
    const R2dSkeletonColorPick pick = {.alpha = 0x40u};
    unsigned int color = 0u;
    return (EMBED_CALL(r2d_skeleton_color.typed, R2dSkeletonColorCfg, .text = text, .length = length, .pick = pick,
                       .color_out = &color) == length)
               ? color
               : 0u;
}

static void texts_checked(void)
{
    cli_check(typed("ff8000", 6ULL) == 0xff800040u, "six digits keep the alpha");
    cli_check(typed("ff800010", 8ULL) == 0xff800010u, "eight digits give the alpha");
    cli_check((typed("ff80", 4ULL) == 0u) && (typed("ff80zz", 6ULL) == 0u), "a text that is no color gives none");
    char text[R2D_SKELETON_FIELD_BYTES];
    EMBED_CALL(r2d_skeleton_color.digits, R2dSkeletonColorCfg, .color = 0x0080ffu, .count = 6u, .text_out = text);
    cli_check(typed(text, 6ULL) == 0x0080ff40u, "the digits of a color give that color");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    picks_checked();
    fields_checked();
    areas_checked();
    texts_checked();
    return cli_on_check();
}
