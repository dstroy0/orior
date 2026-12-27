// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// art_pack.c: the pack of the images of an import, in the shape of the pack of a bake (bake_pack.c). A sort puts the
// images in the order of their heights once, tallest first. The images with the same pixels then stand side by side,
// and the first of them has the place of all of them.
//
// The pack fills one page after the other on one skyline (skyline.h). A page takes each image without a place that fits
// it, in the order of the sort. Thus the first page with room gets each image, and no table has a bound of pages. A
// second sort puts the images in the order of their pages, and the draw of the pages is one walk
#include "art_pack.h"
#include "../../graphics/compositor/skyline.h"
#include "../../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"

// An image in the order of the pack: its height, its width and the digest of its pixels. Then its place among the
// images, and its page
typedef struct
{
    unsigned int height;
    unsigned int width;
    unsigned char digest[BLAKE3_BYTES];
    unsigned int image;
    unsigned int page;
} ArtPackOrder;

// the cells of a pack, in the order that it takes them
typedef struct
{
    Color *canvas;
    void *order_cell;
    Color *page;
} ArtPackCells;

// A pack: its call and its cells. Then the order of the images and the room that a sort writes, and the skyline of the
// page that fills. Then the side of a page, and the count of the pages
typedef struct
{
    const Reddo2dArtPackCfg *args;
    ArtPackCells cells;
    ArtPackOrder *orders;
    ArtPackOrder *scratch;
    Skyline skyline;
    unsigned int side;
    unsigned int pages;
} ArtPack;

// the cells of the pack given back, the last one first
static void art_pack_ended(ArtPackCells *cells, const CellOwner *owner)
{
    void *const taken[] = {cells->page, cells->order_cell, cells->canvas};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (taken[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(taken[at], owner);
        }
    }
}

// the order of two images: the taller first, then the wider, then by their digests, then the first of the table
static int art_pack_order(const void *left, const void *right)
{
    const ArtPackOrder *const one = (const ArtPackOrder *)left;
    const ArtPackOrder *const other = (const ArtPackOrder *)right;
    if (one->height != other->height)
    {
        return (one->height > other->height) ? -1 : 1;
    }
    if (one->width != other->width)
    {
        return (one->width > other->width) ? -1 : 1;
    }
    // the difference of two bytes fits an int
    const int digests =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->digest, .other = other->digest, .bytes = BLAKE3_BYTES);
    if (digests != 0)
    {
        return digests;
    }
    return (one->image < other->image) ? -1 : ((one->image > other->image) ? 1 : 0);
}

// the order of two images with a place: by their pages, then the first of the table
static int art_pack_page_order(const void *left, const void *right)
{
    const ArtPackOrder *const one = (const ArtPackOrder *)left;
    const ArtPackOrder *const other = (const ArtPackOrder *)right;
    if (one->page != other->page)
    {
        return (one->page < other->page) ? -1 : 1;
    }
    return (one->image < other->image) ? -1 : ((one->image > other->image) ? 1 : 0);
}

// whether two images in the order of the pack have the same size and the same pixels
static int art_pack_same(const ArtPackOrder *one, const ArtPackOrder *other)
{
    return (one->height == other->height) && (one->width == other->width) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->digest, .other = other->digest, .bytes = BLAKE3_BYTES) == 0);
}

// whether a trim of `width` by `height` with its padding passes the skyline, and so has a page of its own
static int art_pack_alone(unsigned int width, unsigned int height)
{
    return ((width + REDDO2D_ART_PACK_PADDING) > REDDO2D_ART_PACK_SIDE_MOST) ||
           ((height + REDDO2D_ART_PACK_PADDING) > REDDO2D_ART_PACK_SIDE_MOST);
}

// the image `at` drawn into the canvas, which goes clear first: the answer of the draw
static unsigned int art_pack_drawn(ArtPack *pack, unsigned int at, Raster *canvas)
{
    const Reddo2dArtPackCfg *const args = pack->args;
    *canvas = (Raster){.width = args->width, .height = args->height, .pixels = pack->cells.canvas};
    // the canvas is in the pool, and so its bytes fit a size
    EMBED_CALL(memor.set, MemoriaCfg, .dst = canvas->pixels, .val = 0u,
               .bytes = (embed_word)args->width * args->height * EMBED_SIZEOF(Color));
    return args->draw(args->context, at, canvas);
}

// Each image drawn once, with its trim and the digest of its pixels into its record. The side of a page grows to the
// greatest side of a trim with its padding. The answer is REDDO2D_READ, the refusal of a draw, or REDDO2D_TOO_LARGE for
// a trim past REDDO2D_PNG_SIDE
static unsigned int art_pack_measured(ArtPack *pack)
{
    const Reddo2dArtPackCfg *const args = pack->args;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        Raster canvas;
        const unsigned int answer = art_pack_drawn(pack, at, &canvas);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        unsigned int box[4];
        if (bake_covered(&canvas, EMBED_NULL, box) == 0u)
        {
            box[0] = 0u;
            box[1] = 0u;
            box[2] = 1u;
            box[3] = 1u;
        }
        if ((box[2] > REDDO2D_PNG_SIDE) || (box[3] > REDDO2D_PNG_SIDE))
        {
            return REDDO2D_TOO_LARGE;
        }
        Reddo2dArtImage *const image = &args->images[at];
        *image = (Reddo2dArtImage){
            .left = box[0], .top = box[1], .width = box[2], .height = box[3], .page = REDDO2D_NONE, .same = at};
        Blake3 digest;
        blake3_begun(&digest);
        for (unsigned int line = 0u; line < box[3]; line += 1u)
        {
            // a row of the canvas widens to a size
            blake3_taken(&digest, canvas.pixels + ((embed_word)(box[1] + line) * canvas.width) + box[0],
                         (embed_word)box[2] * EMBED_SIZEOF(Color));
        }
        blake3_digest(&digest, image->digest);
        const unsigned int greatest = ((box[2] > box[3]) ? box[2] : box[3]) + REDDO2D_ART_PACK_PADDING;
        pack->side = (!art_pack_alone(box[2], box[3]) && (greatest > pack->side)) ? greatest : pack->side;
    }
    return REDDO2D_READ;
}

// The cell of the orders, of the room of their sort and of the skyline, laid out, with the order of each image. The
// answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int art_pack_laid(ArtPack *pack)
{
    const Reddo2dArtPackCfg *const args = pack->args;
    // The count of the images widens before the product. The slots of a side of REDDO2D_ART_PACK_SIDE_MOST at most fit
    // a size
    const unsigned long long orders = (((unsigned long long)args->count * EMBED_SIZEOF(ArtPackOrder)) + 7ULL) & ~7ULL;
    const unsigned long long slots = SKYLINE_SLOTS(pack->side) * EMBED_SIZEOF(embed_u16);
    pack->cells.order_cell =
        g_platform_guard->temporary_buf_alloc((embed_word)((2ULL * orders) + (3ULL * slots)), args->owner);
    if (pack->cells.order_cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned char *const cell = (unsigned char *)pack->cells.order_cell;
    unsigned char *const segments = cell + (2ULL * orders);
    pack->orders = (ArtPackOrder *)(void *)cell;
    pack->scratch = (ArtPackOrder *)(void *)(cell + orders);
    pack->skyline = (Skyline){.segment_x = (embed_u16 *)(void *)segments,
                              .segment_y = (embed_u16 *)(void *)(segments + slots),
                              .segment_width = (embed_u16 *)(void *)(segments + (2ULL * slots)),
                              .page_width = pack->side,
                              .page_height = pack->side};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dArtImage *const image = &args->images[at];
        ArtPackOrder *const order = &pack->orders[at];
        *order = (ArtPackOrder){.height = image->height, .width = image->width, .image = at, .page = REDDO2D_NONE};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = order->digest, .src = image->digest, .bytes = BLAKE3_BYTES);
    }
    return REDDO2D_READ;
}

// The page `page` filled with each image without a place that fits it, from the order `from` on. A trim that passes the
// skyline goes on an empty page alone. The answer is the count of the images that got a place, 1 or more
static unsigned int art_pack_page_filled(ArtPack *pack, unsigned int page, unsigned int from)
{
    Skyline *const skyline = &pack->skyline;
    EMBED_CALL(compositor_skyline.cleared, SkylineCfg, .skyline = skyline);
    unsigned int placed = 0u;
    int alone = 0;
    for (unsigned int at = from; !alone && (at < pack->args->count); at += 1u)
    {
        ArtPackOrder *const order = &pack->orders[at];
        Reddo2dArtImage *const image = &pack->args->images[order->image];
        const int past = art_pack_alone(order->width, order->height);
        if ((image->same != order->image) || (order->page != REDDO2D_NONE) || (past && (placed != 0u)))
        {
            continue;
        }
        const embed_u32 width = order->width + REDDO2D_ART_PACK_PADDING;
        const embed_u32 height = order->height + REDDO2D_ART_PACK_PADDING;
        embed_u32 x = 0u;
        embed_u32 y = 0u;
        const embed_u32 segment = past ? 0u
                                       : EMBED_CALL(compositor_skyline.fit, SkylineCfg, .skyline_read = skyline,
                                                    .width = width, .height = height, .x_out = &x, .y_out = &y);
        if (segment >= skyline->segments)
        {
            continue;
        }
        if (!past)
        {
            EMBED_CALL(compositor_skyline.taken, SkylineCfg, .skyline = skyline, .width = width, .height = height,
                       .at = segment, .y_out = &y);
        }
        order->page = page;
        image->page = page;
        image->x = x;
        image->y = y;
        placed += 1u;
        alone = past;
    }
    return placed;
}

// Each image put on its page, and the count of the pages into the pack. An image with the pixels of one before it takes
// the place of that one
static void art_pack_placed(ArtPack *pack)
{
    const Reddo2dArtPackCfg *const args = pack->args;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = pack->orders, .bytes = EMBED_SIZEOF(ArtPackOrder),
                     .scratch = pack->scratch, .count = args->count, .order = art_pack_order);
    unsigned int left = (args->count != 0u) ? 1u : 0u;
    for (unsigned int at = 1u; at < args->count; at += 1u)
    {
        const int same = art_pack_same(&pack->orders[at - 1u], &pack->orders[at]);
        args->images[pack->orders[at].image].same =
            same ? args->images[pack->orders[at - 1u].image].same : pack->orders[at].image;
        left += same ? 0u : 1u;
    }
    unsigned int from = 0u;
    while (left != 0u)
    {
        // an empty page holds the first image without a place, as its side is the greatest of the sides
        left -= art_pack_page_filled(pack, pack->pages, from);
        pack->pages += 1u;
        while ((from < args->count) && ((pack->orders[from].page != REDDO2D_NONE) ||
                                        (args->images[pack->orders[from].image].same != pack->orders[from].image)))
        {
            from += 1u;
        }
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        Reddo2dArtImage *const image = &args->images[at];
        const Reddo2dArtImage *const first = &args->images[image->same];
        image->page = first->page;
        image->x = first->x;
        image->y = first->y;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = pack->orders, .bytes = EMBED_SIZEOF(ArtPackOrder),
                     .scratch = pack->scratch, .count = args->count, .order = art_pack_page_order);
}

// the trim of `image` drawn again and copied onto `page` at its place: REDDO2D_READ, or the refusal of the draw
static unsigned int art_pack_copied(ArtPack *pack, unsigned int at, const Raster *page)
{
    const Reddo2dArtImage *const image = &pack->args->images[at];
    Raster canvas;
    const unsigned int answer = art_pack_drawn(pack, at, &canvas);
    for (unsigned int line = 0u; (answer == REDDO2D_READ) && (line < image->height); line += 1u)
    {
        // a row of the canvas and a row of the page widen to a size
        EMBED_CALL(memor.cpy, MemoriaCfg,
                   .dst = page->pixels + ((embed_word)(image->y + line) * page->width) + image->x,
                   .src = canvas.pixels + ((embed_word)(image->top + line) * canvas.width) + image->left,
                   .bytes = (embed_word)image->width * EMBED_SIZEOF(Color));
    }
    return answer;
}

// The page `page`, whose images are the orders from `from` to before `end`, made in a cell at its extent and given to
// the caller. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a draw or of the caller
static unsigned int art_pack_page_put(ArtPack *pack, unsigned int page, unsigned int from, unsigned int end)
{
    const Reddo2dArtPackCfg *const args = pack->args;
    Raster raster = {0};
    for (unsigned int at = from; at < end; at += 1u)
    {
        const Reddo2dArtImage *const image = &args->images[pack->orders[at].image];
        raster.width = ((image->x + image->width) > raster.width) ? (image->x + image->width) : raster.width;
        raster.height = ((image->y + image->height) > raster.height) ? (image->y + image->height) : raster.height;
    }
    // a side of a page is REDDO2D_ART_PACK_SIDE_MOST or REDDO2D_PNG_SIDE at most, and so its bytes fit a size
    const embed_word bytes = (embed_word)raster.width * raster.height * EMBED_SIZEOF(Color);
    pack->cells.page = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (pack->cells.page == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    raster.pixels = pack->cells.page;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = raster.pixels, .val = 0u, .bytes = bytes);
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = from; (answer == REDDO2D_READ) && (at < end); at += 1u)
    {
        answer = art_pack_copied(pack, pack->orders[at].image, &raster);
    }
    answer = (answer == REDDO2D_READ) ? args->page_put(args->context, page, &raster) : answer;
    g_platform_guard->buf_release(pack->cells.page, args->owner);
    pack->cells.page = EMBED_NULL;
    return answer;
}

// Each page made and given to the caller. The orders without a page of their own stand after the last page, as
// REDDO2D_NONE is past each page. The answer is REDDO2D_READ, or the first refusal of a page
static unsigned int art_pack_pages_put(ArtPack *pack)
{
    unsigned int answer = REDDO2D_READ;
    unsigned int from = 0u;
    for (unsigned int page = 0u; (answer == REDDO2D_READ) && (page < pack->pages); page += 1u)
    {
        unsigned int end = from;
        while ((end < pack->args->count) && (pack->orders[end].page == page))
        {
            end += 1u;
        }
        answer = art_pack_page_put(pack, page, from, end);
        from = end;
    }
    return answer;
}

unsigned int reddo2d_art_packed(const Reddo2dArtPackCfg *args)
{
    *args->pages_out = 0u;
    if ((args->width == 0u) || (args->height == 0u) || (args->side > REDDO2D_ART_PACK_SIDE_MOST))
    {
        return REDDO2D_RANGE;
    }
    if (args->count == 0u)
    {
        return REDDO2D_READ;
    }
    ArtPack pack = {.args = args, .side = (args->side == 0u) ? REDDO2D_ART_PACK_SIDE : args->side};
    // The product of two sides fits 64 bits, but its bytes can pass a size. No pool has a cell for such an image
    const unsigned long long pixels = (unsigned long long)args->width * args->height;
    pack.cells.canvas =
        (pixels <= (MMGR_WORD_MAX / EMBED_SIZEOF(Color)))
            ? g_platform_guard->temporary_buf_alloc((embed_word)pixels * EMBED_SIZEOF(Color), args->owner)
            : EMBED_NULL;
    unsigned int answer = (pack.cells.canvas != EMBED_NULL) ? art_pack_measured(&pack) : REDDO2D_NO_CELL;
    answer = (answer == REDDO2D_READ) ? art_pack_laid(&pack) : answer;
    if (answer == REDDO2D_READ)
    {
        art_pack_placed(&pack);
        *args->pages_out = pack.pages;
        answer = art_pack_pages_put(&pack);
    }
    art_pack_ended(&pack.cells, args->owner);
    return answer;
}
