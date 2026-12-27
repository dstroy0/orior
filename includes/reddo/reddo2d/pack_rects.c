// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pack_rects.c: the pack of boxes on pages. A trial puts the boxes without a page on one skyline (skyline.h) at one
// width, in one order. The orders are by the height, by the longest side, by the area and by the width, each with the
// greatest box first. One sort gives each order, and each page takes the boxes from it.
//
// Each box has its padding at its right and its foot in a trial. Thus the skyline is one padding wider than the page
// has room, and the last box of a row needs no padding of its own.
// A box with a mask goes on a map of bits too (pack_ground.h). It takes the first free place by the row, and the way
// with the higher foot. The boxes of a trial then have fewer orders and fewer widths, as each search is slower.
//
// A grid has cells of the greatest width and the greatest height. Its boxes go in the order of the table, and each
// stands upright
#include "pack_rects.h"

#include "../../graphics/compositor/skyline.h"
#include "../../platform/platform_pool.h"
#include "memoria_operor/memoria_operor.h"
#include "pack_ground.h"
#include "png_write.h"

// the orders of the boxes, and the widths between the least width of a page and its most width
#define PACK_ORDERS 4u
#define PACK_WIDTHS 24u
// for masks, the first order, the count of the orders, and the widths from one trial to the next
#define PACK_MASK_ORDER 1u
#define PACK_MASK_ORDERS 2u
#define PACK_MASK_STEP 4u

// a box in an order: its size as that order counts it, and its place in the table
typedef struct
{
    unsigned long long size;
    unsigned int rect;
} PackOrder;

// the place that a trial gives a box, where `placed` is 1
typedef struct
{
    unsigned int x;
    unsigned int y;
    unsigned int turned;
    unsigned int placed;
} PackPlace;

// What a trial gives: the count of its boxes, their pixels, and the size of the page round them
typedef struct
{
    unsigned int placed;
    unsigned long long pixels;
    Reddo2dPackPage page;
} PackTrial;

// A pack: its call, its orders, the places of a trial and those of the best trial. Then come the skyline, the most
// size of a page, its least size, the padding and the padding of an edge. Then come the boxes without a page, and their
// pixels. Last are the ground of the masks, the count of the boxes with a mask, and the pixels that the images take
typedef struct
{
    const Reddo2dPackRectsCfg *args;
    PackOrder *orders[PACK_ORDERS];
    PackPlace *places;
    PackPlace *best;
    Skyline skyline;
    unsigned int most[2];
    unsigned int least[2];
    unsigned int padding[2];
    unsigned int edge[2];
    unsigned int left;
    unsigned long long pixels;
    PackGround ground;
    unsigned int masks;
    unsigned long long taken;
} Pack;

// the greatest of two sides, and the least of them
static unsigned int pack_most(unsigned int one, unsigned int other)
{
    return (one > other) ? one : other;
}
static unsigned int pack_least(unsigned int one, unsigned int other)
{
    return (one < other) ? one : other;
}

// The least power of two that is `side` or more. A side is REDDO2D_PNG_SIDE at most, and `side` is not 0
static unsigned int pack_power(unsigned int side)
{
    unsigned int filled = side - 1u;
    filled |= filled >> 1u;
    filled |= filled >> 2u;
    filled |= filled >> 4u;
    filled |= filled >> 8u;
    filled |= filled >> 16u;
    return filled + 1u;
}

// the side `side` after the rules of the settings, the least side that is `side` or more
static unsigned int pack_ruled(const Reddo2dPackSettings *settings, unsigned int side)
{
    const unsigned int powered = (settings->power_of_two != 0u) ? pack_power(side) : side;
    return (settings->multiple_of_four != 0u) ? ((powered + 3u) & ~3u) : powered;
}

// the most side that the rules of the settings give up to `side`, which is not 0
static unsigned int pack_ruled_down(const Reddo2dPackSettings *settings, unsigned int side)
{
    const unsigned int above = pack_power(side);
    const unsigned int powered = (settings->power_of_two != 0u) ? ((above > side) ? (above / 2u) : above) : side;
    return (settings->multiple_of_four != 0u) ? (powered & ~3u) : powered;
}

// the page round boxes that reach `width` across and `height` down, with its edges and the rules of the settings
static Reddo2dPackPage pack_page(const Pack *pack, unsigned int width, unsigned int height)
{
    const Reddo2dPackSettings *const settings = pack->args->settings_read;
    const unsigned int across = pack_ruled(settings, pack_most(width + (2u * pack->edge[0]), pack->least[0]));
    const unsigned int down = pack_ruled(settings, pack_most(height + (2u * pack->edge[1]), pack->least[1]));
    const unsigned int side = pack_most(across, down);
    return (settings->square != 0u) ? (Reddo2dPackPage){side, side} : (Reddo2dPackPage){across, down};
}

// 1 where the trial `one` is better than `other`. A page with each box is better than a page without one. Then the
// smaller of two whole pages is better, and the page with more pixels of boxes of the others
static int pack_better(const Pack *pack, const PackTrial *one, const PackTrial *other)
{
    const int whole = one->placed == pack->left;
    const int other_whole = other->placed == pack->left;
    if (whole != other_whole)
    {
        return whole;
    }
    // a side of a page is REDDO2D_PNG_SIDE at most, and its pixels fit 64 bits
    const unsigned long long size = (unsigned long long)one->page.width * one->page.height;
    const unsigned long long other_size = (unsigned long long)other->page.width * other->page.height;
    if (!whole && (one->pixels != other->pixels))
    {
        return one->pixels > other->pixels;
    }
    if (size != other_size)
    {
        return size < other_size;
    }
    // of two pages with one size, the nearer to a square is better
    return pack_most(one->page.width, one->page.height) < pack_most(other->page.width, other->page.height);
}

// the trial `trial` kept as the best one where it is better, with the places of its boxes
static void pack_kept(Pack *pack, const PackTrial *trial, PackTrial *best)
{
    if ((trial->placed != 0u) && ((best->placed == 0u) || pack_better(pack, trial, best)))
    {
        PackPlace *const places = pack->places;
        pack->places = pack->best;
        pack->best = places;
        *best = *trial;
    }
}

// The boxes without a page put on a page with `width` pixels of room across, in the order `order`. A box that can turn
// takes the way with the higher foot
static PackTrial pack_tried(Pack *pack, unsigned int width, unsigned int order)
{
    const Reddo2dPackRectsCfg *const args = pack->args;
    const int turns = args->settings_read->rotation != 0u;
    PackTrial trial = {0};
    unsigned int reach[2] = {0u, 0u};
    pack->skyline.page_width = width + pack->padding[0];
    pack->skyline.page_height = pack->most[1] - (2u * pack->edge[1]) + pack->padding[1];
    EMBED_CALL(compositor_skyline.cleared, SkylineCfg, .skyline = &pack->skyline);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int place = pack->orders[order][at].rect;
        const Reddo2dPackRect *const rect = &args->rects[place];
        pack->places[place].placed = 0u;
        if (rect->page != REDDO2D_NONE)
        {
            continue;
        }
        embed_u32 x[2] = {0u, 0u};
        embed_u32 y[2] = {0u, 0u};
        const embed_u32 widths[2] = {rect->width + pack->padding[0], rect->height + pack->padding[0]};
        const embed_u32 heights[2] = {rect->height + pack->padding[1], rect->width + pack->padding[1]};
        embed_u32 segment[2] = {pack->skyline.segments, pack->skyline.segments};
        for (unsigned int way = 0u; way < ((turns && (rect->upright == 0u)) ? 2u : 1u); way += 1u)
        {
            segment[way] = EMBED_CALL(compositor_skyline.fit, SkylineCfg, .skyline_read = &pack->skyline,
                                      .width = widths[way], .height = heights[way], .x_out = &x[way], .y_out = &y[way]);
        }
        const int upright = segment[0] < pack->skyline.segments;
        const int turned =
            (segment[1] < pack->skyline.segments) && (!upright || ((y[1] + heights[1]) < (y[0] + heights[0])));
        if (!upright && !turned)
        {
            continue;
        }
        const unsigned int way = turned ? 1u : 0u;
        EMBED_CALL(compositor_skyline.taken, SkylineCfg, .skyline = &pack->skyline, .width = widths[way],
                   .height = heights[way], .at = segment[way], .y_out = &y[way]);
        pack->places[place] = (PackPlace){.x = x[way], .y = y[way], .turned = way, .placed = 1u};
        reach[0] = pack_most(reach[0], (x[way] + widths[way]) - pack->padding[0]);
        reach[1] = pack_most(reach[1], (y[way] + heights[way]) - pack->padding[1]);
        trial.placed += 1u;
        trial.pixels += (unsigned long long)rect->width * rect->height;
    }
    trial.page = pack_page(pack, reach[0], reach[1]);
    return trial;
}

// the least side of a square with `pixels` pixels or more, up to twice REDDO2D_PNG_SIDE
static unsigned int pack_square(unsigned long long pixels)
{
    unsigned int below = 0u;
    for (unsigned int step = REDDO2D_PNG_SIDE; step != 0u; step /= 2u)
    {
        const unsigned long long side = (unsigned long long)below + step;
        below += ((side * side) < pixels) ? step : 0u;
    }
    return below + 1u;
}

// The boxes without a page put by their masks on a page with `width` pixels of room across, in the order `order`. A box
// that can turn takes the way with the higher foot
static PackTrial pack_masks_tried(Pack *pack, unsigned int width, unsigned int order)
{
    const Reddo2dPackRectsCfg *const args = pack->args;
    const int turns = args->settings_read->rotation != 0u;
    PackTrial trial = {0};
    unsigned int reach[2] = {0u, 0u};
    pack->ground.width = width;
    EMBED_CALL(reddo2d_pack_ground.cleared, PackGroundCfg, .ground = &pack->ground);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int place = pack->orders[order][at].rect;
        const Reddo2dPackRect *const rect = &args->rects[place];
        pack->places[place].placed = 0u;
        if (rect->page != REDDO2D_NONE)
        {
            continue;
        }
        const PackMask masks[2] = {{rect->width, rect->height, rect->mask},
                                   {rect->height, rect->width, rect->turned_mask}};
        PackPlace best = {0};
        for (unsigned int way = 0u; way < ((turns && (rect->upright == 0u)) ? 2u : 1u); way += 1u)
        {
            PackPlace one = {.turned = way, .placed = 1u};
            const int fits = EMBED_CALL(reddo2d_pack_ground.fit, PackGroundCfg, .ground_read = &pack->ground,
                                        .mask = masks[way], .x_out = &one.x, .y_out = &one.y);
            const int better =
                fits && ((best.placed == 0u) || ((one.y + masks[way].height) < (best.y + masks[0].height)));
            best = better ? one : best;
        }
        if (best.placed == 0u)
        {
            continue;
        }
        const PackMask *const mask = &masks[best.turned];
        EMBED_CALL(reddo2d_pack_ground.taken, PackGroundCfg, .ground = &pack->ground, .mask = *mask, .x = best.x,
                   .y = best.y);
        pack->places[place] = best;
        reach[0] = pack_most(reach[0], best.x + mask->width);
        reach[1] = pack_most(reach[1], best.y + mask->height);
        trial.placed += 1u;
        trial.pixels += (unsigned long long)rect->width * rect->height;
    }
    trial.page = pack_page(pack, reach[0], reach[1]);
    return trial;
}

// The best page of boxes kept in `best`, by the masks of the boxes where `masked` is 1. The first width is the side of
// a square of the pixels that the boxes or the images take. The widths go to three times that side, and the last is the
// most width. With more pixels than a page holds, the pack tries the most width
static void pack_page_found(Pack *pack, int masked, PackTrial *best)
{
    const int fast = pack->args->settings_read->fast != 0u;
    const unsigned int room = pack->most[0] - (2u * pack->edge[0]);
    const unsigned long long most = (unsigned long long)room * (pack->most[1] - (2u * pack->edge[1]));
    const unsigned long long pixels = masked ? pack->taken : pack->pixels;
    const unsigned int side = (pixels >= most) ? room : pack_square(pixels);
    const unsigned int first = masked ? PACK_MASK_ORDER : 0u;
    const unsigned int orders = fast ? 1u : (masked ? PACK_MASK_ORDERS : PACK_ORDERS);
    unsigned int before = 0u;
    for (unsigned int step = 0u; step <= PACK_WIDTHS; step += fast ? PACK_WIDTHS : (masked ? PACK_MASK_STEP : 1u))
    {
        const unsigned int wide = (step == PACK_WIDTHS) ? room : (side + ((side * step) / (PACK_WIDTHS / 2u)));
        // the room of a page that the rules of the sides give
        const unsigned int ruled =
            pack_ruled(pack->args->settings_read, pack_most(wide + (2u * pack->edge[0]), pack->least[0]));
        const unsigned int width = pack_least(ruled - (2u * pack->edge[0]), room);
        for (unsigned int order = first; (width != before) && (order < (first + orders)); order += 1u)
        {
            const PackTrial trial = masked ? pack_masks_tried(pack, width, order) : pack_tried(pack, width, order);
            pack_kept(pack, &trial, best);
        }
        before = width;
    }
}

// The best page of a grid. Each count of columns from 1 to the most one gives a page
static PackTrial pack_grid_found(Pack *pack)
{
    const Reddo2dPackRectsCfg *const args = pack->args;
    unsigned int cell[2] = {0u, 0u};
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        cell[0] = pack_most(cell[0], args->rects[at].width + pack->padding[0]);
        cell[1] = pack_most(cell[1], args->rects[at].height + pack->padding[1]);
    }
    const unsigned int columns_most = (pack->most[0] - (2u * pack->edge[0]) + pack->padding[0]) / cell[0];
    const unsigned int rows_most = (pack->most[1] - (2u * pack->edge[1]) + pack->padding[1]) / cell[1];
    PackTrial best = {0};
    unsigned int best_columns = 1u;
    for (unsigned int columns = 1u; (columns <= columns_most) && (rows_most != 0u); columns += 1u)
    {
        const unsigned int rows = pack_least((pack->left + columns - 1u) / columns, rows_most);
        const unsigned int across = pack_least(columns, pack->left);
        // two sides of a page have fewer cells than 2^28
        const unsigned int placed = pack_least(rows * columns, pack->left);
        const PackTrial trial = {
            .placed = placed,
            .pixels = placed,
            .page = pack_page(pack, (across * cell[0]) - pack->padding[0], (rows * cell[1]) - pack->padding[1])};
        if ((best.placed == 0u) || pack_better(pack, &trial, &best))
        {
            best = trial;
            best_columns = columns;
        }
    }
    unsigned int at_cell = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int placed = (args->rects[at].page == REDDO2D_NONE) && (at_cell < best.placed);
        pack->best[at] = (PackPlace){.x = (at_cell % best_columns) * cell[0],
                                     .y = (at_cell / best_columns) * cell[1],
                                     .placed = placed ? 1u : 0u};
        at_cell += placed ? 1u : 0u;
    }
    return best;
}

// the best page of the boxes without a page: that of a grid, that of the boxes, or that of their masks
static PackTrial pack_best_found(Pack *pack)
{
    if (pack->args->settings_read->packing == REDDO2D_PACKING_GRID)
    {
        return pack_grid_found(pack);
    }
    PackTrial best = {0};
    pack_page_found(pack, 0, &best);
    if (pack->masks != 0u)
    {
        pack_page_found(pack, 1, &best);
    }
    return best;
}

// The sizes of the settings put into the pack. The answer is REDDO2D_READ, or REDDO2D_RANGE
static unsigned int pack_sized(Pack *pack)
{
    const Reddo2dPackSettings *const settings = pack->args->settings_read;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const int sides = (settings->most[axis] >= 1.0) && (settings->most[axis] <= (double)REDDO2D_PNG_SIDE) &&
                          (settings->least[axis] >= 0.0) && (settings->least[axis] <= settings->most[axis]);
        const int padded =
            (settings->padding[axis] >= 0.0) && (settings->padding[axis] <= (double)REDDO2D_PACK_PADDING_MOST);
        if (!sides || !padded)
        {
            return REDDO2D_RANGE;
        }
        // each number is in its range, and the cast cuts its fraction
        pack->most[axis] = pack_ruled_down(settings, (unsigned int)settings->most[axis]);
        pack->least[axis] = pack_most((unsigned int)settings->least[axis], 1u);
        pack->padding[axis] = (unsigned int)settings->padding[axis];
        const unsigned int edge =
            (settings->duplicate_padding != 0u) ? (pack->padding[axis] / 2u) : pack->padding[axis];
        pack->edge[axis] = (settings->edge_padding != 0u) ? edge : 0u;
    }
    const unsigned int both = pack_least(pack->most[0], pack->most[1]);
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        pack->most[axis] = (settings->square != 0u) ? both : pack->most[axis];
        if ((pack->most[axis] <= (2u * pack->edge[axis])) ||
            (pack_ruled(settings, pack->least[axis]) > pack->most[axis]))
        {
            return REDDO2D_RANGE;
        }
    }
    return REDDO2D_READ;
}

// 1 where a box of `width` by `height` fits on an empty page of the most size
static int pack_fits(const Pack *pack, unsigned int width, unsigned int height)
{
    return (width <= (pack->most[0] - (2u * pack->edge[0]))) && (height <= (pack->most[1] - (2u * pack->edge[1])));
}

// the pixels that the image of `rect` takes, with a row and a column of padding
static unsigned long long pack_taken(const Pack *pack, const Reddo2dPackRect *rect)
{
    return EMBED_CALL(reddo2d_pack_ground.counted, PackGroundCfg, .mask = {rect->width, rect->height, rect->mask}) +
           ((unsigned long long)rect->width * pack->padding[1]) + ((unsigned long long)rect->height * pack->padding[0]);
}

// Each box checked against the most size of a page, with the count and the pixels of the boxes into the pack. The
// answer is REDDO2D_READ, or a refusal with the place of the box in `refused_out`
static unsigned int pack_checked(Pack *pack)
{
    const Reddo2dPackRectsCfg *const args = pack->args;
    const Reddo2dPackSettings *const settings = args->settings_read;
    const int turns = (settings->rotation != 0u) && (settings->packing != REDDO2D_PACKING_GRID);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        Reddo2dPackRect *const rect = &args->rects[at];
        *args->refused_out = at;
        if ((rect->width == 0u) || (rect->height == 0u))
        {
            return REDDO2D_RANGE;
        }
        if (!pack_fits(pack, rect->width, rect->height) && !(turns && pack_fits(pack, rect->height, rect->width)))
        {
            return REDDO2D_TOO_LARGE;
        }
        rect->page = REDDO2D_NONE;
        pack->pixels += (unsigned long long)(rect->width + pack->padding[0]) * (rect->height + pack->padding[1]);
        pack->masks += (rect->mask != EMBED_NULL) ? 1u : 0u;
        pack->taken += pack_taken(pack, rect);
    }
    *args->refused_out = REDDO2D_NONE;
    pack->left = args->count;
    return REDDO2D_READ;
}

// the order of two boxes: the greater first, then the first of the table
static int pack_order(const void *left, const void *right)
{
    const PackOrder *const one = (const PackOrder *)left;
    const PackOrder *const other = (const PackOrder *)right;
    if (one->size != other->size)
    {
        return (one->size > other->size) ? -1 : 1;
    }
    return (one->rect < other->rect) ? -1 : ((one->rect > other->rect) ? 1 : 0);
}

// The orders of the boxes, each sorted once. The size of an order holds its first side in its high half and its other
// side in its low half. Thus one compare takes both
static void pack_ordered(Pack *pack, PackOrder *scratch)
{
    const Reddo2dPackRectsCfg *const args = pack->args;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned long long width = args->rects[at].width;
        const unsigned long long height = args->rects[at].height;
        const unsigned long long longest = (width > height) ? width : height;
        const unsigned long long shortest = (width > height) ? height : width;
        pack->orders[0][at] = (PackOrder){(height << 32u) | width, at};
        pack->orders[1][at] = (PackOrder){(longest << 32u) | shortest, at};
        pack->orders[2][at] = (PackOrder){width * height, at};
        pack->orders[3][at] = (PackOrder){(width << 32u) | height, at};
    }
    for (unsigned int order = 0u; order < PACK_ORDERS; order += 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = pack->orders[order], .bytes = EMBED_SIZEOF(PackOrder),
                         .scratch = scratch, .count = args->count, .order = pack_order);
    }
}

// the boxes of the best trial put on the page `page`, and taken from the boxes without a page
static void pack_page_put(Pack *pack, unsigned int page, const PackTrial *trial)
{
    const Reddo2dPackRectsCfg *const args = pack->args;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        Reddo2dPackRect *const rect = &args->rects[at];
        const PackPlace *const place = &pack->best[at];
        if ((rect->page != REDDO2D_NONE) || (place->placed == 0u))
        {
            continue;
        }
        rect->page = page;
        rect->x = place->x + pack->edge[0];
        rect->y = place->y + pack->edge[1];
        rect->turned = place->turned;
        pack->pixels -= (unsigned long long)(rect->width + pack->padding[0]) * (rect->height + pack->padding[1]);
        pack->taken -= pack_taken(pack, rect);
        pack->masks -= (rect->mask != EMBED_NULL) ? 1u : 0u;
    }
    args->pages[page] = trial->page;
    pack->left -= trial->placed;
}

unsigned int reddo2d_pack_rects_put(const Reddo2dPackRectsCfg *args)
{
    Pack pack = {.args = args};
    *args->pages_out = 0u;
    *args->refused_out = REDDO2D_NONE;
    unsigned int answer = pack_sized(&pack);
    answer = (answer == REDDO2D_READ) ? pack_checked(&pack) : answer;
    if ((answer != REDDO2D_READ) || (args->count == 0u))
    {
        return answer;
    }
    // The count widens before the products. The boxes of a pack are far below 2^28, and the slots of a page fit a size
    const embed_word orders = (embed_word)args->count * EMBED_SIZEOF(PackOrder);
    const embed_word places = (embed_word)args->count * EMBED_SIZEOF(PackPlace);
    const embed_word slots = (embed_word)SKYLINE_SLOTS(pack.most[0] + pack.padding[0]) * EMBED_SIZEOF(embed_u16);
    pack.ground =
        (PackGround){.height = pack.most[1] - (2u * pack.edge[1]), .padding = {pack.padding[0], pack.padding[1]}};
    const embed_word bits =
        (pack.masks != 0u)
            ? ((embed_word)pack.ground.height * PACK_GROUND_STRIDE(pack.most[0]) * EMBED_SIZEOF(embed_u64))
            : 0u;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        bits + ((PACK_ORDERS + 1u) * orders) + (2u * places) + (3u * slots), args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    pack.ground.bits = (embed_u64 *)(void *)cell;
    unsigned char *at = cell + bits;
    for (unsigned int order = 0u; order < PACK_ORDERS; order += 1u)
    {
        pack.orders[order] = (PackOrder *)(void *)at;
        at += orders;
    }
    PackOrder *const scratch = (PackOrder *)(void *)at;
    at += orders;
    pack.places = (PackPlace *)(void *)at;
    pack.best = (PackPlace *)(void *)(at + places);
    at += 2u * places;
    pack.skyline.segment_x = (embed_u16 *)(void *)at;
    pack.skyline.segment_y = (embed_u16 *)(void *)(at + slots);
    pack.skyline.segment_width = (embed_u16 *)(void *)(at + (2u * slots));
    pack_ordered(&pack, scratch);
    // an empty page of the most size holds each box, and thus each page takes one box or more
    while (pack.left != 0u)
    {
        const PackTrial trial = pack_best_found(&pack);
        if (trial.placed == 0u)
        {
            answer = REDDO2D_TOO_LARGE;
            break;
        }
        pack_page_put(&pack, *args->pages_out, &trial);
        *args->pages_out += 1u;
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}
