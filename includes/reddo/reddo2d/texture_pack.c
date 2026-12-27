// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// texture_pack.c: the texture packer of Spine. A first walk draws each image and finds the box that stays of it, with
// the digest of the pixels in that box. A sort by the digests puts the images with the same pixels side by side.
// The first of them has the place of all of them. The boxes of those images go on pages (pack_rects.h). A second walk
// draws the images of each page again and puts them on it (texture_page.h).
//
// With Polygons, the first walk makes the masks of the images too, and the second walk puts the pixels of the masks
// alone (texture_mask.h)
#include "texture_pack.h"
#include "../../codecs/blake3/blake3.h"
#include "../../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "pack_rects.h"
#include "png_write.h"
#include "texture_mask.h"
#include "texture_page.h"

// an image in the order of the digests: the digest and the size of its box, and its place in the table
typedef struct
{
    unsigned char digest[BLAKE3_BYTES];
    unsigned int width;
    unsigned int height;
    unsigned int image;
} TextureOrder;

// A pack: its call, the cell of the canvas and the cell of the tables. The tables are the orders, the room of their
// sort, the boxes, the image of each box, and the pages. Then comes the count of the boxes. With Polygons, `masks` has
// the mask of each image, EMBED_NULL for an image that takes its box. `bits` is the next free word of the same cell
typedef struct
{
    const Reddo2dTexturePackCfg *args;
    const embed_u64 **masks;
    embed_u64 *bits;
    Color *canvas;
    void *tables;
    TextureOrder *orders;
    TextureOrder *scratch;
    Reddo2dPackRect *rects;
    unsigned int *owners;
    Reddo2dPackPage *pages;
    unsigned int rects_count;
} TexturePack;

// the image `at` drawn into `canvas`, which has its size and goes clear first: the answer of the draw
static unsigned int texture_drawn(const TexturePack *pack, unsigned int at, Raster *canvas)
{
    const Reddo2dTexturePackCfg *const args = pack->args;
    const Reddo2dTextureImage *const image = &args->images[at];
    *canvas = (Raster){.width = image->width, .height = image->height, .pixels = pack->canvas};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = canvas->pixels, .val = 0u,
               .bytes = (embed_word)image->width * image->height * EMBED_SIZEOF(Color));
    *args->refused_out = at;
    const unsigned int answer = args->draw(args->context, at, canvas);
    *args->refused_out = (answer == REDDO2D_READ) ? REDDO2D_NONE : at;
    return answer;
}

// The box of the pixels of `canvas` whose alpha is `threshold` or more, into `box` as its left, its top, its right and
// its foot. 1, or 0 for no such pixel
static int texture_covered(const Raster *canvas, unsigned int threshold, unsigned int *box)
{
    unsigned int covered[4];
    if (bake_covered(canvas, EMBED_NULL, covered) == 0u)
    {
        return 0;
    }
    box[0] = canvas->width;
    box[1] = canvas->height;
    box[2] = 0u;
    box[3] = 0u;
    for (unsigned int line = covered[1]; line < (covered[1] + covered[3]); line += 1u)
    {
        const Color *const row = canvas->pixels + ((embed_word)line * canvas->width);
        unsigned int first = canvas->width;
        unsigned int end = 0u;
        for (unsigned int at = covered[0]; at < (covered[0] + covered[2]); at += 1u)
        {
            const int hit = ALPHA_OF(row[at]) >= threshold;
            first = (hit && (at < first)) ? at : first;
            end = hit ? (at + 1u) : end;
        }
        box[0] = (first < box[0]) ? first : box[0];
        box[1] = ((end != 0u) && (line < box[1])) ? line : box[1];
        box[2] = (end > box[2]) ? end : box[2];
        box[3] = (end != 0u) ? (line + 1u) : box[3];
    }
    return box[2] != 0u;
}

// The box that stays of the image `at`, which `canvas` holds, put into its record. 1, or 0 for an image that Ignore
// blank images leaves out
static int texture_stripped(const TexturePack *pack, unsigned int at, const Raster *canvas)
{
    const Reddo2dPackSettings *const settings = pack->args->settings_read;
    Reddo2dTextureImage *const image = &pack->args->images[at];
    // an alpha of 0 is always whitespace, and a threshold past 255 leaves no pixel
    const double given = settings->alpha_threshold;
    const unsigned int threshold = (given >= 256.0) ? 256u : ((given > 1.0) ? (unsigned int)given : 1u);
    unsigned int box[4] = {0u, 0u, 0u, 0u};
    const int covered = texture_covered(canvas, threshold, box);
    const int counted = covered && (image->covered != 0u);
    const int kept = (image->kept[2] > image->kept[0]) && (image->kept[3] > image->kept[1]);
    if (!covered && (settings->ignore_blank != 0u))
    {
        return 0;
    }
    if (image->patch != 0u)
    {
        image->left = 0u;
        image->top = 0u;
        image->trim_width = image->width;
        image->trim_height = image->height;
        return 1;
    }
    if (kept)
    {
        box[0] = (counted && (box[0] < image->kept[0])) ? box[0] : image->kept[0];
        box[1] = (counted && (box[1] < image->kept[1])) ? box[1] : image->kept[1];
        box[2] = (counted && (box[2] > image->kept[2])) ? box[2] : image->kept[2];
        box[3] = (counted && (box[3] > image->kept[3])) ? box[3] : image->kept[3];
    }
    else if (!covered)
    {
        // an image with no pixel that stays keeps one clear pixel
        box[0] = 0u;
        box[1] = 0u;
        box[2] = 1u;
        box[3] = 1u;
    }
    // the box is inside the image, also where the caller keeps a box past it
    box[2] = (box[2] < image->width) ? box[2] : image->width;
    box[3] = (box[3] < image->height) ? box[3] : image->height;
    box[0] = (box[0] < box[2]) ? box[0] : (box[2] - 1u);
    box[1] = (box[1] < box[3]) ? box[1] : (box[3] - 1u);
    image->left = (settings->strip_x != 0u) ? box[0] : 0u;
    image->top = (settings->strip_y != 0u) ? box[1] : 0u;
    image->trim_width = (settings->strip_x != 0u) ? (box[2] - box[0]) : image->width;
    image->trim_height = (settings->strip_y != 0u) ? (box[3] - box[1]) : image->height;
    return 1;
}

// The mask of the image `at` made from its triangles, with the turned mask after it. An image that takes each pixel of
// its box has no mask
static void texture_masked(TexturePack *pack, unsigned int at)
{
    const Reddo2dTexturePackCfg *const args = pack->args;
    const Reddo2dTextureImage *const image = &args->images[at];
    if ((pack->masks == EMBED_NULL) || (image->masked == 0u))
    {
        return;
    }
    const unsigned int number = args->triangles_base + at;
    const unsigned int first = texture_mask_first(args->triangles_read, args->triangles, number);
    const unsigned int end = texture_mask_first(args->triangles_read, args->triangles, number + 1u);
    texture_mask_drawn(image, args->triangles_read + first, end - first, pack->bits);
    const PackMask mask = {image->trim_width, image->trim_height, pack->bits};
    const unsigned long long taken = EMBED_CALL(reddo2d_pack_ground.counted, PackGroundCfg, .mask = mask);
    // an image with no triangle keeps its box, as nothing says what of it shows
    if ((taken != 0ULL) && (taken != ((unsigned long long)mask.width * mask.height)))
    {
        embed_u64 *const turned = pack->bits + texture_mask_words(mask.width, mask.height);
        texture_mask_turned(&mask, turned);
        pack->masks[at] = pack->bits;
        pack->bits = turned + texture_mask_words(mask.height, mask.width);
    }
}

// Each image drawn once, with the box that stays into its record. An order with the digest of the pixels of that box
// goes into the table, for each image that stays. The answer is REDDO2D_READ, or the refusal of a draw
static unsigned int texture_measured(TexturePack *pack)
{
    const Reddo2dTexturePackCfg *const args = pack->args;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        Reddo2dTextureImage *const image = &args->images[at];
        Raster canvas;
        const unsigned int answer = texture_drawn(pack, at, &canvas);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        image->page = REDDO2D_NONE;
        image->same = at;
        image->turned = 0u;
        if (!texture_stripped(pack, at, &canvas))
        {
            continue;
        }
        TextureOrder *const order = &pack->orders[pack->rects_count];
        *order = (TextureOrder){.width = image->trim_width, .height = image->trim_height, .image = at};
        Blake3 digest;
        blake3_begun(&digest);
        // a ninepatch is the same as another ninepatch alone, as its place does not turn
        blake3_taken(&digest, &image->patch, EMBED_SIZEOF(image->patch));
        for (unsigned int line = 0u; line < image->trim_height; line += 1u)
        {
            // a row of the canvas widens to a size
            blake3_taken(&digest, canvas.pixels + ((embed_word)(image->top + line) * canvas.width) + image->left,
                         (embed_word)image->trim_width * EMBED_SIZEOF(Color));
        }
        texture_masked(pack, at);
        const embed_u64 *const mask = (pack->masks != EMBED_NULL) ? pack->masks[at] : EMBED_NULL;
        if (mask != EMBED_NULL)
        {
            // two images with the same pixels and other triangles are two images
            blake3_taken(&digest, mask,
                         texture_mask_words(image->trim_width, image->trim_height) * EMBED_SIZEOF(embed_u64));
        }
        blake3_digest(&digest, order->digest);
        pack->rects_count += 1u;
    }
    return REDDO2D_READ;
}

// 1 where two orders have the same size and the same pixels
static int texture_same(const TextureOrder *one, const TextureOrder *other)
{
    return (one->width == other->width) && (one->height == other->height) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->digest, .other = other->digest, .bytes = BLAKE3_BYTES) == 0);
}

// the order of two images: by their digests, then by their widths, then the first of the table
static int texture_order(const void *left, const void *right)
{
    const TextureOrder *const one = (const TextureOrder *)left;
    const TextureOrder *const other = (const TextureOrder *)right;
    // the difference of two bytes fits an int
    const int digests =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->digest, .other = other->digest, .bytes = BLAKE3_BYTES);
    if (digests != 0)
    {
        return digests;
    }
    if (one->width != other->width)
    {
        return (one->width < other->width) ? -1 : 1;
    }
    return (one->image < other->image) ? -1 : ((one->image > other->image) ? 1 : 0);
}

// The first image of the same pixels put into the record of each image. With no Alias, each image is its own
static void texture_joined(const TexturePack *pack)
{
    if (pack->args->settings_read->alias == 0u)
    {
        return;
    }
    Reddo2dTextureImage *const images = pack->args->images;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = pack->orders, .bytes = EMBED_SIZEOF(TextureOrder),
                     .scratch = pack->scratch, .count = pack->rects_count, .order = texture_order);
    for (unsigned int at = 1u; at < pack->rects_count; at += 1u)
    {
        const TextureOrder *const order = &pack->orders[at];
        images[order->image].same =
            texture_same(order - 1, order) ? images[(order - 1)->image].same : images[order->image].same;
    }
}

// Each image put on its page. The boxes go in the order of the table of the caller, as a grid shows them in that order.
// The answer is REDDO2D_READ, or a refusal of the boxes with the place of its image in `refused_out`
static unsigned int texture_placed(TexturePack *pack)
{
    const Reddo2dTexturePackCfg *const args = pack->args;
    // an image that stays has a width, and one that Ignore blank images leaves out has none
    pack->rects_count = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dTextureImage *const image = &args->images[at];
        if ((image->trim_width != 0u) && (image->same == at))
        {
            const embed_u64 *const mask = (pack->masks != EMBED_NULL) ? pack->masks[at] : EMBED_NULL;
            const embed_word words = texture_mask_words(image->trim_width, image->trim_height);
            pack->rects[pack->rects_count] =
                (Reddo2dPackRect){.width = image->trim_width,
                                  .height = image->trim_height,
                                  .upright = image->patch,
                                  .mask = mask,
                                  .turned_mask = (mask != EMBED_NULL) ? (mask + words) : EMBED_NULL};
            pack->owners[pack->rects_count] = at;
            pack->rects_count += 1u;
        }
    }
    unsigned int refused = REDDO2D_NONE;
    const unsigned int answer =
        EMBED_CALL(reddo2d_pack_rects.put, Reddo2dPackRectsCfg, .settings_read = args->settings_read,
                   .rects = pack->rects, .count = pack->rects_count, .pages = pack->pages, .pages_out = args->pages_out,
                   .refused_out = &refused, .owner = args->owner);
    *args->refused_out = (refused != REDDO2D_NONE) ? pack->owners[refused] : REDDO2D_NONE;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < pack->rects_count); at += 1u)
    {
        const Reddo2dPackRect *const rect = &pack->rects[at];
        Reddo2dTextureImage *const image = &args->images[pack->owners[at]];
        image->page = rect->page;
        image->x = rect->x;
        image->y = rect->y;
        image->turned = rect->turned;
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < args->count); at += 1u)
    {
        Reddo2dTextureImage *const image = &args->images[at];
        const Reddo2dTextureImage *const first = &args->images[image->same];
        image->page = first->page;
        image->x = first->x;
        image->y = first->y;
        image->turned = first->turned;
    }
    return answer;
}

// The page `page` made in a cell and given to the caller. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal
// of a draw or of the caller
static unsigned int texture_page_put(const TexturePack *pack, unsigned int page)
{
    const Reddo2dTexturePackCfg *const args = pack->args;
    Raster raster = {.width = pack->pages[page].width, .height = pack->pages[page].height};
    // a side of a page is REDDO2D_PNG_SIDE at most, and its bytes fit a size
    const embed_word bytes = (embed_word)raster.width * raster.height * EMBED_SIZEOF(Color);
    raster.pixels = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
    if (raster.pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = raster.pixels, .val = 0u, .bytes = bytes);
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < pack->rects_count); at += 1u)
    {
        if (pack->rects[at].page == page)
        {
            Raster canvas;
            answer = texture_drawn(pack, pack->owners[at], &canvas);
            if (answer == REDDO2D_READ)
            {
                texture_image_put(args->settings_read, &args->images[pack->owners[at]], &canvas, pack->rects[at].mask,
                                  &raster);
            }
        }
    }
    answer = (answer == REDDO2D_READ) ? texture_page_ended(args, page, &raster) : answer;
    answer = (answer == REDDO2D_READ) ? args->page_put(args->context, page, &raster) : answer;
    g_platform_guard->buf_release(raster.pixels, args->owner);
    return answer;
}

// The cells of the pack taken: the canvas for the image with the most pixels, and the tables. The answer is
// REDDO2D_READ, REDDO2D_NO_CELL, or REDDO2D_RANGE with the place of the image in `refused_out`
static unsigned int texture_begun(TexturePack *pack)
{
    const Reddo2dTexturePackCfg *const args = pack->args;
    embed_word pixels = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        Reddo2dTextureImage *const image = &args->images[at];
        if ((image->width == 0u) || (image->height == 0u) || (image->width > REDDO2D_PNG_SIDE) ||
            (image->height > REDDO2D_PNG_SIDE))
        {
            *args->refused_out = at;
            return REDDO2D_RANGE;
        }
        image->trim_width = 0u;
        image->trim_height = 0u;
        const embed_word own = (embed_word)image->width * image->height;
        pixels = (own > pixels) ? own : pixels;
    }
    // the count widens before the products, and the images of a pack are far below 2^28
    const embed_word count = args->count;
    const embed_word orders = ((count * EMBED_SIZEOF(TextureOrder)) + 7u) & ~(embed_word)7u;
    const embed_word rects = count * EMBED_SIZEOF(Reddo2dPackRect);
    const embed_word pages = count * EMBED_SIZEOF(Reddo2dPackPage);
    pack->canvas = g_platform_guard->temporary_buf_alloc(pixels * EMBED_SIZEOF(Color), args->owner);
    unsigned char *const cell =
        (pack->canvas != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc(
                  (2u * orders) + rects + pages + (count * EMBED_SIZEOF(unsigned int)), args->owner)
            : EMBED_NULL;
    pack->tables = cell;
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    pack->orders = (TextureOrder *)(void *)cell;
    pack->scratch = (TextureOrder *)(void *)(cell + orders);
    pack->rects = (Reddo2dPackRect *)(void *)(cell + (2u * orders));
    pack->pages = (Reddo2dPackPage *)(void *)(cell + (2u * orders) + rects);
    pack->owners = (unsigned int *)(void *)(cell + (2u * orders) + rects + pages);
    return REDDO2D_READ;
}

// The cell of the masks taken with Polygons, for the pixels of each whole image that takes a mask. The answer is
// REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int texture_masks_begun(TexturePack *pack)
{
    const Reddo2dTexturePackCfg *const args = pack->args;
    embed_word words = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const Reddo2dTextureImage *const image = &args->images[at];
        const embed_word both =
            texture_mask_words(image->width, image->height) + texture_mask_words(image->height, image->width);
        words += (image->masked != 0u) ? both : 0u;
    }
    if ((args->settings_read->packing != REDDO2D_PACKING_POLYGONS) || (args->triangles == 0u) || (words == 0u))
    {
        return REDDO2D_READ;
    }
    // a word and a pointer both fit 8 bytes, and the count widens before the product
    const embed_word table = (embed_word)args->count * EMBED_SIZEOF(embed_u64);
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc(table + (words * EMBED_SIZEOF(embed_u64)), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = table);
    pack->masks = (const embed_u64 **)(void *)cell;
    pack->bits = (embed_u64 *)(void *)(cell + table);
    return REDDO2D_READ;
}

unsigned int reddo2d_texture_packed(const Reddo2dTexturePackCfg *args)
{
    TexturePack pack = {.args = args};
    *args->pages_out = 0u;
    *args->refused_out = REDDO2D_NONE;
    if (args->count == 0u)
    {
        return REDDO2D_READ;
    }
    unsigned int answer = texture_begun(&pack);
    answer = (answer == REDDO2D_READ) ? texture_masks_begun(&pack) : answer;
    answer = (answer == REDDO2D_READ) ? texture_measured(&pack) : answer;
    if (answer == REDDO2D_READ)
    {
        texture_joined(&pack);
        answer = texture_placed(&pack);
        const int past = (args->pages_most != 0u) && (*args->pages_out > args->pages_most);
        answer = ((answer == REDDO2D_READ) && past) ? REDDO2D_TOO_LARGE : answer;
    }
    const unsigned int pages = (args->page_put != EMBED_NULL) ? *args->pages_out : 0u;
    for (unsigned int page = 0u; (answer == REDDO2D_READ) && (page < pages); page += 1u)
    {
        answer = texture_page_put(&pack, page);
    }
    if (pack.masks != EMBED_NULL)
    {
        g_platform_guard->buf_release((void *)pack.masks, args->owner);
    }
    if (pack.tables != EMBED_NULL)
    {
        g_platform_guard->buf_release(pack.tables, args->owner);
    }
    if (pack.canvas != EMBED_NULL)
    {
        g_platform_guard->buf_release(pack.canvas, args->owner);
    }
    return answer;
}
