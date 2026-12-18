// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// art_test.c: the check of the read of the art of a skeleton from the disk. An empty `images` reads no art. An SVG file
// reads into its groups, and an SVG that does not close is a refusal at its line. A folder reads each PNG file of it
// and of its folders into a part and a raster. The parts sort by name and index, and a file that is no PNG stays out.
//
// A path that names nothing is a refusal. Each read gives back each cell that it took. The stamp of an SVG is its time
// of change. The stamp of a folder is the count and the newest time of its PNG files
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../../../includes/reddo/reddo2d/art.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

static char s_root[CLI_PATH_MAX_LEN];

// the path `relative` of the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = {path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// the file `relative` written with `count` bytes of `bytes`
static void file_written(const char *relative, const void *bytes, unsigned long long count)
{
    char path[CLI_PATH_MAX_LEN];
    path_of(relative, path);
    cli_check(platform_file_written(path, bytes, count), relative);
}

// the file `relative` written as a PNG of one row of `width` pixels, each `color`
static void png_written(const char *relative, unsigned int width, GuiColor color)
{
    GuiColor pixels[4] = {color, color, color, color};
    const GuiRaster raster = {.width = width, .height = 1u, .pixels = pixels};
    unsigned char file[1024];
    unsigned long long size = 0ULL;
    cli_check(EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = width, .height = 1u, .raster = &raster,
                         .out = file, .room = sizeof(file), .size_out = &size,
                         .owner = g_cli_view_owner) == REDDO2D_READ,
              "the writer gives a PNG of the check");
    file_written(relative, file, size);
}

// the art that `images` names read into `art`, with the line of a refusal into `line`
static unsigned int art_read(const char *images, Reddo2dArt *art, unsigned int *line)
{
    return EMBED_CALL(reddo2d_art.read, Reddo2dArtCfg, .folder = s_root, .images = images, .art = art,
                      .owner = g_cli_view_owner, .line_out = line);
}

// the stamp of the art that `images` names into `stamp`
static unsigned int art_stamp(const char *images, Reddo2dArtStamp *stamp)
{
    return EMBED_CALL(reddo2d_art.stamp, Reddo2dArtCfg, .folder = s_root, .images = images, .stamp_out = stamp);
}

// whether the part at `at` has the terminated name `name`, the index `index`, and a raster `width` wide
static int part_is(const Reddo2dArt *art, unsigned int at, const char *name, embed_i32 index, unsigned int width)
{
    const Reddo2dPngPart *const part = &art->parts[at];
    const unsigned long long length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = 64u);
    return (part->name[length] == '\0') &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = part->name, .other = name, .bytes = length) == 0) &&
           (part->index == index) && (art->raster_list[part->file]->width == width);
}

static void svg_checked(void)
{
    const char svg[] = "<svg viewBox=\"0 0 8 8\">\n<g id=\"arm\"><rect width=\"2\" height=\"2\"/></g>\n"
                       "<g id=\"leg\"><rect width=\"4\" height=\"2\"/></g>\n</svg>\n";
    const char broken[] = "<svg>\n<g id=\"arm\">\n</svg>\n";
    file_written("hero.svg", svg, sizeof(svg) - 1u);
    file_written("broken.svg", broken, sizeof(broken) - 1u);
    Reddo2dArt art;
    unsigned int line = 0u;
    cli_check((art_read("", &art, &line) == REDDO2D_READ) && (art.kind == REDDO2D_ART_NONE), "no images reads no art");
    cli_check((art_read("hero.svg", &art, &line) == REDDO2D_READ) && (art.kind == REDDO2D_ART_SVG) &&
                  (art.svg.document.groups_count == 2u),
              "an SVG file reads into its groups");
    EMBED_CALL(reddo2d_art.ended, Reddo2dArtCfg, .art = &art, .owner = g_cli_view_owner);
    cli_check((art_read("broken.svg", &art, &line) == REDDO2D_MARKUP) && (line != 0u),
              "an SVG that does not close is a refusal at its line");
    cli_check(art_read("gone.svg", &art, &line) == REDDO2D_NAME_UNKNOWN, "an SVG that is not there is a refusal");
    Reddo2dArtStamp stamp = {0};
    cli_check((art_stamp("", &stamp) == REDDO2D_READ) && (stamp.count == 0u) && (stamp.newest == 0ULL),
              "no images has the stamp 0");
    cli_check((art_stamp("hero.svg", &stamp) == REDDO2D_READ) && (stamp.count == 1u) && (stamp.newest != 0ULL),
              "the stamp of an SVG file is its time of change");
    cli_check(art_stamp("gone.svg", &stamp) == REDDO2D_NAME_UNKNOWN, "the stamp of an SVG that is not there refuses");
}

static void png_checked(void)
{
    char path[CLI_PATH_MAX_LEN];
    path_of("parts", path);
    cli_check(platform_folder_made(path), "the folder of the parts is made");
    path_of("parts/hero", path);
    cli_check(platform_folder_made(path), "the folder of the hero is made");
    png_written("parts/hero/walk_1.png", 2u, 0xff00ff00u);
    png_written("parts/hero/walk_0.png", 1u, 0xffff0000u);
    png_written("parts/arm.png", 3u, 0xff0000ffu);
    file_written("parts/notes.txt", "notes", 5u);
    Reddo2dArt art;
    unsigned int line = 0u;
    const unsigned int answer = art_read("parts", &art, &line);
    cli_check((answer == REDDO2D_READ) && (art.kind == REDDO2D_ART_PNG) && (art.parts_count == 3u) &&
                  part_is(&art, 0u, "arm", -1, 3u) && part_is(&art, 1u, "hero.walk", 0, 1u) &&
                  part_is(&art, 2u, "hero.walk", 1, 2u),
              "a folder reads each PNG of it and of its folders, sorted by name and index");
    cli_check((answer == REDDO2D_READ) && (art.raster_list[art.parts[2].file]->pixels[1] == 0xff00ff00u),
              "each part reads to the pixels of its file");
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_art.ended, Reddo2dArtCfg, .art = &art, .owner = g_cli_view_owner);
    }
    cli_check(art_read("missing", &art, &line) == REDDO2D_NAME_UNKNOWN, "a folder that is not there is a refusal");
    Reddo2dArtStamp before = {0};
    cli_check((art_stamp("parts", &before) == REDDO2D_READ) && (before.count == 3u) && (before.newest != 0ULL),
              "the stamp of a folder counts its PNG files and keeps the newest time");
    png_written("parts/hero/walk_2.png", 1u, 0xffff0000u);
    Reddo2dArtStamp after = {0};
    cli_check((art_stamp("parts", &after) == REDDO2D_READ) && (after.count == 4u),
              "a new PNG file changes the stamp of its folder");
    file_written("parts/hero/bad name.png", "x", 1u);
    cli_check(art_read("parts", &art, &line) == REDDO2D_UNKNOWN, "a PNG that names no part is a refusal");
}

static void reasons_checked(void)
{
    const char *const reason = EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_TWICE);
    cli_check(EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = reason, .cap = 64u, .other = "a name, or") != 0,
              "an answer gives its reason");
    cli_check(EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = 999u) ==
                  EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_UNKNOWN),
              "an answer past the table gives the reason of an unknown word");
    const char *const game =
        EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_NAME_UNKNOWN, .game = 1u);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = game, .cap = 128u,
                         .other = "a chain or a name names nothing, or an object comes before its parent") != 0,
              "an answer of a game gives the reason of the answers table of a game");
    cli_check(EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_MARKUP, .game = 1u) ==
                  EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = REDDO2D_MARKUP),
              "an answer that the table of a game does not hold gives the reason of the first table");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_check_folder("art_tree", s_root);
    svg_checked();
    png_checked();
    reasons_checked();
    return cli_on_check();
}
