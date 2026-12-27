// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pack_ground_test.c: the check of the pack by Polygons. The first free place of a mask on the ground is that of a scan
// of each pixel. Two images whose meshes are two halves of a box share that box, and each page has the pixels of both
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pack_ground.h"
#include "../../../../../../includes/reddo/reddo2d/texture_pack.h"
#include "../../../ui/cli/cli_check.h"

// the sides of the ground of the check, and the most sides of its masks
#define CHECK_WIDE 200u
#define CHECK_HIGH 90u
#define CHECK_MASK_WIDE 150u
#define CHECK_MASK_HIGH 20u
#define CHECK_ROUNDS 300u
// the side of an image of the pack, and the most pixels of its page
#define CHECK_SIDE 40u
#define CHECK_PAGE (256u * 256u)

static embed_u64 s_ground[CHECK_HIGH * PACK_GROUND_STRIDE(CHECK_WIDE)];
static unsigned char s_taken[CHECK_HIGH][CHECK_WIDE];
static embed_u64 s_mask[CHECK_MASK_HIGH * PACK_GROUND_WORDS(CHECK_MASK_WIDE)];
static unsigned int s_seed = 12345u;

// the next number of the check, from 0 to below `most`
static unsigned int next_of(unsigned int most)
{
    s_seed = (s_seed * 1103515245u) + 12345u;
    return (s_seed >> 16u) % most;
}

// 1 where the mask of `width` pixels has the pixel `x`, `y`
static int mask_has(const PackMask *mask, unsigned int x, unsigned int y)
{
    return (mask->bits == EMBED_NULL) ||
           (((mask->bits[(y * PACK_GROUND_WORDS(mask->width)) + (x / 64u)] >> (x % 64u)) & 1ULL) != 0ULL);
}

// a mask with one or two runs in each row, or a whole one
static PackMask mask_made(void)
{
    PackMask mask = {1u + next_of(CHECK_MASK_WIDE), 1u + next_of(CHECK_MASK_HIGH), EMBED_NULL};
    if (next_of(4u) == 0u)
    {
        return mask;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_mask, .val = 0u, .bytes = EMBED_SIZEOF(s_mask));
    for (unsigned int run = 0u; run < (2u * mask.height); run += 1u)
    {
        const unsigned int from = next_of(mask.width);
        const unsigned int to = from + 1u + next_of(mask.width - from);
        EMBED_CALL(reddo2d_pack_ground.filled, PackGroundCfg,
                   .bits = s_mask + ((run % mask.height) * PACK_GROUND_WORDS(mask.width)), .from = from, .to = to);
    }
    mask.bits = s_mask;
    return mask;
}

// 1 where the plain map has each pixel of `mask` free at `x`, `y`
static int plain_free(const PackMask *mask, unsigned int x, unsigned int y)
{
    int clear = 1;
    for (unsigned int row = 0u; clear && (row < mask->height); row += 1u)
    {
        for (unsigned int at = 0u; clear && (at < mask->width); at += 1u)
        {
            clear = !mask_has(mask, at, row) || (s_taken[y + row][x + at] == 0u);
        }
    }
    return clear;
}

// the pixels of `mask` at `x`, `y` and their padding taken from the plain map
static void plain_taken(const PackMask *mask, unsigned int x, unsigned int y, const unsigned int *padding)
{
    for (unsigned int down = 0u; down < CHECK_HIGH; down += 1u)
    {
        for (unsigned int across = 0u; across < CHECK_WIDE; across += 1u)
        {
            for (unsigned int row = (down > (y + padding[1])) ? (down - y - padding[1]) : 0u;
                 (row < mask->height) && ((y + row) <= (down + padding[1])); row += 1u)
            {
                for (unsigned int at = (across > (x + padding[0])) ? (across - x - padding[0]) : 0u;
                     (at < mask->width) && ((x + at) <= (across + padding[0])); at += 1u)
                {
                    s_taken[down][across] |= mask_has(mask, at, row) ? 1u : 0u;
                }
            }
        }
    }
}

// 1 where the ground and the plain map have the same pixels
static int plain_same(const PackGround *ground)
{
    int same = 1;
    for (unsigned int y = 0u; y < ground->height; y += 1u)
    {
        for (unsigned int x = 0u; x < ground->width; x += 1u)
        {
            const embed_u64 word = ground->bits[(y * PACK_GROUND_STRIDE(ground->width)) + (x / 64u)];
            same = same && (((word >> (x % 64u)) & 1ULL) == s_taken[y][x]);
        }
    }
    return same;
}

static void ground_checked(void)
{
    PackGround ground = {.width = CHECK_WIDE, .height = CHECK_HIGH, .padding = {3u, 2u}, .bits = s_ground};
    EMBED_CALL(reddo2d_pack_ground.cleared, PackGroundCfg, .ground = &ground);
    int same = 1;
    unsigned int placed = 0u;
    for (unsigned int round = 0u; round < CHECK_ROUNDS; round += 1u)
    {
        const PackMask mask = mask_made();
        unsigned int plain[2] = {0u, 0u};
        int found = 0;
        for (unsigned int y = 0u; !found && ((y + mask.height) <= CHECK_HIGH); y += 1u)
        {
            for (unsigned int x = 0u; !found && ((x + mask.width) <= CHECK_WIDE); x += 1u)
            {
                found = plain_free(&mask, x, y);
                plain[0] = x;
                plain[1] = y;
            }
        }
        unsigned int x = 0u;
        unsigned int y = 0u;
        const int fits = EMBED_CALL(reddo2d_pack_ground.fit, PackGroundCfg, .ground_read = &ground, .mask = mask,
                                    .x_out = &x, .y_out = &y);
        same = same && (fits == found) && (!found || ((x == plain[0]) && (y == plain[1])));
        // a few masks go on the ground, and it stays open for the others
        if (found && (next_of(12u) == 0u))
        {
            EMBED_CALL(reddo2d_pack_ground.taken, PackGroundCfg, .ground = &ground, .mask = mask, .x = x, .y = y);
            plain_taken(&mask, x, y, ground.padding);
            same = same && plain_same(&ground);
            placed += 1u;
        }
    }
    cli_check(same && (placed > 3u), "the first free place of a mask is that of a scan of each pixel");
    unsigned long long pixels = 0ULL;
    const PackMask mask = mask_made();
    for (unsigned int at = 0u; at < (mask.width * mask.height); at += 1u)
    {
        pixels += mask_has(&mask, at % mask.width, at / mask.width) ? 1u : 0u;
    }
    cli_check(EMBED_CALL(reddo2d_pack_ground.counted, PackGroundCfg, .mask = mask) == pixels,
              "the count of a mask is that of its pixels");
}

static Color s_page[CHECK_PAGE];
static Raster s_raster;

// the color of the pixel `x`, `y` of the image `at`
static Color color_of(unsigned int at, unsigned int x, unsigned int y)
{
    return 0xff000000u | ((at + 1u) << 16u) | (y << 8u) | x;
}

static unsigned int half_drawn(void *context, unsigned int at, Raster *raster)
{
    (void)context;
    for (unsigned int pixel = 0u; pixel < (CHECK_SIDE * CHECK_SIDE); pixel += 1u)
    {
        raster->pixels[pixel] = color_of(at, pixel % CHECK_SIDE, pixel / CHECK_SIDE);
    }
    return REDDO2D_READ;
}

static unsigned int half_page_put(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    if ((page != 0u) || (((embed_word)raster->width * raster->height) > CHECK_PAGE))
    {
        return REDDO2D_TOO_LARGE;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_page, .src = raster->pixels,
               .bytes = (embed_word)raster->width * raster->height * EMBED_SIZEOF(Color));
    s_raster = (Raster){.width = raster->width, .height = raster->height, .pixels = s_page};
    return REDDO2D_READ;
}

// the pixels of a page when `images`, two halves of a box and a region, pack by `packing`
static unsigned int halves_packed(unsigned int packing, Reddo2dTextureImage *images)
{
    // the half under the diagonal of the image 5, and the half over the diagonal of the image 6
    static const Reddo2dTextureTriangle s_halves[] = {{5u, {0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f}},
                                                      {6u, {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f}}};
    const Reddo2dPackSettings settings = {.strip_x = 1u,
                                          .strip_y = 1u,
                                          .rotation = 1u,
                                          .most = {256.0, 256.0},
                                          .premultiply = 1u,
                                          .padding = {2.0, 2.0},
                                          .packing = packing};
    unsigned int pages = 0u;
    unsigned int refused = 0u;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        images[at] = (Reddo2dTextureImage){
            .width = CHECK_SIDE, .height = CHECK_SIDE, .kept = {0u, 0u, CHECK_SIDE, CHECK_SIDE}, .masked = 1u};
    }
    const unsigned int answer = EMBED_CALL(
        reddo2d_texture_pack.packed, Reddo2dTexturePackCfg, .settings_read = &settings, .images = images, .count = 2u,
        .draw = half_drawn, .page_put = half_page_put, .triangles_read = s_halves, .triangles = 2u,
        .triangles_base = 5u, .pages_out = &pages, .refused_out = &refused, .owner = g_view_owner);
    return (answer == REDDO2D_READ) ? (s_raster.width * s_raster.height) : 0u;
}

static void halves_checked(void)
{
    Reddo2dTextureImage images[2];
    const unsigned int boxes = halves_packed(REDDO2D_PACKING_RECTANGLES, images);
    const unsigned int polygons = halves_packed(REDDO2D_PACKING_POLYGONS, images);
    cli_check((boxes != 0u) && (polygons != 0u) && ((polygons * 4u) < (boxes * 3u)),
              "two halves of a box share one box with Polygons");
    int kept = 1;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        for (unsigned int pixel = 0u; pixel < (CHECK_SIDE * CHECK_SIDE); pixel += 1u)
        {
            const unsigned int x = pixel % CHECK_SIDE;
            const unsigned int y = pixel / CHECK_SIDE;
            // a pixel that a linear filter reads has its middle less than one pixel from the half
            const int inside = (at == 0u) ? (x <= (y + 1u)) : (y <= (x + 1u));
            const unsigned int across = images[at].x + ((images[at].turned != 0u) ? y : x);
            const unsigned int down = images[at].y + ((images[at].turned != 0u) ? (CHECK_SIDE - 1u - x) : y);
            kept = kept && (!inside || (s_page[(down * s_raster.width) + across] == color_of(at, x, y)));
        }
    }
    cli_check(kept, "a page has each pixel that a triangle reads");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    ground_checked();
    const unsigned long long before = mmgr_owner_in_use(g_view_owner);
    halves_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a pack goes back");
    return cli_on_check();
}
