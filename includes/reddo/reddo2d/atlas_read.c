// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// atlas_read.c: the read of an atlas. The read jumps from one line end to the next, and cuts the blanks off each line.
// A line with no `:`, or in double quotes, names a page or a region. Each other line is a key and its values, split at
// each comma. The key finds its row in the table of the page or of the region. A key of no row is a pair, and so is a
// format, a filter or a repeat with a word of no row.
//
// The tables of keys and words are short, and a find walks them as the decoder walks its names (decoder_internal.h).
// The regions are whole before a find, and the read sorts them once by name and index (chain.c)
#include "../../base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_atlas_internal.h"
#include "statement.h"

// the blanks that the read cuts off a line and a value, and the bytes of a whole number
static const char s_blanks[] = " \t\r";
static const char s_whole[] = "+-0123456789";

// the most values of a key, and the bytes of the longest number
#define ATLAS_VALUES 4u
#define ATLAS_NUMBER_BYTES 24u

// a word and its code
typedef struct
{
    const char *word;
    unsigned int code;
} AtlasWord;

// the words of the formats, the filters and the repeats, each table in the order of its words
#define ATLAS_FORMATS 7u
static const AtlasWord s_formats[ATLAS_FORMATS] = {{"Alpha", REDDO2D_ATLAS_ALPHA},
                                                   {"Intensity", REDDO2D_ATLAS_INTENSITY},
                                                   {"LuminanceAlpha", REDDO2D_ATLAS_LUMINANCE_ALPHA},
                                                   {"RGB565", REDDO2D_ATLAS_RGB565},
                                                   {"RGB888", REDDO2D_ATLAS_RGB888},
                                                   {"RGBA4444", REDDO2D_ATLAS_RGBA4444},
                                                   {"RGBA8888", REDDO2D_ATLAS_RGBA8888}};
#define ATLAS_FILTERS 7u
static const AtlasWord s_filters[ATLAS_FILTERS] = {{"Linear", REDDO2D_ATLAS_LINEAR},
                                                   {"MipMap", REDDO2D_ATLAS_MIPMAP},
                                                   {"MipMapLinearLinear", REDDO2D_ATLAS_MIPMAP_LINEAR_LINEAR},
                                                   {"MipMapLinearNearest", REDDO2D_ATLAS_MIPMAP_LINEAR_NEAREST},
                                                   {"MipMapNearestLinear", REDDO2D_ATLAS_MIPMAP_NEAREST_LINEAR},
                                                   {"MipMapNearestNearest", REDDO2D_ATLAS_MIPMAP_NEAREST_NEAREST},
                                                   {"Nearest", REDDO2D_ATLAS_NEAREST}};
#define ATLAS_REPEATS 4u
static const AtlasWord s_repeats[ATLAS_REPEATS] = {{"none", REDDO2D_ATLAS_REPEAT_NONE},
                                                   {"x", REDDO2D_ATLAS_REPEAT_X},
                                                   {"xy", REDDO2D_ATLAS_REPEAT_XY},
                                                   {"y", REDDO2D_ATLAS_REPEAT_Y}};
#define ATLAS_TRUTHS 2u
static const AtlasWord s_truths[ATLAS_TRUTHS] = {{"false", 0u}, {"true", 1u}};

// the keys of a page and of a region, and the count of values that each takes
#define ATLAS_PAGE_SIZE 0u
#define ATLAS_PAGE_FORMAT 1u
#define ATLAS_PAGE_FILTER 2u
#define ATLAS_PAGE_REPEAT 3u
#define ATLAS_PAGE_PMA 4u
#define ATLAS_PAGE_SCALE 5u
#define ATLAS_PAGE_KEYS 6u
static const AtlasWord s_page_keys[ATLAS_PAGE_KEYS] = {{"size", ATLAS_PAGE_SIZE},     {"format", ATLAS_PAGE_FORMAT},
                                                       {"filter", ATLAS_PAGE_FILTER}, {"repeat", ATLAS_PAGE_REPEAT},
                                                       {"pma", ATLAS_PAGE_PMA},       {"scale", ATLAS_PAGE_SCALE}};
static const unsigned int s_page_values[ATLAS_PAGE_KEYS] = {2u, 1u, 2u, 1u, 1u, 1u};

// the most scale of a page, past which a scale is out of range
#define ATLAS_SCALE_MOST 1024.0
// the most whole pivot on each side of 0, past which a pivot is out of range
#define ATLAS_PIVOT_MOST 2147483647.0
// the degrees of a whole turn, the most of a `rotate`
#define ATLAS_TURN 360.0

#define ATLAS_BOUNDS 0u
#define ATLAS_XY 1u
#define ATLAS_SIZE 2u
#define ATLAS_OFFSETS 3u
#define ATLAS_OFFSET 4u
#define ATLAS_ORIG 5u
#define ATLAS_ROTATE 6u
#define ATLAS_INDEX 7u
#define ATLAS_SPLIT 8u
#define ATLAS_PAD 9u
#define ATLAS_PIVOT 10u
#define ATLAS_DURATION 11u
#define ATLAS_BOX 12u
#define ATLAS_ROOT 13u
#define ATLAS_REGION_KEYS 14u
static const AtlasWord s_region_keys[ATLAS_REGION_KEYS] = {
    {"bounds", ATLAS_BOUNDS},   {"xy", ATLAS_XY},     {"size", ATLAS_SIZE},     {"offsets", ATLAS_OFFSETS},
    {"offset", ATLAS_OFFSET},   {"orig", ATLAS_ORIG}, {"rotate", ATLAS_ROTATE}, {"index", ATLAS_INDEX},
    {"split", ATLAS_SPLIT},     {"pad", ATLAS_PAD},   {"pivot", ATLAS_PIVOT},   {"duration", ATLAS_DURATION},
    {"boundingbox", ATLAS_BOX}, {"root", ATLAS_ROOT}};
static const unsigned int s_region_values[ATLAS_REGION_KEYS] = {4u, 2u, 2u, 4u, 2u, 2u, 1u, 1u, 4u, 4u, 2u, 1u, 4u, 2u};

// a piece of the text
typedef struct
{
    const char *text;
    unsigned int length;
} AtlasPiece;

typedef struct
{
    Reddo2dAtlas *atlas;
    unsigned int in;
    AtlasPiece key;
    unsigned int code;
    AtlasPiece rest;
    AtlasPiece value[ATLAS_VALUES];
    unsigned int values;
    embed_i32 number[ATLAS_VALUES];
} AtlasCtx;

// the piece without the blanks at its ends
static AtlasPiece atlas_trimmed(AtlasPiece piece)
{
    const unsigned int front = (piece.length == 0u)
                                   ? 0u
                                   : (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = piece.text,
                                                              .cap = piece.length, .other = s_blanks);
    const unsigned int back =
        (front == piece.length) ? 0u
                                : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = piece.text + front,
                                                           .cap = piece.length - front, .other = s_blanks);
    return (AtlasPiece){.text = piece.text + front, .length = piece.length - front - back};
}

// whether the piece holds the bytes of the terminated `word`
static int atlas_is(AtlasPiece piece, const char *word)
{
    return (EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = (embed_word)piece.length + 1u) ==
            piece.length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = piece.text, .other = word, .bytes = piece.length) == 0);
}

// the code of the word of the piece among `count` words, REDDO2D_NONE where none has it
static unsigned int atlas_word_code(AtlasPiece piece, const AtlasWord *words, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (atlas_is(piece, words[at].word))
        {
            return words[at].code;
        }
    }
    return REDDO2D_NONE;
}

// The values of the line after its `:`, split at each comma, into the context. The answer is REDDO2D_READ, or
// REDDO2D_WORD_COUNT for more than ATLAS_VALUES or an empty value
static unsigned int atlas_values_split(AtlasCtx *read, AtlasPiece rest)
{
    read->values = 0u;
    unsigned int at = 0u;
    for (;;)
    {
        const char *const comma =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = rest.text + at, .cap = rest.length - at, .byte = ',');
        // a comma lies inside the rest
        const unsigned int end = (comma != EMBED_NULL) ? (unsigned int)(comma - rest.text) : rest.length;
        const AtlasPiece value = atlas_trimmed((AtlasPiece){.text = rest.text + at, .length = end - at});
        if ((read->values == ATLAS_VALUES) || (value.length == 0u))
        {
            return REDDO2D_WORD_COUNT;
        }
        read->value[read->values] = value;
        read->values += 1u;
        if (comma == EMBED_NULL)
        {
            return REDDO2D_READ;
        }
        at = end + 1u;
    }
}

// The values of the context read as whole numbers. The answer is REDDO2D_READ, or REDDO2D_NUMBER for a value that is
// no whole number or passes 32 bits
static unsigned int atlas_numbers_read(AtlasCtx *read)
{
    for (unsigned int at = 0u; at < read->values; at += 1u)
    {
        const AtlasPiece value = read->value[at];
        char digits[ATLAS_NUMBER_BYTES];
        if ((value.length >= ATLAS_NUMBER_BYTES) || (EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = value.text,
                                                                .cap = value.length, .other = s_whole) != value.length))
        {
            return REDDO2D_NUMBER;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = value.text, .bytes = value.length);
        digits[value.length] = '\0';
        const char *end = EMBED_NULL;
        const embed_iword number = EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = digits, .end = &end);
        if ((end != (digits + value.length)) || (number < -2147483647L) || (number > 2147483647L))
        {
            return REDDO2D_NUMBER;
        }
        // the number lies inside 32 bits
        read->number[at] = (embed_i32)number;
    }
    return REDDO2D_READ;
}

// the name of the piece into `name` of REDDO2D_CHAIN_BYTES, 0 after its end: REDDO2D_READ, or REDDO2D_TEXT_LONG
static unsigned int atlas_name_set(char *name, AtlasPiece piece)
{
    if (piece.length >= REDDO2D_CHAIN_BYTES)
    {
        return REDDO2D_TEXT_LONG;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .val = 0, .bytes = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = piece.text, .bytes = piece.length);
    return REDDO2D_READ;
}

// the piece read as a decimal into `number`: REDDO2D_READ, or REDDO2D_NUMBER for a value that is no decimal
static unsigned int atlas_decimal_read(AtlasPiece value, double *number)
{
    char digits[ATLAS_NUMBER_BYTES];
    if (value.length >= ATLAS_NUMBER_BYTES)
    {
        return REDDO2D_NUMBER;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = digits, .src = value.text, .bytes = value.length);
    digits[value.length] = '\0';
    const char *end = EMBED_NULL;
    *number = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = digits, .end = &end);
    return (end == (digits + value.length)) ? REDDO2D_READ : REDDO2D_NUMBER;
}

// The value of the context read as the scale of `page`, a decimal above 0. The answer is REDDO2D_READ, REDDO2D_NUMBER
// for a value that is no decimal, or REDDO2D_RANGE for a scale at 0 or below, or past ATLAS_SCALE_MOST
static unsigned int atlas_scale_read(const AtlasCtx *read, Reddo2dAtlasPage *page)
{
    double scale = 0.0;
    const unsigned int answer = atlas_decimal_read(read->value[0], &scale);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (!(scale > 0.0) || (scale > ATLAS_SCALE_MOST))
    {
        return REDDO2D_RANGE;
    }
    // the scale is above 0 and at ATLAS_SCALE_MOST or below, inside the range of a float
    page->scale = (float)scale;
    return REDDO2D_READ;
}

// The codes of the words of the key of the context into `codes`, for a key of a page that takes words. The answer is
// REDDO2D_READ, or REDDO2D_UNKNOWN for a word of no row
static unsigned int atlas_page_words(const AtlasCtx *read, unsigned int codes[2])
{
    static const AtlasWord *const s_words[ATLAS_PAGE_KEYS] = {EMBED_NULL, s_formats, s_filters,
                                                              s_repeats,  s_truths,  EMBED_NULL};
    static const unsigned int s_counts[ATLAS_PAGE_KEYS] = {
        0u, ATLAS_FORMATS, ATLAS_FILTERS, ATLAS_REPEATS, ATLAS_TRUTHS, 0u};
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; at < read->values; at += 1u)
    {
        codes[at] = atlas_word_code(read->value[at], s_words[read->code], s_counts[read->code]);
        answer = (codes[at] == REDDO2D_NONE) ? REDDO2D_UNKNOWN : answer;
    }
    return answer;
}

// The key of the context put on the last page, a key of a row. The answer is REDDO2D_READ, or a refusal of the format
static unsigned int atlas_page_key(AtlasCtx *read)
{
    Reddo2dAtlasPage *const page = &read->atlas->pages[read->atlas->pages_count - 1u];
    const unsigned int key = read->code;
    if (read->values != s_page_values[key])
    {
        return REDDO2D_WORD_COUNT;
    }
    if (key == ATLAS_PAGE_SIZE)
    {
        const unsigned int answer = atlas_numbers_read(read);
        if ((answer != REDDO2D_READ) || (read->number[0] < 0) || (read->number[1] < 0))
        {
            return (answer != REDDO2D_READ) ? answer : REDDO2D_RANGE;
        }
        // each side is at 0 or above
        page->width = (unsigned int)read->number[0];
        page->height = (unsigned int)read->number[1];
        return REDDO2D_READ;
    }
    if (key == ATLAS_PAGE_SCALE)
    {
        return atlas_scale_read(read, page);
    }
    unsigned int codes[2] = {0u, 0u};
    const unsigned int worded = atlas_page_words(read, codes);
    if (worded != REDDO2D_READ)
    {
        return worded;
    }
    page->format = (key == ATLAS_PAGE_FORMAT) ? codes[0] : page->format;
    page->filter_min = (key == ATLAS_PAGE_FILTER) ? codes[0] : page->filter_min;
    page->filter_mag = (key == ATLAS_PAGE_FILTER) ? codes[1] : page->filter_mag;
    page->repeat = (key == ATLAS_PAGE_REPEAT) ? codes[0] : page->repeat;
    page->pma = (key == ATLAS_PAGE_PMA) ? codes[0] : page->pma;
    return REDDO2D_READ;
}

// The numbers of the context put on the region by the key `key`. The answer is REDDO2D_READ, or REDDO2D_RANGE for a
// place, a size or a time below 0
static unsigned int atlas_region_numbers(const AtlasCtx *read, Reddo2dAtlasRegion *region, unsigned int key)
{
    const embed_i32 *const number = read->number;
    const int sides = (key == ATLAS_BOUNDS) || (key == ATLAS_XY) || (key == ATLAS_SIZE) || (key == ATLAS_ORIG);
    for (unsigned int at = 0u; at < read->values; at += 1u)
    {
        if (sides && (number[at] < 0))
        {
            return REDDO2D_RANGE;
        }
    }
    // the places and sizes are at 0 or above, which the check above holds
    switch (key)
    {
    case ATLAS_BOUNDS:
        region->x = (unsigned int)number[0];
        region->y = (unsigned int)number[1];
        region->width = (unsigned int)number[2];
        region->height = (unsigned int)number[3];
        break;
    case ATLAS_XY:
        region->x = (unsigned int)number[0];
        region->y = (unsigned int)number[1];
        break;
    case ATLAS_SIZE:
        region->width = (unsigned int)number[0];
        region->height = (unsigned int)number[1];
        break;
    case ATLAS_OFFSETS:
        if ((number[2] < 0) || (number[3] < 0))
        {
            return REDDO2D_RANGE;
        }
        region->offset_x = number[0];
        region->offset_y = number[1];
        region->original_width = (unsigned int)number[2];
        region->original_height = (unsigned int)number[3];
        break;
    case ATLAS_OFFSET:
        region->offset_x = number[0];
        region->offset_y = number[1];
        break;
    case ATLAS_ORIG:
        region->original_width = (unsigned int)number[0];
        region->original_height = (unsigned int)number[1];
        break;
    case ATLAS_INDEX:
        region->index = number[0];
        break;
    case ATLAS_SPLIT:
        region->has_split = 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = region->split, .src = number, .bytes = EMBED_SIZEOF(region->split));
        break;
    case ATLAS_PAD:
        region->has_pad = 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = region->pad, .src = number, .bytes = EMBED_SIZEOF(region->pad));
        break;
    case ATLAS_DURATION:
        if (number[0] < 0)
        {
            return REDDO2D_RANGE;
        }
        region->duration = (unsigned int)number[0];
        break;
    case ATLAS_ROOT:
        region->has_root = 1u;
        region->root[0] = number[0];
        region->root[1] = number[1];
        break;
    default:
        region->has_box = 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = region->box, .src = number, .bytes = EMBED_SIZEOF(region->box));
        break;
    }
    return REDDO2D_READ;
}

// The two decimals of the context read as the pivot of `region`. A whole number past the range of 16.16 keeps its whole
// part alone. The answer is REDDO2D_READ, REDDO2D_NUMBER for a value that is no decimal, or REDDO2D_RANGE for any other
// value past the range of 16.16, or past ATLAS_PIVOT_MOST
static unsigned int atlas_pivot_read(const AtlasCtx *read, Reddo2dAtlasRegion *region)
{
    embed_i32 whole[2] = {0, 0};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        double number = 0.0;
        const unsigned int answer = atlas_decimal_read(read->value[at], &number);
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        if (statement_fixed(number, &region->pivot_fixed[at]) == REDDO2D_READ)
        {
            whole[at] = statement_fixed_whole(region->pivot_fixed[at]);
            continue;
        }
        if ((arith_abs(number) > ATLAS_PIVOT_MOST) || (arith_whole(number) != number))
        {
            return REDDO2D_RANGE;
        }
        region->pivot_fixed[at] = 0;
        // the number is whole and at ATLAS_PIVOT_MOST or below on each side of 0, which 32 bits hold
        whole[at] = (embed_i32)number;
    }
    region->has_pivot = 1u;
    region->pivot_x = whole[0];
    region->pivot_y = whole[1];
    return REDDO2D_READ;
}

// The value of the context read as the turn of `region`, a decimal from 0 to 360, where 360 is 0. The words `true` and
// `false` of the older atlas are 90 degrees and none. The answer is REDDO2D_READ, REDDO2D_NUMBER for a value that is no
// decimal, or REDDO2D_RANGE for a turn outside 0 to 360
static unsigned int atlas_turn_read(const AtlasCtx *read, Reddo2dAtlasRegion *region)
{
    const unsigned int truth = atlas_word_code(read->value[0], s_truths, ATLAS_TRUTHS);
    double turn = (truth == 1u) ? 90.0 : 0.0;
    const unsigned int answer = (truth == REDDO2D_NONE) ? atlas_decimal_read(read->value[0], &turn) : REDDO2D_READ;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if (!(turn >= 0.0) || (turn > ATLAS_TURN))
    {
        return REDDO2D_RANGE;
    }
    // the turn lies from 0 to 360, inside the range of a float
    const float degrees = (float)turn;
    region->rotate = (degrees >= (float)ATLAS_TURN) ? 0.0f : degrees;
    return REDDO2D_READ;
}

// The key of the context put on the last region, a key of a row. The answer is REDDO2D_READ, or a refusal of the format
static unsigned int atlas_region_key(AtlasCtx *read)
{
    Reddo2dAtlasRegion *const region = &read->atlas->regions[read->atlas->regions_count - 1u];
    const unsigned int key = read->code;
    if (read->values != s_region_values[key])
    {
        return REDDO2D_WORD_COUNT;
    }
    if (key == ATLAS_ROTATE)
    {
        return atlas_turn_read(read, region);
    }
    if (key == ATLAS_PIVOT)
    {
        return atlas_pivot_read(read, region);
    }
    const unsigned int answer = atlas_numbers_read(read);
    return (answer == REDDO2D_READ) ? atlas_region_numbers(read, region, key) : answer;
}

// The name `line` put as a new page where `page` is 1, else as a new region of the last page. `number` is the number of
// the line. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG, or REDDO2D_TABLE_FULL
static unsigned int atlas_name_put(AtlasCtx *read, AtlasPiece line, unsigned int number, int page)
{
    Reddo2dAtlas *const atlas = read->atlas;
    if (page)
    {
        if (atlas->pages_count == atlas->pages_room)
        {
            return REDDO2D_TABLE_FULL;
        }
        Reddo2dAtlasPage *const put = &atlas->pages[atlas->pages_count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = put, .val = 0, .bytes = EMBED_SIZEOF(*put));
        put->format = REDDO2D_ATLAS_RGBA8888;
        put->filter_min = REDDO2D_ATLAS_NEAREST;
        put->filter_mag = REDDO2D_ATLAS_NEAREST;
        atlas->pages_count += 1u;
        read->in = ATLAS_IN_PAGE;
        return atlas_name_set(put->name, line);
    }
    if (atlas->regions_count == atlas->regions_room)
    {
        return REDDO2D_TABLE_FULL;
    }
    Reddo2dAtlasRegion *const put = &atlas->regions[atlas->regions_count];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = put, .val = 0, .bytes = EMBED_SIZEOF(*put));
    put->page = atlas->pages_count - 1u;
    put->index = REDDO2D_ATLAS_NO_INDEX;
    put->line = number;
    atlas->regions_count += 1u;
    read->in = ATLAS_IN_REGION;
    return atlas_name_set(put->name, line);
}

// The key and the values of the line into the context, for a line with a `:` at `colon`. The answer is REDDO2D_READ, or
// the refusal of the split of the values
static unsigned int atlas_key_split(AtlasCtx *read, AtlasPiece line, const char *colon)
{
    // the colon lies inside the line
    const unsigned int length = (unsigned int)(colon - line.text);
    const int page = read->in == ATLAS_IN_PAGE;
    read->key = atlas_trimmed((AtlasPiece){.text = line.text, .length = length});
    read->code =
        atlas_word_code(read->key, page ? s_page_keys : s_region_keys, page ? ATLAS_PAGE_KEYS : ATLAS_REGION_KEYS);
    read->rest = atlas_trimmed((AtlasPiece){.text = colon + 1, .length = line.length - length - 1u});
    return atlas_values_split(read, read->rest);
}

// Whether the key of the context is a pair. A key of no row is one, and so is a format, a filter or a repeat with a
// word of no row. `split` is the answer of the split of its values, as a key of a row with a wrong count of values is
// damage
static int atlas_paired(const AtlasCtx *read, unsigned int split)
{
    if (read->code == REDDO2D_NONE)
    {
        return 1;
    }
    const int worded =
        (read->in == ATLAS_IN_PAGE) &&
        ((read->code == ATLAS_PAGE_FORMAT) || (read->code == ATLAS_PAGE_FILTER) || (read->code == ATLAS_PAGE_REPEAT));
    if (!worded || (split != REDDO2D_READ) || (read->values != s_page_values[read->code]))
    {
        return 0;
    }
    unsigned int codes[2] = {0u, 0u};
    return atlas_page_words(read, codes) != REDDO2D_READ;
}

// The key of the context put as a pair at the end of the pairs, where the caller takes them. The answer is
// REDDO2D_READ, or REDDO2D_TABLE_FULL
static unsigned int atlas_pair_put(const AtlasCtx *read, const AtlasLineCfg *args)
{
    Reddo2dAtlas *const atlas = read->atlas;
    if (atlas->pairs == EMBED_NULL)
    {
        return REDDO2D_READ;
    }
    if (atlas->pairs_count == atlas->pairs_room)
    {
        return REDDO2D_TABLE_FULL;
    }
    // the key and the values lie inside the line, and the line inside the text, whose length is an unsigned int
    atlas->pairs[atlas->pairs_count] =
        (Reddo2dAtlasPair){.page = atlas->pages_count - 1u,
                           .region = (read->in == ATLAS_IN_REGION) ? (atlas->regions_count - 1u) : REDDO2D_NONE,
                           .line = *args->head,
                           .name = {args->at + (unsigned int)(read->key.text - args->text), read->key.length},
                           .values = {args->at + (unsigned int)(read->rest.text - args->text), read->rest.length}};
    atlas->pairs_count += 1u;
    return REDDO2D_READ;
}

// the place of the `:` of the line, EMBED_NULL for a line with none and for a name in double quotes
static const char *atlas_colon(AtlasPiece line)
{
    return atlas_quoted(line.text, line.length)
               ? EMBED_NULL
               : EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line.text, .cap = line.length, .byte = ':');
}

int atlas_line_paired(const AtlasLineCfg *args)
{
    AtlasCtx read = {.in = *args->in};
    const AtlasPiece line = {.text = args->text, .length = args->length};
    const char *const colon = atlas_colon(line);
    if ((colon == EMBED_NULL) || (read.in == ATLAS_IN_NONE))
    {
        return 0;
    }
    const unsigned int split = atlas_key_split(&read, line, colon);
    return atlas_paired(&read, split);
}

unsigned int atlas_line_read(const AtlasLineCfg *args)
{
    AtlasCtx read = {.atlas = args->atlas, .in = *args->in};
    const AtlasPiece line = {.text = args->text, .length = args->length};
    const int quoted = atlas_quoted(line.text, line.length);
    const char *const colon = atlas_colon(line);
    unsigned int answer = REDDO2D_READ;
    if (colon == EMBED_NULL)
    {
        // a quoted line holds its two quotes at the least
        const AtlasPiece name = quoted ? (AtlasPiece){.text = line.text + 1, .length = line.length - 2u} : line;
        answer = atlas_name_put(&read, name, args->line, args->blank || (read.in == ATLAS_IN_NONE));
        *args->head = args->line;
    }
    else if (read.in == ATLAS_IN_NONE)
    {
        answer = REDDO2D_NO_HEAD;
    }
    else
    {
        answer = atlas_key_split(&read, line, colon);
        if (atlas_paired(&read, answer))
        {
            answer = atlas_pair_put(&read, args);
        }
        else if (answer == REDDO2D_READ)
        {
            answer = (read.in == ATLAS_IN_PAGE) ? atlas_page_key(&read) : atlas_region_key(&read);
        }
    }
    *args->in = read.in;
    return answer;
}
