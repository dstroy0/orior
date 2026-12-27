// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// path_icon_test.c: the check of the draw of an icon, on a prism that has holes. The prism has its three sides, one
// beam at its left and three at its right, and its hollows show the ground. Each size has the prism, and each pixel is
// opaque. A raster with no size, past the most, or not a square is a refusal. The pair for a window has the two sides
// that the systems take
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/window/path_icon.h"
#include "../../../../../includes/window/window_thread/window_thread_calls.h"
#include "../cli/cli_check.h"

// the ground of the icon, and the prism on it
#define CHECK_GROUND FORMATS_RGB(41u, 48u, 120u)
#define CHECK_MARK FORMATS_RGB(221u, 228u, 255u)

// The prism on a square of 1024 units: its outer edge with the four beams, then its three hollows. The rule evenodd
// leaves the hollows clear
static const char s_prism_path[] =
    "M511.9 255L633.7 460.6L857.7 376.6L857.6 434.9L647.4 483.9L656.8 499.6L857.7 483.4L857.6 540.9L672.8 526.3"
    "L686.9 549.8L857.6 589.5L857.7 647.2L709.5 589L816.1 768.8L207.9 768.8L335.5 553L166.4 622.3L166.4 586"
    "L363.7 505.2z"
    "M512 318.6L403.7 501L598.9 465.3z"
    "M610.1 483.6L418 519L653.9 557.7z"
    "M384.3 534L264.4 736.6L759.5 736.6L667 580.4z";
static const PathIcon s_prism = {
    .path = s_prism_path,
    .length = EMBED_SIZEOF(s_prism_path) - 1u,
    .left = 128.0f,
    .span = 768.0f,
    .ground = CHECK_GROUND,
    .mark = CHECK_MARK,
};

// the units of the square of the icon, 768 across
#define CHECK_UNITS 768u

static Color s_pixels[PATH_ICON_SIDE * PATH_ICON_SIDE];

// the icon drawn at `width` by `height` into the pixels of the check: the answer
static int drawn(unsigned int width, unsigned int height)
{
    const Raster raster = {.width = width, .height = height, .pixels = s_pixels};
    return EMBED_CALL(path_icon.drawn, PathIconCfg, .icon = &s_prism, .raster = &raster, .owner = g_view_owner);
}

// the color of the icon of the largest side at x, y of its units
static Color at(unsigned int x, unsigned int y)
{
    return s_pixels[(((y * PATH_ICON_SIDE) / CHECK_UNITS) * PATH_ICON_SIDE) + ((x * PATH_ICON_SIDE) / CHECK_UNITS)];
}

static void shape_checked(void)
{
    cli_check(drawn(PATH_ICON_SIDE, PATH_ICON_SIDE), "the icon draws at its largest side");
    cli_check((at(384u, 624u) == CHECK_MARK) && (at(155u, 545u) == CHECK_MARK) && (at(612u, 545u) == CHECK_MARK),
              "the prism has its base and its two sides");
    cli_check(at(72u, 462u) == CHECK_MARK, "one beam goes in at the left");
    cli_check((at(672u, 295u) == CHECK_MARK) && (at(672u, 384u) == CHECK_MARK) && (at(672u, 472u) == CHECK_MARK),
              "three beams go out at the right");
    cli_check((at(672u, 340u) == CHECK_GROUND) && (at(672u, 429u) == CHECK_GROUND),
              "the ground shows between the beams at the right");
    cli_check((at(384u, 280u) == CHECK_GROUND) && (at(450u, 390u) == CHECK_GROUND) && (at(384u, 520u) == CHECK_GROUND),
              "the three hollows of the prism show the ground");
    cli_check((at(0u, 0u) == CHECK_GROUND) && (at(767u, 0u) == CHECK_GROUND) && (at(0u, 767u) == CHECK_GROUND) &&
                  (at(767u, 767u) == CHECK_GROUND),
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
    const int answer = EMBED_CALL(path_icon.window, PathIconCfg, .icon = &s_prism, .title = &title, .taskbar = &taskbar,
                                  .owner = g_view_owner);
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
