// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas.c: the compositor's glyph atlas. Pages of coverage bytes, each packed by a skyline (skyline.c). The
// place of a glyph of a reserved range in the range finds it, and a hash of its key finds any other. A page with no
// room lets the page drawn from least recently go, unless a range keeps it. The contrast tables lift a byte of coverage
// more where the text's brightness is near its ground's
#include "atlas_internal.h"
#include "skyline.h"

#include "../arith/arith.h"

// the alignment of the parts of a block in bytes, and the gutter of a page, the empty pixels right of and below a glyph
#define ATLAS_ALIGN 64ULL
#define ATLAS_ALIGNED(bytes_) ((((embed_u64)(bytes_)) + ATLAS_ALIGN - 1ULL) & ~(ATLAS_ALIGN - 1ULL))
#define ATLAS_GUTTER 1u

// the gamma that each contrast band lifts coverage through, the band of the most contrast first. That band lifts text
// as the text gamma of the window lifts it. Each band of less contrast lifts it more
static const float s_band_gamma[GUI_COMPOSITOR_BANDS] = {1.4f, 1.6f, 1.8f, 2.0f};

typedef struct
{
    GuiCompositor *compositor;
    const GuiCompositor *compositor_read;
    embed_u64 key;
    embed_u32 width;
    embed_u32 height;
    embed_u32 at;
    embed_u32 *x_out;
    embed_u32 *y_out;
} AtlasCtx;

// the entries of the hash for `glyphs_max` glyphs: a power of 2 at least twice them
static embed_u32 atlas_hash_size(embed_u32 glyphs_max)
{
    embed_u32 size = 16u;
    while (size < (glyphs_max * 2u))
    {
        size <<= 1u;
    }
    return size;
}

embed_u64 gui_compositor_atlas_bytes(const GuiCompositorLimitsCfg *limits)
{
    const embed_u32 side = limits->atlas_side;
    if ((side < 64u) || (side > 4096u) || ((side & (side - 1u)) != 0u) || (limits->atlas_pages == 0u) ||
        (limits->atlas_pages >= 0xffffu) || (limits->glyphs_max == 0u) || (limits->glyphs_max > 0x00ffffffu) ||
        (limits->items_max == 0u))
    {
        return 0ULL;
    }
    const embed_u64 pages = limits->atlas_pages;
    return ATLAS_ALIGNED(pages * side * side) + ATLAS_ALIGNED(pages * sizeof(GuiCompositorPage)) +
           ATLAS_ALIGNED(pages * 3ULL * GUI_SKYLINE_SLOTS(side) * sizeof(embed_u16)) +
           ATLAS_ALIGNED((embed_u64)limits->glyphs_max * sizeof(GuiCompositorGlyphEntry)) +
           ATLAS_ALIGNED((embed_u64)atlas_hash_size(limits->glyphs_max) * sizeof(embed_u32));
}

unsigned char *gui_compositor_atlas_place(GuiCompositor *compositor, unsigned char *place)
{
    const GuiCompositorLimitsCfg *const limits = &compositor->limits;
    const embed_u64 side = limits->atlas_side;
    compositor->coverage = place;
    place += ATLAS_ALIGNED((embed_u64)limits->atlas_pages * side * side);
    compositor->page = (GuiCompositorPage *)(void *)place;
    place += ATLAS_ALIGNED((embed_u64)limits->atlas_pages * sizeof(GuiCompositorPage));
    embed_u16 *const segments = (embed_u16 *)(void *)place;
    const embed_u64 slots = GUI_SKYLINE_SLOTS(side);
    place += ATLAS_ALIGNED((embed_u64)limits->atlas_pages * 3ULL * slots * sizeof(embed_u16));
    for (embed_u32 at = 0u; at < limits->atlas_pages; at += 1u)
    {
        GuiCompositorPage *const page = &compositor->page[at];
        GuiSkyline *const skyline = &page->skyline;
        skyline->segment_x = segments + ((embed_u64)at * 3ULL * slots);
        skyline->segment_y = skyline->segment_x + slots;
        skyline->segment_width = skyline->segment_y + slots;
        // a page's side is at most 4096, inside the 65535 of a skyline
        skyline->page_width = limits->atlas_side;
        skyline->page_height = limits->atlas_side;
        page->stamp = 0u;
        page->pinned = 0;
        EMBED_CALL(gui_skyline.cleared, GuiSkylineCfg, .skyline = skyline);
    }
    compositor->entry = (GuiCompositorGlyphEntry *)(void *)place;
    place += ATLAS_ALIGNED((embed_u64)limits->glyphs_max * sizeof(GuiCompositorGlyphEntry));
    __builtin_memset(compositor->entry, 0, (embed_u64)limits->glyphs_max * sizeof(GuiCompositorGlyphEntry));
    const embed_u32 hash_size = atlas_hash_size(limits->glyphs_max);
    compositor->hash = (embed_u32 *)(void *)place;
    place += ATLAS_ALIGNED((embed_u64)hash_size * sizeof(embed_u32));
    __builtin_memset(compositor->hash, 0, (embed_u64)hash_size * sizeof(embed_u32));
    compositor->hash_mask = hash_size - 1u;
    compositor->ranges = 0u;
    compositor->reserved = 0u;
    compositor->stamp = 0u;
    for (embed_u32 band = 0u; band < GUI_COMPOSITOR_BANDS; band += 1u)
    {
        for (embed_u32 at = 0u; at < 256u; at += 1u)
        {
            const float lifted = arith_pow_f32((float)at / 255.0f, 1.0f / s_band_gamma[band]);
            // a share from 0 to 1 is a byte once scaled
            compositor->contrast[band][at] = (unsigned char)((lifted * 255.0f) + 0.5f);
        }
    }
    return place;
}

// the key of a glyph: its face, size, place across a pixel and glyph packed in one word
static embed_u64 atlas_key(embed_u32 face, embed_u32 size, embed_u32 glyph, embed_u32 phase)
{
    return ((embed_u64)glyph << 32u) | ((embed_u64)(phase & 3u) << 30u) | ((embed_u64)(size & 0x3fffffu) << 8u) |
           (embed_u64)(face & 0xffu);
}

// the first place in the hash `key` probes from
static embed_u32 atlas_hash_start(const GuiCompositor *compositor, embed_u64 key)
{
    // the high half of the product spreads every bit of the key
    return (embed_u32)((key * 0x9e3779b97f4a7c15ULL) >> 32u) & compositor->hash_mask;
}

// the entry of a range's glyph: GUI_COMPOSITOR_NO_GLYPH where no range holds it
static embed_u32 atlas_range_entry(const GuiCompositor *compositor, embed_u32 face, embed_u32 size, embed_u32 glyph,
                                   embed_u32 phase)
{
    for (embed_u32 at = 0u; at < compositor->ranges; at += 1u)
    {
        const GuiCompositorGlyphRange *const range = &compositor->range[at];
        if ((range->face == face) && (range->size == size) && (glyph >= range->first) &&
            ((glyph - range->first) < range->count))
        {
            return range->base + ((glyph - range->first) * GUI_COMPOSITOR_PHASES) + (phase & 3u);
        }
    }
    return GUI_COMPOSITOR_NO_GLYPH;
}

// the entry the hash holds for `key`: GUI_COMPOSITOR_NO_GLYPH where it holds none
EMBED_INLINE embed_u32 atlas_hash_find(const AtlasCtx *args)
{
    const GuiCompositor *const compositor = args->compositor_read;
    embed_u32 at = atlas_hash_start(compositor, args->key);
    while (compositor->hash[at] != 0u)
    {
        const embed_u32 entry = compositor->hash[at] - 1u;
        if (compositor->entry[entry].baked && (compositor->entry[entry].key == args->key))
        {
            return entry;
        }
        at = (at + 1u) & compositor->hash_mask;
    }
    return GUI_COMPOSITOR_NO_GLYPH;
}

// the entry `at` put in the hash under its key
EMBED_INLINE void atlas_hash_put(const AtlasCtx *args)
{
    GuiCompositor *const compositor = args->compositor;
    embed_u32 place = atlas_hash_start(compositor, compositor->entry[args->at].key);
    while (compositor->hash[place] != 0u)
    {
        place = (place + 1u) & compositor->hash_mask;
    }
    compositor->hash[place] = args->at + 1u;
}

embed_u32 gui_compositor_glyph_find(const GuiCompositorGlyphFindCfg *args)
{
    const GuiCompositor *const compositor = args->compositor_read;
    const embed_u32 ranged = atlas_range_entry(compositor, args->face, args->size, args->glyph, args->phase);
    if (ranged != GUI_COMPOSITOR_NO_GLYPH)
    {
        return compositor->entry[ranged].baked ? ranged : GUI_COMPOSITOR_NO_GLYPH;
    }
    return EMBED_CALL(atlas_hash_find, AtlasCtx, .compositor_read = compositor,
                      .key = atlas_key(args->face, args->size, args->glyph, args->phase));
}

int gui_compositor_glyph_range(const GuiCompositorGlyphRangeCfg *args)
{
    GuiCompositor *const compositor = args->compositor;
    const embed_u64 entries = (embed_u64)args->count * GUI_COMPOSITOR_PHASES;
    if ((compositor->ranges >= GUI_COMPOSITOR_RANGES) || (args->count == 0u) ||
        ((compositor->reserved + entries) > compositor->limits.glyphs_max))
    {
        return 0;
    }
    // a range takes entries that hold no baked glyph yet
    for (embed_u64 at = compositor->reserved; at < (compositor->reserved + entries); at += 1u)
    {
        if (compositor->entry[at].baked)
        {
            return 0;
        }
    }
    GuiCompositorGlyphRange *const range = &compositor->range[compositor->ranges];
    range->face = args->face;
    range->size = args->size;
    range->first = args->first;
    range->count = args->count;
    range->base = compositor->reserved;
    compositor->ranges += 1u;
    // the entries are fewer than glyphs_max, inside 32 bits
    compositor->reserved += (embed_u32)entries;
    return 1;
}

// The page `at` let go: its skyline cleared, every glyph baked on it no longer baked, and the hash made again from
// the glyphs left
EMBED_INLINE void atlas_page_evict(const AtlasCtx *args)
{
    GuiCompositor *const compositor = args->compositor;
    EMBED_CALL(gui_skyline.cleared, GuiSkylineCfg, .skyline = &compositor->page[args->at].skyline);
    for (embed_u32 entry = 0u; entry < compositor->limits.glyphs_max; entry += 1u)
    {
        if (compositor->entry[entry].baked && (compositor->entry[entry].page == args->at))
        {
            compositor->entry[entry].baked = 0u;
        }
    }
    __builtin_memset(compositor->hash, 0, ((embed_u64)compositor->hash_mask + 1ULL) * sizeof(embed_u32));
    for (embed_u32 entry = compositor->reserved; entry < compositor->limits.glyphs_max; entry += 1u)
    {
        if (compositor->entry[entry].baked)
        {
            EMBED_CALL(atlas_hash_put, AtlasCtx, .compositor = compositor, .at = entry);
        }
    }
}

// A place on a page for a box `width` by `height`, with the page in the place of `at`. The result is the page. It is
// atlas_pages where each page is full and a range keeps each full page. The page with the oldest draw goes first
EMBED_INLINE embed_u32 atlas_room(const AtlasCtx *args)
{
    GuiCompositor *const compositor = args->compositor;
    for (embed_u32 page = 0u; page < compositor->limits.atlas_pages; page += 1u)
    {
        if (EMBED_CALL(gui_skyline.fit, GuiSkylineCfg, .skyline_read = &compositor->page[page].skyline,
                       .width = args->width, .height = args->height, .x_out = args->x_out,
                       .y_out = args->y_out) < compositor->page[page].skyline.segments)
        {
            return page;
        }
    }
    embed_u32 oldest = compositor->limits.atlas_pages;
    for (embed_u32 page = 0u; page < compositor->limits.atlas_pages; page += 1u)
    {
        if (!compositor->page[page].pinned && ((oldest == compositor->limits.atlas_pages) ||
                                               (compositor->page[page].stamp < compositor->page[oldest].stamp)))
        {
            oldest = page;
        }
    }
    if (oldest == compositor->limits.atlas_pages)
    {
        return oldest;
    }
    EMBED_CALL(atlas_page_evict, AtlasCtx, .compositor = compositor, .at = oldest);
    const embed_u32 fit =
        EMBED_CALL(gui_skyline.fit, GuiSkylineCfg, .skyline_read = &compositor->page[oldest].skyline,
                   .width = args->width, .height = args->height, .x_out = args->x_out, .y_out = args->y_out);
    return (fit < compositor->page[oldest].skyline.segments) ? oldest : compositor->limits.atlas_pages;
}

// a free entry past the ranges: GUI_COMPOSITOR_NO_GLYPH where every one holds a glyph
static embed_u32 atlas_entry_free(const GuiCompositor *compositor)
{
    for (embed_u32 at = compositor->reserved; at < compositor->limits.glyphs_max; at += 1u)
    {
        if (!compositor->entry[at].baked)
        {
            return at;
        }
    }
    return GUI_COMPOSITOR_NO_GLYPH;
}

embed_u32 gui_compositor_glyph_bake(const GuiCompositorGlyphBakeCfg *args)
{
    GuiCompositor *const compositor = args->compositor;
    const embed_u32 side = compositor->limits.atlas_side;
    if (((args->width != 0u) && (args->height != 0u) && (args->coverage == NULL)) ||
        ((args->width + ATLAS_GUTTER) > side) || ((args->height + ATLAS_GUTTER) > side))
    {
        return GUI_COMPOSITOR_NO_GLYPH;
    }
    const embed_u64 key = atlas_key(args->face, args->size, args->glyph, args->phase);
    const embed_u32 ranged = atlas_range_entry(compositor, args->face, args->size, args->glyph, args->phase);
    embed_u32 entry = ranged;
    if (entry == GUI_COMPOSITOR_NO_GLYPH)
    {
        entry = EMBED_CALL(atlas_hash_find, AtlasCtx, .compositor_read = compositor, .key = key);
    }
    const int hashed = (ranged == GUI_COMPOSITOR_NO_GLYPH) && (entry == GUI_COMPOSITOR_NO_GLYPH);
    if (hashed)
    {
        entry = atlas_entry_free(compositor);
        if (entry == GUI_COMPOSITOR_NO_GLYPH)
        {
            return entry;
        }
    }
    embed_u32 page = 0u;
    embed_u32 x = 0u;
    embed_u32 y = 0u;
    // A glyph baked again writes over its own box where the new box fits in it. A skyline cannot give back one box.
    // Thus a new box would hold the old one's room until its page goes
    const GuiCompositorGlyphEntry *const old = &compositor->entry[entry];
    const int in_place = old->baked && (old->width != 0u) && (args->width != 0u) && (args->height != 0u) &&
                         (args->width <= old->width) && (args->height <= old->height);
    if (in_place)
    {
        page = old->page;
        x = old->x;
        y = old->y;
        unsigned char *const bytes = compositor->coverage + ((embed_u64)page * side * side);
        // the old box cleared first: none of its coverage then stays beside a smaller glyph
        for (embed_u32 row = 0u; row < old->height; row += 1u)
        {
            __builtin_memset(bytes + ((embed_u64)(y + row) * side) + x, 0, old->width);
        }
        for (embed_u32 row = 0u; row < args->height; row += 1u)
        {
            __builtin_memcpy(bytes + ((embed_u64)(y + row) * side) + x, args->coverage + ((embed_u64)row * args->width),
                             args->width);
        }
        compositor->page[page].stamp = compositor->stamp;
    }
    else if ((args->width != 0u) && (args->height != 0u))
    {
        page = EMBED_CALL(atlas_room, AtlasCtx, .compositor = compositor, .width = args->width + ATLAS_GUTTER,
                          .height = args->height + ATLAS_GUTTER, .x_out = &x, .y_out = &y);
        if (page == compositor->limits.atlas_pages)
        {
            return GUI_COMPOSITOR_NO_GLYPH;
        }
        // a page let go to make room can have had this glyph's own entry: the entry is this glyph's again below
        GuiCompositorPage *const taken = &compositor->page[page];
        embed_u32 x_found = x;
        const embed_u32 at = EMBED_CALL(gui_skyline.fit, GuiSkylineCfg, .skyline_read = &taken->skyline,
                                        .width = args->width + ATLAS_GUTTER, .height = args->height + ATLAS_GUTTER,
                                        .x_out = &x_found, .y_out = &y);
        EMBED_CALL(gui_skyline.taken, GuiSkylineCfg, .skyline = &taken->skyline, .width = args->width + ATLAS_GUTTER,
                   .height = args->height + ATLAS_GUTTER, .at = at, .y_out = &y);
        x = x_found;
        unsigned char *const bytes = compositor->coverage + ((embed_u64)page * side * side);
        for (embed_u32 row = 0u; row < args->height; row += 1u)
        {
            __builtin_memcpy(bytes + ((embed_u64)(y + row) * side) + x, args->coverage + ((embed_u64)row * args->width),
                             args->width);
        }
        taken->pinned |= (ranged != GUI_COMPOSITOR_NO_GLYPH);
        taken->stamp = compositor->stamp;
    }
    GuiCompositorGlyphEntry *const put = &compositor->entry[entry];
    put->key = key;
    // a page's number, its places and a glyph's box are inside 16 bits by the limits
    put->page = (embed_u16)page;
    put->x = (embed_u16)x;
    put->y = (embed_u16)y;
    put->width = (embed_u16)args->width;
    put->height = (embed_u16)args->height;
    // a glyph's box is a few hundred pixels from its pen at the most, inside 16 bits
    put->left = (embed_i16)args->left;
    put->top = (embed_i16)args->top;
    put->advance = args->advance;
    const int was_baked = (put->baked != 0u);
    put->baked = 1u;
    if (hashed || ((ranged == GUI_COMPOSITOR_NO_GLYPH) && !was_baked))
    {
        EMBED_CALL(atlas_hash_put, AtlasCtx, .compositor = compositor, .at = entry);
    }
    return entry;
}
