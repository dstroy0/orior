// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_pack.c: the pack of the frames of a bake on pages. A sort puts the frames in the order of their heights once,
// tallest first, as the texture packer of Spine sorts them. Each frame then goes on the skyline of the first page that
// has room for it (skyline.h). A frame that no page has room for opens a new page.
//
// Two frames of one size and one digest come side by side in the sort. The second takes the place of the first, as
// the `alias` of the packer of Spine takes it. Thus its pixels go on no page twice.
//
// Each page is then as large as its frames reach. Each page fills as the bake draws its frames again (bake.c), and the
// bake gives the page to the caller. The atlas takes the page and a region for each frame, sorted by name and index
// once (atlas.c).
//
// The colors alone make the pack. The normals and the masks of a page take the places of its colors, and their pages
// fill the same raster one after the other
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "statement.h"
#include "verba_scribo/verba_linea.h"

// The cells of the pack. They hold the order of the frames and the room that its sort writes, the skyline of each page,
// and the extent of each page
typedef struct
{
    BakeOrder *orders;
    BakeOrder *scratch;
    Skyline skylines[REDDO2D_PAGES];
    unsigned int extent[REDDO2D_PAGES][2];
    unsigned int pages;
    void *cell;
} Pack;

// the order of two frames: the taller first, then the wider, then by their digests, then the first made
static int pack_order(const void *left, const void *right)
{
    const BakeOrder *const one = (const BakeOrder *)left;
    const BakeOrder *const other = (const BakeOrder *)right;
    if (one->height != other->height)
    {
        return (one->height > other->height) ? -1 : 1;
    }
    if (one->width != other->width)
    {
        return (one->width > other->width) ? -1 : 1;
    }
    const int digests =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->digest, .other = other->digest, .bytes = BLAKE3_BYTES);
    if (digests != 0)
    {
        return digests;
    }
    return (one->frame < other->frame) ? -1 : ((one->frame > other->frame) ? 1 : 0);
}

// whether two frames in the order of the pack have the same size and the same pixels
static int pack_same(const BakeOrder *one, const BakeOrder *other)
{
    return (one->height == other->height) && (one->width == other->width) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->digest, .other = other->digest, .bytes = BLAKE3_BYTES) == 0);
}

// The cell of the pack for the frames of the bake on pages of `side`, laid out, with the order of each frame. The
// answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int pack_taken(Pack *pack, const Bake *bake, unsigned int side)
{
    // The count of the frames widens before the product. The orders and the skylines of REDDO2D_PAGES pages of a side
    // of 65535 at most fit a size
    const unsigned long long orders =
        (((unsigned long long)bake->frames_count * EMBED_SIZEOF(BakeOrder)) + 7ULL) & ~7ULL;
    const unsigned long long slots = SKYLINE_SLOTS(side) * EMBED_SIZEOF(embed_u16);
    pack->cell = g_platform_guard->temporary_buf_alloc((embed_word)((2ULL * orders) + (3ULL * slots * REDDO2D_PAGES)),
                                                       bake->args->owner);
    if (pack->cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned char *place = (unsigned char *)pack->cell;
    pack->orders = (BakeOrder *)(void *)place;
    pack->scratch = (BakeOrder *)(void *)(place + orders);
    place += 2ULL * orders;
    for (unsigned int page = 0u; page < REDDO2D_PAGES; page += 1u)
    {
        Skyline *const skyline = &pack->skylines[page];
        skyline->segment_x = (embed_u16 *)(void *)place;
        skyline->segment_y = (embed_u16 *)(void *)(place + slots);
        skyline->segment_width = (embed_u16 *)(void *)(place + (2ULL * slots));
        skyline->page_width = side;
        skyline->page_height = side;
        place += 3ULL * slots;
    }
    pack->pages = 0u;
    for (unsigned int at = 0u; at < bake->frames_count; at += 1u)
    {
        const BakeFrame *const frame = &bake->frames[at];
        BakeOrder *const order = &pack->orders[at];
        order->height = frame->height;
        order->width = frame->width;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = order->digest, .src = frame->digest, .bytes = BLAKE3_BYTES);
        order->frame = at;
    }
    return REDDO2D_READ;
}

// The frame `frame` put on the first page with room, or on a new page. The answer is REDDO2D_READ, or
// REDDO2D_TABLE_FULL where it needs a page past REDDO2D_PAGES
static unsigned int pack_frame_placed(Pack *pack, BakeFrame *frame)
{
    const embed_u32 width = frame->width + REDDO2D_BAKE_PADDING;
    const embed_u32 height = frame->height + REDDO2D_BAKE_PADDING;
    for (unsigned int page = 0u; page <= pack->pages; page += 1u)
    {
        if (page == REDDO2D_PAGES)
        {
            return REDDO2D_TABLE_FULL;
        }
        Skyline *const skyline = &pack->skylines[page];
        if (page == pack->pages)
        {
            EMBED_CALL(compositor_skyline.cleared, SkylineCfg, .skyline = skyline);
            pack->extent[page][0] = 0u;
            pack->extent[page][1] = 0u;
        }
        embed_u32 x = 0u;
        embed_u32 y = 0u;
        const embed_u32 at = EMBED_CALL(compositor_skyline.fit, SkylineCfg, .skyline_read = skyline, .width = width,
                                        .height = height, .x_out = &x, .y_out = &y);
        if (at < skyline->segments)
        {
            EMBED_CALL(compositor_skyline.taken, SkylineCfg, .skyline = skyline, .width = width, .height = height,
                       .at = at, .y_out = &y);
            frame->page = page;
            frame->x = x;
            frame->y = y;
            pack->extent[page][0] =
                (x + frame->width > pack->extent[page][0]) ? (x + frame->width) : pack->extent[page][0];
            pack->extent[page][1] =
                (y + frame->height > pack->extent[page][1]) ? (y + frame->height) : pack->extent[page][1];
            pack->pages += (page == pack->pages) ? 1u : 0u;
            return REDDO2D_READ;
        }
    }
    return REDDO2D_TABLE_FULL;
}

// The name of the file of the page `page`, as the texture packer of libGDX names it. It is the name of the skeleton,
// the number of the page after the first, and `.png`. 1, or 0 for a name past REDDO2D_CHAIN_BYTES
static unsigned int pack_page_named(const Bake *bake, unsigned int page, char *name)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .val = 0u, .bytes = REDDO2D_CHAIN_BYTES);
    VerbaLinea line = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, bake->skeleton->name);
    if (page > 0u)
    {
        mmgr_line_decimal(&line, page + 1u, 1u);
    }
    mmgr_line_put(&line, ".png");
    return (mmgr_line_finish(&line) > 0u) ? 1u : 0u;
}

// The place `place` of a pivot into `fixed` in 16.16, 0 where it is past that range. The answer is the whole number
// nearest to it
static embed_i32 pack_pivot(float place, embed_i32 *fixed)
{
    if (statement_fixed((double)place, fixed) == REDDO2D_READ)
    {
        return statement_fixed_whole(*fixed);
    }
    *fixed = 0;
    // a pivot is inside the range of a frame, far inside an embed_i32
    return (embed_i32)arith_floor_f32(place + 0.5f);
}

// The region of the frame `frame` on the atlas: its name is the name of the skeleton, a dot, and the name of its
// animation. The frame of the setup pose has the name of the skeleton alone. 1, or 0 for a name past
// REDDO2D_CHAIN_BYTES
static unsigned int pack_region_made(const Bake *bake, const BakeFrame *frame, Reddo2dAtlasRegion *region)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = region, .val = 0u, .bytes = EMBED_SIZEOF(Reddo2dAtlasRegion));
    VerbaLinea line = mmgr_line_over(region->name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, bake->skeleton->name);
    if (frame->animation != REDDO2D_NONE)
    {
        mmgr_line_ch(&line, '.');
        mmgr_line_put(&line, bake->skeleton->animations[frame->animation].name);
    }
    const unsigned int named = (mmgr_line_finish(&line) > 0u) ? 1u : 0u;
    // the place of a frame and its index are inside a page and the frames of an animation
    region->page = frame->page;
    region->index = (embed_i32)frame->index;
    region->x = frame->x;
    region->y = frame->y;
    region->width = frame->width;
    region->height = frame->height;
    region->offset_x = (embed_i32)frame->left;
    region->offset_y = (embed_i32)(bake->height - frame->top - frame->height);
    region->original_width = bake->width;
    region->original_height = bake->height;
    region->has_pivot = 1u;
    region->pivot_x = pack_pivot(frame->pivot_x, &region->pivot_fixed[0]);
    region->pivot_y = pack_pivot(frame->pivot_y, &region->pivot_fixed[1]);
    region->duration = (unsigned int)arith_round_whole_f32((float)(1000.0 / bake->skeleton->fps));
    region->has_box = 1u;
    // a box is inside the range of a frame, far inside an embed_i32
    const float left = (frame->has_box != 0u) ? arith_floor_f32(frame->box[0]) : 0.0f;
    const float top = (frame->has_box != 0u) ? arith_floor_f32(frame->box[1]) : 0.0f;
    region->box[0] = (embed_i32)left;
    region->box[1] = (embed_i32)top;
    region->box[2] =
        (frame->has_box != 0u) ? (embed_i32)(arith_ceil_f32(frame->box[2]) - left) : (embed_i32)frame->width;
    region->box[3] =
        (frame->has_box != 0u) ? (embed_i32)(arith_ceil_f32(frame->box[3]) - top) : (embed_i32)frame->height;
    region->has_root = frame->has_root;
    // a root is a place in the units of the skeleton, far inside the 16 bits of a place of 16.16
    region->root[0] = (embed_i32)arith_round_whole_f32(frame->root[0] * 65536.0f);
    region->root[1] = (embed_i32)arith_round_whole_f32(frame->root[1] * 65536.0f);
    // the place of a frame among the frames of the bake is far fewer than an unsigned int counts
    region->frame = (unsigned int)(frame - bake->frames);
    return named;
}

// The page `page` filled into `raster` as the bake draws its frames again, and given to the caller. Then the same for
// each kind of companion of the art, over the flat normal or over white. The answer is REDDO2D_READ, or the refusal of
// a paint
static unsigned int pack_page_put(Bake *bake, const Pack *pack, unsigned int page, Raster *raster)
{
    raster->width = pack->extent[page][0u];
    raster->height = pack->extent[page][1u];
    // the width of a page widens to a size, and the pixels of a page fit a size
    EMBED_CALL(memor.set, MemoriaCfg, .dst = raster->pixels, .val = 0u,
               .bytes = (embed_word)raster->width * raster->height * EMBED_SIZEOF(Color));
    bake->companions = 0u;
    unsigned int answer = bake_page_drawn(bake, page, raster);
    if (answer == REDDO2D_READ)
    {
        bake->args->page_put(bake->args->context, page, raster);
    }
    const unsigned int whole[4] = {0u, 0u, raster->width, raster->height};
    for (unsigned int kind = 0u; (answer == REDDO2D_READ) && (kind < REDDO2D_COMPANIONS); kind += 1u)
    {
        bake->companions = bake->measure->companions & (1u << kind);
        if (bake->companions == 0u)
        {
            continue;
        }
        bake_companion_filled(raster, whole, kind);
        answer = bake_page_drawn(bake, page, raster);
        if (answer == REDDO2D_READ)
        {
            bake->args->companion_put(bake->args->context, kind, page, raster);
        }
    }
    return answer;
}

// The pages given to the caller, and the atlas made: a page for each, and a region for each frame. The answer is
// REDDO2D_READ, or REDDO2D_TABLE_FULL for pages past the room of the atlas. It is REDDO2D_TEXT_LONG for a name past
// REDDO2D_CHAIN_BYTES, else REDDO2D_NO_CELL or the refusal of a paint
static unsigned int pack_atlas_made(Bake *bake, const Pack *pack)
{
    Reddo2dAtlas *const atlas = bake->args->atlas;
    unsigned int widest = 1u;
    unsigned int tallest = 1u;
    if (pack->pages > atlas->pages_room)
    {
        return REDDO2D_TABLE_FULL;
    }
    atlas->pages_count = pack->pages;
    for (unsigned int page = 0u; page < pack->pages; page += 1u)
    {
        Reddo2dAtlasPage *const record = &atlas->pages[page];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .val = 0u, .bytes = EMBED_SIZEOF(*record));
        if (pack_page_named(bake, page, record->name) == 0u)
        {
            return REDDO2D_TEXT_LONG;
        }
        record->width = pack->extent[page][0u];
        record->height = pack->extent[page][1u];
        record->format = REDDO2D_ATLAS_RGBA8888;
        record->filter_min = REDDO2D_ATLAS_NEAREST;
        record->filter_mag = REDDO2D_ATLAS_NEAREST;
        record->repeat = REDDO2D_ATLAS_REPEAT_NONE;
        record->pma = 1u;
        widest = (record->width > widest) ? record->width : widest;
        tallest = (record->height > tallest) ? record->height : tallest;
    }
    atlas->regions_count = bake->frames_count;
    for (unsigned int at = 0u; at < bake->frames_count; at += 1u)
    {
        if (pack_region_made(bake, &bake->frames[at], &atlas->regions[at]) == 0u)
        {
            return REDDO2D_TEXT_LONG;
        }
    }
    // the widest page widens to a size, and the pixels of the largest page fit a size
    Raster raster = {.pixels = g_platform_guard->temporary_buf_alloc((embed_word)widest * tallest * EMBED_SIZEOF(Color),
                                                                     bake->args->owner)};
    if (raster.pixels == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int answer = REDDO2D_READ;
    for (unsigned int page = 0u; (answer == REDDO2D_READ) && (page < pack->pages); page += 1u)
    {
        answer = pack_page_put(bake, pack, page, &raster);
    }
    g_platform_guard->buf_release(raster.pixels, bake->args->owner);
    return (answer == REDDO2D_READ)
               ? EMBED_CALL(reddo2d_atlas.sorted, Reddo2dAtlasCfg, .atlas = atlas, .owner = bake->args->owner)
               : answer;
}

unsigned int bake_packed(Bake *bake)
{
    Pack pack;
    unsigned int answer = pack_taken(&pack, bake, bake->measure->side);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = pack.orders, .bytes = EMBED_SIZEOF(BakeOrder),
                     .scratch = pack.scratch, .count = bake->frames_count, .order = pack_order);
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < bake->frames_count); at += 1u)
    {
        const BakeOrder *const order = &pack.orders[at];
        BakeFrame *const frame = &bake->frames[order->frame];
        if ((at > 0u) && pack_same(&pack.orders[at - 1u], order))
        {
            const BakeFrame *const first = &bake->frames[pack.orders[at - 1u].frame];
            frame->page = first->page;
            frame->x = first->x;
            frame->y = first->y;
            frame->alias = 1u;
            continue;
        }
        answer = pack_frame_placed(&pack, frame);
    }
    // the pages read the extents alone, and the draw of a page needs the room of these tables
    g_platform_guard->buf_release(pack.cell, bake->args->owner);
    return (answer == REDDO2D_READ) ? pack_atlas_made(bake, &pack) : answer;
}
