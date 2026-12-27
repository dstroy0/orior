// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// art_pack_test.c: the check of the pack of the images of an import. Two images with the same pixels have one place,
// and the trim of an image goes on its page. A full image goes first, as it is the tallest. The count of the pages
// comes before the first page, and a pack can have more pages than an atlas holds.
//
// Images of many sizes go on their pages with their padding between them, each pixel at its place. An image with no
// covered pixel keeps one clear pixel. A refusal of a draw or of a page ends the pack, and each cell goes back
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/art_pack.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_IMAGES 600u
#define CHECK_SIDE 8u
#define CHECK_PAGE_SIDE 64u
#define CHECK_PAGES 600u

static Reddo2dArtImage s_images[CHECK_IMAGES];

// What a pack gives to the check. It holds the kind of its images, the draws, the pages with their sizes, and the count
// of the pages at the first page. Then it holds the pages whose pixels are wrong, and the draw and the page that refuse
typedef struct
{
    unsigned int width;
    unsigned int height;
    void (*painted)(unsigned int at, Raster *raster);
    unsigned int draws;
    unsigned int pages;
    unsigned int page_width[CHECK_PAGES];
    unsigned int page_height[CHECK_PAGES];
    unsigned int pages_out;
    unsigned int counted_first;
    unsigned int wrong;
    unsigned int draw_refused;
    unsigned int page_refused;
} CheckPack;

static CheckPack s_pack;

// one pixel at 1, 2 in the images 0 and 1, and the image 2 full
static void three_painted(unsigned int at, Raster *raster)
{
    if (at < 2u)
    {
        raster->pixels[(2u * raster->width) + 1u] = 0xff112233u;
        return;
    }
    for (unsigned int pixel = 0u; pixel < (raster->width * raster->height); pixel += 1u)
    {
        raster->pixels[pixel] = 0xff445566u;
    }
}

// each image full, in a color of its own
static void full_painted(unsigned int at, Raster *raster)
{
    for (unsigned int pixel = 0u; pixel < (raster->width * raster->height); pixel += 1u)
    {
        raster->pixels[pixel] = 0xff000000u + at;
    }
}

// an image that stays clear
static void clear_painted(unsigned int at, Raster *raster)
{
    (void)at;
    (void)raster;
}

// The image `at` as a box of its own size and color, with the image 7 clear. The boxes repeat after 48 images
static void boxes_painted(unsigned int at, Raster *raster)
{
    const unsigned int kind = at % 48u;
    for (unsigned int y = 0u; (kind != 7u) && (y <= (kind / 8u)); y += 1u)
    {
        for (unsigned int x = 0u; x <= (kind % 8u); x += 1u)
        {
            raster->pixels[(y * raster->width) + x] = 0xff000000u + (kind << 8u) + (y * 8u) + x;
        }
    }
}

static unsigned int check_drawn(void *context, unsigned int at, Raster *raster)
{
    CheckPack *const pack = (CheckPack *)context;
    if ((raster->width != pack->width) || (raster->height != pack->height) ||
        (EMBED_CALL(memor.run, MemoriaCfg, .src = raster->pixels,
                    .bytes = (embed_word)raster->width * raster->height * EMBED_SIZEOF(Color),
                    .val = 0u) != ((embed_word)raster->width * raster->height * EMBED_SIZEOF(Color))))
    {
        pack->wrong += 1u;
    }
    pack->draws += 1u;
    pack->painted(at, raster);
    return (pack->draws == pack->draw_refused) ? REDDO2D_UNREAD : REDDO2D_READ;
}

// The page `page` kept as its size, and each image on it compared with its own draw. The page has as many
// covered pixels as its images have together
static unsigned int check_page_put(void *context, unsigned int page, const Raster *raster)
{
    CheckPack *const pack = (CheckPack *)context;
    static Color s_canvas[CHECK_SIDE * CHECK_SIDE];
    pack->counted_first = (page == 0u) ? pack->pages_out : pack->counted_first;
    pack->wrong += (page != pack->pages) ? 1u : 0u;
    pack->page_width[page] = raster->width;
    pack->page_height[page] = raster->height;
    pack->pages += 1u;
    unsigned long long covered = 0ULL;
    for (unsigned int pixel = 0u; pixel < (raster->width * raster->height); pixel += 1u)
    {
        covered += (raster->pixels[pixel] != 0u) ? 1ULL : 0ULL;
    }
    unsigned long long drawn = 0ULL;
    for (unsigned int at = 0u; at < CHECK_IMAGES; at += 1u)
    {
        const Reddo2dArtImage *const image = &s_images[at];
        if ((image->page != page) || (image->width == 0u))
        {
            continue;
        }
        Raster canvas = {.width = pack->width, .height = pack->height, .pixels = s_canvas};
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_canvas, .val = 0u, .bytes = EMBED_SIZEOF(s_canvas));
        pack->painted(at, &canvas);
        for (unsigned int y = 0u; y < image->height; y += 1u)
        {
            const Color *const from = s_canvas + ((embed_word)(image->top + y) * pack->width) + image->left;
            const Color *const on = raster->pixels + ((embed_word)(image->y + y) * raster->width) + image->x;
            pack->wrong += (EMBED_CALL(memor.cmp, MemoriaCfg, .src = from, .other = on,
                                       .bytes = image->width * EMBED_SIZEOF(Color)) != 0)
                               ? 1u
                               : 0u;
            for (unsigned int x = 0u; (image->same == at) && (x < image->width); x += 1u)
            {
                drawn += (from[x] != 0u) ? 1ULL : 0ULL;
            }
        }
    }
    pack->wrong += (covered != drawn) ? 1u : 0u;
    return (pack->pages == pack->page_refused) ? REDDO2D_UNWRITTEN : REDDO2D_READ;
}

// `count` images of `width` by `height` that `painted` draws, packed on pages of `side`: the answer
static unsigned int packed(unsigned int width, unsigned int height, unsigned int count, unsigned int side,
                           void (*painted)(unsigned int at, Raster *raster), unsigned int draw_refused,
                           unsigned int page_refused)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_images, .val = 0u, .bytes = EMBED_SIZEOF(s_images));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_pack, .val = 0u, .bytes = EMBED_SIZEOF(s_pack));
    s_pack.width = width;
    s_pack.height = height;
    s_pack.painted = painted;
    s_pack.draw_refused = draw_refused;
    s_pack.page_refused = page_refused;
    return EMBED_CALL(reddo2d_art_pack.packed, Reddo2dArtPackCfg, .width = width, .height = height, .side = side,
                      .images = s_images, .count = count, .draw = check_drawn, .page_put = check_page_put,
                      .context = &s_pack, .pages_out = &s_pack.pages_out, .owner = g_view_owner);
}

static void three_checked(void)
{
    cli_check(packed(4u, 4u, 3u, 0u, three_painted, 0u, 0u) == REDDO2D_READ, "three images pack");
    const Reddo2dArtImage *const first = &s_images[0];
    const Reddo2dArtImage *const second = &s_images[1];
    const Reddo2dArtImage *const full = &s_images[2];
    cli_check((first->left == 1u) && (first->top == 2u) && (first->width == 1u) && (first->height == 1u),
              "the trim of an image is the box of its covered pixels");
    cli_check((first->same == 0u) && (second->same == 0u) && (full->same == 2u) && (second->page == first->page) &&
                  (second->x == first->x) && (second->y == first->y) && (second->left == 1u) && (second->top == 2u),
              "two images with the same pixels have one place, the place of the first");
    cli_check((full->page == 0u) && (full->x == 0u) && (full->y == 0u) && (full->width == 4u) && (full->height == 4u),
              "the tallest image goes first, at the top left of the first page");
    cli_check((first->page == 0u) && (first->x == 6u) && (first->y == 0u),
              "the next image goes beside it, past the padding");
    cli_check((s_pack.pages == 1u) && (s_pack.pages_out == 1u) && (s_pack.counted_first == 1u) &&
                  (s_pack.page_width[0] == 7u) && (s_pack.page_height[0] == 4u),
              "a page is as large as its images reach, and the count of the pages comes before it");
    cli_check((s_pack.draws == 5u) && (s_pack.wrong == 0u),
              "each draw gets a clear image, and the page holds the pixels of each image at its place");
}

static void pages_checked(void)
{
    cli_check(packed(8u, 8u, CHECK_IMAGES, 8u, full_painted, 0u, 0u) == REDDO2D_READ, "600 full images pack");
    unsigned int alone = 0u;
    for (unsigned int at = 0u; at < CHECK_IMAGES; at += 1u)
    {
        alone += ((s_images[at].x == 0u) && (s_images[at].y == 0u) && (s_images[at].same == at) &&
                  (s_pack.page_width[at] == 8u) && (s_pack.page_height[at] == 8u))
                     ? 1u
                     : 0u;
    }
    cli_check((s_pack.pages == 600u) && (s_pack.pages_out == 600u) && (s_pack.pages > REDDO2D_PAGES) &&
                  (alone == CHECK_IMAGES) && (s_pack.wrong == 0u),
              "a side below an image grows to hold it, and the pages have no bound");
}

static void boxes_checked(void)
{
    cli_check(packed(8u, 6u, 200u, CHECK_PAGE_SIDE, boxes_painted, 0u, 0u) == REDDO2D_READ,
              "images of many sizes pack");
    unsigned int apart = 1u;
    unsigned int repeated = 0u;
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        const Reddo2dArtImage *const one = &s_images[at];
        repeated += (one->same == (at % 48u)) ? 1u : 0u;
        for (unsigned int before = 0u; before < at; before += 1u)
        {
            const Reddo2dArtImage *const other = &s_images[before];
            const int past = ((one->x + one->width + REDDO2D_ART_PACK_PADDING) <= other->x) ||
                             ((other->x + other->width + REDDO2D_ART_PACK_PADDING) <= one->x) ||
                             ((one->y + one->height + REDDO2D_ART_PACK_PADDING) <= other->y) ||
                             ((other->y + other->height + REDDO2D_ART_PACK_PADDING) <= one->y);
            apart = ((one->page != other->page) || (one->same == other->same) || past) ? apart : 0u;
        }
    }
    cli_check((repeated == 200u) && (apart == 1u), "the padding is between each two images of a page");
    cli_check((s_images[7].left == 0u) && (s_images[7].top == 0u) && (s_images[7].width == 1u) &&
                  (s_images[7].height == 1u),
              "an image with no covered pixel keeps one clear pixel");
    cli_check((s_pack.wrong == 0u) && (s_pack.pages == s_pack.pages_out), "each page holds the pixels of its images");
}

static void refusals_checked(void)
{
    cli_check((packed(4u, 4u, 3u, 0u, three_painted, 2u, 0u) == REDDO2D_UNREAD) && (s_pack.pages == 0u) &&
                  (s_pack.draws == 2u),
              "a refusal of the first draw of an image ends the pack");
    cli_check((packed(4u, 4u, 3u, 0u, three_painted, 4u, 0u) == REDDO2D_UNREAD) && (s_pack.pages == 0u),
              "a refusal of the second draw of an image ends the pack");
    cli_check((packed(8u, 8u, 5u, 8u, full_painted, 0u, 2u) == REDDO2D_UNWRITTEN) && (s_pack.pages == 2u) &&
                  (s_pack.pages_out == 5u),
              "a refusal of a page ends the pack");
    cli_check((packed(0u, 4u, 1u, 0u, full_painted, 0u, 0u) == REDDO2D_RANGE) &&
                  (packed(4u, 4u, 1u, REDDO2D_ART_PACK_SIDE_MOST + 1u, full_painted, 0u, 0u) == REDDO2D_RANGE) &&
                  (packed(REDDO2D_PNG_SIDE + 1u, 1u, 1u, 0u, full_painted, 0u, 0u) == REDDO2D_TOO_LARGE),
              "a side of 0, a side past a skyline and a trim past a PNG are refusals");
    // the bytes of an image with two sides of 2^31 are 2^64
    cli_check((packed(0x80000000u, 0x80000000u, 1u, 0u, clear_painted, 1u, 0u) == REDDO2D_NO_CELL) &&
                  (s_pack.draws == 0u),
              "an image whose bytes pass 64 bits has no cell, and no draw");
    cli_check((packed(4u, 4u, 0u, 0u, full_painted, 0u, 0u) == REDDO2D_READ) && (s_pack.pages == 0u) &&
                  (s_pack.draws == 0u),
              "no image gives no page");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    three_checked();
    pages_checked();
    boxes_checked();
    refusals_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a pack goes back, after a refusal too");
    return cli_on_check();
}
