// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// path_icon_test.c: the check of the draw of an icon, on the icon of reddo. The prism has its three sides, one beam at
// its left and three at its right, and its hollows show the ground. Each size has the prism, and each pixel is opaque.
// A raster with no size, past the most, or not a square is a refusal. The pair for a window has the two sides that the
// systems take
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/icon/reddo_icon.h"
#include "../../../../../includes/window/path_icon.h"
#include "../../../../../includes/window/window_thread/window_thread_calls.h"
#include "../cli/cli_check.h"

// the units of the square of the icon, 768 across
#define CHECK_UNITS 768u

static Color s_pixels[PATH_ICON_SIDE * PATH_ICON_SIDE];

// the icon drawn at `width` by `height` into the pixels of the check: the answer
static int drawn(unsigned int width, unsigned int height)
{
    const Raster raster = {.width = width, .height = height, .pixels = s_pixels};
    return EMBED_CALL(path_icon.drawn, PathIconCfg, .icon = &s_reddo_icon, .raster = &raster, .owner = g_view_owner);
}

// the color of the icon of the largest side at x, y of its units
static Color at(unsigned int x, unsigned int y)
{
    return s_pixels[(((y * PATH_ICON_SIDE) / CHECK_UNITS) * PATH_ICON_SIDE) + ((x * PATH_ICON_SIDE) / CHECK_UNITS)];
}

static void shape_checked(void)
{
    cli_check(drawn(PATH_ICON_SIDE, PATH_ICON_SIDE), "the icon draws at its largest side");
    cli_check((at(384u, 624u) == REDDO_ICON_MARK) && (at(155u, 545u) == REDDO_ICON_MARK) &&
                  (at(612u, 545u) == REDDO_ICON_MARK),
              "the prism has its base and its two sides");
    cli_check(at(72u, 462u) == REDDO_ICON_MARK, "one beam goes in at the left");
    cli_check((at(672u, 295u) == REDDO_ICON_MARK) && (at(672u, 384u) == REDDO_ICON_MARK) &&
                  (at(672u, 472u) == REDDO_ICON_MARK),
              "three beams go out at the right");
    cli_check((at(672u, 340u) == REDDO_ICON_GROUND) && (at(672u, 429u) == REDDO_ICON_GROUND),
              "the ground shows between the beams at the right");
    cli_check((at(384u, 280u) == REDDO_ICON_GROUND) && (at(450u, 390u) == REDDO_ICON_GROUND) &&
                  (at(384u, 520u) == REDDO_ICON_GROUND),
              "the three hollows of the prism show the ground");
    cli_check((at(0u, 0u) == REDDO_ICON_GROUND) && (at(767u, 0u) == REDDO_ICON_GROUND) &&
                  (at(0u, 767u) == REDDO_ICON_GROUND) && (at(767u, 767u) == REDDO_ICON_GROUND),
              "the corners show the ground");
}

static void sizes_checked(void)
{
    static const unsigned int s_sides[] = {16u, 24u, 32u, 48u, 64u, 128u, 256u};
    unsigned int right = 0u;
    for (unsigned int size = 0u; size < (EMBED_SIZEOF(s_sides) / EMBED_SIZEOF(s_sides[0])); size += 1u)
    {
        const unsigned int side = s_sides[size];
        const int answer = drawn(side, side);
        unsigned int opaque = 0u;
        unsigned int light = 0u;
        for (unsigned int pixel = 0u; pixel < (side * side); pixel += 1u)
        {
            opaque += (ALPHA_OF(s_pixels[pixel]) == 255u) ? 1u : 0u;
            light += (RED_OF(s_pixels[pixel]) > 130u) ? 1u : 0u;
        }
        // the prism covers a seventh of the square, and the threshold of a light pixel moves that share at a small side
        right +=
            (answer && (opaque == (side * side)) && ((light * 14u) > (side * side)) && ((light * 4u) < (side * side)))
                ? 1u
                : 0u;
    }
    cli_check(right == (EMBED_SIZEOF(s_sides) / EMBED_SIZEOF(s_sides[0])),
              "each side of an icon has the prism, and is opaque");
}

static void refusals_checked(void)
{
    cli_check(!drawn(0u, 0u) && !drawn(32u, 16u) && !drawn(PATH_ICON_SIDE + 1u, PATH_ICON_SIDE + 1u),
              "no side, two sides that differ and a side past the most are refusals");
}

static void window_checked(void)
{
    Raster title;
    Raster taskbar;
    const int answer = EMBED_CALL(path_icon.window, PathIconCfg, .icon = &s_reddo_icon, .title = &title,
                                  .taskbar = &taskbar, .owner = g_view_owner);
    cli_check(answer && (title.width == THREAD_ICON_SMALL) && (title.height == THREAD_ICON_SMALL) &&
                  (taskbar.width == ICON_LARGE) && (taskbar.height == ICON_LARGE),
              "a window takes the icon at the two sides of the systems");
    if (!answer)
    {
        return;
    }
    (void)drawn(ICON_LARGE, ICON_LARGE);
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = taskbar.pixels, .other = s_pixels,
                         .bytes = (embed_word)ICON_LARGE * ICON_LARGE * EMBED_SIZEOF(Color)) == 0,
              "the icon of the taskbar is the icon at its side");
    (void)drawn(THREAD_ICON_SMALL, THREAD_ICON_SMALL);
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = title.pixels, .other = s_pixels,
                         .bytes = (embed_word)THREAD_ICON_SMALL * THREAD_ICON_SMALL * EMBED_SIZEOF(Color)) == 0,
              "the icon of the title is the icon at its side");
    g_platform_guard->buf_release(title.pixels, g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    shape_checked();
    sizes_checked();
    refusals_checked();
    window_checked();
    return cli_on_check();
}
