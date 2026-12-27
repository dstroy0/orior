// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// page_filter_test.c: the check of the filter of a page in a window whose scale is above 1. The check writes a game
// with one page in a folder, and a runner draws it at the scale 8. The page has one red texel and one blue texel side
// by side.
//
// The linear filter blends the two over the 8 pixels of the window that go from the middle of one to the middle of the
// other. The nearest filter gives each pixel the red or the blue. A map that draws the image of a page keeps its tiles.
// A normal map keeps the size of its page
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../../includes/reddo/reddo2d/runner.h"
#include "../../../ui/cli/cli_check.h"

// the scale of the window, and the size of the view
#define PAGE_SCALE 8u
#define PAGE_VIEW_WIDTH 8u
#define PAGE_VIEW_HEIGHT 4u

#define PAGE_RED 0xffff0000u
#define PAGE_BLUE 0xff0000ffu
#define PAGE_FLAT 0xff8080ffu

// the game with the keys `keys` on its hero, whose origin is at 2, 3
#define PAGE_GAME(keys)                                                                                                \
    "game page\nview 8 4\natlas a a.atlas\nobject hero sprite_index a.hero" keys "\ninstance hero 2 3\n"

// the page with its filter: the hero is two texels wide and two high
#define PAGE_ATLAS(filter) "a.png\nsize: 2, 2\nfilter: " filter "\nhero\n  bounds: 0, 0, 2, 2\n  pivot: 0, 2\n"

static char s_root[PATH_MAX_LEN];
static Reddo2dRunner s_runner;
static unsigned char s_png[4096];

// the path `relative` of the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// the text `text` written to the file `relative` of the folder of the check
static void text_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u));
}

// a PNG of 2 by 2 pixels written to the file `relative`, its left column in `left` and its right column in `right`
static void png_file_put(const char *relative, Color left, Color right)
{
    Color pixels[4] = {left, right, left, right};
    const Raster raster = {2u, 2u, pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png_written, Reddo2dPngCfg, .width = 2u, .height = 2u, .raster = &raster, .out = s_png,
                     .room = EMBED_SIZEOF(s_png), .size_out = &size, .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, s_png, size);
}

// The game `text` with the page `atlas` begun at the scale of the check and drawn. The answer is 1, or 0 for a refusal
static int page_shown(const char *text, const char *atlas)
{
    text_written("game.game", text);
    text_written("a.atlas", atlas);
    char path[PATH_MAX_LEN];
    path_of("game.game", path);
    const char *refused = "";
    unsigned int line = 0u;
    const unsigned int width = PAGE_VIEW_WIDTH * PAGE_SCALE;
    const unsigned int height = PAGE_VIEW_HEIGHT * PAGE_SCALE;
    if (EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_runner, .path = path, .owner = g_view_owner,
                   .width = width, .height = height, .width_max = width, .height_max = height, .path_out = &refused,
                   .line_out = &line) != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_runner);
    CompositorRect box = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    // each side of the view is far below 32768 pixels
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner, .clip = {0, 0, (int)width, (int)height},
               .whole = 1u, .box_out = &box, .made_out = &made);
    return s_runner.scale == PAGE_SCALE;
}

// the pixel of the last draw at `x`, `y` of the window
static Color page_at(unsigned int x, unsigned int y)
{
    return s_runner.view.pixels[(y * s_runner.view.width) + x];
}

// The count of the pixels of the row `y` of the window that have some red and some blue. The hero covers the columns 16
// to 31, and its two texels meet at the column 24
static unsigned int page_blended(unsigned int y)
{
    unsigned int blended = 0u;
    for (unsigned int x = 0u; x < s_runner.view.width; x += 1u)
    {
        const Color pixel = page_at(x, y);
        blended += (((pixel >> 16u) & 0xffu) != 0u) && ((pixel & 0xffu) != 0u) ? 1u : 0u;
    }
    return blended;
}

static void page_ended(void)
{
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

static void filters_checked(void)
{
    cli_check(page_shown(PAGE_GAME(""), PAGE_ATLAS("Nearest, Nearest")) && (page_blended(8u) == 0u) &&
                  (page_at(16u, 8u) == PAGE_RED) && (page_at(23u, 8u) == PAGE_RED) && (page_at(24u, 8u) == PAGE_BLUE) &&
                  (page_at(31u, 8u) == PAGE_BLUE),
              "a page with the nearest filter gives each texel a square of the window");
    page_ended();
    cli_check(page_shown(PAGE_GAME(""), PAGE_ATLAS("Linear, Linear")) && (page_blended(8u) == PAGE_SCALE) &&
                  (page_at(16u, 8u) == PAGE_RED) && (page_at(31u, 8u) == PAGE_BLUE) &&
                  (page_at(15u, 8u) == 0xff000000u) && (page_at(32u, 8u) == 0xff000000u),
              "a page with the linear filter blends its texels over the pixels of the window, at its place");
    page_ended();
    cli_check(page_shown(PAGE_GAME(" image_xscale 2"), PAGE_ATLAS("Linear, Linear")) &&
                  (page_blended(8u) == (2u * PAGE_SCALE)) && (page_at(16u, 8u) == PAGE_RED) &&
                  (page_at(47u, 8u) == PAGE_BLUE),
              "the scale of an instance goes on the texels of a linear page and not on squares of the window");
    page_ended();
    cli_check(page_shown(PAGE_GAME(" image_xscale -1"), PAGE_ATLAS("Linear, Linear")) &&
                  (page_blended(8u) == PAGE_SCALE) && (page_at(0u, 8u) == PAGE_BLUE) &&
                  (page_at(15u, 8u) == PAGE_RED) && (page_at(16u, 8u) == 0xff000000u),
              "a mirror turns a linear page about its origin");
    page_ended();
}

// The ambient light of the game lights the page with its normal map, which has the size of the page. A normal map of
// another size stops the game
static void normals_checked(void)
{
    png_file_put("a_n.png", PAGE_FLAT, PAGE_FLAT);
    cli_check(page_shown("game page\nview 8 4\natlas a a.atlas\nlight sky global\nobject hero sprite_index a.hero\n"
                         "object sun light sky\ninstance hero 2 3\ninstance sun 0 0\n",
                         PAGE_ATLAS("Linear, Linear")) &&
                  (page_blended(8u) == PAGE_SCALE) && (page_at(16u, 8u) == PAGE_RED),
              "a linear page with a normal map draws lit");
    page_ended();
    char path[PATH_MAX_LEN];
    path_of("a_n.png", path);
    (void)platform_file_removed(path);
}

// The image of a linear page is also the image of a tileset. The map draws its tile as squares of the window
static void tiles_checked(void)
{
    text_written("one.tmx", "<map orientation=\"orthogonal\" width=\"4\" height=\"2\" tilewidth=\"2\" "
                            "tileheight=\"2\">\n"
                            " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"2\" tileheight=\"2\" tilecount=\"1\" "
                            "columns=\"1\">\n"
                            "  <image source=\"a.png\" width=\"2\" height=\"2\"/>\n"
                            " </tileset>\n"
                            " <layer name=\"ground\" width=\"4\" height=\"2\"><data encoding=\"csv\">0,0,0,1,0,0,0,0"
                            "</data></layer>\n"
                            "</map>\n");
    cli_check(page_shown("game page\nview 8 4\natlas a a.atlas\nmap one one.tmx\nobject hero sprite_index a.hero\n"
                         "instance hero 2 3\n",
                         PAGE_ATLAS("Linear, Linear")) &&
                  (page_at(48u, 4u) == PAGE_RED) && (page_at(55u, 4u) == PAGE_RED) && (page_at(56u, 4u) == PAGE_BLUE) &&
                  (page_at(63u, 4u) == PAGE_BLUE) && (page_at(16u, 8u) == PAGE_RED) && (page_at(31u, 8u) == PAGE_BLUE),
              "a map keeps its tiles where it shares the image of a linear page");
    page_ended();
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("page_filter_tree", s_root);
    png_file_put("a.png", PAGE_RED, PAGE_BLUE);
    filters_checked();
    normals_checked();
    tiles_checked();
    return cli_on_check();
}
