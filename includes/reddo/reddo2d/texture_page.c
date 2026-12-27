// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// texture_page.c: the pixels of a page of the texture packer. A turned image has its right edge up, as the atlas of
// Spine turns it. The pixel at `i` across and `j` down goes `j` across and `width - 1 - i` down.
//
// The bleed goes out from the covered pixels, one ring for each iteration. A clear pixel takes the mean color of its
// neighbors that have a color, and its alpha stays 0. A mask holds the ring of each pixel. Thus a ring reads only the
// rings before it, and the order of the pixels changes nothing
#include "texture_page.h"
#include "../../graphics/raster/raster_straight.h"
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"
#include "pack_ground.h"

// the color of the lines of Debug
#define TEXTURE_DEBUG 0xffff00ffu
// the most iterations of the bleed, as a mask of one byte counts its rings
#define TEXTURE_RINGS 254u

// the pixels that `image` takes across on its page, and those that it takes down
static unsigned int texture_across(const Reddo2dTextureImage *image)
{
    return (image->turned != 0u) ? image->trim_height : image->trim_width;
}
static unsigned int texture_down(const Reddo2dTextureImage *image)
{
    return (image->turned != 0u) ? image->trim_width : image->trim_height;
}

// The edges of `image` on its page that have no whitespace stripped, into `whole`: the left, the top, the right and the
// foot of the page
static void texture_edges(const Reddo2dTextureImage *image, int *whole)
{
    const int left = image->left == 0u;
    const int top = image->top == 0u;
    const int right = (image->left + image->trim_width) == image->width;
    const int foot = (image->top + image->trim_height) == image->height;
    const int turned = image->turned != 0u;
    whole[0] = turned ? top : left;
    whole[1] = turned ? right : top;
    whole[2] = turned ? foot : right;
    whole[3] = turned ? left : foot;
}

// The edges of `image` on `page` put on into half of the padding, across first and then down. The corners then take the
// pixel of the corner
static void texture_edges_put(const Reddo2dPackSettings *settings, const Reddo2dTextureImage *image, const Raster *page)
{
    int whole[4];
    texture_edges(image, whole);
    // a padding is in the range that the boxes take, and the cast cuts its fraction
    const unsigned int across = (unsigned int)settings->padding[0] / 2u;
    const unsigned int down = (unsigned int)settings->padding[1] / 2u;
    const unsigned int right = image->x + texture_across(image);
    const unsigned int foot = image->y + texture_down(image);
    const unsigned int before = whole[0] ? ((image->x < across) ? image->x : across) : 0u;
    const unsigned int after = whole[2] ? (((page->width - right) < across) ? (page->width - right) : across) : 0u;
    const unsigned int above = whole[1] ? ((image->y < down) ? image->y : down) : 0u;
    const unsigned int under = whole[3] ? (((page->height - foot) < down) ? (page->height - foot) : down) : 0u;
    for (unsigned int line = image->y; line < foot; line += 1u)
    {
        Color *const row = page->pixels + ((embed_word)line * page->width);
        for (unsigned int at = image->x - before; at < image->x; at += 1u)
        {
            row[at] = row[image->x];
        }
        for (unsigned int at = right; at < (right + after); at += 1u)
        {
            row[at] = row[right - 1u];
        }
    }
    const unsigned int from = image->x - before;
    const embed_word bytes = (embed_word)(right + after - from) * EMBED_SIZEOF(Color);
    const Color *const first = page->pixels + ((embed_word)image->y * page->width) + from;
    const Color *const last = page->pixels + ((embed_word)(foot - 1u) * page->width) + from;
    for (unsigned int line = image->y - above; line < image->y; line += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = page->pixels + ((embed_word)line * page->width) + from, .src = first,
                   .bytes = bytes);
    }
    for (unsigned int line = foot; line < (foot + under); line += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = page->pixels + ((embed_word)line * page->width) + from, .src = last,
                   .bytes = bytes);
    }
}

// each pixel of `mask` in the box of `image`, from `canvas` onto `page`
static void texture_masked_put(const Reddo2dTextureImage *image, const Raster *canvas, const embed_u64 *mask,
                               const Raster *page)
{
    const unsigned int words = PACK_GROUND_WORDS(image->trim_width);
    for (unsigned int line = 0u; line < image->trim_height; line += 1u)
    {
        const Color *const from = canvas->pixels + ((embed_word)(image->top + line) * canvas->width) + image->left;
        for (unsigned int word = 0u; word < words; word += 1u)
        {
            embed_u64 left = mask[((embed_word)line * words) + word];
            while (left != 0ULL)
            {
                // the place of the lowest bit is below 64
                const unsigned int at = (word * PACK_GROUND_BITS) + (unsigned int)__builtin_ctzll(left);
                const unsigned int x = image->x + ((image->turned != 0u) ? line : at);
                const unsigned int y = image->y + ((image->turned != 0u) ? (image->trim_width - 1u - at) : line);
                page->pixels[((embed_word)y * page->width) + x] = from[at];
                left &= left - 1ULL;
            }
        }
    }
}

void texture_image_put(const Reddo2dPackSettings *settings, const Reddo2dTextureImage *image, const Raster *canvas,
                       const embed_u64 *mask, const Raster *page)
{
    if (mask != EMBED_NULL)
    {
        texture_masked_put(image, canvas, mask, page);
        return;
    }
    for (unsigned int line = 0u; line < image->trim_height; line += 1u)
    {
        const Color *const from = canvas->pixels + ((embed_word)(image->top + line) * canvas->width) + image->left;
        if (image->turned == 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg,
                       .dst = page->pixels + ((embed_word)(image->y + line) * page->width) + image->x, .src = from,
                       .bytes = (embed_word)image->trim_width * EMBED_SIZEOF(Color));
            continue;
        }
        Color *out = page->pixels + ((embed_word)(image->y + image->trim_width - 1u) * page->width) + image->x + line;
        for (unsigned int at = 0u; at < image->trim_width; at += 1u)
        {
            *out = from[at];
            // the last step ends one row above the image, and no pixel goes there
            out -= (at + 1u < image->trim_width) ? page->width : 0u;
        }
    }
    if (settings->duplicate_padding != 0u)
    {
        texture_edges_put(settings, image, page);
    }
}

// The mean of the straight colors of the neighbors of the pixel at `x`, `y` whose ring in `rings` is from 1 to `ring`,
// with an alpha of 0. `found` is the count of those neighbors
static Color texture_mean(const Raster *raster, const unsigned char *rings, unsigned int ring, unsigned int x,
                          unsigned int y, unsigned int *found)
{
    unsigned int sums[3] = {0u, 0u, 0u};
    unsigned int count = 0u;
    const unsigned int right = ((x + 1u) < raster->width) ? (x + 1u) : x;
    const unsigned int foot = ((y + 1u) < raster->height) ? (y + 1u) : y;
    for (unsigned int row = (y != 0u) ? (y - 1u) : y; row <= foot; row += 1u)
    {
        for (unsigned int at = (x != 0u) ? (x - 1u) : x; at <= right; at += 1u)
        {
            const embed_word place = ((embed_word)row * raster->width) + at;
            const unsigned int taken = ((rings[place] != 0u) && (rings[place] <= ring)) ? 1u : 0u;
            const Color color = raster->pixels[place];
            sums[0] += taken * RED_OF(color);
            sums[1] += taken * GREEN_OF(color);
            sums[2] += taken * BLUE_OF(color);
            count += taken;
        }
    }
    *found = count;
    const unsigned int by = (count != 0u) ? count : 1u;
    return ((sums[0] / by) << 16u) | ((sums[1] / by) << 8u) | (sums[2] / by);
}

// The colors of the clear pixels of `raster`, which is straight, taken from the pixels round them, `steps` rings far.
// The answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int texture_bled(const Raster *raster, unsigned int steps, const CellOwner *owner)
{
    // the sides of a page are REDDO2D_PNG_SIDE at most, and its pixels fit a size
    const embed_word pixels = (embed_word)raster->width * raster->height;
    unsigned char *const rings = g_platform_guard->temporary_buf_alloc(pixels, owner);
    if (rings == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    for (embed_word at = 0u; at < pixels; at += 1u)
    {
        rings[at] = (ALPHA_OF(raster->pixels[at]) != 0u) ? 1u : 0u;
    }
    for (unsigned int ring = 1u; ring <= steps; ring += 1u)
    {
        for (unsigned int y = 0u; y < raster->height; y += 1u)
        {
            for (unsigned int x = 0u; x < raster->width; x += 1u)
            {
                const embed_word place = ((embed_word)y * raster->width) + x;
                if (rings[place] != 0u)
                {
                    continue;
                }
                unsigned int found = 0u;
                const Color mean = texture_mean(raster, rings, ring, x, y, &found);
                raster->pixels[place] = (found != 0u) ? mean : raster->pixels[place];
                // a ring is TEXTURE_RINGS + 1 at most, inside a byte
                rings[place] = (unsigned char)((found != 0u) ? (ring + 1u) : 0u);
            }
        }
    }
    g_platform_guard->buf_release(rings, owner);
    return REDDO2D_READ;
}

// the outline of the box `left`, `top` of `width` by `height` drawn on `raster` in the color of Debug
static void texture_outlined(const Raster *raster, unsigned int left, unsigned int top, unsigned int width,
                             unsigned int height)
{
    Color *const first = raster->pixels + ((embed_word)top * raster->width) + left;
    Color *const last = first + ((embed_word)(height - 1u) * raster->width);
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        first[at] = TEXTURE_DEBUG;
        last[at] = TEXTURE_DEBUG;
    }
    for (unsigned int line = 0u; line < height; line += 1u)
    {
        first[(embed_word)line * raster->width] = TEXTURE_DEBUG;
        first[((embed_word)line * raster->width) + width - 1u] = TEXTURE_DEBUG;
    }
}

unsigned int texture_page_ended(const Reddo2dTexturePackCfg *args, unsigned int page, const Raster *raster)
{
    const Reddo2dPackSettings *const settings = args->settings_read;
    unsigned int answer = REDDO2D_READ;
    // a JPG has no alpha, and its colors stay as they are over black
    if ((settings->premultiply == 0u) && (settings->output_format == REDDO2D_PACK_PNG))
    {
        const embed_word pixels = (embed_word)raster->width * raster->height;
        for (embed_word at = 0u; at < pixels; at += 1u)
        {
            raster->pixels[at] = raster_straight(raster->pixels[at]);
        }
        // the iterations are a small whole number, and the cast cuts a fraction
        const double steps = settings->bleed_steps;
        const unsigned int rings =
            (steps >= (double)TEXTURE_RINGS) ? TEXTURE_RINGS : ((steps > 0.0) ? (unsigned int)steps : 0u);
        answer = ((settings->bleed != 0u) && (rings != 0u)) ? texture_bled(raster, rings, args->owner) : answer;
    }
    for (unsigned int at = 0u; (settings->debug != 0u) && (at < args->count); at += 1u)
    {
        const Reddo2dTextureImage *const image = &args->images[at];
        if (image->page == page)
        {
            texture_outlined(raster, image->x, image->y, texture_across(image), texture_down(image));
        }
    }
    return answer;
}
