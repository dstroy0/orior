// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// aseprite_draw_test.c: the check of the frames of Aseprite as they draw. Each pixel of the fixture has the color of
// its raw, its zlib and its linked cel. An import gives its frames on one page. The check writes files of its own
// for the three depths, the opacity, the background, the reference layer, and a cel past the sprite. Others are for the
// groups, alone and one in another.
//
// A cel whose data does not give the bytes of its size is a refusal at its place, and each cell goes back. The samples
// under build/aseprite_samples draw the colors that their cels hold. A sample that is not there has no check
#include "../../../../../../includes/reddo/reddo2d/blend_mode.h"
#include "../../../ui/cli/cli_check.h"
#include "aseprite_file.h"

// the side of the largest sprite that the check draws, and the places of the three cels of the fixture
#define CHECK_SIDE 32u
#define TINY_RAW 232u
#define TINY_ZLIB 274u
#define TINY_LINKED 331u

static Color s_pixels[CHECK_SIDE * CHECK_SIDE];

// the pixels of a file of 32 bits, with the byte of red first and the byte of alpha last
#define FILE_RED 0xff0000ffu
#define FILE_GREEN 0xff00ff00u
#define FILE_BLUE 0xffff0000u
#define FILE_WHITE 0xffffffffu
#define FILE_BLACK 0xff000000u

// The frame `frame` of the file of the check drawn into s_pixels, row after row at the width of the sprite. The answer
// is that of the read or of the draw, with the place of its byte into `at` where that is not EMBED_NULL
static unsigned int drawn(unsigned int frame, unsigned int *at)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_pixels, .val = 0u, .bytes = EMBED_SIZEOF(s_pixels));
    AseDraw draw = {0};
    unsigned int answer = file_read(s_file, s_size);
    answer = (answer == REDDO2D_READ) ? aseprite_draw_begun(&draw, &s_ase, g_view_owner) : answer;
    Raster raster = {.width = s_ase.width, .height = s_ase.height, .pixels = s_pixels};
    answer = (answer == REDDO2D_READ) ? aseprite_frame_drawn(&draw, frame, &raster) : answer;
    if (at != EMBED_NULL)
    {
        *at = s_ase.at;
    }
    aseprite_draw_ended(&draw, g_view_owner);
    file_ended();
    return answer;
}

// whether the first `count` pixels of the last draw are `colors`
static int pixels_are(const Color *colors, unsigned int count)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_pixels, .other = colors, .bytes = count * EMBED_SIZEOF(Color)) ==
           0;
}

static void tiny_put(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_file, .src = s_tiny, .bytes = TINY_BYTES);
    s_size = TINY_BYTES;
}

static void tiny_checked(void)
{
    static const Color s_first[4] = {0xffc86432u, 0xff8b5923u, 0xffc86432u, 0xffc86432u};
    static const Color s_second[4] = {0xffc86432u, 0xffc86432u, 0xffc86432u, 0xffc86432u};
    tiny_put();
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_first, 4u),
              "a zlib cel goes over a raw cel with the blend mode of its layer and its alpha");
    cli_check((drawn(1u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_second, 4u),
              "a linked cel draws the image of its link");
    unsigned int at = 0u;
    cli_check((imported(TINY_BYTES, &at) == REDDO2D_READ) && (at == 0u) && (s_page.pages == 1u) &&
                  (s_page.width == 6u) && (s_page.height == 2u) && (s_page.pixels[0] == 0xffc86432u) &&
                  (s_page.pixels[1] == 0xffc86432u) && (s_page.pixels[2] == 0u) && (s_page.pixels[5] == 0xff8b5923u),
              "an import gives the two frames on one page, in the order of their pixels");
}

// a sprite of 1 by 1 with one layer and one zlib cel of `width` by `height` whose data is `size` bytes of 0
static unsigned int zlib_put(unsigned int width, unsigned int height, unsigned int size)
{
    file_begun(1u, 1u, 1u, 32u, 1u);
    const unsigned int frame = frame_begun(2u, 0u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    const unsigned int cel = cel_begun(0u, 0, 0, 255u, ASE_CEL_ZLIB, 0);
    put(2u, width);
    put(2u, height);
    zeros_put(size);
    part_ended(cel);
    part_ended(frame);
    return cel;
}

// A cel of 20 by 1 whose zlib data gives 65 pixels of one color, with one run past the end of the cel. The data
// is one block of the fixed codes, with a match of 257 bytes or more after its first bytes
static void large_checked(void)
{
    static const unsigned char s_run[] = {0x78, 0x01, 0x63, 0x64, 0x62, 0xfe, 0xcf, 0x38,
                                          0xc2, 0x31, 0x00, 0x6a, 0x42, 0x42, 0x46};
    file_begun(1u, 20u, 1u, 32u, 1u);
    const unsigned int frame = frame_begun(2u, 0u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    const unsigned int cel = cel_begun(0u, 0, 0, 255u, ASE_CEL_ZLIB, 0);
    put(2u, 20u);
    put(2u, 1u);
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_run); at += 1u)
    {
        put(1u, s_run[at]);
    }
    part_ended(cel);
    part_ended(frame);
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_noted == 1u) && (s_noted_at == cel) &&
                  (s_pixels[0] == 0xff010203u) && (s_pixels[1] == 0xff010203u) && (s_pixels[19] == 0xff010203u),
              "zlib data with more bytes than its cel fills the cel to its last pixel");
}

static void damage_checked(void)
{
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    unsigned int at = 0u;
    tiny_put();
    s_file[TINY_LINKED - 17u] ^= 1u;
    static const Color s_whole[4] = {0xffc86432u, 0xff8b5923u, 0xffc86432u, 0xffc86432u};
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_whole, 4u) && (s_noted == 1u) &&
                  (s_reason == REDDO2D_UNREAD) && (s_noted_at == TINY_ZLIB),
              "zlib data with another sum keeps its pixels, and the caller gets the place of its cel");
    cli_check((imported(TINY_BYTES, &at) == REDDO2D_READ) && (at == 0u) && (s_noted == 1u) &&
                  (s_noted_at == TINY_ZLIB) && (s_page.pixels[5] == 0xff8b5923u),
              "an import gives the place of such a cel one time");
    tiny_put();
    s_file[TINY_ZLIB + 24u] = 2u;
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_whole, 4u) && (s_noted == 1u) &&
                  (s_noted_at == TINY_ZLIB),
              "zlib data with fewer bytes than its cel draws the pixels that it has");
    tiny_put();
    s_file[TINY_ZLIB + 22u] = 0u;
    cli_check(drawn(0u, EMBED_NULL) == REDDO2D_READ, "a cel with a side of 0 draws nothing");
    tiny_put();
    s_file[TINY_RAW + 22u] = 1u;
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_noted == 1u) && (s_reason == REDDO2D_UNREAD) &&
                  (s_noted_at == TINY_RAW) && (s_pixels[0] == 0xffc86432u) && (s_pixels[2] == 0xffc86432u),
              "a raw cel with more bytes than those of its size draws its size");
    tiny_put();
    s_file[TINY_RAW + 22u] = 3u;
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_noted == 1u) && (s_pixels[0] == 0xffc86432u) &&
                  (s_pixels[2] == 0xffc86432u) && (s_pixels[3] == 0u),
              "a raw cel with fewer bytes than those of its size draws the pixels that it has");
    const unsigned int cel = zlib_put(65535u, 65535u, 10u);
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_noted == 1u) && (s_noted_at == cel) && (s_pixels[0] == 0u),
              "a cel far larger than its data takes no room for the pixels that it lacks");
    (void)zlib_put(1u, 1u, 0u);
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_noted == 1u) && (s_pixels[0] == 0u),
              "a zlib cel with no data draws nothing");
    large_checked();
    file_begun(1u, 0u, 1u, 32u, 1u);
    part_ended(frame_begun(0u, 0u));
    cli_check(imported(s_size, &at) == REDDO2D_RANGE, "a sprite with a side of 0 is a refusal");
    file_begun(1u, 65535u, 65535u, 32u, 1u);
    part_ended(frame_begun(0u, 0u));
    cli_check((imported(s_size, &at) == REDDO2D_NO_CELL) && (at == 0u), "a sprite larger than the pool is a refusal");
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a draw goes back after a refusal");
}

// A sprite of 2 by 1 with 8 bits a pixel. The first layer is the background, with the clear index 0 over both pixels.
// The second layer has the index 0 and the index 1. The palette of the second frame has another index 1
static void indexes_checked(void)
{
    file_begun(2u, 2u, 1u, 8u, 1u);
    unsigned int frame = frame_begun(5u, 0u);
    for (unsigned int layer = 0u; layer < 2u; layer += 1u)
    {
        layer_put((layer == 0u) ? 9u : 1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
        const unsigned int cel = cel_begun(layer, 0, 0, 255u, ASE_CEL_RAW, 0);
        put(2u, 2u);
        put(2u, 1u);
        put(2u, layer << 8u);
        part_ended(cel);
    }
    const Color colors[2][2] = {{0xff102030u, 0xff405060u}, {0xff102030u, 0x80708090u}};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (at == 1u)
        {
            part_ended(frame);
            frame = frame_begun(3u, 0u);
            linked_put(0u, 0u);
            linked_put(1u, 0u);
        }
        const unsigned int palette = chunk_begun(ASE_CHUNK_PALETTE);
        put(4u, 2u);
        put(4u, at);
        put(4u, 1u);
        zeros_put(8u);
        for (unsigned int entry = at; entry < 2u; entry += 1u)
        {
            const Color color = colors[at][entry];
            put(2u, 0u);
            put(1u, RED_OF(color));
            put(1u, GREEN_OF(color));
            put(1u, BLUE_OF(color));
            put(1u, ALPHA_OF(color));
        }
        part_ended(palette);
    }
    part_ended(frame);
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && pixels_are(colors[0], 2u),
              "the clear index is clear on a layer, and it has its color on the background");
    // 0x70 * 128 / 255 + 0x10 * 127 / 255, and the same for green and blue
    static const Color s_second[2] = {0xff102030u, 0xff405060u};
    cli_check((drawn(1u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_second, 2u),
              "a linked cel takes the palette of the frame that shows it");
}

// a sprite of `width` by 1 with 32 bits a pixel begun, with one frame of `chunks` chunks: the place of the frame
static unsigned int sprite_begun(unsigned int width, unsigned int flags, unsigned int chunks)
{
    file_begun(1u, width, 1u, 32u, flags);
    return frame_begun(chunks, 0u);
}

// The pixels of a green layer under a red one with the flags `flags` and the opacity 128, and a cel of the opacity
// `opacity`. The header has the flags `file`
static Color opacity_drawn(unsigned int file, unsigned int flags, unsigned int opacity)
{
    const unsigned int frame = sprite_begun(1u, file, 4u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "under");
    layer_put(flags, ASE_LAYER_IMAGE, 0u, REDDO2D_BLEND_MULTIPLY, 128u, "over");
    pixel_put(0u, 0, 0, 4u, FILE_GREEN);
    const unsigned int cel = cel_begun(1u, 0, 0, opacity, ASE_CEL_RAW, 0);
    put(2u, 1u);
    put(2u, 1u);
    put(4u, FILE_RED);
    part_ended(cel);
    part_ended(frame);
    return (drawn(0u, EMBED_NULL) == REDDO2D_READ) ? s_pixels[0] : 1u;
}

static void layers_checked(void)
{
    cli_check(opacity_drawn(1u, 1u, 255u) == 0xff007f00u, "a layer has its opacity where the header says so");
    cli_check(opacity_drawn(0u, 1u, 255u) == 0xff000000u, "a layer has no opacity where the header has no flag for it");
    cli_check(opacity_drawn(1u, 1u, 0u) == 0xff00ff00u, "a cel has its opacity too");
    cli_check(opacity_drawn(1u, 9u, 255u) == 0xffff0000u, "the background has no blend mode and no opacity");
    cli_check(opacity_drawn(1u, 65u, 255u) == 0xff00ff00u, "a reference layer does not draw");
    cli_check(opacity_drawn(1u, 0u, 255u) == 0xff00ff00u, "a hidden layer does not draw");
    file_begun(1u, 1u, 1u, 16u, 1u);
    unsigned int frame = frame_begun(2u, 0u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    pixel_put(0u, 0, 0, 2u, 0x8040u);
    part_ended(frame);
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_pixels[0] == 0x80404040u),
              "a pixel of 16 bits is its value and its alpha");
    file_begun(1u, 2u, 2u, 32u, 1u);
    frame = frame_begun(3u, 0u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const embed_i32 place = (at == 0u) ? -1 : 1;
        const unsigned int cel = cel_begun(0u, place, place, 255u, ASE_CEL_RAW, 0);
        put(2u, 2u);
        put(2u, 2u);
        put(4u, FILE_RED);
        put(4u, FILE_GREEN);
        put(4u, FILE_BLUE);
        put(4u, FILE_WHITE);
        part_ended(cel);
    }
    part_ended(frame);
    static const Color s_cut[4] = {0xffffffffu, 0u, 0u, 0xffff0000u};
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_cut, 4u),
              "the part of a cel outside the sprite does not draw");
    // the alpha 1 times the opacity 100 of 255 is below half a step of a byte
    file_begun(1u, 2u, 1u, 32u, 1u);
    frame = frame_begun(3u, 0u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    pixel_put(0u, 0, 0, 4u, FILE_RED);
    const unsigned int faint = cel_begun(0u, 1, 0, 100u, ASE_CEL_RAW, 0);
    put(2u, 1u);
    put(2u, 1u);
    put(4u, 0x010000ffu);
    part_ended(faint);
    part_ended(frame);
    unsigned int at = 0u;
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_pixels[0] == 0xffff0000u) && (s_pixels[1] == 0u) &&
                  (imported(s_size, &at) == REDDO2D_READ) && (s_page.width == 1u) && (s_page.height == 1u),
              "a pixel with no alpha after the round is clear, and the trim leaves it out");
}

// The pixel of a green layer under a group of a red layer and a blue one. The header has the flags `file`, the group
// has the blend mode `blend` and the opacity 128, and the blue layer has the blend mode `inside`
static Color group_drawn(unsigned int file, unsigned int blend, unsigned int inside)
{
    const unsigned int frame = sprite_begun(1u, file, 7u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "under");
    layer_put(1u, ASE_LAYER_GROUP, 0u, blend, 128u, "group");
    layer_put(1u, ASE_LAYER_IMAGE, 1u, 0u, 255u, "red");
    layer_put(1u, ASE_LAYER_IMAGE, 1u, inside, 255u, "blue");
    pixel_put(3u, 0, 0, 4u, FILE_BLUE);
    pixel_put(2u, 0, 0, 4u, FILE_RED);
    pixel_put(0u, 0, 0, 4u, FILE_GREEN);
    part_ended(frame);
    return (drawn(0u, EMBED_NULL) == REDDO2D_READ) ? s_pixels[0] : 1u;
}

// A sprite of 2 by 1 with a layer `a`, a group `g` of the layers `b` and `c`, and a layer `d`. The z-index of `a` is
// `z`. The answer is the first pixel, where all of them have a cel
static Color place_drawn(unsigned int file, embed_i32 z)
{
    const unsigned int frame = sprite_begun(2u, file, 9u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    layer_put(1u, ASE_LAYER_GROUP, 0u, 0u, 255u, "g");
    layer_put(1u, ASE_LAYER_IMAGE, 1u, 0u, 255u, "b");
    layer_put(1u, ASE_LAYER_IMAGE, 1u, 0u, 255u, "c");
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "d");
    pixel_put(0u, 0, z, 4u, FILE_RED);
    pixel_put(2u, 0, 0, 4u, FILE_GREEN);
    pixel_put(3u, 0, 0, 4u, FILE_BLUE);
    pixel_put(4u, 0, 0, 4u, FILE_WHITE);
    part_ended(frame);
    return (drawn(0u, EMBED_NULL) == REDDO2D_READ) ? s_pixels[0] : 1u;
}

static void groups_checked(void)
{
    cli_check(group_drawn(3u, 0u, 0u) == 0xff007f80u, "a group goes over the sprite as one image with its opacity");
    cli_check(group_drawn(1u, 0u, 0u) == 0xff0000ffu, "a group has no opacity where the header has no flag for it");
    cli_check(group_drawn(2u, 0u, 0u) == 0xff0000ffu, "a group has no opacity where no layer has one");
    cli_check(group_drawn(2u, REDDO2D_BLEND_MULTIPLY, 0u) == 0xff000000u, "a group goes on with its blend mode");
    cli_check(group_drawn(1u, REDDO2D_BLEND_MULTIPLY, 0u) == 0xff0000ffu,
              "a group has no blend mode where the header has no flag for it");
    cli_check((group_drawn(2u, 0u, REDDO2D_BLEND_ADDITION) == 0xffff00ffu) &&
                  (group_drawn(1u, 0u, REDDO2D_BLEND_ADDITION) == 0xffff00ffu),
              "a layer of a group mixes with the layers below it");
    // a group in a group, each with the opacity 128, over black
    unsigned int frame = sprite_begun(1u, 3u, 8u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "under");
    layer_put(1u, ASE_LAYER_GROUP, 0u, 0u, 128u, "outer");
    layer_put(1u, ASE_LAYER_GROUP, 1u, 0u, 128u, "inner");
    layer_put(1u, ASE_LAYER_IMAGE, 2u, 0u, 255u, "white");
    layer_put(0u, ASE_LAYER_GROUP, 0u, 0u, 255u, "hidden");
    layer_put(1u, ASE_LAYER_IMAGE, 1u, 0u, 255u, "covered");
    pixel_put(0u, 0, 0, 4u, FILE_BLACK);
    pixel_put(3u, 0, 0, 4u, FILE_WHITE);
    part_ended(frame);
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && (s_pixels[0] == 0xff404040u),
              "a group in a group has the opacity of both");
    // a layer, a group of one layer, a group with no layer, and a layer over the second pixel
    frame = sprite_begun(2u, 3u, 10u);
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "a");
    layer_put(1u, ASE_LAYER_GROUP, 0u, 0u, 255u, "g0");
    layer_put(1u, ASE_LAYER_IMAGE, 1u, 0u, 255u, "b");
    layer_put(1u, ASE_LAYER_GROUP, 0u, 0u, 255u, "g1");
    layer_put(1u, ASE_LAYER_IMAGE, 0u, 0u, 255u, "c");
    pixel_put(0u, 0, 0, 4u, FILE_RED);
    pixel_put(0u, 1, 0, 4u, FILE_RED);
    pixel_put(2u, 0, 0, 4u, FILE_BLUE);
    pixel_put(2u, 1, 0, 4u, FILE_BLUE);
    pixel_put(4u, 1, 0, 4u, FILE_GREEN);
    part_ended(frame);
    static const Color s_order[2] = {0xff0000ffu, 0xff00ff00u};
    cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_order, 2u),
              "a group draws in the place of its layer");
    cli_check((place_drawn(3u, 0) == 0xffffffffu) && (place_drawn(3u, 1) == 0xffffffffu) &&
                  (place_drawn(3u, 2) == 0xffff0000u),
              "a z-index passes a group as one layer where the groups count");
    cli_check((place_drawn(1u, 2) == 0xffffffffu) && (place_drawn(1u, 3) == 0xffffffffu) &&
                  (place_drawn(1u, 4) == 0xffff0000u),
              "a z-index passes each layer of a group where the groups do not count");
}

// the pixel x, y of the frame `frame` of the sample in the file of the check, whose width is `width`
static Color sample_pixel(unsigned int frame, unsigned int width, unsigned int x, unsigned int y)
{
    return (drawn(frame, EMBED_NULL) == REDDO2D_READ) ? s_pixels[(y * width) + x] : 1u;
}

static void samples_checked(void)
{
    if (sample_read("bg-index-3.aseprite"))
    {
        static const Color s_rows[16] = {0u,          0xff9bbc0fu, 0xff9bbc0fu, 0u,          0xff306230u, 0xff306230u,
                                         0xff8bac0fu, 0xff8bac0fu, 0xff306230u, 0xff306230u, 0xff8bac0fu, 0xff8bac0fu,
                                         0u,          0xff9bbc0fu, 0xff9bbc0fu, 0u};
        cli_check((drawn(0u, EMBED_NULL) == REDDO2D_READ) && pixels_are(s_rows, 16u),
                  "the sample with the clear index 3 has its 16 pixels");
    }
    if (sample_read("groups3abc.aseprite"))
    {
        cli_check((sample_pixel(0u, 9u, 0u, 0u) == 0xfffbf236u) && (sample_pixel(0u, 9u, 1u, 1u) == 0u) &&
                      (sample_pixel(0u, 9u, 6u, 4u) == 0xff524b24u) && (sample_pixel(0u, 9u, 3u, 4u) == 0u) &&
                      (sample_pixel(0u, 9u, 0u, 8u) == 0u) && (sample_pixel(0u, 9u, 6u, 8u) == 0u),
                  "the sample with groups draws its six layers that show");
    }
    if (sample_read("tags3.aseprite"))
    {
        cli_check((sample_pixel(5u, 4u, 1u, 0u) == 0xff8f563bu) && (sample_pixel(5u, 4u, 1u, 2u) == 0xffffffffu) &&
                      (sample_pixel(5u, 4u, 0u, 3u) == 0xff76428au) && (sample_pixel(5u, 4u, 0u, 2u) == 0u) &&
                      (sample_pixel(8u, 4u, 3u, 3u) == 0xffffffffu) && (sample_pixel(8u, 4u, 1u, 0u) == 0u),
                  "the sample with links draws the image of each link");
    }
    if (sample_read("point4frames.aseprite"))
    {
        unsigned int at = 0u;
        cli_check((imported(s_size, &at) == REDDO2D_READ) && (s_page.pages == 1u) && (s_page.width == 12u) &&
                      (s_page.height == 5u) && ((s_page.pixels[1] ^ s_page.pixels[8]) == (0xff45283cu ^ 0xffff00b0u)),
                  "the sample with one image at four places has two images on its page");
    }
    static const char *const s_names[] = {"1empty3.aseprite", "2f-index-3x3.aseprite", "abcd.aseprite",
                                          "groups2.aseprite", "link.aseprite",         "point2frames.aseprite"};
    for (unsigned int name = 0u; name < 6u; name += 1u)
    {
        unsigned int at = 0u;
        if (sample_read(s_names[name]))
        {
            cli_check((imported(s_size, &at) == REDDO2D_READ) && (s_page.pages == 1u), s_names[name]);
        }
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    tiny_checked();
    damage_checked();
    indexes_checked();
    layers_checked();
    groups_checked();
    samples_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a draw goes back");
    return cli_on_check();
}
