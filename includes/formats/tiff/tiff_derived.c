// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_derived.c: reduced-resolution pages that a rule rebuilds from the image above them
//
// A cloud-optimized GeoTIFF keeps overviews of its image after it in the chain. Each has half the sides of the image
// above it, rounded up, and each sample is the mean of a window of that image. GDAL leaves the no-data value
// (GDAL_NODATA) out of each mean, and gives the no-data value where no sample remains. Its mean rounds half up. The
// Sentinel-2 files on AWS hold a first overview of windows of 2 by 2, and later ones of 3 by 3 centered on (2x, 2y).
//
// The read holds an overview as derived where a rule gives every one of its samples. The side bytes then hold the
// rule in place of the samples, and each chunk's part as for the array's chunks. The bridge makes each level from the
// one above and writes its chunks again. The first level comes from the array's page as its walk goes, one chunk at
// a time. Each window of the first level must thus lie inside one chunk of the array's page.
//
// The head of the derived pages is their count, then each one's rule and its no-data value plus 1, or 0 for none,
// all in LEB128. The side bytes hold it ahead of the chunks' parts, and the leaf's stored word names it
// (TIFF_STORED_DERIVED). A file with no derived pages thus holds no byte for them
#include "../../platform/platform.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "tiff_internal.h"

// GDAL keeps a band's no-data value as text in this tag
#define TIFF_TAG_GDAL_NODATA 42113ULL
// the longest no-data text the read takes as a number
#define TIFF_NODATA_TEXT 64u

// The window along one axis of the derived sample at `place`: its first and last sample in a source of `extent`
// samples, cut to the source
static void tiff_derived_window(unsigned int rule, unsigned long long place, unsigned long long extent,
                                unsigned long long *from, unsigned long long *to)
{
    const unsigned long long before = (rule == TIFF_DERIVED_THREES) ? 1ULL : 0ULL;
    *from = ((2ULL * place) >= before) ? ((2ULL * place) - before) : 0ULL;
    *to = (((2ULL * place) + 1ULL) < extent) ? ((2ULL * place) + 1ULL) : (extent - 1ULL);
}

// A block of a source image. It holds its first sample and the samples from one of its rows to the next. Its place
// and size in the source follow, then the source's size
typedef struct
{
    const unsigned char *samples;
    unsigned long long stride;
    unsigned long long top;
    unsigned long long left;
    unsigned long long rows;
    unsigned long long columns;
    unsigned long long height;
    unsigned long long width;
} TiffDerivedBlock;

// The samples of the level whose windows lie inside the block, under `rule` and `nodata` (the value plus 1, or 0).
// A window that crosses the block's edge belongs to another block. Each sample is `width` bytes, which
// tiff_derived_block passes as a constant
EMBED_INLINE void tiff_derived_block_at(const TiffDerivedBlock *block, unsigned int rule, unsigned long long nodata,
                                        mmgr_endian_width width, unsigned char *level, unsigned long long level_width,
                                        unsigned long long level_height)
{
    // the enumerators of mmgr_endian_width are the byte counts
    const unsigned long long element_bytes = (unsigned long long)width;
    const unsigned long long y_first = (block->top >= 2ULL) ? ((block->top / 2ULL) - 1ULL) : 0ULL;
    const unsigned long long y_reach = ((block->top + block->rows) / 2ULL) + 2ULL;
    const unsigned long long y_end = (y_reach < level_height) ? y_reach : level_height;
    const unsigned long long x_first = (block->left >= 2ULL) ? ((block->left / 2ULL) - 1ULL) : 0ULL;
    const unsigned long long x_reach = ((block->left + block->columns) / 2ULL) + 2ULL;
    const unsigned long long x_end = (x_reach < level_width) ? x_reach : level_width;
    for (unsigned long long y = y_first; y < y_end; y += 1ULL)
    {
        unsigned long long row_from = 0ULL;
        unsigned long long row_to = 0ULL;
        tiff_derived_window(rule, y, block->height, &row_from, &row_to);
        if ((row_from < block->top) || (row_to >= (block->top + block->rows)))
        {
            continue;
        }
        for (unsigned long long x = x_first; x < x_end; x += 1ULL)
        {
            unsigned long long column_from = 0ULL;
            unsigned long long column_to = 0ULL;
            tiff_derived_window(rule, x, block->width, &column_from, &column_to);
            if ((column_from < block->left) || (column_to >= (block->left + block->columns)))
            {
                continue;
            }
            unsigned long long sum = 0ULL;
            unsigned long long count = 0ULL;
            for (unsigned long long row = row_from; row <= row_to; row += 1ULL)
            {
                const unsigned char *const line = block->samples + ((row - block->top) * block->stride * element_bytes);
                for (unsigned long long column = column_from; column <= column_to; column += 1ULL)
                {
                    // a sample is 1, 2 or 4 bytes, least byte first (tiff_derived_begun)
                    const unsigned long long value =
                        EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                   .src = line + ((column - block->left) * element_bytes), .width = width);
                    const unsigned int kept = (nodata == 0ULL) || (value != (nodata - 1ULL));
                    sum += kept ? value : 0ULL;
                    count += kept ? 1ULL : 0ULL;
                }
            }
            const unsigned long long mean = (count != 0ULL)    ? ((sum + (count / 2ULL)) / count)
                                            : (nodata != 0ULL) ? (nodata - 1ULL)
                                                               : 0ULL;
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = level + (((y * level_width) + x) * element_bytes),
                             .val = mean, .width = width);
        }
    }
}

// tiff_derived_block_at for a sample of `element_bytes`, which tiff_derived_begun holds to 1, 2 or 4. The switch takes
// the width once for the block. Each inlined copy then reads and writes a sample as one load or store
static void tiff_derived_block(const TiffDerivedBlock *block, unsigned int rule, unsigned long long nodata,
                               unsigned int element_bytes, unsigned char *level, unsigned long long level_width,
                               unsigned long long level_height)
{
    switch (element_bytes)
    {
    case 1u:
        tiff_derived_block_at(block, rule, nodata, MMGR_ENDIAN_8, level, level_width, level_height);
        break;
    case 2u:
        tiff_derived_block_at(block, rule, nodata, MMGR_ENDIAN_16, level, level_width, level_height);
        break;
    default:
        tiff_derived_block_at(block, rule, nodata, MMGR_ENDIAN_32, level, level_width, level_height);
        break;
    }
}

// A failure on a page past the array ends the derived pages, and not the read. The file keeps those pages' bytes as
// it did before any rule. Returns 1 where nothing failed
static int tiff_derived_tried(TiffFile *file)
{
    const int clean = file->reason == EMBED_NULL;
    file->reason = EMBED_NULL;
    return clean;
}

// 1 where `page` may derive from an image of `width` by `height` like the array's page `first`. It must have half
// those sides, rounded up, and the same unsigned samples of whole bytes. The bridge must write its chunks again
static int tiff_derived_fits(const TiffPage *first, unsigned long long width, unsigned long long height,
                             const TiffPage *page)
{
    return (page->width == ((width + 1ULL) / 2ULL)) && (page->height == ((height + 1ULL) / 2ULL)) &&
           (page->element_bytes == first->element_bytes) && (page->element_type == first->element_type) &&
           (page->bits == first->bits) && tiff_compression_bridged(page->compression);
}

// The no-data value of the IFD at `ifd` plus 1 into `*nodata`, or 0 where it has none, or one no sample can hold.
// Returns 0 where its text is no decimal integer, whose mean the rules do not know
static int tiff_derived_nodata(TiffFile *file, unsigned long long ifd, unsigned int element_bytes,
                               unsigned long long *nodata)
{
    TiffEntry entry;
    *nodata = 0ULL;
    if (!tiff_ifd_tag(file, ifd, TIFF_TAG_GDAL_NODATA, &entry) || !entry.present)
    {
        return file->reason == EMBED_NULL;
    }
    char text[TIFF_NODATA_TEXT + 1u];
    if ((entry.type != 2u) || (entry.count == 0ULL) || (entry.count > TIFF_NODATA_TEXT) ||
        !tiff_entry_bytes(file, &entry, entry.count, (unsigned char *)text))
    {
        return 0;
    }
    text[entry.count] = '\0';
    unsigned int at = 0u;
    while (text[at] == ' ')
    {
        at += 1u;
    }
    const unsigned int negative = text[at] == '-';
    at += ((text[at] == '-') || (text[at] == '+')) ? 1u : 0u;
    const unsigned long long top = (element_bytes >= 8u) ? ~0ULL : ((1ULL << (8u * element_bytes)) - 1ULL);
    unsigned long long value = 0ULL;
    unsigned int digits = 0u;
    unsigned int over = 0u;
    for (; (text[at] >= '0') && (text[at] <= '9'); at += 1u)
    {
        const unsigned long long digit = (unsigned long long)(text[at] - '0');
        over = over || (value > ((top - digit) / 10ULL));
        value = over ? value : ((value * 10ULL) + digit);
        digits += 1u;
    }
    while (text[at] == ' ')
    {
        at += 1u;
    }
    if ((digits == 0u) || (text[at] != '\0'))
    {
        return 0;
    }
    // a value outside the samples' range matches none of them, and so leaves out nothing
    *nodata = (negative && (value != 0ULL)) || over ? 0ULL : (value + 1ULL);
    return 1;
}

// A level of `width` by `height` samples of `element_bytes`, cleared. Side bytes that a damage makes name a rule no
// walk fills thus give the same file every time, and its CRC-32 then fails. A level of a read ends with the read's
// call, on the temporary tier. The writer of a shard keeps its level across its tiles, on the persistent tier
static unsigned char *tiff_derived_taken(TiffFile *file, unsigned long long width, unsigned long long height,
                                         unsigned int element_bytes, int tier, unsigned long long *bytes)
{
    *bytes = 0ULL;
    unsigned long long samples = 0ULL;
    if (!tiff_multiply(file, width, height, &samples) || !tiff_multiply(file, samples, element_bytes, bytes))
    {
        return EMBED_NULL;
    }
    unsigned char *const level =
        ((unsigned long long)(embed_word)*bytes == *bytes)
            ? (unsigned char *)platform_cell_cleared((embed_word)*bytes + 1u, 1u, platform_place_g_program_owner, tier)
            : EMBED_NULL;
    if (level == EMBED_NULL)
    {
        tiff_fail(file, "out of memory");
    }
    return level;
}

int tiff_derived_begun(TiffFile *file, const TiffPage *first, unsigned long long ifd, TiffDerived *derived)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = derived, .bytes = EMBED_SIZEOF(*derived), .val = 0);
    const unsigned int element_bytes = first->element_bytes;
    // a window of 2 by 2 from an even place lies inside one chunk where the chunk's sides are even
    const unsigned int inside = (((first->chunk_height % 2ULL) == 0ULL) || (first->chunks_down == 1ULL)) &&
                                (((first->chunk_width % 2ULL) == 0ULL) || (first->chunks_across == 1ULL));
    const unsigned int samples = (first->element_type == ENGINE_ELEMENT_UNSIGNED) &&
                                 ((element_bytes == 1u) || (element_bytes == 2u) || (element_bytes == 4u)) &&
                                 (first->bits == (8ULL * element_bytes));
    if ((file->reason != EMBED_NULL) || !inside || !samples)
    {
        return file->reason == EMBED_NULL;
    }
    unsigned long long next = 0ULL;
    TiffPage page;
    unsigned long long nodata = 0ULL;
    const int found = tiff_ifd_overview(file, ifd, &next) && (next != 0ULL) && tiff_page(file, next, &page) &&
                      tiff_derived_fits(first, first->width, first->height, &page) &&
                      tiff_derived_nodata(file, ifd, element_bytes, &nodata);
    if (!tiff_derived_tried(file) || !found)
    {
        return 1;
    }
    unsigned long long bytes = 0ULL;
    derived->level = tiff_derived_taken(file, page.width, page.height, element_bytes, PLATFORM_TIER_TEMPORARY, &bytes);
    if (!tiff_derived_tried(file) || (derived->level == EMBED_NULL))
    {
        return 1;
    }
    derived->building = 1u;
    derived->rule[0] = TIFF_DERIVED_PAIRS;
    derived->nodata[0] = nodata;
    derived->element_bytes = element_bytes;
    derived->source_width = first->width;
    derived->source_height = first->height;
    derived->level_width = page.width;
    derived->level_height = page.height;
    derived->ifd = next;
    derived->working = bytes + (((page.width + 1ULL) / 2ULL) * ((page.height + 1ULL) / 2ULL) * element_bytes);
    return 1;
}

void tiff_derived_chunk(TiffDerived *derived, const TiffPage *page, const unsigned char *chunk,
                        unsigned long long index, unsigned long long rows, unsigned long long columns)
{
    if ((derived == EMBED_NULL) || (derived->building == 0u) || (derived->level == EMBED_NULL))
    {
        return;
    }
    const TiffDerivedBlock block = {chunk,
                                    page->chunk_width,
                                    (index / page->chunks_across) * page->chunk_height,
                                    (index % page->chunks_across) * page->chunk_width,
                                    rows,
                                    columns,
                                    page->height,
                                    page->width};
    tiff_derived_block(&block, derived->rule[0], derived->nodata[0], derived->element_bytes, derived->level,
                       derived->level_width, derived->level_height);
}

// The next level made from `derived->level` under `rule` and `nodata`, in place of it
static int tiff_derived_level_made(TiffFile *file, TiffDerived *derived, unsigned int rule, unsigned long long nodata)
{
    const unsigned long long width = (derived->level_width + 1ULL) / 2ULL;
    const unsigned long long height = (derived->level_height + 1ULL) / 2ULL;
    unsigned long long bytes = 0ULL;
    unsigned char *const level =
        tiff_derived_taken(file, width, height, derived->element_bytes, PLATFORM_TIER_TEMPORARY, &bytes);
    if (level == EMBED_NULL)
    {
        return file->reason == EMBED_NULL;
    }
    const TiffDerivedBlock block = {
        derived->level,        derived->level_width, 0ULL, 0ULL, derived->level_height, derived->level_width,
        derived->level_height, derived->level_width};
    tiff_derived_block(&block, rule, nodata, derived->element_bytes, level, width, height);
    platform_cell_released(derived->level, platform_place_g_program_owner);
    derived->level = level;
    derived->source_width = derived->level_width;
    derived->source_height = derived->level_height;
    derived->level_width = width;
    derived->level_height = height;
    return file->reason == EMBED_NULL;
}

// The level under `rule` from the level above, which `above` holds, into `derived->level`
static int tiff_derived_level_tried(const TiffFile *file, TiffDerived *derived, const unsigned char *above,
                                    unsigned int rule, unsigned long long nodata)
{
    const TiffDerivedBlock block = {above,
                                    derived->source_width,
                                    0ULL,
                                    0ULL,
                                    derived->source_height,
                                    derived->source_width,
                                    derived->source_height,
                                    derived->source_width};
    tiff_derived_block(&block, rule, nodata, derived->element_bytes, derived->level, derived->level_width,
                       derived->level_height);
    return file->reason == EMBED_NULL;
}

// 1 where every chunk of the overview `page` decodes to the level's samples and records its part. Any other chunk
// gives 0 and leaves the record as it was: one out of order, an empty one, or one the bridge cannot write
static int tiff_derived_matched(TiffFile *file, TiffScratch *scratch, const TiffPage *page, const unsigned char *level)
{
    const unsigned long long holes = scratch->holes.count;
    const unsigned long long parts = platform_text_size(&scratch->parts);
    const unsigned long long element_bytes = page->element_bytes;
    unsigned long long *offsets = EMBED_NULL;
    unsigned long long *counts = EMBED_NULL;
    int matched = tiff_page_chunks(file, page, &offsets, &counts);
    unsigned long long past = 0ULL;
    const unsigned long long chunks = page->chunks_across * page->chunks_down;
    for (unsigned long long index = 0ULL; matched && (index < chunks); index += 1ULL)
    {
        const unsigned long long top = (index / page->chunks_across) * page->chunk_height;
        const unsigned long long left = (index % page->chunks_across) * page->chunk_width;
        const unsigned long long rows =
            ((page->height - top) < page->chunk_height) ? (page->height - top) : page->chunk_height;
        const unsigned long long columns =
            ((page->width - left) < page->chunk_width) ? (page->width - left) : page->chunk_width;
        matched = (counts[index] != 0ULL) && (offsets[index] >= past) &&
                  tiff_chunk_decode(file, page, scratch, offsets[index], counts[index], rows);
        past = offsets[index] + counts[index];
        for (unsigned long long row = 0ULL; matched && (row < rows); row += 1ULL)
        {
            matched =
                EMBED_CALL(memor.cmp, MemoriaCfg, .src = scratch->chunk + (row * page->chunk_width * element_bytes),
                           .other = level + ((((top + row) * page->width) + left) * element_bytes),
                           .bytes = (embed_word)(columns * element_bytes)) == 0;
        }
        matched = matched && tiff_chunk_record(file, page, scratch, offsets[index], counts[index], rows, columns) &&
                  (scratch->record != 0u);
    }
    platform_cell_released(offsets, platform_place_g_program_owner);
    platform_cell_released(counts, platform_place_g_program_owner);
    if (!tiff_derived_tried(file) || !matched)
    {
        scratch->record = 1u;
        // a cut to fewer elements takes no room from the pool, and so it does not fail
        (void)platform_array_counted(&scratch->holes, holes);
        // a text that no write began has no cell to cut
        if (scratch->parts.max != 0ULL)
        {
            platform_text_cut(&scratch->parts, parts);
        }
        return 0;
    }
    return 1;
}

// The level of `derived` matched to its overview and recorded, then the next overview's level built from it, with
// `above` the level before it. 1 where a next level waits, else 0
static int tiff_derived_level_next(TiffFile *file, TiffScratch *scratch, TiffDerived *derived, unsigned char **above)
{
    TiffPage page;
    const unsigned int first = derived->count == 0u;
    const int parsed = tiff_page(file, derived->ifd, &page);
    if (!tiff_derived_tried(file) || !parsed || (!first && (page.width != derived->level_width)) ||
        (!first && (page.height != derived->level_height)))
    {
        return 0;
    }
    // The first level has one rule, the one the walk of the array's page built. Each later one tries each
    const unsigned int rules = first ? 1u : 2u;
    unsigned int matched = 0u;
    for (unsigned int rule = 1u; (file->reason == EMBED_NULL) && (matched == 0u) && (rule <= rules); rule += 1u)
    {
        const unsigned int tried = first ? derived->rule[0] : rule;
        if (!first)
        {
            tiff_derived_level_tried(file, derived, *above, tried, derived->nodata[0]);
        }
        matched = (unsigned int)tiff_derived_matched(file, scratch, &page, derived->level);
        derived->rule[derived->count] = tried;
    }
    if (matched == 0u)
    {
        return 0;
    }
    derived->nodata[derived->count] = derived->nodata[0];
    derived->count += 1u;
    // the next overview's level takes the place of the one above this one
    unsigned long long next = 0ULL;
    TiffPage next_page;
    const int fits = tiff_ifd_overview(file, derived->ifd, &next) && (next != 0ULL) &&
                     tiff_page(file, next, &next_page) && tiff_derived_fits(&page, page.width, page.height, &next_page);
    if (!tiff_derived_tried(file) || !fits)
    {
        return 0;
    }
    platform_cell_released(*above, platform_place_g_program_owner);
    *above = derived->level;
    unsigned long long bytes = 0ULL;
    derived->level = tiff_derived_taken(file, next_page.width, next_page.height, derived->element_bytes,
                                        PLATFORM_TIER_TEMPORARY, &bytes);
    (void)tiff_derived_tried(file);
    derived->source_width = page.width;
    derived->source_height = page.height;
    derived->level_width = next_page.width;
    derived->level_height = next_page.height;
    derived->ifd = next;
    return 1;
}

int tiff_derived_record(TiffFile *file, TiffScratch *scratch, TiffDerived *derived)
{
    derived->building = 0u;
    derived->count = 0u;
    unsigned char *above = EMBED_NULL;
    while ((file->reason == EMBED_NULL) && (derived->level != EMBED_NULL) && (derived->count < TIFF_DERIVED_PAGES_MAX))
    {
        if (!tiff_derived_level_next(file, scratch, derived, &above))
        {
            break;
        }
    }
    platform_cell_released(above, platform_place_g_program_owner);
    platform_cell_released(derived->level, platform_place_g_program_owner);
    derived->level = EMBED_NULL;
    derived->head_bytes = tiff_number_put(derived->head, derived->count);
    for (unsigned int page = 0u; page < derived->count; page += 1u)
    {
        derived->head_bytes += tiff_number_put(derived->head + derived->head_bytes, derived->rule[page]);
        derived->head_bytes += tiff_number_put(derived->head + derived->head_bytes, derived->nodata[page]);
    }
    return file->reason == EMBED_NULL;
}

int tiff_derived_head_read(TiffFile *file, const unsigned char *in, unsigned long long end, unsigned long long *at,
                           const TiffPage *first, unsigned long long ifd, TiffDerived *derived)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = derived, .bytes = EMBED_SIZEOF(*derived), .val = 0);
    unsigned long long count = 0ULL;
    // the stored word names a head only where the read derived a page, and thus a head of none is broken
    if ((file->reason != EMBED_NULL) || !tiff_number_get(in, end, at, &count) || (count == 0ULL) ||
        (count > TIFF_DERIVED_PAGES_MAX))
    {
        return tiff_fail(file, "the side bytes hold no head of derived pages");
    }
    for (unsigned long long page = 0ULL; page < count; page += 1ULL)
    {
        unsigned long long rule = 0ULL;
        unsigned long long nodata = 0ULL;
        if (!tiff_number_get(in, end, at, &rule) || !tiff_number_get(in, end, at, &nodata) ||
            ((rule != TIFF_DERIVED_PAIRS) && (rule != TIFF_DERIVED_THREES)) ||
            ((page == 0ULL) && (rule != TIFF_DERIVED_PAIRS)))
        {
            return tiff_fail(file, "the side bytes hold a broken head of derived pages");
        }
        derived->rule[page] = (unsigned int)rule;
        derived->nodata[page] = nodata;
    }
    derived->count = (unsigned int)count;
    const unsigned int element_bytes = first->element_bytes;
    if ((element_bytes != 1u) && (element_bytes != 2u) && (element_bytes != 4u))
    {
        return tiff_fail(file, "the side bytes derive pages of samples no rule reads");
    }
    unsigned long long next = 0ULL;
    if (!tiff_ifd_overview(file, ifd, &next) || (next == 0ULL))
    {
        return tiff_fail(file, "the side bytes name derived pages that the file does not have");
    }
    unsigned long long bytes = 0ULL;
    const unsigned long long width = (first->width + 1ULL) / 2ULL;
    const unsigned long long height = (first->height + 1ULL) / 2ULL;
    derived->level = tiff_derived_taken(file, width, height, first->element_bytes, PLATFORM_TIER_PERSISTENT, &bytes);
    derived->building = 1u;
    derived->element_bytes = first->element_bytes;
    derived->source_width = first->width;
    derived->source_height = first->height;
    derived->level_width = width;
    derived->level_height = height;
    derived->ifd = next;
    derived->working = bytes + (((width + 1ULL) / 2ULL) * ((height + 1ULL) / 2ULL) * first->element_bytes);
    return file->reason == EMBED_NULL;
}

int tiff_derived_next(TiffFile *file, TiffDerived *derived, TiffPage *page)
{
    if ((file->reason != EMBED_NULL) || (derived->at >= derived->count) || (derived->level == EMBED_NULL))
    {
        return tiff_fail(file, "a walk past the derived pages");
    }
    derived->building = 0u;
    if ((derived->at > 0u) && (tiff_ifd_overview(file, derived->ifd, &derived->ifd) == 0))
    {
        return file->reason == EMBED_NULL;
    }
    if (derived->ifd == 0ULL)
    {
        return tiff_fail(file, "the side bytes name derived pages that the file does not have");
    }
    if ((derived->at > 0u) &&
        !tiff_derived_level_made(file, derived, derived->rule[derived->at], derived->nodata[derived->at]))
    {
        return file->reason == EMBED_NULL;
    }
    if (!tiff_page(file, derived->ifd, page))
    {
        return file->reason == EMBED_NULL;
    }
    if ((page->width != derived->level_width) || (page->height != derived->level_height) ||
        (page->element_bytes != derived->element_bytes))
    {
        return tiff_fail(file, "a derived page has other sides than its rule gives");
    }
    derived->at += 1u;
    return file->reason == EMBED_NULL;
}

int tiff_derived_fill(TiffFile *file, const TiffDerived *derived, const TiffPage *page, TiffScratch *scratch,
                      unsigned long long index, unsigned long long rows, unsigned long long columns)
{
    const unsigned long long element_bytes = page->element_bytes;
    if (!tiff_reserve(file, &scratch->chunk, &scratch->chunk_capacity,
                      page->chunk_width * page->chunk_height * element_bytes))
    {
        return file->reason == EMBED_NULL;
    }
    const unsigned long long top = (index / page->chunks_across) * page->chunk_height;
    const unsigned long long left = (index % page->chunks_across) * page->chunk_width;
    for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scratch->chunk + (row * page->chunk_width * element_bytes),
                   .src = derived->level + ((((top + row) * page->width) + left) * element_bytes),
                   .bytes = (embed_word)(columns * element_bytes));
    }
    return file->reason == EMBED_NULL;
}

void tiff_derived_release(TiffDerived *derived)
{
    platform_cell_released(derived->level, platform_place_g_program_owner);
    derived->level = EMBED_NULL;
}
