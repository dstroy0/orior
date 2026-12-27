// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// palette_test.c: the palette's check. The dark scheme's colors are the stylesheet's under the glare cap. A token's
// name finds its color. A name that no token has finds the editor's text color. The light scheme keeps each color's
// contrast with the ground, and puts the tokens of a language on the helix of their concern
#include "../../../../../includes/base/arith/arith.h"
#include "../../../../../includes/window/palette.h"
#include "../../../../../ui/gui/src/wordmark.h"
#include "../cli/cli_check.h"

// the named color called `required`: whether one has the name and its color is `color`
static int named_is(const Palette *palette, const char *required, Color color)
{
    const unsigned int count = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char name[64];
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = palette, .at = at, .name = name,
                   .size = EMBED_SIZEOF(name));
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = required, .cap = EMBED_SIZEOF(name)}))
        {
            return EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = palette, .at = at) == color;
        }
    }
    return 0;
}

// whether every named color's name differs from every other's
static int named_differ(const Palette *palette)
{
    const unsigned int count = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = palette);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char name[64];
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = palette, .at = at, .name = name,
                   .size = EMBED_SIZEOF(name));
        for (unsigned int other = at + 1u; other < count; other += 1u)
        {
            char other_name[64];
            EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = palette, .at = other, .name = other_name,
                       .size = EMBED_SIZEOF(other_name));
            if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = other_name, .cap = EMBED_SIZEOF(name)}))
            {
                return 0;
            }
        }
    }
    return 1;
}

// The C plugin's tokens in the dark scheme, as its plugin.json gives them. Two tokens share a color twice
static const Color s_tokens_dark[] = {
    FORMATS_RGB(0x6eu, 0x6bu, 0x99u), FORMATS_RGB(0x9eu, 0x9bu, 0xc4u), FORMATS_RGB(0x9eu, 0xa3u, 0xb5u),
    FORMATS_RGB(0x7fu, 0xd8u, 0xe8u), FORMATS_RGB(0xf0u, 0xa0u, 0x7au), FORMATS_RGB(0x6fu, 0xdcu, 0xb4u),
    FORMATS_RGB(0x7fu, 0xd8u, 0xe8u), FORMATS_RGB(0xaeu, 0xd6u, 0x94u), FORMATS_RGB(0xa8u, 0xc8u, 0xffu),
    FORMATS_RGB(0xc9u, 0xb8u, 0xffu), FORMATS_RGB(0xf2u, 0xd4u, 0x8au), FORMATS_RGB(0xa4u, 0x8cu, 0xffu),
    FORMATS_RGB(0xf2u, 0xd4u, 0x8au), FORMATS_RGB(0xffu, 0xffu, 0xffu), FORMATS_RGB(0xf2u, 0x9bu, 0xb0u),
    FORMATS_RGB(0x9fu, 0xe3u, 0xc8u),
};
#define TOKENS_DARK (EMBED_SIZEOF(s_tokens_dark) / EMBED_SIZEOF(s_tokens_dark[0]))

// the contrast of `color` with `ground`, in tenths
static unsigned int contrast_with(Color color, Color ground)
{
    return EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = color, .back = ground,
                      .background_fill = ground);
}

// The C plugin's tokens put on the helix of the scheme of `own`, and checked. A token of more contrast with the dark
// ground has as much contrast with the ground of `own` at the least. Two tokens of one color share a rung, and two
// tokens of two colors get two rungs. Whether each holds goes in `kept`, in that order. The least and the most
// contrast of a token with that ground go in `bounds`
static void scheme_helix_checked(PaletteOwn *own, Color dark_ground, int *kept, unsigned int *bounds)
{
    EMBED_CALL(window_palette_own.tokens_clear, PaletteOwnCfg, .own = own);
    for (unsigned int at = 0u; at < TOKENS_DARK; at += 1u)
    {
        EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = own, .name = "token",
                   .color = s_tokens_dark[at]);
    }
    EMBED_CALL(window_palette_own.tokens_place, PaletteOwnCfg, .own = own);
    const Color ground = own->colors.background_fill;
    int ladder = 1;
    int shared = 1;
    int spread = 1;
    bounds[0] = 210u;
    bounds[1] = 0u;
    for (unsigned int at = 0u; at < TOKENS_DARK; at += 1u)
    {
        const unsigned int placed = contrast_with(own->token[at].color, ground);
        bounds[0] = (placed < bounds[0]) ? placed : bounds[0];
        bounds[1] = (placed > bounds[1]) ? placed : bounds[1];
        for (unsigned int other = 0u; other < TOKENS_DARK; other += 1u)
        {
            const unsigned int dark_one = contrast_with(s_tokens_dark[at], dark_ground);
            const unsigned int dark_other = contrast_with(s_tokens_dark[other], dark_ground);
            const Color one = own->token[at].color;
            const Color two = own->token[other].color;
            ladder = ladder && ((dark_one <= dark_other) || (contrast_with(one, ground) >= contrast_with(two, ground)));
            shared = shared && ((s_tokens_dark[at] != s_tokens_dark[other]) || (one == two));
            spread = spread && ((s_tokens_dark[at] == s_tokens_dark[other]) || (one != two));
        }
    }
    kept[0] = ladder;
    kept[1] = shared;
    kept[2] = spread;
}

// the linear light of the sRGB byte `byte`, in doubles, by the transfer of sRGB
static double reference_linear_byte(unsigned int byte)
{
    const double encoded = (double)byte / 255.0;
    return (encoded <= 0.04045) ? (encoded / 12.92) : arith_pow((encoded + 0.055) / 1.055, 2.4);
}

// the cube root of `value`, 0 or more, in doubles
static double reference_cube_root(double value)
{
    return (value > 0.0) ? arith_pow(value, 1.0 / 3.0) : 0.0;
}

// The luminance of `color` with its lift by CIECAM97C at a hue factor of 1, in doubles. The XYZ of the color comes from
// the sRGB matrix to four decimals, and each white is the sum of a row. CIELAB takes the cube root of each ratio. The
// lift in units of depth is (1 - fy) C* / 300, as ColorCheck.lean states it. Without the lift, the answer is the
// luminance
static double reference_lifted(Color color, int lifted)
{
    const double red = reference_linear_byte(RED_OF(color));
    const double green = reference_linear_byte(GREEN_OF(color));
    const double blue = reference_linear_byte(BLUE_OF(color));
    const double root_x = reference_cube_root(((0.4124 * red) + (0.3576 * green) + (0.1805 * blue)) / 0.9505);
    const double root_y = reference_cube_root((0.2126 * red) + (0.7152 * green) + (0.0722 * blue));
    const double root_z = reference_cube_root(((0.0193 * red) + (0.1192 * green) + (0.9505 * blue)) / 1.089);
    const double green_red = 500.0 * (root_x - root_y);
    const double yellow_blue = 200.0 * (root_y - root_z);
    const double chroma = arith_pow((green_red * green_red) + (yellow_blue * yellow_blue), 0.5);
    const double depth = root_y + (lifted ? ((1.0 - root_y) * chroma / 300.0) : 0.0);
    return depth * depth * depth;
}

// Whether each token of `own` has its luminance with its lift under the ceiling of its scheme. In the dark scheme the
// ceiling is the glare cap, a contrast of 14 with the ground. In the light scheme it is the comfort threshold, a
// contrast of 3 with the ground. The ceiling of palette.c is a depth to the nearest 2^-16, and the light ground is a
// byte. Thus the bound has a margin of PALETTE_LIFT_MARGIN of a contrast
#define PALETTE_LIFT_MARGIN 0.01
static int lift_bounded(const PaletteOwn *own, int light)
{
    const double ground = reference_lifted(own->colors.background_fill, 0) + 0.05;
    int bounded = 1;
    for (unsigned int at = 0u; at < TOKENS_DARK; at += 1u)
    {
        const double lifted = reference_lifted(own->token[at].color, 1) + 0.05;
        bounded = bounded && (light ? ((ground / lifted) >= (3.0 - PALETTE_LIFT_MARGIN))
                                    : ((lifted / ground) <= (14.0 + PALETTE_LIFT_MARGIN)));
    }
    return bounded;
}

// The colors that the exact search of the shell gives these tokens, in the dark scheme and in the light one
static const Color s_tokens_placed_dark[] = {
    FORMATS_RGB(0x48u, 0x7bu, 0x58u), FORMATS_RGB(0x9du, 0x7au, 0x53u), FORMATS_RGB(0x68u, 0x90u, 0x95u),
    FORMATS_RGB(0xdeu, 0xc5u, 0x86u), FORMATS_RGB(0xe5u, 0x60u, 0xb7u), FORMATS_RGB(0x5eu, 0xc7u, 0xabu),
    FORMATS_RGB(0xdeu, 0xc5u, 0x86u), FORMATS_RGB(0xd3u, 0xb1u, 0xebu), FORMATS_RGB(0xe3u, 0x9au, 0x86u),
    FORMATS_RGB(0x7cu, 0xa5u, 0xe2u), FORMATS_RGB(0xecu, 0xd3u, 0xd9u), FORMATS_RGB(0x84u, 0x5bu, 0xf3u),
    FORMATS_RGB(0xecu, 0xd3u, 0xd9u), FORMATS_RGB(0xe2u, 0xe2u, 0xe2u), FORMATS_RGB(0x8eu, 0xa3u, 0x4eu),
    FORMATS_RGB(0xa8u, 0xd7u, 0xecu),
};
static const Color s_tokens_placed_light[] = {
    FORMATS_RGB(0x7eu, 0x7du, 0x9cu), FORMATS_RGB(0xa3u, 0x65u, 0x6cu), FORMATS_RGB(0x55u, 0x76u, 0x89u),
    FORMATS_RGB(0x84u, 0x35u, 0x5cu), FORMATS_RGB(0x79u, 0x6du, 0x35u), FORMATS_RGB(0x30u, 0x50u, 0xc0u),
    FORMATS_RGB(0x84u, 0x35u, 0x5cu), FORMATS_RGB(0x45u, 0x5cu, 0x2bu), FORMATS_RGB(0x8au, 0x50u, 0x35u),
    FORMATS_RGB(0x37u, 0x6cu, 0x64u), FORMATS_RGB(0x59u, 0x44u, 0x24u), FORMATS_RGB(0x5eu, 0x84u, 0x65u),
    FORMATS_RGB(0x59u, 0x44u, 0x24u), FORMATS_RGB(0x4au, 0x3du, 0x63u), FORMATS_RGB(0x8cu, 0x50u, 0x9bu),
    FORMATS_RGB(0x2eu, 0x51u, 0x5au),
};

// whether the tokens of `own` have the colors `placed`, each to the byte
static int placed_as(const PaletteOwn *own, const Color *placed)
{
    int same = own->colors.token_count == TOKENS_DARK;
    for (unsigned int at = 0u; same && (at < TOKENS_DARK); at += 1u)
    {
        same = (own->token[at].color & 0x00ffffffu) == (placed[at] & 0x00ffffffu);
    }
    return same;
}

// The helix of a concern (theory/luminance_ceiling/LuminanceCeiling/Helix.lean) in each scheme. In the light scheme the
// strongest rung has the contrast of the least for text. No rung of it passes the comfort threshold, a contrast of 3
// with the ground. In the dark scheme the strongest rung is at the glare cap, a contrast of 14 with the ground. No rung
// is past it, and no rung is under a contrast of 3
static void helix_checked(const Palette *dark, PaletteOwn *light)
{
    unsigned int bounds[2];
    int kept[3];
    scheme_helix_checked(light, dark->background_fill, kept, bounds);
    cli_check(kept[0], "the light scheme keeps the ladder of the tokens' contrast with the ground");
    cli_check(kept[1], "the light scheme gives two tokens of one color one rung");
    cli_check(kept[2], "the light scheme gives two tokens of two colors two rungs");
    cli_check(contrast_with(light->token[13].color, light->colors.background_fill) >= PALETTE_CONTRAST_MIN,
              "the light scheme's strongest rung has the contrast of the least for text");
    cli_check(bounds[0] >= 30u, "no rung of the light scheme passes the comfort threshold, a contrast of 3");
    cli_check(lift_bounded(light, 1), "no rung of the light scheme with its lift passes the comfort threshold");
    cli_check(placed_as(light, s_tokens_placed_light),
              "each token has the color of the exact search in the light scheme");
    static PaletteOwn dark_own;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &dark_own, .scheme = SCHEME_DARK);
    scheme_helix_checked(&dark_own, dark->background_fill, kept, bounds);
    cli_check(kept[0], "the dark scheme keeps the ladder of the tokens' contrast with the ground");
    cli_check(kept[1], "the dark scheme gives two tokens of one color one rung");
    cli_check(kept[2], "the dark scheme gives two tokens of two colors two rungs");
    const unsigned int strongest = contrast_with(dark_own.token[13].color, dark->background_fill);
    cli_check((strongest >= 138u) && (strongest <= 140u), "the dark scheme's strongest rung is at the glare cap of 14");
    cli_check(bounds[1] <= 140u, "no rung of the dark scheme is past the glare cap, a contrast of 14");
    cli_check(bounds[0] >= 30u, "no rung of the dark scheme is under a contrast of 3");
    cli_check(lift_bounded(&dark_own, 0), "no rung of the dark scheme with its lift is past the glare cap of 14");
    cli_check(placed_as(&dark_own, s_tokens_placed_dark),
              "each token has the color of the exact search in the dark scheme");
}

// The linear red, green and blue of the OKLab color `lightness`, `across`, `down` into `linear`, in doubles. The
// matrices are those of OKLab's own definition
static void reference_linear(double lightness, double across, double down, double *linear)
{
    const double long_root = lightness + (0.3963377774 * across) + (0.2158037573 * down);
    const double middle_root = lightness - (0.1055613458 * across) - (0.0638541728 * down);
    const double short_root = lightness - (0.0894841775 * across) - (1.2914855480 * down);
    const double cone_long = long_root * long_root * long_root;
    const double cone_middle = middle_root * middle_root * middle_root;
    const double cone_short = short_root * short_root * short_root;
    linear[0] = (4.0767416621 * cone_long) - (3.3077115913 * cone_middle) + (0.2309699292 * cone_short);
    linear[1] = (-1.2684380046 * cone_long) + (2.6097574011 * cone_middle) - (0.3413193965 * cone_short);
    linear[2] = (-0.0041960863 * cone_long) - (0.7034186147 * cone_middle) + (1.7076147010 * cone_short);
}

// the OKLab of the linear red, green and blue `linear` into `lab`, in doubles, by the matrices of OKLab's definition
static void reference_lab(const double *linear, double *lab)
{
    const double third = 1.0 / 3.0;
    const double long_root =
        arith_pow((0.4122214708 * linear[0]) + (0.5363325363 * linear[1]) + (0.0514459929 * linear[2]), third);
    const double middle_root =
        arith_pow((0.2119034982 * linear[0]) + (0.6806995451 * linear[1]) + (0.1073969566 * linear[2]), third);
    const double short_root =
        arith_pow((0.0883024619 * linear[0]) + (0.2817188376 * linear[1]) + (0.6299787005 * linear[2]), third);
    lab[0] = (0.2104542553 * long_root) + (0.7936177850 * middle_root) - (0.0040720468 * short_root);
    lab[1] = (1.9779984951 * long_root) - (2.4285922050 * middle_root) + (0.4505937099 * short_root);
    lab[2] = (0.0259040371 * long_root) + (0.7827717662 * middle_root) - (0.8086757660 * short_root);
}

// whether sRGB holds the chroma `chroma` at `lightness` and the hue whose cosine and sine are `across` and `down`, with
// no margin
static int reference_held(double lightness, double chroma, double across, double down)
{
    double linear[3];
    reference_linear(lightness, chroma * across, chroma * down, linear);
    return (linear[0] >= 0.0) && (linear[0] <= 1.0) && (linear[1] >= 0.0) && (linear[1] <= 1.0) && (linear[2] >= 0.0) &&
           (linear[2] <= 1.0);
}

// The reach of the reference at one ray, or -1 where the ray leaves sRGB and comes back. A scan of REACH_SCAN steps
// out to 0.5 finds the first chroma that sRGB does not hold, and checks that it holds none past it. A binary search of
// 50 steps between the last step in sRGB and the first step out finds the edge
#define REACH_SCAN 4096u
static double reference_reach(double lightness, double across, double down)
{
    unsigned int out = 0u;
    int back = 0;
    for (unsigned int step = 1u; step <= REACH_SCAN; step += 1u)
    {
        const int held = reference_held(lightness, (0.5 * step) / REACH_SCAN, across, down);
        out = ((out == 0u) && !held) ? step : out;
        back = back || ((out != 0u) && held);
    }
    double low = (out == 0u) ? 0.5 : ((0.5 * (out - 1u)) / REACH_SCAN);
    double high = (out == 0u) ? 0.5 : ((0.5 * out) / REACH_SCAN);
    for (unsigned int step = 0u; step < 50u; step += 1u)
    {
        const double middle = (low + high) * 0.5;
        const int held = reference_held(lightness, middle, across, down);
        low = held ? middle : low;
        high = held ? high : middle;
    }
    return back ? -1.0 : low;
}

// The reach, window_palette_reach, against the reference over 31 depths and 256 hues. Each ray of sRGB is one span from
// gray out to its edge, and thus a binary search finds the edge. No edge is past the bound of the search. The reach is
// within REACH_ERROR of the edge.
//
// Five corners of the cube end the span of their own ray, and the reach there is the corner's chroma. Blue does not.
// The edge of its hue from black to blue turns back over the lightness of blue. Thus the ray from gray leaves sRGB at
// 0.266 and meets it again at blue alone, at 0.313.
//
// The ray of blue leaves at a slant, and a channel moves little for a step of chroma there. Thus the margin of a
// float, REACH_MARGIN of the largest channel, holds a chroma up to REACH_GRAZE past the edge. The reach at each corner
// holds each channel within that margin
#define REACH_ERROR 0.0001
#define REACH_GRAZE 0.0002
#define REACH_MARGIN 0.0000102
static void reach_checked(void)
{
    int spans = 1;
    int bounded = 1;
    double most_error = 0.0;
    for (unsigned int depth = 1u; depth < 32u; depth += 1u)
    {
        for (unsigned int turn = 0u; turn < 256u; turn += 1u)
        {
            const double lightness = depth / 32.0;
            const double hue = (6.283185307179586 * turn) / 256.0;
            const double edge = reference_reach(lightness, arith_cos(hue), arith_sin(hue));
            const double found = (double)window_palette_reach((float)lightness, (float)hue);
            const double error = (found > edge) ? (found - edge) : (edge - found);
            spans = spans && (edge >= 0.0);
            bounded = bounded && (edge < 0.5);
            most_error = (error > most_error) ? error : most_error;
        }
    }
    cli_check(spans, "each ray of sRGB at a depth and a hue is one span from gray out to its edge");
    cli_check(bounded, "no edge of sRGB is past 0.5, the bound of the search");
    cli_check(most_error <= REACH_ERROR, "the reach is within 0.0001 of the edge at each depth and hue");
    const double corner[6][3] = {{1.0, 0.0, 0.0}, {1.0, 1.0, 0.0}, {0.0, 1.0, 0.0},
                                 {0.0, 1.0, 1.0}, {0.0, 0.0, 1.0}, {1.0, 0.0, 1.0}};
    int ends = 1;
    int five = 1;
    int blue = 0;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        double lab[3];
        reference_lab(corner[at], lab);
        const double chroma = arith_hypot(lab[1], lab[2]);
        const double hue = arith_atan2(lab[2], lab[1]);
        const double edge = reference_reach(lab[0], arith_cos(hue), arith_sin(hue));
        const double found = (double)window_palette_reach((float)lab[0], (float)hue);
        double linear[3];
        reference_linear(lab[0], found * arith_cos(hue), found * arith_sin(hue), linear);
        const double largest = arith_max(arith_max(arith_abs(linear[0]), arith_abs(linear[1])), arith_abs(linear[2]));
        const double margin = REACH_MARGIN * largest;
        const double apart = (chroma > edge) ? (chroma - edge) : (edge - chroma);
        ends = ends && (found <= edge + REACH_GRAZE);
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            ends = ends && (linear[channel] >= -margin) && (linear[channel] <= 1.0 + margin);
        }
        five = five && ((at == 4u) || (apart <= REACH_ERROR));
        blue = blue || ((at == 4u) && (chroma - edge > 0.04) && (edge > 0.26) && (edge < 0.27));
    }
    cli_check(ends, "at each corner's lightness and hue, the reach holds each channel within the margin of a float");
    cli_check(five, "red, yellow, green, cyan and magenta each end the span of their own ray");
    cli_check(blue, "the ray of blue leaves sRGB at 0.266, short of blue's chroma of 0.313");
}

// The light scheme. A color on no helix keeps its hue and its contrast with the ground, on the other side of the
// ground. A gray keeps no chroma, and the colors of light and shade stay. The text of the light scheme has the contrast
// with its ground that the dark scheme has
static void light_scheme_checked(const Palette *dark)
{
    cli_check(window_palette_light(FORMATS_RGB(0u, 0u, 0u)) == FORMATS_RGB(0xffu, 0xffu, 0xffu),
              "black turns to white");
    const Color ink = window_palette_light(FORMATS_RGB(0xffu, 0xffu, 0xffu));
    cli_check((RED_OF(ink) < 0x20u) && (GREEN_OF(ink) < 0x20u) && (BLUE_OF(ink) < 0x20u),
              "and white to the darkest ink");
    const Color ground = window_palette_light(dark->background_fill);
    cli_check((RED_OF(ground) > 0xe8u) && (GREEN_OF(ground) > 0xe8u) && (BLUE_OF(ground) > 0xe8u),
              "the dark ground turns to a ground near white");
    const Color grey = window_palette_light(FORMATS_RGB(0x40u, 0x40u, 0x40u));
    cli_check((RED_OF(grey) == GREEN_OF(grey)) && (GREEN_OF(grey) == BLUE_OF(grey)) && (RED_OF(grey) > 0x80u),
              "a dark grey turns to a light grey, with no hue");
    cli_check(ALPHA_OF(window_palette_light(RGBA(0x10u, 0x20u, 0x30u, 0x33u))) == 0x33u, "the alpha stays");
    const Color signal = window_palette_light(dark->signal);
    cli_check((GREEN_OF(signal) > RED_OF(signal)) && (GREEN_OF(signal) < GREEN_OF(dark->signal)),
              "the accent stays green and goes darker");
    static PaletteOwn light;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &light, .scheme = SCHEME_LIGHT);
    cli_check(light.colors.background_fill == window_palette_light(dark->background_fill),
              "the light scheme's ground is the dark ground turned");
    cli_check((light.colors.lifted == dark->lifted) && (light.colors.bead_shadow == dark->bead_shadow) &&
                  (light.colors.fuse_fire == dark->fuse_fire) && (light.colors.grain == dark->grain),
              "the shade, the fuse and the grain stay");
    cli_check(EMBED_CALL(palette_scheme.color, PaletteCfg, .scheme = SCHEME_LIGHT, .at = 0u) ==
                  light.colors.background_fill,
              "a named color of the light scheme is the own palette's");
    const unsigned int contrast =
        EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = light.colors.text,
                   .back = light.colors.background_fill, .background_fill = light.colors.background_fill);
    cli_check(contrast >= PALETTE_CONTRAST_MIN, "the light scheme's text is over the least on its ground");
    helix_checked(dark, &light);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    EMBED_CALL(wordmark_still_table.colors, WordmarkStillCfg);
    const Palette *const dark = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    cli_check(dark->background_fill == FORMATS_RGB(0x13u, 0x13u, 0x31u), "the dark ground is the stylesheet's --bg");
    cli_check(dark->text == FORMATS_RGB(0xdfu, 0xdfu, 0xf0u),
              "the dark text is --fg on the rung of 89, under the glare cap");
    cli_check(dark->text_color == FORMATS_RGB(0x1du, 0x18u, 0x50u), "the dark ink is the stylesheet's --ink");
    cli_check(dark->number == FORMATS_RGB(0x5eu, 0x5bu, 0x8au), "the line numbers are the stylesheet's --ed-num");
    // A palette that the window can change. Its colors are the scheme's until the reader changes them. The stylesheet's
    // name finds each named color, and the ink's tint and the editor's ground take their opacities
    static PaletteOwn own;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &own, .scheme = SCHEME_DARK);
    cli_check(
        (own.colors.glass == dark->glass) && (own.colors.token == own.token) && (own.colors.token_count == 0u),
        "a palette of its own starts as the scheme's, with no tokens: those come from the displayed language's plugin");
    EMBED_CALL(palette_own_bar_percent.opacity_layout, PaletteOwnBarPercentCfg, .own = &own, .bar_percent = 30u,
               .editor_percent = 80u);
    cli_check((own.colors.glass == dark->glass) && (own.colors.editor_background == dark->editor_background),
              "the opacities the scheme is at position the colors the scheme gives");
    EMBED_CALL(palette_own_bar_percent.opacity_layout, PaletteOwnBarPercentCfg, .own = &own, .bar_percent = 50u,
               .editor_percent = 100u);
    cli_check((ALPHA_OF(own.colors.glass) == 128u) && (ALPHA_OF(own.colors.editor_background) == 255u),
              "other opacities position the alpha");
    cli_check((own.colors.glass & 0x00ffffffu) == (dark->text_color & 0x00ffffffu), "and leave the color");
    char name[32];
    EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = &own.colors, .at = 0u, .name = name,
               .size = EMBED_SIZEOF(name));
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "window.background", .cap = EMBED_SIZEOF(name)}) &&
                  (EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = &own.colors, .at = 0u) ==
                   dark->background_fill),
              "the first color named is the window's background");
    // each color goes by the name of what it colors
    cli_check(named_differ(dark), "no two colors share a name");
    cli_check(named_is(dark, "lattice.background", dark->deep), "what the lattice is drawn on");
    cli_check(named_is(dark, "widget.background", dark->surface) &&
                  named_is(dark, "widget.border", dark->widget_line) && named_is(dark, "widget.shadow", dark->lifted),
              "a widget's ground, line and shadow");
    cli_check(named_is(dark, "input.background", dark->well), "an input's ground");
    cli_check(named_is(dark, "text.primary", dark->text) && named_is(dark, "text.secondary", dark->text_2) &&
                  named_is(dark, "text.tertiary", dark->text_3),
              "the text at its three strengths");
    cli_check(named_is(dark, "divider", dark->line) && named_is(dark, "accent", dark->signal),
              "the hairline and the accent");
    cli_check(named_is(dark, "link.foreground", dark->link) && named_is(dark, "hover.foreground", dark->hover) &&
                  named_is(dark, "failure.foreground", dark->fail),
              "the link, what the pointer lights and a failure");
    cli_check(named_is(dark, "glass.tint", dark->text_color), "the tint of the panes");
    cli_check(named_is(dark, "titleBar.foreground", dark->top_menu_text) &&
                  named_is(dark, "menubar.foreground", dark->top_menu_title),
              "the bar's text and its menu titles");
    cli_check(named_is(dark, "toolbar.hoverBackground", dark->top_menu_title_hover) &&
                  named_is(dark, "toolbar.hoverForeground", dark->top_menu_bright),
              "a pointed title or tool");
    cli_check(named_is(dark, "breadcrumb.separator", dark->top_menu_path) &&
                  named_is(dark, "statusBar.foreground", dark->status_text),
              "the status bar's text and the marks between its crumbs");
    cli_check(named_is(dark, "wordmark.foreground", dark->program[WORDMARK_COLOR_NAME]) &&
                  named_is(dark, "wordmark.eye", dark->program[WORDMARK_COLOR_EYE]),
              "the large name and the eye");
    cli_check(named_is(dark, "editor.background", dark->editor_background) &&
                  named_is(dark, "editor.foreground", dark->editor_text),
              "the editor's ground and text");
    cli_check(named_is(dark, "editor.lineNumber", dark->number) &&
                  named_is(dark, "editor.lineHighlight", dark->current),
              "the line numbers and the current line");
    cli_check(named_is(dark, "editor.selection", dark->selection) &&
                  named_is(dark, "editor.inactiveSelection", dark->selection_idle),
              "the selection, with the keys and without them");
    cli_check(named_is(dark, "editor.cursor", dark->caret) && named_is(dark, "editor.indentGuide", dark->guide) &&
                  named_is(dark, "editor.foldBackground", dark->same),
              "the cursor, the indent guide and a closed fold's mark");
    cli_check(named_is(dark, "editor.findMatch", dark->match_on) &&
                  named_is(dark, "editor.findMatchHighlight", dark->match),
              "the current match and the others");
    cli_check(named_is(dark, "minimap.selection", dark->map_selection) &&
                  named_is(dark, "minimap.findMatch", dark->map_match) &&
                  named_is(dark, "minimap.slider", dark->map_slider) &&
                  named_is(dark, "minimap.sliderActive", dark->map_slider_on),
              "the minimap's");
    cli_check(named_is(dark, "diagnostic.error", dark->error) && named_is(dark, "diagnostic.warning", dark->warning) &&
                  named_is(dark, "diagnostic.information", dark->note),
              "a diagnostic's severities");
    cli_check(named_is(dark, "tab.activeBackground", dark->tab_background), "the displayed tab's ground");
    cli_check(named_is(dark, "button.background", dark->button) && named_is(dark, "button.border", dark->button_line),
              "a button's glass and its lip");
    cli_check(named_is(dark, "fuse.ash", dark->fuse_ash) && named_is(dark, "fuse.burn", dark->fuse_burn) &&
                  named_is(dark, "fuse.fire", dark->fuse_fire),
              "the busy circle's fuse");
    cli_check(named_is(dark, "lattice.inPlace", dark->lattice[0]) &&
                  named_is(dark, "lattice.moving", dark->lattice[1]) &&
                  named_is(dark, "lattice.displaced", dark->lattice[2]),
              "a lattice point in place and moved");
    cli_check(named_is(dark, "fileIcon.red", dark->mark[0]) && named_is(dark, "fileIcon.green", dark->mark[1]) &&
                  named_is(dark, "fileIcon.yellow", dark->mark[2]) && named_is(dark, "fileIcon.blue", dark->mark[3]) &&
                  named_is(dark, "fileIcon.violet", dark->mark[4]) && named_is(dark, "fileIcon.cyan", dark->mark[5]) &&
                  named_is(dark, "fileIcon.white", dark->mark[6]) && named_is(dark, "fileIcon.gray", dark->mark[7]),
              "a file's icon, each by its hue");
    // a language plugin's tokens added, each by the name its grammar gives it, and counted among the named colors
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &own, .name = "keyword",
               .color = FORMATS_RGB(0xa4u, 0x8cu, 0xffu));
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &own, .name = "comment",
               .color = FORMATS_RGB(0x6eu, 0x6bu, 0x99u));
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &own, .name = "operator.memory",
               .color = FORMATS_RGB(0xf2u, 0x9bu, 0xb0u));
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &own, .name = "",
               .color = FORMATS_RGB(1u, 1u, 1u));
    cli_check(own.colors.token_count == 3u, "three tokens are, an empty name left out");
    const unsigned int named = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = &own.colors);
    cli_check(named > own.colors.token_count, "the named colors count the tokens among them");
    EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = &own.colors, .at = named - own.colors.token_count,
               .name = name, .size = EMBED_SIZEOF(name));
    cli_check((name[0] == 't') && (name[5] == '.') &&
                  (EMBED_CALL(window_palette_at.name_color, PaletteAtCfg, .palette = &own.colors,
                              .at = named - own.colors.token_count) == own.token[0].color),
              "a token goes by the name its grammar gives it");
    EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &own, .at = 0u, .color = FORMATS_RGB(1u, 2u, 3u));
    cli_check(own.colors.background_fill == FORMATS_RGB(1u, 2u, 3u), "a color named is set");
    EMBED_CALL(window_palette_own.name_set, PaletteOwnCfg, .own = &own, .at = named - 1u,
               .color = FORMATS_RGB(4u, 5u, 6u));
    cli_check(own.token[own.colors.token_count - 1u].color == FORMATS_RGB(4u, 5u, 6u), "and a token");
    cli_check(dark->background_fill == FORMATS_RGB(0x13u, 0x13u, 0x31u), "and the scheme's own is");
    // a value as text and read back
    char value[16];
    EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .color = FORMATS_RGB(0x12u, 0xa4u, 0xefu),
               .text = value, .size = EMBED_SIZEOF(value));
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "#12a4ef", .cap = EMBED_SIZEOF(value)}),
              "an opaque color is written in six digits");
    EMBED_CALL(palette_size_color.value_text, PaletteSizeColorCfg, .color = RGBA(0x12u, 0xa4u, 0xefu, 0x33u),
               .text = value, .size = EMBED_SIZEOF(value));
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "#12a4ef33", .cap = EMBED_SIZEOF(value)}),
              "a translucent one in eight");
    Color read_color = 0u;
    cli_check(EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = "#12A4ef", .length = 7ULL,
                         .current = RGBA(0u, 0u, 0u, 0x40u), .color_pointer = &read_color) &&
                  (read_color == RGBA(0x12u, 0xa4u, 0xefu, 0x40u)),
              "six digits are read under the alpha retained");
    cli_check(EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = "12a4ef33", .length = 8ULL,
                         .current = 0u, .color_pointer = &read_color) &&
                  (read_color == RGBA(0x12u, 0xa4u, 0xefu, 0x33u)),
              "eight with their own, with or without the mark");
    cli_check(!EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = "#12a4e", .length = 6ULL, .current = 0u,
                          .color_pointer = &read_color) &&
                  !EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = "#12a4eg", .length = 7ULL,
                              .current = 0u, .color_pointer = &read_color) &&
                  !EMBED_CALL(palette_text.value_read, PaletteTextCfg, .text_read = "", .length = 0ULL, .current = 0u,
                              .color_pointer = &read_color),
              "and what is no color is refused");
    // contrast in whole tenths of a ratio, rounded down, as WCAG 2 measures it
    const Color white = FORMATS_RGB(0xffu, 0xffu, 0xffu);
    const Color black = FORMATS_RGB(0u, 0u, 0u);
    cli_check(EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = white, .back = black,
                         .background_fill = black) == 210u,
              "white on black is 21:1");
    cli_check(EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = black, .back = white,
                         .background_fill = white) == 210u,
              "and black on white the same");
    cli_check(EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = black, .back = black,
                         .background_fill = black) == 10u,
              "a color on itself is 1:1");
    cli_check(EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg,
                         .foreground_color = FORMATS_RGB(0x77u, 0x77u, 0x77u), .back = white,
                         .background_fill = white) == 44u,
              "#777777 on white is 4.47:1, under the least");
    cli_check(EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg,
                         .foreground_color = RGBA(0xffu, 0xffu, 0xffu, 0x80u), .back = black,
                         .background_fill = black) == 53u,
              "a translucent color is positioned over what is under it");
    cli_check(EMBED_CALL(palette_foreground.contrast, PaletteForegroundCfg, .foreground_color = dark->editor_text,
                         .back = dark->editor_background, .background_fill = dark->background_fill) == 136u,
              "a translucent ground is positioned over the window's");
    // the colors checked for text, each named with the color under it
    unsigned int tenths = 0u;
    char under[32];
    const unsigned int colors_named = EMBED_CALL(palette_length.name_count, PaletteLengthCfg, .palette = dark);
    unsigned int number_at = colors_named;
    unsigned int comment_at = colors_named;
    unsigned int foreground_at = colors_named;
    unsigned int low_count = 0u;
    for (unsigned int at = 0u; at < colors_named; at += 1u)
    {
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = dark, .at = at, .name = name,
                   .size = EMBED_SIZEOF(name));
        number_at = cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "editor.lineNumber", .cap = EMBED_SIZEOF(name)})
                        ? at
                        : number_at;
        comment_at = cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "token.comment", .cap = EMBED_SIZEOF(name)})
                         ? at
                         : comment_at;
        foreground_at =
            cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "editor.foreground", .cap = EMBED_SIZEOF(name)})
                ? at
                : foreground_at;
        low_count += (unsigned int)EMBED_CALL(palette_at_size.name_low, PaletteAtSizeCfg, .palette = dark, .at = at,
                                              .tenths = &tenths, .under = under, .size = EMBED_SIZEOF(under));
    }
    cli_check(low_count == 1u, "one of the dark scheme's colors is under the least");
    cli_check(comment_at == colors_named, "the scheme names no token: a comment's color is a plugin's");
    cli_check(EMBED_CALL(palette_at_size.name_low, PaletteAtSizeCfg, .palette = dark, .at = number_at,
                         .tenths = &tenths, .under = under, .size = EMBED_SIZEOF(under)) &&
                  (tenths == 28u) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = under, .other = "editor.background", .cap = EMBED_SIZEOF(under)}),
              "the line numbers are 2.8:1 on the editor's background");
    cli_check(!EMBED_CALL(palette_at_size.name_low, PaletteAtSizeCfg, .palette = dark, .at = foreground_at,
                          .tenths = &tenths, .under = under, .size = EMBED_SIZEOF(under)),
              "the editor's text is over the least");
    cli_check(!EMBED_CALL(palette_at_size.name_low, PaletteAtSizeCfg, .palette = dark, .at = 0u, .tenths = &tenths,
                          .under = under, .size = EMBED_SIZEOF(under)),
              "a color that is no text is not checked");
    static PaletteOwn dim;
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &dim, .scheme = SCHEME_DARK);
    dim.colors.text_2 = FORMATS_RGB(0x20u, 0x20u, 0x40u);
    unsigned int secondary_at = colors_named;
    for (unsigned int at = 0u; at < colors_named; at += 1u)
    {
        EMBED_CALL(window_palette_at.name_name, PaletteAtCfg, .palette = &dim.colors, .at = at, .name = name,
                   .size = EMBED_SIZEOF(name));
        secondary_at = cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "text.secondary", .cap = EMBED_SIZEOF(name)})
                           ? at
                           : secondary_at;
    }
    cli_check(EMBED_CALL(palette_at_size.name_low, PaletteAtSizeCfg, .palette = &dim.colors, .at = secondary_at,
                         .tenths = &tenths, .under = under, .size = EMBED_SIZEOF(under)) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = under, .other = "window.background", .cap = EMBED_SIZEOF(under)}),
              "a color made dim goes under the least on the window's background");
    char ratio[16];
    EMBED_CALL(palette_size.contrast_text, PaletteSizeCfg, .tenths_value = 28u, .text = ratio,
               .size = EMBED_SIZEOF(ratio));
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = ratio, .other = "2.8:1", .cap = EMBED_SIZEOF(ratio)}),
              "a contrast reads as its ratio");
    EMBED_CALL(palette_size.contrast_text, PaletteSizeCfg, .tenths_value = 210u, .text = ratio,
               .size = EMBED_SIZEOF(ratio));
    cli_check(cellul.eq(&(CatenaFinitaCfg){.src = ratio, .other = "21.0:1", .cap = EMBED_SIZEOF(ratio)}),
              "and the max");
    cli_check((dark->fuse_ash == FORMATS_RGB(50u, 18u, 98u)) && (dark->fuse_burn == FORMATS_RGB(94u, 40u, 166u)) &&
                  (dark->fuse_fire == FORMATS_RGB(148u, 94u, 232u)),
              "a fuse's colors are the stylesheet's --fuse-ash, --fuse-burn and --fuse-fire");
    // the tokens are the plugin's: the scheme itself colors none
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = dark, .name_read = "keyword",
                         .length = 7ULL) == dark->editor_text,
              "the scheme has no tokens of its own");
    EMBED_CALL(window_palette_own.tokens_clear, PaletteOwnCfg, .own = &own);
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &own, .name = "keyword",
               .color = FORMATS_RGB(0xa4u, 0x8cu, 0xffu));
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &own, .name = "comment",
               .color = FORMATS_RGB(0x6eu, 0x6bu, 0x99u));
    EMBED_CALL(palette_own_name.token_add, PaletteOwnNameCfg, .own = &own, .name = "operator.memory",
               .color = FORMATS_RGB(0xf2u, 0x9bu, 0xb0u));
    const Palette *const tokens = &own.colors;
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "keyword",
                         .length = 7ULL) == FORMATS_RGB(0xa4u, 0x8cu, 0xffu),
              "keyword finds the plugin's keyword");
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "comment",
                         .length = 7ULL) == FORMATS_RGB(0x6eu, 0x6bu, 0x99u),
              "comment finds the plugin's comment");
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "operator.memory",
                         .length = 15ULL) == FORMATS_RGB(0xf2u, 0x9bu, 0xb0u),
              "a dotted name the plugin colors finds its own color");
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "keyword.bold",
                         .length = 12ULL) == FORMATS_RGB(0xa4u, 0x8cu, 0xffu),
              "a dotted name takes its head's color");
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "keyword.foreground.1",
                         .length = 20ULL) == FORMATS_RGB(0xa4u, 0x8cu, 0xffu),
              "and through every dot to the head the plugin colors");
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "nothing.known",
                         .length = 13ULL) == dark->editor_text,
              "a dotted name with no head the plugin colors is the editor's text");
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "keywords",
                         .length = 8ULL) == dark->editor_text,
              "a name no token has is the editor's text");
    cli_check(EMBED_CALL(palette_length.token, PaletteLengthCfg, .palette = tokens, .name_read = "", .length = 0ULL) ==
                  dark->editor_text,
              "an empty name is the editor's text");
    cli_check(ALPHA_OF(dark->line) < 0xffu, "the line color is translucent");
    cli_check((dark->lattice[0] == FORMATS_RGB(0x6fu, 0xdcu, 0xb4u)) &&
                  (dark->lattice[2] == FORMATS_RGB(0xb4u, 0x9cu, 0xffu)),
              "the lattice's colors are the stylesheet's --lattice-1 to --lattice-3");
    cli_check(dark->program[WORDMARK_COLOR_NAME] == FORMATS_RGB(0xd7u, 0xd6u, 0xdfu),
              "the large name is on the ladder's rung of 86, under the text's 89");
    cli_check(dark->top_menu_text == FORMATS_RGB(0xd7u, 0xd6u, 0xdfu),
              "the bar's resting text is on the rung of 86, under the text's 89");
    cli_check(dark->top_menu_bright == FORMATS_RGB(0xe0u, 0xdfu, 0xe8u),
              "what the pointer lights is on the rung of 89, under the operators' 90");
    cli_check(dark->program[WORDMARK_COLOR_EYE] == FORMATS_RGB(0xdcu, 0xddu, 0xecu),
              "the eye in the bar is --bar-mark on the rung of 88");
    cli_check(dark->lifted == RGBA(0x08u, 0x06u, 0x1eu, 0x73u), "the shade is the stylesheet's --lifted");
    cli_check(dark->program[WORDMARK_COLOR_CUT] == FORMATS_RGB(0x11u, 0x10u, 0x2bu),
              "the cuts are --deep at 80% with black, its lightness by 1.15");
    light_scheme_checked(dark);
    reach_checked();
    return cli_on_check();
}
