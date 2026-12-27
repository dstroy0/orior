// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas_test.c: the check of the atlas. An atlas of two pages reads with the keys of Spine and its scale, the older
// keys of libGDX, and the three keys of reddo2d. A region with no offsets has its own size as its frame. The regions
// sort by name and index. A find gives a region at its index, and the frames of an animation in order.
//
// A pivot keeps its fraction in 16.16, and a name in double quotes holds a `:`. Each reads back from the write.
//
// A key that the format does not give is a pair of its page or its region. So is a word of a format, a filter or a
// repeat. A pair keeps its region after the sort. A turn is a decimal from 0 to 360, and 360 is 0.
//
// The write gives a text that reads back to the same tables. A key before a page is a refusal at its line. So are a
// wrong count of values, a name that is too long, and a name and index that come twice
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/atlas.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_REGIONS 16u

static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasRegion s_again_regions[CHECK_REGIONS];
static Reddo2dAtlas s_atlas;
static Reddo2dAtlas s_again;
// the pages of an atlas of the check, and the pages of the atlas that reads its text again
#define CHECK_PAGES 4u
static Reddo2dAtlasPage s_pages[CHECK_PAGES];
static Reddo2dAtlasPage s_again_pages[CHECK_PAGES];

// the pages of an atlas past the pages of a bake, and the bytes of the text of each at most
#define CHECK_MANY (REDDO2D_PAGES + 88u)
#define CHECK_PAGE_BYTES 64u

// the atlas of the check: the second page in the older keys, and a walk of three frames out of order
static const char s_text[] = "\n"
                             "hero.png\n"
                             "size: 256, 128\n"
                             "filter: Linear, Linear\n"
                             "pma: true\n"
                             "scale: 0.5\n"
                             "walk\n"
                             "  bounds: 40, 0, 20, 30\n"
                             "  index: 2\n"
                             "  duration: 120\n"
                             "walk\n"
                             "  bounds: 0, 0, 20, 30\n"
                             "  offsets: 2, 1, 24, 32\n"
                             "  index: 0\n"
                             "  pivot: 12, 31\n"
                             "  boundingbox: 4, 2, 16, 28\n"
                             "  root: 0, 196608\n"
                             "idle\n"
                             "  bounds: 60, 0, 18, 28\n"
                             "  rotate: 90\n"
                             "walk\n"
                             "  bounds: 20, 0, 20, 30\n"
                             "  index: 1\n"
                             "\n"
                             "tiles.png\n"
                             "size: 64,64\n"
                             "format: RGB888\n"
                             "repeat: xy\n"
                             "grass\n"
                             "  rotate: true\n"
                             "  xy: 0, 0\n"
                             "  size: 16, 16\n"
                             "  orig: 18, 18\n"
                             "  offset: 1, 1\n"
                             "  split: 2, 2, 3, 3\n";

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the text read into `atlas` over `regions`: the answer, with the line of a refusal into `line`
static unsigned int read_of(const char *text, Reddo2dAtlas *atlas, Reddo2dAtlasRegion *regions, unsigned int *line)
{
    atlas->pages = (atlas == &s_atlas) ? s_pages : s_again_pages;
    atlas->pages_room = CHECK_PAGES;
    atlas->regions = regions;
    atlas->regions_room = CHECK_REGIONS;
    *line = 0u;
    return EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = text, .length = length_of(text), .atlas = atlas,
                      .line_out = line, .owner = g_view_owner);
}

// the lines of the `count` regions at `regions` taken out, as a write puts a region at another line of its text
static void lines_dropped(Reddo2dAtlasRegion *regions, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        regions[at].line = 0u;
    }
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = 4096u);
}

// the place of the region `name` at `index` of the atlas of the check
static unsigned int found(const char *name, embed_i32 index)
{
    return EMBED_CALL(reddo2d_atlas.found, Reddo2dAtlasCfg, .atlas_read = &s_atlas, .name = name, .index = index);
}

static void read_checked(void)
{
    unsigned int regions = 0u;
    unsigned int pages = 0u;
    cli_check((EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = s_text, .length = length_of(s_text),
                          .pages_out = &pages, .regions_out = &regions) == REDDO2D_READ) &&
                  (pages == 2u) && (regions == 5u),
              "the first pass counts each page and each region");
    unsigned int line = 0u;
    cli_check(read_of(s_text, &s_atlas, s_regions, &line) == REDDO2D_READ, "the atlas reads whole");
    const Reddo2dAtlasPage *const hero = &s_atlas.pages[0];
    const Reddo2dAtlasPage *const tiles = &s_atlas.pages[1];
    cli_check((s_atlas.pages_count == 2u) && same(hero->name, "hero.png") && (hero->width == 256u) &&
                  (hero->height == 128u) && (hero->filter_min == REDDO2D_ATLAS_LINEAR) &&
                  (hero->filter_mag == REDDO2D_ATLAS_LINEAR) && (hero->pma == 1u) &&
                  (hero->format == REDDO2D_ATLAS_RGBA8888) && (hero->repeat == REDDO2D_ATLAS_REPEAT_NONE) &&
                  (hero->scale == 0.5f),
              "a page holds its keys, and the format and repeat that it leaves out");
    cli_check(same(tiles->name, "tiles.png") && (tiles->width == 64u) && (tiles->format == REDDO2D_ATLAS_RGB888) &&
                  (tiles->repeat == REDDO2D_ATLAS_REPEAT_XY) && (tiles->filter_min == REDDO2D_ATLAS_NEAREST) &&
                  (tiles->pma == 0u) && (tiles->scale == 0.0f),
              "a page after a blank line is a page of its own");
    cli_check((s_atlas.regions_count == 5u) && same(s_regions[0].name, "grass") && same(s_regions[1].name, "idle") &&
                  same(s_regions[2].name, "walk") && (s_regions[2].index == 0) && (s_regions[3].index == 1) &&
                  (s_regions[4].index == 2),
              "the regions sort by name, then by index");
    const Reddo2dAtlasRegion *const walk = &s_regions[found("walk", 0)];
    cli_check((walk->page == 0u) && (walk->width == 20u) && (walk->offset_x == 2) && (walk->offset_y == 1) &&
                  (walk->original_width == 24u) && (walk->original_height == 32u) && (walk->has_pivot == 1u) &&
                  (walk->pivot_x == 12) && (walk->pivot_y == 31) && (walk->has_box == 1u) && (walk->box[3] == 28) &&
                  (walk->has_root == 1u) && (walk->root[0] == 0) && (walk->root[1] == 196608),
              "a region holds its bounds, its offsets, and the pivot, box and root of reddo2d");
    const Reddo2dAtlasRegion *const idle = &s_regions[found("idle", REDDO2D_ATLAS_NO_INDEX)];
    cli_check((idle->rotate == 90.0f) && (idle->line == 18u) && (idle->index == REDDO2D_ATLAS_NO_INDEX) &&
                  (idle->original_width == 18u) && (idle->original_height == 28u),
              "a region with no offsets has its own size as its frame, and no index");
    const Reddo2dAtlasRegion *const grass = &s_regions[found("grass", REDDO2D_ATLAS_NO_INDEX)];
    cli_check((grass->page == 1u) && (grass->rotate == 90.0f) && (grass->width == 16u) &&
                  (grass->original_width == 18u) && (grass->offset_x == 1) && (grass->has_split == 1u) &&
                  (grass->split[2] == 3),
              "the older keys give the same facts");
    unsigned int count = 0u;
    cli_check((EMBED_CALL(reddo2d_atlas.frames, Reddo2dAtlasCfg, .atlas_read = &s_atlas, .name = "walk",
                          .count_out = &count) == 2u) &&
                  (count == 3u) && (s_regions[4].duration == 120u) && (found("walk", 3) == REDDO2D_NONE) &&
                  (found("run", 0) == REDDO2D_NONE),
              "the frames of an animation come in order, and a region that is not there is none");
}

static void written_checked(void)
{
    PlatformText text;
    platform_text_begun(&text, 1ULL << 20u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = &s_atlas, .text_out = &text);
    const unsigned long long size = platform_text_size(&text);
    const char *const bytes = platform_text_bytes(&text);
    unsigned int line = 0u;
    s_again.pages = s_again_pages;
    s_again.pages_room = CHECK_PAGES;
    s_again.regions = s_again_regions;
    s_again.regions_room = CHECK_REGIONS;
    // the text of the check is a few hundred bytes
    const unsigned int answer = (bytes != EMBED_NULL) ? EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = bytes,
                                                                   .length = (unsigned int)size, .atlas = &s_again,
                                                                   .line_out = &line, .owner = g_view_owner)
                                                      : REDDO2D_NO_CELL;
    platform_text_ended(&text);
    lines_dropped(s_again_regions, CHECK_REGIONS);
    lines_dropped(s_regions, CHECK_REGIONS);
    cli_check((answer == REDDO2D_READ) && (s_again.pages_count == s_atlas.pages_count) &&
                  (s_again.regions_count == s_atlas.regions_count) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_again.pages, .other = s_atlas.pages,
                              .bytes = EMBED_SIZEOF(Reddo2dAtlasPage) * s_atlas.pages_count) == 0) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_again_regions, .other = s_regions,
                              .bytes = EMBED_SIZEOF(Reddo2dAtlasRegion) * s_atlas.regions_count) == 0),
              "the text of the write reads back to the same tables");
}

// the atlas of the check written in the form `form`: 1 where the text is `text`
static int formed(const Reddo2dAtlas *atlas, unsigned int form, const char *text)
{
    PlatformText made;
    platform_text_begun(&made, 1ULL << 16u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = atlas, .text_out = &made, .form = form);
    const char *const bytes = platform_text_bytes(&made);
    const int right = (bytes != EMBED_NULL) && (platform_text_size(&made) == length_of(text)) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes, .other = text, .bytes = length_of(text)) == 0);
    platform_text_ended(&made);
    return right;
}

// one page with a turned region that a trim cut, in the compact form and in the form of the versions before 4.0
static void forms_checked(void)
{
    static const char s_compact[] = "a.png\nsize:64,32\nfilter:Linear,Linear\npma:true\nhead\nbounds:2,4,10,20\n"
                                    "offsets:1,3,12,24\nrotate:90\n";
    static const char s_legacy[] = "\na.png\nsize: 64, 32\nformat: RGBA8888\nfilter: Linear, Linear\nrepeat: none\n"
                                   "head\n  rotate: true\n  xy: 2, 4\n  size: 10, 20\n  orig: 12, 24\n"
                                   "  offset: 1, 3\n  index: -1\n";
    Reddo2dAtlas atlas = {0};
    unsigned int line = 0u;
    cli_check((read_of(s_compact, &atlas, s_again_regions, &line) == REDDO2D_READ) &&
                  formed(&atlas, REDDO2D_ATLAS_COMPACT, s_compact),
              "the compact form has no blanks, and reads back");
    cli_check(formed(&atlas, REDDO2D_ATLAS_LEGACY, s_legacy), "the form before 4.0 gives each key of those versions");
    cli_check((read_of(s_legacy, &atlas, s_again_regions, &line) == REDDO2D_READ) && (atlas.regions_count == 1u) &&
                  (atlas.regions[0].rotate == 90.0f) && (atlas.regions[0].offset_y == 3) &&
                  (atlas.regions[0].original_width == 12u),
              "the form before 4.0 reads back");
}

// a name with a `:`, a pivot with a fraction, a whole pivot past the range of 16.16, and the names that need quotes
static const char s_decimal[] = "a.png\nsize: 8, 8\n\"run:fast\"\nbounds: 0, 0, 8, 8\npivot: 3.5, -1.25\n"
                                "far\nbounds: 0, 0, 8, 8\npivot: 40000, 0.5\n"
                                "  \"\"  \nbounds: 0, 0, 8, 8\n"
                                "\" blank \"\nbounds: 0, 0, 8, 8\n"
                                "\"\"quoted\"\"\nbounds: 0, 0, 8, 8\n";

static void decimal_checked(void)
{
    unsigned int line = 0u;
    unsigned int pages = 0u;
    unsigned int names = 0u;
    Reddo2dAtlas atlas = {0};
    Reddo2dAtlas again = {0};
    Reddo2dAtlasRegion regions[CHECK_REGIONS];
    cli_check((EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = s_decimal, .length = length_of(s_decimal),
                          .pages_out = &pages, .regions_out = &names) == REDDO2D_READ) &&
                  (pages == 1u) && (names == 5u),
              "the first pass counts a name in quotes, with a `:` or with no byte");
    cli_check(read_of(s_decimal, &atlas, s_again_regions, &line) == REDDO2D_READ, "a quoted name and a decimal read");
    const Reddo2dAtlasRegion *const fast = &atlas.regions[4];
    cli_check((atlas.regions_count == 5u) && same(atlas.regions[0].name, "") &&
                  same(atlas.regions[1].name, " blank ") && same(atlas.regions[2].name, "\"quoted\"") &&
                  same(atlas.regions[3].name, "far") && same(fast->name, "run:fast"),
              "a name in quotes keeps each byte between them");
    cli_check((fast->pivot_x == 4) && (fast->pivot_y == -1) && (fast->pivot_fixed[0] == 229376) &&
                  (fast->pivot_fixed[1] == -81920),
              "a pivot keeps its fraction in 16.16, and its whole number is the nearest one");
    cli_check((atlas.regions[3].pivot_x == 40000) && (atlas.regions[3].pivot_fixed[0] == 0) &&
                  (atlas.regions[3].pivot_y == 1) && (atlas.regions[3].pivot_fixed[1] == 32768),
              "a whole pivot past the range of 16.16 keeps its whole part alone");
    PlatformText text;
    platform_text_begun(&text, 1ULL << 20u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = &atlas, .text_out = &text);
    const char *const bytes = platform_text_bytes(&text);
    const unsigned int answer = (bytes != EMBED_NULL) ? read_of(bytes, &again, regions, &line) : REDDO2D_NO_CELL;
    platform_text_ended(&text);
    lines_dropped(regions, again.regions_count);
    lines_dropped(s_again_regions, atlas.regions_count);
    cli_check((answer == REDDO2D_READ) && (again.regions_count == atlas.regions_count) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = regions, .other = s_again_regions,
                              .bytes = EMBED_SIZEOF(Reddo2dAtlasRegion) * atlas.regions_count) == 0),
              "each quoted name and each fraction of a pivot reads back from the write");
    cli_check((read_of("a.png\nr\npivot: 1.5, x\n", &atlas, regions, &line) == REDDO2D_NUMBER) && (line == 3u) &&
                  (read_of("a.png\nr\npivot: 40000.5, 1\n", &atlas, regions, &line) == REDDO2D_RANGE) &&
                  (read_of("a.png\nr\npivot: 3000000000, 1\n", &atlas, regions, &line) == REDDO2D_RANGE),
              "a pivot that is no decimal, or past its range, is a refusal at its line");
}

// A page with a word of a format and a filter that no row has, and with a key of its own. Its two regions have keys of
// their own, and a turn of 360 and of a part of a degree
static const char s_pairs[] = "a.png\nsize: 8, 8\nformat: ASTC\nfilter: Linear, Cubic\nshape: 1\n"
                              "run\nbounds: 0, 0, 8, 8\norigin: 12, 7\n  tag:  a, b, c, d, e \nrotate: 360\n"
                              "idle\nbounds: 0, 0, 8, 8\norigin:\nrotate: 45.5\n";
#define CHECK_PAIRS 6u

// whether the pair at `at` of `atlas` has the name `name` and the values `values`, the page 0 and the region `region`
static int pair_is(const Reddo2dAtlas *atlas, unsigned int at, unsigned int region, const char *name,
                   const char *values)
{
    const Reddo2dAtlasPair *const pair = &atlas->pairs[at];
    return (pair->page == 0u) && (pair->region == region) && (pair->name[1] == length_of(name)) &&
           (pair->values[1] == length_of(values)) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_pairs + pair->name[0], .other = name, .bytes = pair->name[1]) ==
            0) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_pairs + pair->values[0], .other = values,
                       .bytes = pair->values[1]) == 0);
}

static void pairs_checked(void)
{
    Reddo2dAtlas atlas = {0};
    Reddo2dAtlas again = {0};
    Reddo2dAtlasRegion regions[CHECK_REGIONS];
    Reddo2dAtlasRegion again_regions[CHECK_REGIONS];
    Reddo2dAtlasPair pairs[CHECK_PAIRS];
    unsigned int pages = 0u;
    unsigned int names = 0u;
    unsigned int count = 0u;
    unsigned int line = 0u;
    cli_check((EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = s_pairs, .length = length_of(s_pairs),
                          .pages_out = &pages, .regions_out = &names, .pairs_out = &count) == REDDO2D_READ) &&
                  (pages == 1u) && (names == 2u) && (count == CHECK_PAIRS),
              "the first pass counts each key and each word that the format does not give");
    atlas.pairs = pairs;
    atlas.pairs_room = CHECK_PAIRS;
    cli_check((read_of(s_pairs, &atlas, regions, &line) == REDDO2D_READ) && (atlas.pairs_count == CHECK_PAIRS),
              "an atlas with keys of its own reads");
    cli_check(pair_is(&atlas, 0u, REDDO2D_NONE, "format", "ASTC") &&
                  pair_is(&atlas, 1u, REDDO2D_NONE, "filter", "Linear, Cubic") &&
                  pair_is(&atlas, 2u, REDDO2D_NONE, "shape", "1") &&
                  (atlas.pages[0].format == REDDO2D_ATLAS_RGBA8888) &&
                  (atlas.pages[0].filter_min == REDDO2D_ATLAS_NEAREST),
              "a pair of a page keeps its text, and the page keeps its defaults");
    cli_check(same(regions[1].name, "run") && pair_is(&atlas, 3u, 1u, "origin", "12, 7") &&
                  pair_is(&atlas, 4u, 1u, "tag", "a, b, c, d, e") && pair_is(&atlas, 5u, 0u, "origin", "") &&
                  (atlas.pairs[4].line == 6u) && (regions[1].line == 6u) && (atlas.pairs[0].line == 1u),
              "a pair of a region keeps its region after the sort");
    cli_check((regions[1].rotate == 0.0f) && (regions[0].rotate == 45.5f),
              "a turn of 360 is 0, and a turn keeps its part of a degree");
    atlas.pairs_room = CHECK_PAIRS - 1u;
    cli_check((read_of(s_pairs, &atlas, regions, &line) == REDDO2D_TABLE_FULL) && (line == 13u),
              "a pair with no room is a refusal at its line");
    atlas.pairs = EMBED_NULL;
    atlas.pairs_room = 0u;
    cli_check((read_of(s_pairs, &atlas, regions, &line) == REDDO2D_READ) && (atlas.pairs_count == 0u),
              "a caller with no table takes no pair");
    PlatformText text;
    platform_text_begun(&text, 1ULL << 20u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(reddo2d_atlas.written, Reddo2dAtlasCfg, .atlas_read = &atlas, .text_out = &text);
    const char *const bytes = platform_text_bytes(&text);
    const unsigned int answer = (bytes != EMBED_NULL) ? read_of(bytes, &again, again_regions, &line) : REDDO2D_NO_CELL;
    platform_text_ended(&text);
    cli_check((answer == REDDO2D_READ) && (again_regions[0].rotate == 45.5f),
              "a turn with a part of a degree reads back from the write");
}

// An atlas with more pages than a bake packs, each with one region of its name, read into one cell at its counts
static void pages_checked(void)
{
    PlatformText text;
    platform_text_begun(&text, CHECK_MANY * CHECK_PAGE_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    for (unsigned int page = 0u; page < CHECK_MANY; page += 1u)
    {
        mmgr_line_put(&text.line, (page == 0u) ? "p" : "\np");
        mmgr_line_decimal(&text.line, page, 4u);
        mmgr_line_put(&text.line, ".png\nsize: 1, 1\nr");
        mmgr_line_decimal(&text.line, page, 4u);
        mmgr_line_put(&text.line, "\nbounds: 0, 0, 1, 1\n");
    }
    const char *const bytes = platform_text_bytes(&text);
    // the text is CHECK_MANY times CHECK_PAGE_BYTES bytes at most, which an unsigned int holds
    const unsigned int length = (unsigned int)platform_text_size(&text);
    unsigned int pages = 0u;
    unsigned int regions = 0u;
    cli_check((bytes != EMBED_NULL) &&
                  (EMBED_CALL(reddo2d_atlas.counted, Reddo2dAtlasCfg, .text = bytes, .length = length,
                              .pages_out = &pages, .regions_out = &regions) == REDDO2D_READ) &&
                  (pages == CHECK_MANY) && (regions == CHECK_MANY),
              "the first pass counts more pages than a bake packs");
    const embed_word pages_bytes = (embed_word)CHECK_MANY * EMBED_SIZEOF(Reddo2dAtlasPage);
    unsigned char *const cell = (unsigned char *)g_platform_guard->temporary_buf_alloc(
        pages_bytes + ((embed_word)CHECK_MANY * EMBED_SIZEOF(Reddo2dAtlasRegion)), g_view_owner);
    Reddo2dAtlas atlas = {.pages = (Reddo2dAtlasPage *)(void *)cell,
                          .pages_room = CHECK_MANY,
                          .regions = (Reddo2dAtlasRegion *)(void *)(cell + pages_bytes),
                          .regions_room = CHECK_MANY};
    unsigned int line = 0u;
    cli_check((EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = bytes, .length = length, .atlas = &atlas,
                          .line_out = &line, .owner = g_view_owner) == REDDO2D_READ) &&
                  (atlas.pages_count == CHECK_MANY) && same(atlas.pages[CHECK_MANY - 1u].name, "p0599.png") &&
                  same(atlas.regions[CHECK_MANY - 1u].name, "r0599") &&
                  (atlas.regions[CHECK_MANY - 1u].page == (CHECK_MANY - 1u)),
              "an atlas reads each of its pages");
    atlas.pages_room = CHECK_MANY - 1u;
    cli_check((EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = bytes, .length = length, .atlas = &atlas,
                          .line_out = &line, .owner = g_view_owner) == REDDO2D_TABLE_FULL) &&
                  (line == ((5u * (CHECK_MANY - 1u)) + 1u)),
              "a page with no room is a refusal at its line");
    g_platform_guard->buf_release(cell, g_view_owner);
    platform_text_ended(&text);
}

static void refusals_checked(void)
{
    Reddo2dAtlasRegion regions[CHECK_REGIONS];
    Reddo2dAtlas atlas = {0};
    unsigned int line = 0u;
    cli_check((read_of("size: 4, 4\n", &atlas, regions, &line) == REDDO2D_NO_HEAD) && (line == 1u),
              "a key before a page is a refusal");
    cli_check((read_of("a.png\nr\nrotate: 361\n", &atlas, regions, &line) == REDDO2D_RANGE) && (line == 3u) &&
                  (read_of("a.png\nr\nrotate: -1\n", &atlas, regions, &line) == REDDO2D_RANGE) &&
                  (read_of("a.png\nr\nrotate: inf\n", &atlas, regions, &line) == REDDO2D_NUMBER) &&
                  (read_of("a.png\nr\nrotate: half\n", &atlas, regions, &line) == REDDO2D_NUMBER),
              "a turn outside 0 to 360, or one that is no decimal, is a refusal at its line");
    cli_check((read_of("a.png\npma: maybe\n", &atlas, regions, &line) == REDDO2D_UNKNOWN) && (line == 2u) &&
                  (read_of("a.png\nfilter: Linear\n", &atlas, regions, &line) == REDDO2D_WORD_COUNT) &&
                  (read_of("a.png\nr\nbounds: 1, 2, 3\n", &atlas, regions, &line) == REDDO2D_WORD_COUNT) &&
                  (read_of("a.png\nr\nbounds: 1, 2, x, 4\n", &atlas, regions, &line) == REDDO2D_NUMBER) &&
                  (read_of("a.png\nr\nbounds: 1, -2, 3, 4\n", &atlas, regions, &line) == REDDO2D_RANGE),
              "a wrong word, a wrong count of values, and a value that is no number or below 0 are refusals");
    cli_check((read_of("a.png\nscale: half\n", &atlas, regions, &line) == REDDO2D_NUMBER) &&
                  (read_of("a.png\nscale: 0\n", &atlas, regions, &line) == REDDO2D_RANGE) &&
                  (read_of("a.png\nscale: 2048\n", &atlas, regions, &line) == REDDO2D_RANGE) &&
                  (read_of("a.png\nscale: 1.25\n", &atlas, regions, &line) == REDDO2D_READ) &&
                  (atlas.pages[0].scale == 1.25f),
              "a scale is a decimal above 0 and at 1024 or below");
    cli_check(read_of("a.png\n"
                      "an_animation_name_that_runs_past_the_bytes_of_a_chain_name_and_on_"
                      "an_animation_name_that_runs_past_the_bytes_of_a_chain_name_and_on_"
                      "an_animation_name_that_runs_past_the_bytes_of_a_chain_name_and_on_"
                      "an_animation_name_that_runs_past_the_bytes_of_a_chain_name_and_on\n",
                      &atlas, regions, &line) == REDDO2D_TEXT_LONG,
              "a name past its bound is a refusal");
    cli_check((read_of("a.png\nr\nindex: 1\nr\nindex: 1\n", &atlas, regions, &line) == REDDO2D_TWICE) && (line == 4u),
              "a name and index that come twice are a refusal at the line of the second");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    read_checked();
    written_checked();
    forms_checked();
    decimal_checked();
    pairs_checked();
    pages_checked();
    refusals_checked();
    return cli_on_check();
}
