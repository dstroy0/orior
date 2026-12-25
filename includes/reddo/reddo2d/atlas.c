// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas.c: the walk of the lines of an atlas, the sort of its regions, the finds, and the write. The walk jumps from
// one line end to the next and gives each line to atlas_read.c. The sort is the sort of the decoder through a cell of
// the temporary tier (decoder_internal.h), and each find is a binary search (chain.c)
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_atlas_internal.h"
#include "statement.h"

// the blanks at the ends of a line
static const char s_blanks[] = " \t\r";

// the significant digits of a float that the write gives, which a float reads back whole
#define ATLAS_FLOAT_DIGITS 9u
// the decimals of a pivot that the write gives, which a number of 16.16 reads back whole
#define ATLAS_PIVOT_DECIMALS 6u

// the words that the write gives for the formats, the filters and the repeats, in the order of their codes
static const char *const s_format_words[] = {"Alpha",  "Intensity", "LuminanceAlpha", "RGB565",
                                             "RGB888", "RGBA4444",  "RGBA8888"};
static const char *const s_filter_words[] = {
    "Linear", "MipMap", "MipMapLinearLinear", "MipMapLinearNearest", "MipMapNearestLinear", "MipMapNearestNearest",
    "Nearest"};
static const char *const s_repeat_words[] = {"none", "x", "y", "xy"};

// the order of two regions: by name, then by index
static int atlas_region_order(const void *left, const void *right)
{
    const Reddo2dAtlasRegion *const one = (const Reddo2dAtlasRegion *)left;
    const Reddo2dAtlasRegion *const other = (const Reddo2dAtlasRegion *)right;
    const int names =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (names != 0) ? names : ((one->index < other->index) ? -1 : ((one->index > other->index) ? 1 : 0));
}

// the counts of the lines of an atlas: the names of its pages, the names of its regions, and its pairs
typedef struct
{
    unsigned int pages;
    unsigned int regions;
    unsigned int pairs;
} AtlasCounts;

// The counts of the `length` bytes at `text`. A jump finds each line end. A line that holds a byte and no `:`, or in
// double quotes, names a page or a region
static AtlasCounts atlas_lines_counted(const char *text, unsigned int length)
{
    AtlasCounts counts = {0u, 0u, 0u};
    unsigned int in = ATLAS_IN_NONE;
    int blank = 1;
    unsigned int at = 0u;
    while (at < length)
    {
        const StatementLine line = statement_line(text, length, at);
        const int keyed =
            !atlas_quoted(line.text, line.length) &&
            (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = ':') != NULL);
        if ((line.length != 0u) && !keyed)
        {
            in = (blank || (in == ATLAS_IN_NONE)) ? ATLAS_IN_PAGE : ATLAS_IN_REGION;
            counts.pages += (in == ATLAS_IN_PAGE) ? 1u : 0u;
            counts.regions += (in == ATLAS_IN_REGION) ? 1u : 0u;
        }
        const int paired =
            keyed && EMBED_CALL(atlas_line_paired, AtlasLineCfg, .in = &in, .text = line.text, .length = line.length);
        counts.pairs += paired ? 1u : 0u;
        blank = line.length == 0u;
        at = line.next;
    }
    return counts;
}

unsigned int reddo2d_atlas_counted(const Reddo2dAtlasCfg *args)
{
    if (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = args->length) != args->length)
    {
        return REDDO2D_NOT_TEXT;
    }
    const AtlasCounts counts = atlas_lines_counted(args->text, args->length);
    if (counts.regions > REDDO2D_REGIONS)
    {
        return REDDO2D_TOO_LARGE;
    }
    *args->pages_out = counts.pages;
    *args->regions_out = counts.regions;
    if (args->pairs_out != NULL)
    {
        *args->pairs_out = counts.pairs;
    }
    return REDDO2D_READ;
}

unsigned int reddo2d_atlas_sorted(const Reddo2dAtlasCfg *args)
{
    Reddo2dAtlas *const atlas = args->atlas;
    const CellOwner *const owner = args->owner;
    if (atlas->regions_count < 2u)
    {
        return REDDO2D_READ;
    }
    void *const spare = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)atlas->regions_count * sizeof(Reddo2dAtlasRegion), owner);
    if (spare == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = atlas->regions, .bytes = sizeof(Reddo2dAtlasRegion),
                     .scratch = spare, .count = atlas->regions_count, .order = atlas_region_order);
    g_platform_guard->buf_release(spare, owner);
    for (unsigned int at = 1u; at < atlas->regions_count; at += 1u)
    {
        const Reddo2dAtlasRegion *const one = &atlas->regions[at - 1u];
        const Reddo2dAtlasRegion *const other = &atlas->regions[at];
        if (atlas_region_order(one, other) == 0)
        {
            if (args->line_out != NULL)
            {
                *args->line_out = (one->line > other->line) ? one->line : other->line;
            }
            return REDDO2D_TWICE;
        }
    }
    return REDDO2D_READ;
}

// The place of each region after the sort put into its pairs. The pairs go in the order of the text, and so their lines
// rise. A binary search finds the first pair of the line of a region, and the others follow it
static void atlas_pairs_placed(const Reddo2dAtlas *atlas)
{
    for (unsigned int at = 0u; at < atlas->regions_count; at += 1u)
    {
        const unsigned int line = atlas->regions[at].line;
        unsigned int low = 0u;
        unsigned int high = atlas->pairs_count;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            const int below = atlas->pairs[middle].line < line;
            low = below ? (middle + 1u) : low;
            high = below ? high : middle;
        }
        for (; (low < atlas->pairs_count) && (atlas->pairs[low].line == line); low += 1u)
        {
            atlas->pairs[low].region = at;
        }
    }
}

unsigned int reddo2d_atlas_read(const Reddo2dAtlasCfg *args)
{
    Reddo2dAtlas *const atlas = args->atlas;
    atlas->pages_count = 0u;
    atlas->regions_count = 0u;
    atlas->pairs_count = 0u;
    unsigned int in = ATLAS_IN_NONE;
    unsigned int head = 0u;
    int blank = 1;
    unsigned int line = 0u;
    unsigned int at = 0u;
    unsigned int answer = REDDO2D_READ;
    while ((answer == REDDO2D_READ) && (at < args->length))
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = args->text + at, .cap = args->length - at, .byte = '\n');
        // the line end lies inside the text
        const unsigned int stop = (end != NULL) ? (unsigned int)(end - args->text) : args->length;
        const unsigned int front = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->text + at,
                                                            .cap = stop - at, .other = s_blanks);
        const unsigned int back =
            ((at + front) == stop)
                ? 0u
                : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = args->text + at + front,
                                           .cap = stop - at - front, .other = s_blanks);
        const unsigned int length = stop - at - front - back;
        line += 1u;
        if (length == 0u)
        {
            blank = 1;
        }
        else
        {
            answer = EMBED_CALL(atlas_line_read, AtlasLineCfg, .atlas = atlas, .in = &in, .head = &head,
                                .text = args->text + at + front, .length = length, .at = at + front, .line = line,
                                .blank = blank);
            blank = 0;
        }
        at = stop + 1u;
    }
    for (unsigned int each = 0u; (answer == REDDO2D_READ) && (each < atlas->regions_count); each += 1u)
    {
        Reddo2dAtlasRegion *const region = &atlas->regions[each];
        const int framed = (region->original_width != 0u) || (region->original_height != 0u);
        region->original_width = framed ? region->original_width : region->width;
        region->original_height = framed ? region->original_height : region->height;
    }
    if (answer == REDDO2D_READ)
    {
        // the sort gives the line of a name that comes twice, and no other refusal of it has a line
        line = 0u;
        answer =
            EMBED_CALL(reddo2d_atlas.sorted, Reddo2dAtlasCfg, .atlas = atlas, .line_out = &line, .owner = args->owner);
        atlas_pairs_placed(atlas);
    }
    if ((answer != REDDO2D_READ) && (args->line_out != NULL))
    {
        *args->line_out = line;
    }
    return answer;
}

// The first place of the sorted regions that does not go before the name `key` at `index`
static unsigned int atlas_lower(const Reddo2dAtlas *atlas, const Reddo2dAtlasRegion *key)
{
    unsigned int low = 0u;
    unsigned int high = atlas->regions_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int below = atlas_region_order(&atlas->regions[middle], key) < 0;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

// the name of `args` and its index as a key of the search: 1, or 0 for a name past REDDO2D_CHAIN_BYTES
static int atlas_key_set(const Reddo2dAtlasCfg *args, embed_i32 index, Reddo2dAtlasRegion *key)
{
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = REDDO2D_CHAIN_BYTES);
    if (length >= REDDO2D_CHAIN_BYTES)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .val = 0, .bytes = sizeof(*key));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = key->name, .src = args->name, .bytes = length);
    key->index = index;
    return 1;
}

unsigned int reddo2d_atlas_found(const Reddo2dAtlasCfg *args)
{
    Reddo2dAtlasRegion key;
    if (!atlas_key_set(args, args->index, &key))
    {
        return REDDO2D_NONE;
    }
    const Reddo2dAtlas *const atlas = args->atlas_read;
    const unsigned int at = atlas_lower(atlas, &key);
    return ((at < atlas->regions_count) && (atlas_region_order(&atlas->regions[at], &key) == 0)) ? at : REDDO2D_NONE;
}

unsigned int reddo2d_atlas_frames(const Reddo2dAtlasCfg *args)
{
    Reddo2dAtlasRegion key;
    // the least index goes before each index of the name
    if (!atlas_key_set(args, (embed_i32)(-2147483647 - 1), &key))
    {
        return REDDO2D_NONE;
    }
    const Reddo2dAtlas *const atlas = args->atlas_read;
    const unsigned int first = atlas_lower(atlas, &key);
    unsigned int end = first;
    while ((end < atlas->regions_count) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = atlas->regions[end].name,
                                                       .other = key.name, .bytes = REDDO2D_CHAIN_BYTES) == 0))
    {
        end += 1u;
    }
    *args->count_out = end - first;
    return (end > first) ? first : REDDO2D_NONE;
}

// the key `key` on the line, with two blanks before a key of a region, in the form `form`
static void atlas_key_put(VerbaLinea *line, unsigned int form, int region, const char *key)
{
    mmgr_line_put(line, (region && (form != REDDO2D_ATLAS_COMPACT)) ? "  " : "");
    mmgr_line_put(line, key);
    mmgr_line_put(line, (form != REDDO2D_ATLAS_COMPACT) ? ": " : ":");
}

// the sign between two values of a key in the form `form`
static const char *atlas_between(unsigned int form)
{
    return (form != REDDO2D_ATLAS_COMPACT) ? ", " : ",";
}

// the key `key` and its `count` numbers on the line, a key of a region where `region` is 1
static void atlas_numbers_put(VerbaLinea *line, unsigned int form, int region, const char *key,
                              const embed_i32 *numbers, unsigned int count)
{
    atlas_key_put(line, form, region, key);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : atlas_between(form));
        mmgr_line_decimal_signed(line, numbers[at]);
    }
    mmgr_line_ch(line, '\n');
}

// The line of the name `name`. It goes in double quotes where the read takes another name without them. That is a name
// with a `:`, with no byte, with a blank at one of its ends, or in double quotes itself
static void atlas_name_line_put(VerbaLinea *line, const char *name)
{
    // a name is below REDDO2D_CHAIN_BYTES
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = REDDO2D_CHAIN_BYTES);
    const StatementLine read = statement_line(name, length, 0u);
    const int quoted = (read.length != length) || (length == 0u) || atlas_quoted(name, length) ||
                       (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = name, .cap = length, .byte = ':') != NULL);
    mmgr_line_put(line, quoted ? "\"" : "");
    mmgr_line_put_n(line, name, length);
    mmgr_line_put(line, quoted ? "\"\n" : "\n");
}

// The line of the pivot of the region. A number with a fraction goes as a decimal, and each other goes whole
static void atlas_pivot_put(VerbaLinea *line, unsigned int form, const Reddo2dAtlasRegion *region)
{
    const embed_i32 whole[2] = {region->pivot_x, region->pivot_y};
    atlas_key_put(line, form, 1, "pivot");
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        mmgr_line_put(line, (at == 0u) ? "" : atlas_between(form));
        if ((region->pivot_fixed[at] % REDDO2D_FIXED(1)) != 0)
        {
            // a double holds each number of 16.16 whole
            mmgr_line_fixed(line, (double)region->pivot_fixed[at] / 65536.0, ATLAS_PIVOT_DECIMALS, 0u, EMBED_FALSE);
        }
        else
        {
            mmgr_line_decimal_signed(line, whole[at]);
        }
    }
    mmgr_line_ch(line, '\n');
}

// the lines of the region on the line, each key with a value other than the one the read takes without it
static void atlas_region_put(VerbaLinea *line, unsigned int form, const Reddo2dAtlasRegion *region)
{
    atlas_name_line_put(line, region->name);
    // a side of a page is far below 2^31
    const embed_i32 bounds[4] = {(embed_i32)region->x, (embed_i32)region->y, (embed_i32)region->width,
                                 (embed_i32)region->height};
    atlas_numbers_put(line, form, 1, "bounds", bounds, 4u);
    const embed_i32 offsets[4] = {region->offset_x, region->offset_y, (embed_i32)region->original_width,
                                  (embed_i32)region->original_height};
    const int trimmed = (region->offset_x != 0) || (region->offset_y != 0) ||
                        (region->original_width != region->width) || (region->original_height != region->height);
    const embed_i32 duration = (embed_i32)region->duration;
    if (trimmed)
    {
        atlas_numbers_put(line, form, 1, "offsets", offsets, 4u);
    }
    if (region->rotate != 0.0f)
    {
        atlas_key_put(line, form, 1, "rotate");
        // a double holds each float whole
        mmgr_line_general(line, (double)region->rotate, ATLAS_FLOAT_DIGITS, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    if (region->has_split)
    {
        atlas_numbers_put(line, form, 1, "split", region->split, 4u);
    }
    if (region->has_pad)
    {
        atlas_numbers_put(line, form, 1, "pad", region->pad, 4u);
    }
    if (region->index != REDDO2D_ATLAS_NO_INDEX)
    {
        atlas_numbers_put(line, form, 1, "index", &region->index, 1u);
    }
    if (region->has_pivot)
    {
        atlas_pivot_put(line, form, region);
    }
    if (region->duration != 0u)
    {
        atlas_numbers_put(line, form, 1, "duration", &duration, 1u);
    }
    if (region->has_box)
    {
        atlas_numbers_put(line, form, 1, "boundingbox", region->box, 4u);
    }
    if (region->has_root)
    {
        atlas_numbers_put(line, form, 1, "root", region->root, 2u);
    }
}

// The lines of the region on the line in the form of the versions before 4.0. A turn of 90 degrees is `true` there
static void atlas_legacy_region_put(VerbaLinea *line, const Reddo2dAtlasRegion *region)
{
    const unsigned int form = REDDO2D_ATLAS_LEGACY;
    atlas_name_line_put(line, region->name);
    atlas_key_put(line, form, 1, "rotate");
    if ((region->rotate == 0.0f) || (region->rotate == 90.0f))
    {
        mmgr_line_put(line, (region->rotate == 0.0f) ? "false" : "true");
    }
    else
    {
        // a double holds each float whole
        mmgr_line_general(line, (double)region->rotate, ATLAS_FLOAT_DIGITS, 0u, EMBED_FALSE);
    }
    mmgr_line_ch(line, '\n');
    // a side of a page is far below 2^31
    const embed_i32 place[2] = {(embed_i32)region->x, (embed_i32)region->y};
    const embed_i32 size[2] = {(embed_i32)region->width, (embed_i32)region->height};
    const embed_i32 original[2] = {(embed_i32)region->original_width, (embed_i32)region->original_height};
    const embed_i32 offset[2] = {region->offset_x, region->offset_y};
    atlas_numbers_put(line, form, 1, "xy", place, 2u);
    atlas_numbers_put(line, form, 1, "size", size, 2u);
    if (region->has_split)
    {
        atlas_numbers_put(line, form, 1, "split", region->split, 4u);
    }
    if (region->has_pad)
    {
        atlas_numbers_put(line, form, 1, "pad", region->pad, 4u);
    }
    atlas_numbers_put(line, form, 1, "orig", original, 2u);
    atlas_numbers_put(line, form, 1, "offset", offset, 2u);
    atlas_numbers_put(line, form, 1, "index", &region->index, 1u);
}

// The lines of the page on the line, each key with a value other than the one the read takes without it. The form of
// the versions before 4.0 gives each key that those versions have
static void atlas_page_put(VerbaLinea *line, unsigned int form, const Reddo2dAtlasPage *page)
{
    atlas_name_line_put(line, page->name);
    // a side of a page is far below 2^31
    const embed_i32 size[2] = {(embed_i32)page->width, (embed_i32)page->height};
    const int legacy = form == REDDO2D_ATLAS_LEGACY;
    atlas_numbers_put(line, form, 0, "size", size, 2u);
    if (legacy || (page->format != REDDO2D_ATLAS_RGBA8888))
    {
        atlas_key_put(line, form, 0, "format");
        mmgr_line_put(line, s_format_words[page->format]);
        mmgr_line_ch(line, '\n');
    }
    if (legacy || (page->filter_min != REDDO2D_ATLAS_NEAREST) || (page->filter_mag != REDDO2D_ATLAS_NEAREST))
    {
        atlas_key_put(line, form, 0, "filter");
        mmgr_line_put(line, s_filter_words[page->filter_min]);
        mmgr_line_put(line, atlas_between(form));
        mmgr_line_put(line, s_filter_words[page->filter_mag]);
        mmgr_line_ch(line, '\n');
    }
    if (legacy || (page->repeat != REDDO2D_ATLAS_REPEAT_NONE))
    {
        atlas_key_put(line, form, 0, "repeat");
        mmgr_line_put(line, s_repeat_words[page->repeat]);
        mmgr_line_ch(line, '\n');
    }
    if (page->pma && !legacy)
    {
        atlas_key_put(line, form, 0, "pma");
        mmgr_line_put(line, "true\n");
    }
    if ((page->scale > 0.0f) && !legacy)
    {
        atlas_key_put(line, form, 0, "scale");
        // a double holds each float whole
        mmgr_line_general(line, (double)page->scale, ATLAS_FLOAT_DIGITS, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

void reddo2d_atlas_written(const Reddo2dAtlasCfg *args)
{
    const Reddo2dAtlas *const atlas = args->atlas_read;
    VerbaLinea *const line = &args->text_out->line;
    for (unsigned int page = 0u; page < atlas->pages_count; page += 1u)
    {
        const int legacy = args->form == REDDO2D_ATLAS_LEGACY;
        mmgr_line_put(line, ((page == 0u) && !legacy) ? "" : "\n");
        atlas_page_put(line, args->form, &atlas->pages[page]);
        for (unsigned int at = 0u; at < atlas->regions_count; at += 1u)
        {
            const Reddo2dAtlasRegion *const region = &atlas->regions[at];
            if ((region->page == page) && legacy)
            {
                atlas_legacy_region_put(line, region);
            }
            else if (region->page == page)
            {
                atlas_region_put(line, args->form, region);
            }
        }
    }
}
