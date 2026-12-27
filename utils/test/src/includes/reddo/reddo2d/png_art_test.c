// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// png_art_test.c: the check of art drawn as PNG files. A path names its part as a chain, and the digits after the last
// `_` give the index of a frame. A path that is no PNG, or a link that a chain cannot hold, is a refusal. The parts
// sort by name and index, and a find gives the place of a part. A part twice is a refusal. A
// PNG that the writer gives reads back to the same pixels
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../../../../includes/reddo/reddo2d/png_art.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PARTS 8u

static Reddo2dPngPart s_parts[CHECK_PARTS];

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the path as a part at the place `at` of the parts, with `at` as its file. The answer is the answer of the name
static unsigned int named(const char *path, unsigned int at)
{
    return EMBED_CALL(reddo2d_png_art.named, Reddo2dPngArtCfg, .path = path, .length = length_of(path), .file = at,
                      .part_out = &s_parts[at]);
}

// whether the part at `at` has the terminated name `name` and the index `index`
static int part_is(unsigned int at, const char *name, embed_i32 index)
{
    const unsigned int length = length_of(name);
    return (s_parts[at].name[length] == '\0') &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_parts[at].name, .other = name, .bytes = length) == 0) &&
           (s_parts[at].index == index);
}

// the first `count` parts sorted, with the place of a refusal in `refused`
static unsigned int sorted(unsigned int count, unsigned int *refused)
{
    return EMBED_CALL(reddo2d_png_art.sorted, Reddo2dPngArtCfg, .parts = s_parts, .count = count,
                      .refused_out = refused, .owner = g_view_owner);
}

static void names_checked(void)
{
    cli_check((named("hero/arm.left.png", 0u) == REDDO2D_READ) && part_is(0u, "hero.arm.left", -1) &&
                  (s_parts[0].file == 0u),
              "each folder and each dot of a path begin a link, and the end .png goes");
    cli_check((named("hero\\walk_03.PNG", 1u) == REDDO2D_READ) && part_is(1u, "hero.walk", 3),
              "the digits after the last _ give the index, and the end takes any case");
    cli_check((named("hero/a_b.png", 2u) == REDDO2D_READ) && part_is(2u, "hero.a_b", -1),
              "a _ with no digits after it stays in the name");
    cli_check(named("hero.gif", 3u) == REDDO2D_UNKNOWN, "a path that does not end in .png is a refusal");
    cli_check((named("hero//arm.png", 3u) == REDDO2D_UNKNOWN) && (named("my\"arm.png", 3u) == REDDO2D_UNKNOWN) &&
                  (named("/arm.png", 3u) == REDDO2D_UNKNOWN),
              "an empty link, and a double quote in a link, are refusals");
    cli_check((named("Layer 1/my, arm (2).png", 3u) == REDDO2D_READ) && part_is(3u, "Layer 1.my, arm (2)", -1),
              "a name can have blanks, commas and brackets, as a name of a skeleton can");
    cli_check(named("walk_1234567.png", 3u) == REDDO2D_RANGE, "an index past its digits is a refusal");
    cli_check(named("a123456789/b123456789/c123456789/d123456789/e123456789/f123456789/g123456789/h123456789/"
                    "i123456789/j123456789/k123456789/l123456789/m123456789/n123456789/o123456789/p123456789/"
                    "q123456789/r123456789/s123456789/t123456789/u123456789/v123456789/w123456789/x123456789/y.png",
                    3u) == REDDO2D_TEXT_LONG,
              "a name past the bytes of a chain is a refusal");
}

// the place of the part of the file `name` with no end among the first two parts of the check
static unsigned int imaged(const char *name)
{
    return EMBED_CALL(reddo2d_png_art.imaged, Reddo2dPngArtCfg, .parts_read = s_parts, .count = 2u, .name = name);
}

static void parts_checked(void)
{
    unsigned int refused = REDDO2D_NONE;
    const unsigned int whole = (named("hero/walk_1.png", 0u) == REDDO2D_READ) &&
                               (named("hero/walk_0.png", 1u) == REDDO2D_READ) &&
                               (named("hero/arm.png", 2u) == REDDO2D_READ) && (sorted(3u, &refused) == REDDO2D_READ);
    cli_check(whole && part_is(0u, "hero.arm", -1) && part_is(1u, "hero.walk", 0) && part_is(2u, "hero.walk", 1) &&
                  (s_parts[2].file == 0u),
              "the parts sort by name, then by index");
    cli_check((EMBED_CALL(reddo2d_png_art.found, Reddo2dPngArtCfg, .parts_read = s_parts, .count = 3u,
                          .name = "hero.walk", .index = 1) == 2u) &&
                  (EMBED_CALL(reddo2d_png_art.found, Reddo2dPngArtCfg, .parts_read = s_parts, .count = 3u,
                              .name = "hero.walk", .index = 2) == REDDO2D_NONE),
              "a find gives the place of a part, and none for a part that is not there");
    (void)named("arm.png", 0u);
    (void)named("arm_0.png", 1u);
    cli_check(sorted(2u, &refused) == REDDO2D_READ, "a name alone can also have frames");
    (void)named("walk_1.png", 0u);
    (void)named("walk_03.png", 1u);
    cli_check((sorted(2u, &refused) == REDDO2D_READ) && (imaged("walk_1") == 0u) && (imaged("walk_03") == 1u) &&
                  (imaged("walk_2") == REDDO2D_NONE) && (imaged("walk") == REDDO2D_NONE),
              "the name of a file with no end finds its part, whatever its number");
    (void)named("walk_1.png", 0u);
    (void)named("walk_01.png", 1u);
    cli_check(sorted(2u, &refused) == REDDO2D_TWICE, "a number twice is a refusal");
    (void)named("arm.png", 0u);
    (void)named("arm.PNG", 1u);
    cli_check(sorted(2u, &refused) == REDDO2D_TWICE, "a part twice is a refusal");
}

static void reads_checked(void)
{
    Color pixels[4] = {0xffff0000u, 0x8000ff00u, 0xff0000ffu, 0x00000000u};
    const Raster raster = {.width = 2u, .height = 2u, .pixels = pixels};
    unsigned char file[1024];
    unsigned long long size = 0u;
    const unsigned int written =
        EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = 2u, .height = 2u, .raster = &raster, .out = file,
                   .room = EMBED_SIZEOF(file), .size_out = &size, .owner = g_view_owner);
    Raster read = {0};
    const unsigned int answer = EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = file, .size = size,
                                           .raster_out = &read, .owner = g_view_owner);
    int same = (written == REDDO2D_READ) && (answer == REDDO2D_READ) && (read.width == 2u) && (read.height == 2u);
    for (unsigned int at = 0u; same && (at < 4u); at += 1u)
    {
        same = read.pixels[at] == pixels[at];
    }
    cli_check(same, "a PNG reads at its own size to the pixels that the writer gave");
    if (read.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(read.pixels, g_view_owner);
    }
    file[1] = 'Q';
    cli_check(EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = file, .size = size, .raster_out = &read,
                         .owner = g_view_owner) == REDDO2D_NUMBER,
              "bytes that are no PNG are a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    names_checked();
    parts_checked();
    reads_checked();
    return cli_on_check();
}
