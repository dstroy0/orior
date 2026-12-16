// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// play_test.c: the check of the play of a game from its files. The check writes a game, an atlas with its PNG page, a
// skeleton, and a map in a folder. It also writes a tileset of its own file with its PNG. The play reads each file,
// bakes the skeleton, and reads each image once with its colors multiplied by their alpha. Then the compositor takes
// each image. Last, a file that is not there and a line that does not read each stop the play at the path and the line
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo2d/play.h"
#include "../../../../../includes/reddo2d/png_write.h"
#include "../../ui/cli/cli_check.h"

// the colors of the pages of the check: red at half its alpha, and gray
#define CHECK_RED_HALF 0x80ff0000u
#define CHECK_GRAY 0xff808080u

static char s_root[CLI_PATH_MAX_LEN];
static Reddo2dPlay s_play;
static GuiCompositor s_compositor;
static unsigned char s_block[1u << 20u];
static GuiColor s_pixels[64];
static unsigned char s_png[4096];

static const char s_game[] = "game play\n"
                             "view 32 24\n"
                             "atlas a a.atlas\n"
                             "atlas dot dot.skeleton\n"
                             "map one maps/one.tmx\n"
                             "object hero sprite_index a.hero\n"
                             "object ball sprite_index dot.dot.move\n";

static const char s_atlas[] = "a.png\nsize: 8, 4\nhero\n  bounds: 0, 0, 4, 4\n";

static const char s_skeleton[] = "skeleton dot\n"
                                 "x -8\n"
                                 "y -8\n"
                                 "size 16 16\n"
                                 "fps 2\n"
                                 "bone root\n"
                                 "slot root.body attachment square\n"
                                 "skin default\n"
                                 "attachment root.body.square region\n"
                                 "rect -4 -4 8 8 color ff0000ff\n"
                                 "end\n"
                                 "end\n"
                                 "animation move\n"
                                 "time 0\n"
                                 "root.translate(px 0 0)\n"
                                 "time 1\n"
                                 "root.translate(px 4 0)\n"
                                 "end\n";

static const char s_map[] =
    "<map orientation=\"orthogonal\" width=\"2\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
    " <tileset firstgid=\"1\" source=\"../tiles.tsx\"/>\n"
    " <layer name=\"ground\" width=\"2\" height=\"1\"><data encoding=\"csv\">1,1</data></layer>\n"
    "</map>\n";

static const char s_tileset[] = "<tileset name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">\n"
                                " <image source=\"tiles.png\" width=\"8\" height=\"8\"/>\n"
                                "</tileset>\n";

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the path `relative` of the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = {path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// the text `text` written to the file `relative` of the folder of the check
static void text_written(const char *relative, const char *text)
{
    char path[CLI_PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, text, length_of(text));
}

// a PNG of `width` by `height` in `color` written to the file `relative` of the folder of the check
static void png_written(const char *relative, unsigned int width, unsigned int height, GuiColor color)
{
    for (unsigned int at = 0u; at < width * height; at += 1u)
    {
        s_pixels[at] = color;
    }
    const GuiRaster raster = {width, height, s_pixels, NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png_written, Reddo2dPngCfg, .width = width, .height = height, .raster = &raster,
                     .out = s_png, .room = sizeof(s_png), .size_out = &size, .owner = g_cli_view_owner);
    char path[CLI_PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, s_png, size);
}

// the play of the game of the check made: the answer
static unsigned int play_of(void)
{
    char path[CLI_PATH_MAX_LEN];
    path_of("game.game", path);
    return EMBED_CALL(reddo2d_play.made, Reddo2dPlayCfg, .play = &s_play, .path = path, .owner = g_cli_view_owner);
}

// whether the path of the refusal of the play ends in `end`
static int refused_at(const char *end)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_play.path, .cap = REDDO2D_MAP_PATH_BYTES);
    const size_t end_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = 64u);
    return (length >= end_length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_play.path + length - end_length,
                                                 .other = end, .bytes = end_length) == 0);
}

// the image of the scene whose path ends in `end`, REDDO2D_NONE where none
static unsigned int image_of(const char *end)
{
    const size_t end_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = 64u);
    for (unsigned int image = 0u; image < s_play.scene.images_count; image += 1u)
    {
        const char *const path = s_play.scene.images[image].path;
        const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES);
        if ((length >= end_length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = path + length - end_length,
                                                  .other = end, .bytes = end_length) == 0))
        {
            return image;
        }
    }
    return REDDO2D_NONE;
}

static void made_checked(void)
{
    cli_check_folder("play_tree", s_root);
    char maps[CLI_PATH_MAX_LEN];
    path_of("maps", maps);
    (void)platform_folder_made(maps);
    text_written("game.game", s_game);
    text_written("a.atlas", s_atlas);
    text_written("dot.skeleton", s_skeleton);
    text_written("maps/one.tmx", s_map);
    text_written("tiles.tsx", s_tileset);
    png_written("a.png", 8u, 4u, CHECK_RED_HALF);
    png_written("tiles.png", 8u, 8u, CHECK_GRAY);
    cli_check(play_of() == REDDO2D_READ, "the play reads its game, its atlases, its skeleton and its map");
    cli_check((s_play.scene.sprites_count == 2u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_play.scene.sprites[1].name, .other = "dot.dot.move",
                              .bytes = 13u) == 0),
              "the bake of the skeleton gives its sprite, the atlas then the skeleton and its animation");
    const unsigned int page = image_of("a.png");
    const unsigned int tiles = image_of("tiles.png");
    cli_check((page != REDDO2D_NONE) && (s_play.images[page].pixels[0] == 0x80800000u),
              "a page whose colors do not hold their alpha takes the multiply by it");
    cli_check((tiles != REDDO2D_NONE) && (s_play.images[tiles].width == 8u) &&
                  (s_play.images[tiles].pixels[0] == CHECK_GRAY),
              "the image of a tileset of its own file reads from beside that file");
    cli_check((s_play.scene.images_count == 3u) && (s_play.baked[1] == 1u),
              "the page of the bake is an image of the scene, with no file");
    const GuiCompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u};
    (void)EMBED_CALL(gui_compositor.init, GuiCompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                     .block = s_block, .bytes = sizeof(s_block));
    const unsigned int shown = EMBED_CALL(reddo2d_play.shown, Reddo2dPlayCfg, .play = &s_play,
                                          .compositor = &s_compositor, .owner = g_cli_view_owner);
    cli_check((shown == REDDO2D_READ) && (s_compositor.image[tiles].width == 8u) &&
                  (s_compositor.image[tiles].pixels == s_play.images[tiles].pixels),
              "the compositor takes each image at its handle");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_cli_view_owner);
}

static void refusals_checked(void)
{
    text_written("game.game", "game play\nview 32 24\natlas a gone.atlas\n");
    cli_check((play_of() == REDDO2D_UNREAD) && refused_at("gone.atlas") && (s_play.line == 0u),
              "an atlas that is not there stops the play at its path");
    text_written("game.game", "game play\nview 32 24\natlas a a.atlas\n");
    text_written("a.atlas", "a.png\nsize: 8, 4\nhero\n  bounds: 0, 0\n");
    cli_check((play_of() == REDDO2D_WORD_COUNT) && refused_at("a.atlas") && (s_play.line == 4u),
              "a line of an atlas that does not read stops the play at its path and its line");
    text_written("a.atlas", "gone.png\nsize: 8, 4\nhero\n  bounds: 0, 0, 4, 4\n");
    cli_check((play_of() == REDDO2D_UNREAD) && refused_at("gone.png"),
              "a page that is not there stops the play at its path");
    text_written("game.game", "game play\nview 32 24\nobject hero\nobject hero\n");
    cli_check((play_of() == REDDO2D_TWICE) && refused_at("game.game") && (s_play.line == 4u),
              "a line of the game that does not read stops the play at its line");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    made_checked();
    refusals_checked();
    return cli_on_check();
}
