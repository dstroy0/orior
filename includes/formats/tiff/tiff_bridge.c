// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_bridge.c: the bridge, which writes a TIFF file again from its array and the side bytes of its construction
// set
//
// The side bytes of a file are one leaf. First comes a table of the holes that the array's chunks leave in the
// file. It holds their count, then each hole's distance past the last hole and its bytes, all in LEB128. The file less
// the holes follows, then each chunk's part in the order of the read. Where the read derived pages (tiff_derived.c),
// their head comes ahead of the parts, and their chunks' parts come last, page by page.
//
// A part is the count of the chunk's samples, its samples outside the image, the count of its other bytes, and those
// bytes. Samples outside the image follow a form byte, as they sit or as runs of one value (tiff_padding_put). For an
// uncompressed chunk the other bytes are the bytes past its samples. For a lossless JPEG chunk they are the recipe of
// its stream (ljpeg.h). For a Deflate chunk they are the level, memLevel, window bits and strategy under which
// zlib 1.3.1 writes its stream (deflate.h)
#include "../../codecs/zip/zip.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "tiff_internal.h"

// the block that the side fill reads the file in, for its CRC-32 and the bytes outside the holes
#define TIFF_FILL_BLOCK 4194304ULL

unsigned long long tiff_number_put(unsigned char *out, unsigned long long value)
{
    unsigned long long at = 0ULL;
    while (value >= 0x80ULL)
    {
        out[at] = (unsigned char)((value & 0x7FULL) | 0x80ULL);
        value >>= 7u;
        at += 1ULL;
    }
    out[at] = (unsigned char)value;
    return at + 1ULL;
}

int tiff_number_get(const unsigned char *bytes, unsigned long long end, unsigned long long *at,
                    unsigned long long *value)
{
    *value = 0ULL;
    for (unsigned int shift = 0u; (shift < 64u) && (*at < end); shift += 7u)
    {
        const unsigned long long byte = bytes[*at];
        *at += 1ULL;
        *value |= (byte & 0x7FULL) << shift;
        if ((byte & 0x80ULL) == 0ULL)
        {
            return 1;
        }
    }
    return 0;
}

// `count` bytes from `bytes` put after the parts. The parts begin on the movable tier at their first write, bounded by
// what the machine can address (tiff_internal.h)
static int tiff_part_put(TiffFile *file, TiffScratch *scratch, const unsigned char *bytes, unsigned long long count)
{
    if ((file->reason != EMBED_NULL) || (count == 0ULL))
    {
        return file->reason == EMBED_NULL;
    }
    if ((unsigned long long)(embed_word)count != count)
    {
        return tiff_fail(file, "a buffer larger than this machine can address");
    }
    if (scratch->parts.max == 0ULL)
    {
        // Explicit cast widens the largest size that the machine can address
        platform_text_begun(&scratch->parts, (unsigned long long)~(embed_word)0U, platform_place_g_program_owner,
                            PLATFORM_TIER_MOVABLE);
    }
    // Explicit cast reads the bytes as the characters that the line writes, each the same byte
    if (mmgr_line_put_n(&scratch->parts.line, (const char *)bytes, (embed_word)count) != (embed_word)count)
    {
        return tiff_fail(file, "out of memory");
    }
    return file->reason == EMBED_NULL;
}

// `count` bytes of the file from `offset` put after the parts. They pass through a cell that ends with this call: the
// temporary tier
static int tiff_part_fetched(TiffFile *file, TiffScratch *scratch, unsigned long long offset, unsigned long long count)
{
    if ((file->reason != EMBED_NULL) || (count == 0ULL))
    {
        return file->reason == EMBED_NULL;
    }
    if ((unsigned long long)(embed_word)count != count)
    {
        return tiff_fail(file, "a buffer larger than this machine can address");
    }
    unsigned char *const fetched = (unsigned char *)platform_cell_taken(
        (embed_word)count, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (fetched == EMBED_NULL)
    {
        return tiff_fail(file, "out of memory");
    }
    if (tiff_fetch(file, offset, count, fetched))
    {
        (void)tiff_part_put(file, scratch, fetched, count);
    }
    platform_cell_released(fetched, platform_place_g_program_owner);
    return file->reason == EMBED_NULL;
}

static int tiff_part_number(TiffFile *file, TiffScratch *scratch, unsigned long long value)
{
    unsigned char bytes[TIFF_NUMBER_BYTES];
    return tiff_part_put(file, scratch, bytes, tiff_number_put(bytes, value));
}

// The forms of a part's padding: its samples as they sit, or runs of one value. A writer most often fills the samples
// outside the image with one value, and runs then take a few bytes in place of every sample
#define TIFF_PADDING_SAMPLES 0u
#define TIFF_PADDING_RUNS 1u

// The place in the chunk of padding sample `index`. The padding is the columns past `columns` of each of the chunk's
// first `rows` rows, then every sample past those rows
static unsigned long long tiff_padding_place(const TiffPage *page, unsigned long long rows, unsigned long long columns,
                                             unsigned long long index)
{
    const unsigned long long beside = page->chunk_width - columns;
    const unsigned long long beside_all = rows * beside;
    const unsigned long long sample = (index < beside_all)
                                          ? ((index / beside) * page->chunk_width) + columns + (index % beside)
                                          : (rows * page->chunk_width) + (index - beside_all);
    return sample * page->element_bytes;
}

static int tiff_sample_same(const unsigned char *left, const unsigned char *right, unsigned long long element_bytes)
{
    for (unsigned long long byte = 0ULL; byte < element_bytes; byte += 1ULL)
    {
        if (left[byte] != right[byte])
        {
            return 0;
        }
    }
    return 1;
}

// The bytes of the chunk's `count` padding samples as runs, each a LEB128 length and then the sample. Where `put` is
// 1 the runs also go to the part
static unsigned long long tiff_padding_runs(TiffFile *file, const TiffPage *page, TiffScratch *scratch,
                                            unsigned long long rows, unsigned long long columns,
                                            unsigned long long count, unsigned int put)
{
    const unsigned long long element_bytes = page->element_bytes;
    unsigned char length[TIFF_NUMBER_BYTES];
    unsigned long long bytes = 0ULL;
    unsigned long long first = 0ULL;
    while (first < count)
    {
        const unsigned char *const value = scratch->chunk + tiff_padding_place(page, rows, columns, first);
        unsigned long long run = 1ULL;
        while (((first + run) < count) &&
               tiff_sample_same(value, scratch->chunk + tiff_padding_place(page, rows, columns, first + run),
                                element_bytes))
        {
            run += 1ULL;
        }
        const unsigned long long length_bytes = tiff_number_put(length, run);
        if (put != 0u)
        {
            tiff_part_put(file, scratch, length, length_bytes);
            tiff_part_put(file, scratch, value, element_bytes);
        }
        bytes += length_bytes + element_bytes;
        first += run;
    }
    return bytes;
}

// The chunk's samples outside the image into its part: a form, then the samples as they sit or as runs, whichever is
// fewer bytes. A chunk with no padding puts nothing
static void tiff_padding_put(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long samples,
                             unsigned long long rows, unsigned long long columns)
{
    const unsigned long long count = samples - (rows * columns);
    if (count == 0ULL)
    {
        return;
    }
    const unsigned long long element_bytes = page->element_bytes;
    if (tiff_padding_runs(file, page, scratch, rows, columns, count, 0u) < (count * element_bytes))
    {
        const unsigned char form = TIFF_PADDING_RUNS;
        tiff_part_put(file, scratch, &form, 1ULL);
        (void)tiff_padding_runs(file, page, scratch, rows, columns, count, 1u);
        return;
    }
    const unsigned char form = TIFF_PADDING_SAMPLES;
    tiff_part_put(file, scratch, &form, 1ULL);
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        tiff_part_put(file, scratch, scratch->chunk + tiff_padding_place(page, rows, columns, index), element_bytes);
    }
}

// The padding of a part at `*at` in `in`, which ends at `end`, and `*at` past it. Where `chunk` is not EMBED_NULL the
// samples go to their places in it. A walk that takes the parts out of their order passes EMBED_NULL to step over them
static int tiff_padding_get(TiffFile *file, const TiffPage *page, unsigned char *chunk, const unsigned char *in,
                            unsigned long long end, unsigned long long *at, unsigned long long samples,
                            unsigned long long rows, unsigned long long columns)
{
    const unsigned long long count = samples - (rows * columns);
    const unsigned long long element_bytes = page->element_bytes;
    if (count == 0ULL)
    {
        return file->reason == EMBED_NULL;
    }
    if (*at >= end)
    {
        return tiff_fail(file, "the side bytes end inside a chunk's part");
    }
    const unsigned int form = in[*at];
    *at += 1ULL;
    if ((form != TIFF_PADDING_SAMPLES) && (form != TIFF_PADDING_RUNS))
    {
        return tiff_fail(file, "a chunk's part holds its padding in no form the bridge knows");
    }
    unsigned long long index = 0ULL;
    while (index < count)
    {
        unsigned long long run = 1ULL;
        if ((form == TIFF_PADDING_RUNS) &&
            (!tiff_number_get(in, end, at, &run) || (run == 0ULL) || (run > (count - index))))
        {
            return tiff_fail(file, "a chunk's part holds a run of padding that its chunk cannot hold");
        }
        if (element_bytes > (end - *at))
        {
            return tiff_fail(file, "the side bytes end inside a chunk's part");
        }
        for (unsigned long long step = 0ULL; (chunk != EMBED_NULL) && (step < run); step += 1ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chunk + tiff_padding_place(page, rows, columns, index + step),
                       .src = in + *at, .bytes = (embed_word)element_bytes);
        }
        *at += element_bytes;
        index += run;
    }
    return file->reason == EMBED_NULL;
}

// The bits past the samples in the last byte of a packed row: TIFF leaves them to the writer
static unsigned int tiff_row_spare(const TiffPage *page)
{
    return (unsigned int)((tiff_packed_row_bytes(page) * 8ULL) - (page->chunk_width * page->bits));
}

// The other bytes of a packed chunk. Its rows sit in the scratch's packed bytes as the decode read them
static int tiff_packed_record(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long offset,
                              unsigned long long bytes, unsigned long long samples)
{
    const unsigned long long row_bytes = tiff_packed_row_bytes(page);
    const unsigned long long rows = samples / page->chunk_width;
    const unsigned int spare_mask = (1u << tiff_row_spare(page)) - 1u;
    unsigned int spare_set = 0u;
    for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
    {
        spare_set |= (unsigned int)scratch->packed[(row * row_bytes) + row_bytes - 1ULL] & spare_mask;
    }
    const unsigned long long spare_rows = (spare_set != 0u) ? rows : 0ULL;
    const unsigned long long past = bytes - (rows * row_bytes);
    unsigned char count_bytes[TIFF_NUMBER_BYTES];
    const unsigned long long count_length = tiff_number_put(count_bytes, spare_rows);
    tiff_part_number(file, scratch, count_length + spare_rows + past);
    tiff_part_put(file, scratch, count_bytes, count_length);
    for (unsigned long long row = 0ULL; row < spare_rows; row += 1ULL)
    {
        tiff_part_put(file, scratch, &scratch->packed[(row * row_bytes) + row_bytes - 1ULL], 1ULL);
    }
    return tiff_part_fetched(file, scratch, offset + (rows * row_bytes), past);
}

// The packed chunk written again from its samples and its other bytes
static int tiff_packed_encode(TiffFile *file, const TiffPage *page, const TiffScratch *scratch,
                              unsigned long long samples, const unsigned char *other, unsigned long long extra,
                              unsigned char *target, unsigned long long bytes)
{
    const unsigned long long row_bytes = tiff_packed_row_bytes(page);
    const unsigned long long rows = samples / page->chunk_width;
    const unsigned int bits = (unsigned int)page->bits;
    unsigned long long at = 0ULL;
    unsigned long long spare_rows = 0ULL;
    if (((samples % page->chunk_width) != 0ULL) || !tiff_number_get(other, extra, &at, &spare_rows) ||
        ((spare_rows != 0ULL) && (spare_rows != rows)) || (spare_rows > (extra - at)) ||
        (((rows * row_bytes) + (extra - at - spare_rows)) != bytes))
    {
        return tiff_fail(file, "a packed chunk's part does not fill its strip or tile");
    }
    const unsigned char *const spare = other + at;
    for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
    {
        const unsigned char *const source = scratch->chunk + (row * page->chunk_width * 2ULL);
        unsigned char *const line = target + (row * row_bytes);
        unsigned long long put = 0ULL;
        unsigned int held = 0u;
        unsigned int held_bits = 0u;
        for (unsigned long long sample = 0ULL; sample < page->chunk_width; sample += 1ULL)
        {
            const unsigned int value = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                                                .src = &source[sample * 2ULL], .width = MMGR_ENDIAN_16);
            held = (held << bits) | (value & ((1u << bits) - 1u));
            held_bits += bits;
            while (held_bits >= 8u)
            {
                line[put] = (unsigned char)((held >> (held_bits - 8u)) & 0xFFu);
                put += 1ULL;
                held_bits -= 8u;
                held &= (1u << held_bits) - 1u;
            }
        }
        if (held_bits > 0u)
        {
            const unsigned int spare_bits = (spare_rows != 0ULL) ? spare[row] : 0u;
            line[put] =
                (unsigned char)(((held << (8u - held_bits)) | (spare_bits & ((1u << (8u - held_bits)) - 1u))) & 0xFFu);
        }
    }
    const unsigned long long past = extra - at - spare_rows;
    if (past > 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target + (rows * row_bytes), .src = spare + spare_rows,
                   .bytes = (embed_word)past);
    }
    return file->reason == EMBED_NULL;
}

// Each sample's difference from the one before it in its row, the Predictor 2 that the read undid (TIFF 6.0,
// Section 14). The sample sits low byte first in the chunk, as the read leaves it
static void tiff_redo_differencing(unsigned char *chunk, unsigned long long rows, unsigned long long row_samples,
                                   unsigned int element_bytes)
{
    const unsigned long long row_bytes = row_samples * element_bytes;
    for (unsigned long long row = 0ULL; row < rows; row += 1ULL)
    {
        unsigned char *const line = &chunk[row * row_bytes];
        for (unsigned long long sample = row_bytes; sample > element_bytes; sample -= element_bytes)
        {
            const unsigned long long at = sample - element_bytes;
            unsigned int borrow = 0u;
            for (unsigned int byte = 0u; byte < element_bytes; byte += 1u)
            {
                const unsigned int left = line[at + byte];
                const unsigned int right = (unsigned int)line[at - element_bytes + byte] + borrow;
                line[at + byte] = (unsigned char)((left - right) & 0xFFu);
                borrow = (left < right) ? 1u : 0u;
            }
        }
    }
}

static void tiff_swap_back(unsigned char *chunk, unsigned long long elements, unsigned int element_bytes)
{
    for (unsigned long long element = 0ULL; element < elements; element += 1ULL)
    {
        unsigned char *const bytes = &chunk[element * element_bytes];
        for (unsigned int low = 0u; low < (element_bytes / 2u); low += 1u)
        {
            const unsigned int high = element_bytes - 1u - low;
            const unsigned char swapped = bytes[low];
            bytes[low] = bytes[high];
            bytes[high] = swapped;
        }
    }
}

// The chunk's samples as the file stores them. The read swapped the bytes and then summed the differences of the
// first `rows` rows, and this undoes the two in turn
static void tiff_stored_order(const TiffFile *file, const TiffPage *page, unsigned char *chunk, unsigned long long rows)
{
    if (page->predictor == 2ULL)
    {
        tiff_redo_differencing(chunk, rows, page->chunk_width, page->element_bytes);
    }
    if (file->big_endian && (page->element_bytes > 1ULL))
    {
        tiff_swap_back(chunk, rows * page->chunk_width, page->element_bytes);
    }
}

int tiff_compression_bridged(unsigned long long compression)
{
    return (compression == 1ULL) || (compression == 7ULL) || (compression == 8ULL) || (compression == 32946ULL);
}

// The bytes of zlib's settings in a Deflate chunk's part
#define TIFF_DEFLATE_SETTINGS 4ULL

// zlib's memory levels, its default first and then its largest, the two that writers most often take
static const unsigned char tiff_deflate_memory_order[9] = {8u, 9u, 7u, 6u, 5u, 4u, 3u, 2u, 1u};

// The level flags that zlib 1.3.1 writes in the stream's header for `level` and `strategy` (deflate.c, deflate()).
// A strategy from Huffman-only on, the fixed one too, writes 0 at every level
static unsigned int tiff_deflate_flags(unsigned int level, unsigned int strategy)
{
    if ((strategy >= DEFLATE_ZLIB_HUFFMAN_ONLY) || (level < 2u))
    {
        return 0u;
    }
    return (level < 6u) ? 1u : ((level == 6u) ? 2u : 3u);
}

// The stream that `recipe` writes from the inflated chunk, against the chunk's own
static long long tiff_deflate_tried(const TiffScratch *scratch, unsigned long long inflated_bytes,
                                    unsigned long long bytes, const DeflateZlibRecipe *recipe)
{
    const DeflateZlibRequest request = {scratch->inflated, inflated_bytes, EMBED_NULL, 0ULL,
                                        scratch->packed,   bytes,          *recipe};
    return deflate_zlib_encode(&request);
}

// The settings under which zlib 1.3.1 writes the chunk's stream, in `scratch->deflate_recipe`, and the stream's
// bytes. The settings of the chunk before come first, since a file's writer most often keeps one. The rest are those
// whose window and level flags the stream's header names (RFC 1950, Section 2.2). A level of 1 to 3 takes no account
// of the filtered strategy, and Huffman-only and RLE no account of the level. The search thus tries one of each twin
static long long tiff_deflate_matched(TiffScratch *scratch, unsigned long long inflated_bytes, unsigned long long bytes)
{
    if (scratch->deflate_recipe.level != 0u)
    {
        const long long written = tiff_deflate_tried(scratch, inflated_bytes, bytes, &scratch->deflate_recipe);
        if (written != DEFLATE_ZLIB_DIFFERS)
        {
            return written;
        }
    }
    const unsigned char *const header = scratch->packed;
    // a stream of another method, a window past 15 bits or a preset dictionary is none that this writer gives
    if ((bytes < 2ULL) || ((header[0] & 0x0Fu) != 8u) || ((header[0] >> 4u) > 7u) || ((header[1] & 0x20u) != 0u))
    {
        return DEFLATE_ZLIB_DIFFERS;
    }
    const unsigned int window_bits = (header[0] >> 4u) + 8u;
    const unsigned int flags = header[1] >> 6u;
    const unsigned int strategies[5] = {DEFLATE_ZLIB_DEFAULT, DEFLATE_ZLIB_FIXED, DEFLATE_ZLIB_FILTERED,
                                        DEFLATE_ZLIB_HUFFMAN_ONLY, DEFLATE_ZLIB_RLE};
    for (unsigned int memory = 0u; memory < 9u; memory += 1u)
    {
        for (unsigned int level = 1u; level <= 9u; level += 1u)
        {
            for (unsigned int strategy = 0u; strategy < 5u; strategy += 1u)
            {
                const DeflateZlibRecipe recipe = {level, tiff_deflate_memory_order[memory], window_bits,
                                                  strategies[strategy]};
                const unsigned int level_blind =
                    (recipe.strategy == DEFLATE_ZLIB_HUFFMAN_ONLY) || (recipe.strategy == DEFLATE_ZLIB_RLE);
                // settings whose header is not this one, a twin past its first, and the settings tried first
                const unsigned int skipped = (tiff_deflate_flags(level, recipe.strategy) != flags) ||
                                             ((recipe.strategy == DEFLATE_ZLIB_FILTERED) && (level <= 3u)) ||
                                             (level_blind && (level != 1u)) ||
                                             ((recipe.level == scratch->deflate_recipe.level) &&
                                              (recipe.memory_level == scratch->deflate_recipe.memory_level) &&
                                              (recipe.window_bits == scratch->deflate_recipe.window_bits) &&
                                              (recipe.strategy == scratch->deflate_recipe.strategy));
                if (skipped)
                {
                    continue;
                }
                const long long written = tiff_deflate_tried(scratch, inflated_bytes, bytes, &recipe);
                if (written != DEFLATE_ZLIB_DIFFERS)
                {
                    scratch->deflate_recipe = recipe;
                    return written;
                }
            }
        }
    }
    return DEFLATE_ZLIB_DIFFERS;
}

// 1 where zlib 1.3.1 writes the whole chunk the last decode gave under some settings, which the scratch then keeps.
// The chunk's compressed bytes sit in the scratch's packed bytes. The engine's inflate reads no bytes past a stream,
// and thus a chunk that the stream does not fill never comes here
static int tiff_deflate_found(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long bytes,
                              unsigned long long rows, unsigned long long data_bytes)
{
    if (scratch->recipe_known != 0u)
    {
        return 1;
    }
    if (!tiff_reserve(file, &scratch->inflated, &scratch->inflated_capacity, data_bytes))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = scratch->inflated, .src = scratch->chunk, .bytes = (embed_word)data_bytes);
    tiff_stored_order(file, page, scratch->inflated, rows);
    const long long written = tiff_deflate_matched(scratch, data_bytes, bytes);
    if (written == ENGINE_BYTES_ERROR)
    {
        tiff_fail(file, "out of memory");
    }
    return (written >= 0LL) && ((unsigned long long)written == bytes);
}

// The inflated stream is the chunk in its stored order, before the read undoes its Predictor and byte order. The
// search thus writes again from it as it stands
int tiff_deflate_searched(const TiffPage *page, const unsigned char *inflated, unsigned long long inflated_bytes,
                          const unsigned char *packed, unsigned long long bytes, const DeflateZlibRecipe *hint,
                          DeflateZlibRecipe *recipe)
{
    const unsigned long long element_bytes = page->element_bytes;
    if (element_bytes == 0u)
    {
        return 0;
    }
    TiffScratch scratch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = EMBED_SIZEOF(scratch), .val = 0);
    // Explicit casts let the scratch name the stream and its bytes, which the search reads and never writes
    scratch.packed = (unsigned char *)packed;     // NOSONAR
    scratch.inflated = (unsigned char *)inflated; // NOSONAR
    scratch.deflate_recipe = *hint;
    const long long written = tiff_deflate_matched(&scratch, (inflated_bytes / element_bytes) * element_bytes, bytes);
    *recipe = scratch.deflate_recipe;
    return (written >= 0LL) && ((unsigned long long)written == bytes);
}

int tiff_chunk_record(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long offset,
                      unsigned long long bytes, unsigned long long rows, unsigned long long columns)
{
    const unsigned long long element_bytes = page->element_bytes;
    const unsigned long long samples = scratch->chunk_bytes / element_bytes;
    const unsigned long long data_bytes = samples * element_bytes;
    const unsigned int deflated = (page->compression == 8ULL) || (page->compression == 32946ULL);
    // a page of another compression, or a Deflate chunk no zlib setting writes, has no record and leaves the file
    // without side bytes
    const int found = !deflated || tiff_deflate_found(file, page, scratch, bytes, rows, data_bytes);
    if (!tiff_compression_bridged(page->compression) || !found)
    {
        scratch->record = 0u;
        return file->reason == EMBED_NULL;
    }
    if (scratch->holes.element == 0ULL)
    {
        platform_array_begun(&scratch->holes, EMBED_SIZEOF(TiffHole), platform_place_g_program_owner,
                             PLATFORM_TIER_MOVABLE);
    }
    const TiffHole hole = {offset, bytes, 0ULL};
    if (!platform_array_appended(&scratch->holes, &hole))
    {
        return tiff_fail(file, "out of memory");
    }
    tiff_part_number(file, scratch, samples);
    tiff_padding_put(file, page, scratch, samples, rows, columns);
    if ((page->compression == 1ULL) && (page->bits < 16ULL) && (page->bits > 8ULL))
    {
        return tiff_packed_record(file, page, scratch, offset, bytes, samples);
    }
    if (page->compression == 1ULL)
    {
        // the bytes of the strip or tile past its whole samples, which no sample gives
        const unsigned long long extra = bytes - data_bytes;
        tiff_part_number(file, scratch, extra);
        return tiff_part_fetched(file, scratch, offset + data_bytes, extra);
    }
    if (deflated)
    {
        const unsigned char settings[TIFF_DEFLATE_SETTINGS] = {
            (unsigned char)scratch->deflate_recipe.level, (unsigned char)scratch->deflate_recipe.memory_level,
            (unsigned char)scratch->deflate_recipe.window_bits, (unsigned char)scratch->deflate_recipe.strategy};
        tiff_part_number(file, scratch, TIFF_DEFLATE_SETTINGS);
        return tiff_part_put(file, scratch, settings, TIFF_DEFLATE_SETTINGS);
    }
    const unsigned long long capacity = (2ULL * bytes) + TIFF_RECIPE_MARGIN;
    if (!tiff_reserve(file, &scratch->recipe, &scratch->recipe_capacity, capacity))
    {
        return file->reason == EMBED_NULL;
    }
    const char *reason = EMBED_NULL;
    const EngineBytesRequest request = {scratch->packed, bytes, scratch->recipe, capacity};
    const long long recipe = ljpeg_record(&request, scratch->chunk, data_bytes, &file->rules, &reason);
    if (recipe < 0LL)
    {
        return tiff_fail_named(
            file, "a lossless JPEG chunk gives no recipe:", (reason != EMBED_NULL) ? reason : "no reason given");
    }
    tiff_part_number(file, scratch, (unsigned long long)recipe);
    return tiff_part_put(file, scratch, scratch->recipe, (unsigned long long)recipe);
}

// The Deflate chunk written again from its samples under the zlib settings its part holds
static int tiff_deflate_encode(TiffFile *file, const TiffPage *page, TiffScratch *scratch, const unsigned char *other,
                               unsigned long long extra, unsigned char *target, unsigned long long bytes,
                               unsigned long long rows, unsigned long long data_bytes)
{
    if (extra != TIFF_DEFLATE_SETTINGS)
    {
        return tiff_fail(file, "a Deflate chunk's part does not hold zlib's settings");
    }
    tiff_stored_order(file, page, scratch->chunk, rows);
    const DeflateZlibRequest request = {scratch->chunk,
                                        data_bytes,
                                        target,
                                        bytes,
                                        EMBED_NULL,
                                        0ULL,
                                        (DeflateZlibRecipe){other[0], other[1], other[2], other[3]}};
    const long long written = deflate_zlib_encode(&request);
    if ((written < 0LL) || ((unsigned long long)written != bytes))
    {
        return tiff_fail(file, "a Deflate chunk writes again to other than its bytes");
    }
    return file->reason == EMBED_NULL;
}

int tiff_chunk_encode(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned char *target,
                      unsigned long long bytes, unsigned long long rows, unsigned long long columns)
{
    const unsigned long long element_bytes = page->element_bytes;
    const unsigned long long chunk_samples = page->chunk_width * page->chunk_height;
    const unsigned char *const in = scratch->parts_in;
    const unsigned long long end = scratch->parts_in_bytes;
    unsigned long long samples = 0ULL;
    unsigned long long extra = 0ULL;
    if ((file->reason != EMBED_NULL) || !tiff_number_get(in, end, &scratch->parts_in_at, &samples))
    {
        return tiff_fail(file, "the side bytes end inside a chunk's part");
    }
    if ((samples > chunk_samples) || (samples < (rows * page->chunk_width)))
    {
        return tiff_fail(file, "a chunk's part holds a count of samples that its chunk cannot hold");
    }
    if (!tiff_padding_get(file, page, scratch->chunk, in, end, &scratch->parts_in_at, samples, rows, columns) ||
        !tiff_number_get(in, end, &scratch->parts_in_at, &extra) || (extra > (end - scratch->parts_in_at)))
    {
        return tiff_fail(file, "the side bytes end inside a chunk's part");
    }
    const unsigned char *const other = in + scratch->parts_in_at;
    scratch->parts_in_at += extra;
    const unsigned long long data_bytes = samples * element_bytes;
    if ((page->compression == 1ULL) && (page->bits < 16ULL) && (page->bits > 8ULL))
    {
        return tiff_packed_encode(file, page, scratch, samples, other, extra, target, bytes);
    }
    if (page->compression == 1ULL)
    {
        if ((data_bytes + extra) != bytes)
        {
            return tiff_fail(file, "an uncompressed chunk's part does not fill its strip or tile");
        }
        tiff_stored_order(file, page, scratch->chunk, rows);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target, .src = scratch->chunk, .bytes = (embed_word)data_bytes);
        if (extra > 0ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = target + data_bytes, .src = other, .bytes = (embed_word)extra);
        }
        return file->reason == EMBED_NULL;
    }
    if ((page->compression == 8ULL) || (page->compression == 32946ULL))
    {
        return tiff_deflate_encode(file, page, scratch, other, extra, target, bytes, rows, data_bytes);
    }
    const char *reason = EMBED_NULL;
    const EngineBytesRequest request = {other, extra, target, bytes};
    const long long written = ljpeg_replay(&request, scratch->chunk, data_bytes, &reason);
    if (written < 0LL)
    {
        return tiff_fail_named(
            file, "a lossless JPEG chunk does not replay:", (reason != EMBED_NULL) ? reason : "no reason given");
    }
    return ((unsigned long long)written == bytes)
               ? (file->reason == EMBED_NULL)
               : tiff_fail(file, "a lossless JPEG chunk replays to other than its bytes");
}

void tiff_scratch_release(TiffScratch *scratch)
{
    platform_cell_released(scratch->packed, platform_place_g_program_owner);
    platform_cell_released(scratch->chunk, platform_place_g_program_owner);
    platform_array_ended(&scratch->holes);
    platform_text_ended(&scratch->parts);
    platform_cell_released(scratch->recipe, platform_place_g_program_owner);
    platform_cell_released(scratch->inflated, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scratch, .bytes = EMBED_SIZEOF(*scratch), .val = 0);
}

static int tiff_hole_order(const void *left, const void *right)
{
    const unsigned long long left_offset = ((const TiffHole *)left)->offset;
    const unsigned long long right_offset = ((const TiffHole *)right)->offset;
    return (left_offset < right_offset) ? -1 : ((left_offset > right_offset) ? 1 : 0);
}

static void tiff_side_release(EngineSideBytes *side)
{
    platform_cell_released(side->pixel_at, platform_place_g_program_owner);
    platform_cell_released(side->pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side->byte_start, platform_place_g_program_owner);
    platform_cell_released(side->bytes, platform_place_g_program_owner);
    platform_cell_released(side->name_start, platform_place_g_program_owner);
    platform_cell_released(side->names, platform_place_g_program_owner);
    platform_cell_released(side->member_crc, platform_place_g_program_owner);
    platform_cell_released(side->member_bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = EMBED_SIZEOF(*side), .val = 0);
}

// The table of holes in `out`, in the order of their offsets. Returns its bytes, or 0 where two chunks share bytes
static unsigned long long tiff_hole_table(const TiffHole *holes, unsigned long long count, unsigned char *out)
{
    unsigned long long at = tiff_number_put(out, count);
    unsigned long long past = 0ULL;
    for (unsigned long long hole = 0ULL; hole < count; hole += 1ULL)
    {
        if (holes[hole].offset < past)
        {
            return 0ULL;
        }
        at += tiff_number_put(out + at, holes[hole].offset - past);
        at += tiff_number_put(out + at, holes[hole].bytes);
        past = holes[hole].offset + holes[hole].bytes;
    }
    return at;
}

int tiff_part_skipped(TiffFile *file, const TiffPage *page, const unsigned char *in, unsigned long long end,
                      unsigned long long *at, unsigned long long rows, unsigned long long columns)
{
    unsigned long long samples = 0ULL;
    unsigned long long extra = 0ULL;
    if ((file->reason != EMBED_NULL) || !tiff_number_get(in, end, at, &samples) ||
        (samples > (page->chunk_width * page->chunk_height)) || (samples < (rows * page->chunk_width)))
    {
        return tiff_fail(file, "the side bytes end inside a chunk's part");
    }
    // the samples outside the image, as tiff_padding_put lays them, then the count of the other bytes and the bytes
    if (!tiff_padding_get(file, page, EMBED_NULL, in, end, at, samples, rows, columns) ||
        !tiff_number_get(in, end, at, &extra) || (extra > (end - *at)))
    {
        return tiff_fail(file, "the side bytes end inside a chunk's part");
    }
    *at += extra;
    return file->reason == EMBED_NULL;
}

int tiff_holes_read(TiffFile *file, const unsigned char *bytes, unsigned long long length, unsigned long long whole,
                    unsigned long long *at, TiffHole **holes, unsigned long long *count, unsigned long long *held)
{
    *holes = EMBED_NULL;
    *count = 0ULL;
    *held = 0ULL;
    unsigned long long listed = 0ULL;
    if (!tiff_number_get(bytes, length, at, &listed) || (listed > length))
    {
        return tiff_fail(file, "the side bytes hold no table of holes");
    }
    // the shard's state keeps the table, and the ingest gives the state back before its call returns
    TiffHole *const table = (TiffHole *)platform_cell_taken((embed_word)((listed + 1ULL) * EMBED_SIZEOF(TiffHole)),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (table == EMBED_NULL)
    {
        return tiff_fail(file, "out of memory");
    }
    unsigned long long past = 0ULL;
    for (unsigned long long hole = 0ULL; hole < listed; hole += 1ULL)
    {
        unsigned long long gap = 0ULL;
        unsigned long long hole_bytes = 0ULL;
        if (!tiff_number_get(bytes, length, at, &gap) || !tiff_number_get(bytes, length, at, &hole_bytes) ||
            (gap > (whole - past)) || (hole_bytes > (whole - past - gap)))
        {
            platform_cell_released(table, platform_place_g_program_owner);
            return tiff_fail(file, "the side bytes hold a broken table of holes");
        }
        table[hole].offset = past + gap;
        table[hole].bytes = hole_bytes;
        table[hole].held_before = *held;
        *held += hole_bytes;
        past = table[hole].offset + hole_bytes;
    }
    *holes = table;
    *count = listed;
    return file->reason == EMBED_NULL;
}

int tiff_side_fill(TiffFile *file, TiffScratch *scratch, const char *name, const unsigned char *record,
                   unsigned long long record_bytes, EngineSideBytes *side)
{
    const unsigned long long count = scratch->holes.count;
    const unsigned long long parts_bytes = platform_text_size(&scratch->parts);
    // the sorted holes, the merge and the table end with this call: cells of the temporary tier
    TiffHole *const sorted = (TiffHole *)platform_cell_taken((embed_word)((count + 1ULL) * EMBED_SIZEOF(TiffHole)),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    TiffHole *const merge = (TiffHole *)platform_cell_taken((embed_word)((count + 1ULL) * EMBED_SIZEOF(TiffHole)),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const table =
        (unsigned char *)platform_cell_taken((embed_word)(((2ULL * count) + 1ULL) * TIFF_NUMBER_BYTES),
                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long table_bytes = 0ULL;
    unsigned long long held = 0ULL;
    if ((sorted == EMBED_NULL) || (merge == EMBED_NULL) || (table == EMBED_NULL))
    {
        tiff_fail(file, "out of memory");
    }
    else
    {
        for (unsigned long long hole = 0ULL; hole < count; hole += 1ULL)
        {
            if (!platform_array_read(&scratch->holes, hole, &sorted[hole]))
            {
                tiff_fail(file, "out of memory");
            }
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = sorted, .scratch = merge, .count = (embed_word)count,
                         .bytes = EMBED_SIZEOF(TiffHole), .order = &tiff_hole_order);
        table_bytes = tiff_hole_table(sorted, count, table);
        for (unsigned long long hole = 0ULL; hole < count; hole += 1ULL)
        {
            held += sorted[hole].bytes;
        }
    }
    platform_cell_released(merge, platform_place_g_program_owner);
    // the head of the derived pages leads the parts where the read derived any, and the stored word names it
    const unsigned int any_derived = (scratch->derived != EMBED_NULL) && (scratch->derived->count != 0u);
    const unsigned char *const head = any_derived ? scratch->derived->head : EMBED_NULL;
    const unsigned long long head_bytes = any_derived ? scratch->derived->head_bytes : 0ULL;
    const unsigned long long kept = file->file_bytes - held;
    const unsigned long long total = record_bytes + table_bytes + kept + head_bytes + parts_bytes;
    const unsigned long long name_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // chunks that share bytes give no table, and the file keeps no side bytes
    int taken = 0;
    if ((file->reason == EMBED_NULL) && (table_bytes > 0ULL))
    {
        // The side is a local of the ingest, which gives it back before its call returns. It outlasts this call, and so
        // it is on the persistent tier
        side->pixel_at = (unsigned long long *)platform_cell_cleared(
            2u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        side->pixel_stored = (unsigned long long *)platform_cell_cleared(
            2u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        side->byte_start = (unsigned long long *)platform_cell_cleared(
            2u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        side->bytes =
            (unsigned char *)(((unsigned long long)(embed_word)total == total)
                                  ? platform_cell_taken((embed_word)total + 1u, platform_place_g_program_owner,
                                                        PLATFORM_TIER_PERSISTENT)
                                  : EMBED_NULL);
        side->name_start = (unsigned long long *)platform_cell_cleared(
            2u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        side->names = (char *)platform_cell_taken((embed_word)name_length + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_PERSISTENT);
        side->member_crc = (unsigned long long *)platform_cell_cleared(
            2u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        side->member_bytes = (unsigned long long *)platform_cell_cleared(
            2u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        taken = (side->pixel_at != EMBED_NULL) && (side->pixel_stored != EMBED_NULL) &&
                (side->byte_start != EMBED_NULL) && (side->bytes != EMBED_NULL) && (side->name_start != EMBED_NULL) &&
                (side->names != EMBED_NULL) && (side->member_crc != EMBED_NULL) && (side->member_bytes != EMBED_NULL);
        if (!taken)
        {
            tiff_fail(file, "out of memory");
        }
    }
    if (!taken)
    {
        platform_cell_released(sorted, platform_place_g_program_owner);
        platform_cell_released(table, platform_place_g_program_owner);
        tiff_side_release(side);
        return file->reason == EMBED_NULL;
    }
    if (record_bytes > 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes, .src = record, .bytes = (embed_word)record_bytes);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes + record_bytes, .src = table,
               .bytes = (embed_word)table_bytes);
    platform_cell_released(table, platform_place_g_program_owner);
    // One pass over the file in blocks: every byte into the CRC-32, and the bytes outside the holes into the side
    // bytes
    unsigned long long crc = 0ULL;
    unsigned long long out_at = record_bytes + table_bytes;
    unsigned long long hole = 0ULL;
    for (unsigned long long at = 0ULL; (file->reason == EMBED_NULL) && (at < file->file_bytes);)
    {
        const unsigned long long left = file->file_bytes - at;
        const unsigned long long block = (left < TIFF_FILL_BLOCK) ? left : TIFF_FILL_BLOCK;
        if (!tiff_reserve(file, &scratch->packed, &scratch->packed_capacity, block) ||
            !tiff_fetch(file, at, block, scratch->packed))
        {
            break;
        }
        crc = zip_crc32_continue(crc, scratch->packed, block);
        for (unsigned long long within = 0ULL; within < block;)
        {
            const unsigned long long position = at + within;
            while ((hole < count) && ((sorted[hole].offset + sorted[hole].bytes) <= position))
            {
                hole += 1ULL;
            }
            const unsigned int inside = (hole < count) && (sorted[hole].offset <= position);
            const unsigned long long run_end = inside ? (sorted[hole].offset + sorted[hole].bytes)
                                                      : ((hole < count) ? sorted[hole].offset : file->file_bytes);
            const unsigned long long run =
                ((run_end - position) < (block - within)) ? (run_end - position) : (block - within);
            if (!inside)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes + out_at, .src = scratch->packed + within,
                           .bytes = (embed_word)run);
                out_at += run;
            }
            within += run;
        }
        at += block;
    }
    platform_cell_released(sorted, platform_place_g_program_owner);
    if ((file->reason != EMBED_NULL) || (out_at != (record_bytes + table_bytes + kept)))
    {
        tiff_side_release(side);
        return tiff_fail(file, "the file read for its side bytes gave other than its bytes outside the chunks");
    }
    if (head_bytes > 0ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes + out_at, .src = head, .bytes = (embed_word)head_bytes);
        out_at += head_bytes;
    }
    if ((parts_bytes > 0ULL) && !platform_text_read(&scratch->parts, 0ULL, side->bytes + out_at, parts_bytes))
    {
        tiff_side_release(side);
        return tiff_fail(file, "out of memory");
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->names, .src = name, .bytes = (embed_word)name_length);
    side->byte_start[1] = total;
    side->name_start[1] = name_length;
    side->member_crc[0] = crc;
    side->member_bytes[0] = file->file_bytes;
    side->pixel_stored[0] = ((record_bytes != 0ULL) ? (TIFF_STORED_GRID | record_bytes) : 0ULL) |
                            (any_derived ? TIFF_STORED_DERIVED : 0ULL);
    side->leaves = 1ULL;
    return file->reason == EMBED_NULL;
}

// The file's bytes outside its chunks, laid at their offsets in `out` from the side bytes, and the chunks' parts.
// The holes stay 0 until the walk writes the chunks
static int tiff_member_laid(TiffFile *file, const unsigned char *bytes, unsigned long long length,
                            unsigned long long whole, unsigned char *out, unsigned long long *parts_at)
{
    unsigned long long at = 0ULL;
    unsigned long long count = 0ULL;
    unsigned long long held = 0ULL;
    if (!tiff_number_get(bytes, length, &at, &count) || (count > length))
    {
        return tiff_fail(file, "the side bytes hold no table of holes");
    }
    const unsigned long long table_from = at;
    for (unsigned long long hole = 0ULL; hole < count; hole += 1ULL)
    {
        unsigned long long gap = 0ULL;
        unsigned long long hole_bytes = 0ULL;
        if (!tiff_number_get(bytes, length, &at, &gap) || !tiff_number_get(bytes, length, &at, &hole_bytes) ||
            (hole_bytes > whole) || (held > (whole - hole_bytes)))
        {
            return tiff_fail(file, "the side bytes hold a broken table of holes");
        }
        held += hole_bytes;
    }
    const unsigned long long kept = whole - held;
    if (kept > (length - at))
    {
        return tiff_fail(file, "the side bytes hold fewer bytes than the file less its chunks");
    }
    const unsigned long long kept_from = at;
    unsigned long long kept_at = at;
    unsigned long long out_at = 0ULL;
    at = table_from;
    for (unsigned long long hole = 0ULL; hole < count; hole += 1ULL)
    {
        unsigned long long gap = 0ULL;
        unsigned long long hole_bytes = 0ULL;
        (void)tiff_number_get(bytes, length, &at, &gap);
        (void)tiff_number_get(bytes, length, &at, &hole_bytes);
        // the gaps so far may fit the file and yet pass the kept bytes, where a later hole is long
        if ((gap > (kept - (kept_at - kept_from))) || (gap > (whole - out_at)) || (hole_bytes > (whole - out_at - gap)))
        {
            return tiff_fail(file, "the side bytes place a hole past the end of the file");
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + out_at, .src = bytes + kept_at, .bytes = (embed_word)gap);
        kept_at += gap;
        out_at += gap;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = out + out_at, .bytes = (embed_word)hole_bytes, .val = 0);
        out_at += hole_bytes;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + out_at, .src = bytes + kept_at,
               .bytes = (embed_word)(whole - out_at));
    *parts_at = kept_at + (whole - out_at);
    return file->reason == EMBED_NULL;
}

long long tiff_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                            unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                            EngineError *error)
{
    // a grid's leaf comes back a tile at a time, through tiff_shard_tile
    if (!TIFF_CHECK((side != EMBED_NULL) && (out != EMBED_NULL) && (pixels != EMBED_NULL) && (leaf < side->leaves) &&
                        ((side->pixel_stored[leaf] & TIFF_STORED_GRID) == 0ULL) &&
                        (side->member_bytes[leaf] <= capacity),
                    side, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned long long whole = side->member_bytes[leaf];
    const unsigned char *const bytes = side->bytes + side->byte_start[leaf];
    const unsigned long long length = side->byte_start[leaf + 1ULL] - side->byte_start[leaf];
    TiffFile laid;
    TiffFile file;
    TiffScratch scratch;
    TiffChain chain = {{EMBED_NULL, EMBED_NULL, 0ULL, 0ULL, 0ULL, 0u, 0}, 0ULL, 0ULL};
    TiffPage first;
    TiffLayout layout;
    TiffDerived derived;
    unsigned long long parts_at = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &laid, .bytes = EMBED_SIZEOF(laid), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = EMBED_SIZEOF(scratch), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &first, .bytes = EMBED_SIZEOF(first), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &derived, .bytes = EMBED_SIZEOF(derived), .val = 0);
    tiff_member_laid(&laid, bytes, length, whole, out, &parts_at);
    // The file's IFDs sit outside its chunks, and thus the file parses again before its chunks are back. Its pages
    // give the layout of the array as the read found it
    if (laid.reason == EMBED_NULL)
    {
        tiff_open_image(&file, out, whole);
        tiff_page(&file, file.first_ifd, &first);
        for (unsigned long long offset = file.first_ifd; (file.reason == EMBED_NULL) && (offset != 0ULL);)
        {
            TiffPage page;
            tiff_chain_add(&file, &chain, offset);
            tiff_page(&file, offset, &page);
            offset = page.next;
        }
        char *const text = tiff_description(&file, &first.description);
        tiff_layout(&file, &first, text, chain.count, 1u, &layout);
        platform_cell_released(text, platform_place_g_program_owner);
        platform_array_ended(&chain.offsets);
        unsigned long long array_bytes = first.page_bytes;
        for (unsigned int axis = 0u; axis < layout.leading; axis += 1u)
        {
            tiff_multiply(&file, array_bytes, layout.extent[axis], &array_bytes);
        }
        if ((file.reason == EMBED_NULL) && (array_bytes != pixel_bytes))
        {
            tiff_fail(&file, "the array is not the size of the file's pages");
        }
        scratch.write = 1u;
        scratch.parts_in = bytes;
        scratch.parts_in_at = parts_at;
        scratch.parts_in_bytes = length;
        // the head of the derived pages leads the parts where the stored word names it. The walk of the array's page
        // builds the first derived level, and each later one comes from the level above
        if ((side->pixel_stored[leaf] & TIFF_STORED_DERIVED) != 0ULL)
        {
            tiff_derived_head_read(&file, bytes, length, &scratch.parts_in_at, &first, file.first_ifd, &derived);
        }
        if ((file.reason == EMBED_NULL) && (derived.count != 0u) && (layout.leading != 0u))
        {
            tiff_fail(&file, "the side bytes derive pages from an array of more than one page");
        }
        scratch.derived = &derived;
        const unsigned long long planes = (layout.leading == 0u) ? first.height : layout.extent[0u];
        tiff_planes(&file, &first, &layout, &scratch, 0ULL, planes, EMBED_NULL, pixels);
        for (unsigned int page_at = 0u; (file.reason == EMBED_NULL) && (page_at < derived.count); page_at += 1u)
        {
            TiffPage page;
            tiff_derived_next(&file, &derived, &page);
            tiff_page_rows(&file, &page, &scratch, 0ULL, page.height, EMBED_NULL, derived.level);
        }
        if ((file.reason == EMBED_NULL) && (scratch.parts_in_at != length))
        {
            tiff_fail(&file, "the side bytes hold more parts than the file has chunks");
        }
        laid.reason = file.reason;
    }
    tiff_derived_release(&derived);
    tiff_scratch_release(&scratch);
    if (laid.reason != EMBED_NULL)
    {
        tiff_report(&laid);
    }
    return TIFF_CHECK(laid.reason == EMBED_NULL, out, error, ENGINE_ERROR_LOGIC) ? (long long)whole : -1LL;
}
