// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// fits_tiles.c: a tile-compressed image (FITS Standard 4.0, Sect. 10.1), a binary table with one row per tile and
// the tiles' bytes in its heap, read into the image's elements and written back from them.
//
// The side bytes of such a unit open with one byte per tile, its kind. Then they hold the file less the bytes of the
// tiles that the reader's own coder gives back from the elements, kind 0. A tile of raw words, NOCOMPRESS or the
// UNCOMPRESSED_DATA column, is kind 0 too: the words are the elements. A tile the coder does not give back byte for
// byte stays in the file's bytes whole, kind 1. That is a tile another coder wrote, or a gzip tile. The bridge codes
// each kind 0 tile from the elements into the heap at its descriptor, and copies the rest
#include "../../codecs/hcompress/hcompress.h"
#include "../../codecs/inflate/inflate.h"
#include "../../codecs/plio/plio.h"
#include "../../codecs/rice/rice.h"
#include "fits_internal.h"

#define FITS_TILE_CODED 0u
#define FITS_TILE_KEPT 1u
#define FITS_RICE_BLOCK_DEFAULT 32u
#define FITS_RICE_BYTEPIX_DEFAULT 4u

// The tiles over the image, in the file's axis order, axis 1 first (Sect. 10.1.2). A row of the table is one tile,
// the tile of the first pixel first and the first axis fastest
typedef struct
{
    unsigned int rank;
    unsigned long long size[ENGINE_ARRAY_RANK];
    unsigned long long tile[ENGINE_ARRAY_RANK];
    unsigned long long tiles[ENGINE_ARRAY_RANK];
    unsigned long long stride[ENGINE_ARRAY_RANK];
    unsigned long long rows;
    unsigned long long pixels;
    unsigned long long tile_pixels;
    unsigned int element_bytes;
    unsigned int codec;
    unsigned int block;
    unsigned int bytepix;
    int smooth;
    int compressed;
    int gzip;
    int uncompressed;
    unsigned long long row_bytes;
    unsigned long long table_bytes;
    unsigned long long heap_at;
    unsigned long long heap_bytes;
} FitsTiling;

// one tile's bytes in the file, which the coder gives back, or which are the raw words of the elements
typedef struct
{
    unsigned long long offset;
    unsigned long long bytes;
    unsigned long long row;
    unsigned int raw;
} FitsHole;

static int fits_hole_order(const void *left, const void *right)
{
    const unsigned long long left_offset = ((const FitsHole *)left)->offset;
    const unsigned long long right_offset = ((const FitsHole *)right)->offset;
    return (left_offset < right_offset) ? -1 : ((left_offset > right_offset) ? 1 : 0);
}

static int fits_column_named(const FitsCards *cards, unsigned int name)
{
    for (long long at = 0LL; (at < cards->tfields) && (at < (long long)FITS_COLUMNS_MAX); at += 1LL)
    {
        if (cards->columns[at].name == name)
        {
            return (int)at;
        }
    }
    return -1;
}

// The tiling of the unit, or 0 where the unit is not a tile-compressed image the reader takes. The reader takes one
// whose algorithm it knows, whose rows are its tiles, and whose columns the table describes whole
static unsigned int fits_tiling(const FitsUnit *unit, FitsTiling *tiling)
{
    const FitsCards *const cards = &unit->cards;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tiling, .bytes = sizeof(*tiling), .val = 0);
    if ((cards->table == 0u) || (cards->zimage == 0u) || (cards->has_zbitpix == 0u) || (cards->has_znaxis == 0u) ||
        (cards->znaxis < 1LL) || (cards->znaxis > (long long)ENGINE_ARRAY_RANK) ||
        (cards->zaxes_seen != cards->znaxis) || (cards->ztile_bad != 0u) || (cards->columns_over != 0u) ||
        (cards->has_tfields == 0u) || (cards->tfields < 1LL) || (cards->tfields > (long long)FITS_COLUMNS_MAX) ||
        (cards->naxis != 2LL) || (cards->has_pcount == 0u) || (cards->bitpix != 8LL))
    {
        return 0u;
    }
    for (long long column = 0LL; column < cards->tfields; column += 1LL)
    {
        if (cards->columns[column].has_form == 0u)
        {
            return 0u;
        }
    }
    const FitsColumn *const last = &cards->columns[cards->tfields - 1LL];
    tiling->row_bytes = cards->first_size;
    if ((last->at + last->bytes) != tiling->row_bytes)
    {
        return 0u;
    }
    tiling->codec = cards->codec;
    if ((tiling->codec != FITS_CODEC_RICE) && (tiling->codec != FITS_CODEC_PLIO) &&
        (tiling->codec != FITS_CODEC_GZIP) && (tiling->codec != FITS_CODEC_GZIP_SHUFFLED) &&
        (tiling->codec != FITS_CODEC_HCOMPRESS) && (tiling->codec != FITS_CODEC_UNCOMPRESSED))
    {
        return 0u;
    }
    tiling->block = FITS_RICE_BLOCK_DEFAULT;
    tiling->bytepix = FITS_RICE_BYTEPIX_DEFAULT;
    tiling->smooth = 0;
    for (unsigned int at = 0u; at < FITS_ZVALS; at += 1u)
    {
        if ((cards->zname[at] == FITS_ZNAME_BLOCKSIZE) && (cards->zval_whole[at] != 0u))
        {
            tiling->block = (unsigned int)cards->zval[at];
        }
        if ((cards->zname[at] == FITS_ZNAME_BYTEPIX) && (cards->zval_whole[at] != 0u))
        {
            tiling->bytepix = (unsigned int)cards->zval[at];
        }
        // the H-compress scale a stream used is in the stream; only SMOOTH comes from the header
        if ((cards->zname[at] == FITS_ZNAME_SMOOTH) && (cards->zval_whole[at] != 0u))
        {
            tiling->smooth = (cards->zval[at] != 0LL) ? 1 : 0;
        }
    }
    if ((tiling->codec == FITS_CODEC_RICE) &&
        ((tiling->block < 1u) || (tiling->block > RICE_BLOCK_MAX) ||
         ((tiling->bytepix != 1u) && (tiling->bytepix != 2u) && (tiling->bytepix != 4u))))
    {
        return 0u;
    }
    tiling->compressed = fits_column_named(cards, FITS_COLUMN_COMPRESSED);
    tiling->gzip = fits_column_named(cards, FITS_COLUMN_GZIP);
    tiling->uncompressed = fits_column_named(cards, FITS_COLUMN_UNCOMPRESSED);
    if ((tiling->compressed < 0) || (cards->columns[tiling->compressed].descriptor == 0u) ||
        ((tiling->gzip >= 0) && (cards->columns[tiling->gzip].descriptor == 0u)) ||
        ((tiling->uncompressed >= 0) && (cards->columns[tiling->uncompressed].descriptor == 0u)))
    {
        return 0u;
    }
    // a Rice or gzip stream is bytes, and a PLIO list 16-bit words (Sect. 10.1.3)
    const unsigned long long array_bytes = cards->columns[tiling->compressed].array_bytes;
    if (((tiling->codec == FITS_CODEC_PLIO) && (array_bytes != 2ULL)) ||
        ((tiling->codec != FITS_CODEC_PLIO) && (array_bytes != 1ULL)))
    {
        return 0u;
    }
    tiling->rank = (unsigned int)cards->znaxis;
    tiling->element_bytes = (unsigned int)((cards->zbitpix < 0LL) ? -cards->zbitpix : cards->zbitpix) / 8u;
    tiling->rows = 1ULL;
    tiling->pixels = 1ULL;
    tiling->tile_pixels = 1ULL;
    for (unsigned int axis = 0u; axis < tiling->rank; axis += 1u)
    {
        tiling->size[axis] = cards->zsizes[axis];
        // the tiles are rows of the image unless ZTILEn says otherwise
        const unsigned long long given = cards->ztile[axis];
        tiling->tile[axis] = (given != 0ULL) ? given : ((axis == 0u) ? tiling->size[axis] : 1ULL);
        tiling->tiles[axis] = (tiling->size[axis] + tiling->tile[axis] - 1ULL) / tiling->tile[axis];
        tiling->stride[axis] = tiling->pixels;
        const unsigned long long widest =
            (tiling->tile[axis] < tiling->size[axis]) ? tiling->tile[axis] : tiling->size[axis];
        if (!fits_multiply(tiling->rows, tiling->tiles[axis], &tiling->rows) ||
            !fits_multiply(tiling->pixels, tiling->size[axis], &tiling->pixels) ||
            !fits_multiply(tiling->tile_pixels, widest, &tiling->tile_pixels))
        {
            return 0u;
        }
    }
    // the table's rows are the tiles, and the heap starts at THEAP, the table's end unless the header moves it
    if ((tiling->rows != cards->sizes[1]) || (tiling->tile_pixels > 0x7FFFFFFFULL) ||
        !fits_multiply(tiling->row_bytes, tiling->rows, &tiling->table_bytes))
    {
        return 0u;
    }
    tiling->heap_at = (cards->has_theap != 0u) ? (unsigned long long)cards->theap : tiling->table_bytes;
    if ((tiling->heap_at < tiling->table_bytes) || (tiling->heap_at > unit->data_bytes))
    {
        return 0u;
    }
    tiling->heap_bytes = unit->data_bytes - tiling->heap_at;
    return 1u;
}

unsigned int fits_tiled(const FitsUnit *unit)
{
    FitsTiling tiling;
    return fits_tiling(unit, &tiling);
}

unsigned int fits_tiled_extent(const FitsUnit *unit, EngineArrayExtent *extent, unsigned int *flip)
{
    FitsTiling tiling;
    if (!fits_tiling(unit, &tiling) || !fits_element(&unit->cards, unit->cards.zbitpix, extent, flip))
    {
        return 0u;
    }
    static const char letters[5] = {'\0', 'x', 'y', 'z', 't'};
    extent->rank = tiling.rank;
    for (unsigned int axis = 0u; axis < ENGINE_ARRAY_RANK; axis += 1u)
    {
        const unsigned int named = extent->rank - axis;
        extent->sizes[axis] = (axis < extent->rank) ? tiling.size[named - 1u] : 0ULL;
        extent->axes[axis] = ((axis < extent->rank) && (named <= 4u)) ? letters[named] : '\0';
    }
    return 1u;
}

// the descriptor of the array in `column` at `row`: its elements and its offset into the heap (Sect. 7.3.5)
static unsigned int fits_descriptor(const FitsTiling *tiling, const FitsColumn *column, const unsigned char *table,
                                    unsigned long long row, unsigned long long *count, unsigned long long *offset)
{
    const unsigned char *const at = table + (row * tiling->row_bytes) + column->at;
    const unsigned int width = column->descriptor;
    unsigned long long words[2] = {0ULL, 0ULL};
    for (unsigned int word = 0u; word < 2u; word += 1u)
    {
        for (unsigned int byte = 0u; byte < width; byte += 1u)
        {
            words[word] = (words[word] << 8u) | (unsigned long long)at[(word * width) + byte];
        }
    }
    // a 32-bit descriptor is a signed integer, and one below zero is broken
    const unsigned long long top = (width == 4u) ? 0x80000000ULL : 0x8000000000000000ULL;
    if (((words[0] & top) != 0ULL) || ((words[1] & top) != 0ULL))
    {
        return 0u;
    }
    *count = words[0];
    *offset = words[1];
    return 1u;
}

// where tile `row` starts along each axis and how far it reaches: the last tile along an axis may be short
static unsigned long long fits_tile_placed(const FitsTiling *tiling, unsigned long long row,
                                           unsigned long long start[ENGINE_ARRAY_RANK],
                                           unsigned long long reach[ENGINE_ARRAY_RANK])
{
    unsigned long long index = row;
    unsigned long long count = 1ULL;
    for (unsigned int axis = 0u; axis < tiling->rank; axis += 1u)
    {
        const unsigned long long along = index % tiling->tiles[axis];
        index /= tiling->tiles[axis];
        start[axis] = along * tiling->tile[axis];
        const unsigned long long left = tiling->size[axis] - start[axis];
        reach[axis] = (tiling->tile[axis] < left) ? tiling->tile[axis] : left;
        count *= reach[axis];
    }
    return count;
}

// The image offsets of a tile's pixels in the tile's order, the first axis fastest, into `offsets`. The tile's
// pixels are at most tile_pixels
static void fits_tile_offsets(const FitsTiling *tiling, const unsigned long long start[ENGINE_ARRAY_RANK],
                              const unsigned long long reach[ENGINE_ARRAY_RANK], unsigned long long count,
                              unsigned long long *offsets)
{
    unsigned long long counter[ENGINE_ARRAY_RANK];
    unsigned long long offset = 0ULL;
    for (unsigned int axis = 0u; axis < tiling->rank; axis += 1u)
    {
        counter[axis] = 0ULL;
        offset += start[axis] * tiling->stride[axis];
    }
    for (unsigned long long pixel = 0ULL; pixel < count; pixel += 1ULL)
    {
        offsets[pixel] = offset;
        // the odometer: the first axis steps, and a full axis carries into the next
        for (unsigned int axis = 0u; axis < tiling->rank; axis += 1u)
        {
            counter[axis] += 1ULL;
            offset += tiling->stride[axis];
            if (counter[axis] < reach[axis])
            {
                break;
            }
            offset -= counter[axis] * tiling->stride[axis];
            counter[axis] = 0ULL;
        }
    }
}

// one element of the image from an integer the coder gave, two's complement at the element's width, with the flip
// on its top byte
static void fits_element_put(unsigned char *image, unsigned long long offset, unsigned int element_bytes,
                             unsigned int flip, long long value)
{
    unsigned char *const element = image + (offset * element_bytes);
    const unsigned long long word = (unsigned long long)value;
    for (unsigned int byte = 0u; byte < element_bytes; byte += 1u)
    {
        element[byte] = (unsigned char)((word >> (8u * byte)) & 0xFFULL);
    }
    element[element_bytes - 1u] = (unsigned char)(element[element_bytes - 1u] ^ flip);
}

// One element of the image as the integer the coder takes: the stored word, the flip off, as cfitsio reads it with
// the scaling off. An 8-bit word has no sign (Sect. 5.2), the wider ones two's complement. An element of 8 bytes
// must be the sign extension of its low 4, since no coder here takes wider integers
static unsigned int fits_element_got(const unsigned char *pixels, unsigned long long offset,
                                     unsigned int element_bytes, unsigned int flip, int *value)
{
    const unsigned char *const element = pixels + (offset * element_bytes);
    unsigned long long word = 0ULL;
    for (unsigned int byte = element_bytes; byte > 0u; byte -= 1u)
    {
        word = (word << 8u) | (unsigned long long)element[byte - 1u];
    }
    word ^= (unsigned long long)flip << (8u * (element_bytes - 1u));
    const unsigned int bits = 8u * ((element_bytes < 4u) ? element_bytes : 4u);
    const unsigned long long top = (element_bytes == 1u) ? 0ULL : (1ULL << (bits - 1u));
    const unsigned long long mask = (1ULL << bits) - 1ULL;
    const long long signed_value =
        ((word & top) != 0ULL) ? ((long long)(word & mask) - (long long)(mask + 1ULL)) : (long long)(word & mask);
    if (element_bytes == 8u)
    {
        const unsigned long long high = word >> 32u;
        if (high != ((signed_value < 0LL) ? 0xFFFFFFFFULL : 0ULL))
        {
            return 0u;
        }
    }
    *value = (int)signed_value;
    return 1u;
}

// A tile of raw words from the heap, big-endian elements of the image's width, into the image. The lossless gzip of
// a float image and an uncompressed tile keep their words so
static unsigned int fits_tile_words(const FitsTiling *tiling, const unsigned char *words, unsigned long long bytes,
                                    const unsigned long long *offsets, unsigned long long count, unsigned int flip,
                                    unsigned char *image)
{
    const unsigned int element_bytes = tiling->element_bytes;
    if (bytes != (count * element_bytes))
    {
        return 0u;
    }
    for (unsigned long long pixel = 0ULL; pixel < count; pixel += 1ULL)
    {
        unsigned long long word = 0ULL;
        for (unsigned int byte = 0u; byte < element_bytes; byte += 1u)
        {
            word = (word << 8u) | (unsigned long long)words[(pixel * element_bytes) + byte];
        }
        fits_element_put(image, offsets[pixel], element_bytes, flip, (long long)word);
    }
    return 1u;
}

// The inverse: a tile of the image's elements as raw big-endian words with the flip off, into `out`. Gives the bytes,
// or -1 where `capacity` is short
static long long fits_tile_raw(const FitsTiling *tiling, const unsigned char *pixels, const unsigned long long *offsets,
                               unsigned long long count, unsigned int flip, unsigned char *out,
                               unsigned long long capacity)
{
    const unsigned int element_bytes = tiling->element_bytes;
    if ((count * element_bytes) > capacity)
    {
        return -1LL;
    }
    for (unsigned long long pixel = 0ULL; pixel < count; pixel += 1ULL)
    {
        const unsigned char *const element = pixels + (offsets[pixel] * element_bytes);
        unsigned char *const word = out + (pixel * element_bytes);
        for (unsigned int byte = 0u; byte < element_bytes; byte += 1u)
        {
            word[element_bytes - 1u - byte] = element[byte];
        }
        word[0] = (unsigned char)(word[0] ^ flip);
    }
    return (long long)(count * element_bytes);
}

// The column that holds tile `row` and its descriptor: COMPRESSED_DATA where it holds any bytes, else the gzip column,
// else the uncompressed one (Sect. 10.2). The read and the write see the same table and make the same choice.
// Gives -1 where no column holds the tile or a descriptor is broken
static int fits_tile_stored(const FitsTiling *tiling, const FitsCards *cards, const unsigned char *data,
                            unsigned long long row, unsigned long long *elements, unsigned long long *offset)
{
    const int columns[3] = {tiling->compressed, tiling->gzip, tiling->uncompressed};
    for (unsigned int which = 0u; which < 3u; which += 1u)
    {
        if (columns[which] < 0)
        {
            continue;
        }
        if (!fits_descriptor(tiling, &cards->columns[columns[which]], data, row, elements, offset))
        {
            return -1;
        }
        if (*elements != 0ULL)
        {
            return columns[which];
        }
    }
    return -1;
}

// whether the tile in `column` is raw words: a NOCOMPRESS unit's tiles, or any unit's UNCOMPRESSED_DATA
static unsigned int fits_tile_is_raw(const FitsTiling *tiling, int column)
{
    return ((column == tiling->uncompressed) ||
            ((tiling->codec == FITS_CODEC_UNCOMPRESSED) && (column == tiling->compressed)))
               ? 1u
               : 0u;
}

// GZIP_2 shuffles the bytes of a tile before the gzip, the most significant bytes of every word first (Sect.
// 10.4.2). The unshuffle puts them back
static void fits_unshuffle(const unsigned char *shuffled, unsigned long long count, unsigned int width,
                           unsigned char *out)
{
    for (unsigned long long word = 0ULL; word < count; word += 1ULL)
    {
        for (unsigned int byte = 0u; byte < width; byte += 1u)
        {
            out[(word * width) + byte] = shuffled[(byte * count) + word];
        }
    }
}

// The scratch of a tile's decode and encode: its integers, its offsets, and room for a coded tile and a raw one
typedef struct
{
    int *values;
    unsigned long long *offsets;
    unsigned char *coded;
    unsigned long long coded_capacity;
    unsigned char *raw;
    unsigned long long raw_capacity;
    short *list;
    unsigned long long list_capacity;
    unsigned char *hcompress_cell;
    HcompressWork hcompress;
} FitsTileScratch;

static void fits_scratch_release(FitsTileScratch *scratch)
{
    platform_cell_released(scratch->values, platform_place_g_program_owner);
    platform_cell_released(scratch->offsets, platform_place_g_program_owner);
    platform_cell_released(scratch->coded, platform_place_g_program_owner);
    platform_cell_released(scratch->raw, platform_place_g_program_owner);
    platform_cell_released(scratch->list, platform_place_g_program_owner);
    platform_cell_released(scratch->hcompress_cell, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scratch, .bytes = sizeof(*scratch), .val = 0);
}

static unsigned int fits_scratch_taken(const FitsTiling *tiling, FitsTileScratch *scratch, EngineError *error)
{
    const unsigned long long pixels = tiling->tile_pixels;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = scratch, .bytes = sizeof(*scratch), .val = 0);
    scratch->values = (int *)platform_cell_taken((pixels * sizeof(int)) + 1ULL, platform_place_g_program_owner,
                                                 PLATFORM_TIER_TEMPORARY);
    scratch->offsets = (unsigned long long *)platform_cell_taken(
        (pixels * sizeof(unsigned long long)) + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // a Rice stream direct-codes 32 bits a pixel at the most plus a split a block; a PLIO list two words a pixel
    scratch->coded_capacity = (pixels * 8ULL) + 64ULL;
    scratch->coded = (unsigned char *)platform_cell_taken(scratch->coded_capacity + 1ULL,
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    scratch->raw_capacity = (pixels * 8ULL) + 64ULL;
    scratch->raw = (unsigned char *)platform_cell_taken(scratch->raw_capacity + 1ULL, platform_place_g_program_owner,
                                                        PLATFORM_TIER_TEMPORARY);
    scratch->list_capacity = (pixels * 2ULL) + 16ULL;
    scratch->list = (short *)platform_cell_taken((scratch->list_capacity * sizeof(short)) + 1ULL,
                                                 platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int placed = 1u;
    if (tiling->codec == FITS_CODEC_HCOMPRESS)
    {
        scratch->hcompress_cell = (unsigned char *)platform_cell_taken(
            hcompress_work_bytes(pixels) + 8ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        placed = (scratch->hcompress_cell != NULL) ? 1u : 0u;
        if (placed != 0u)
        {
            hcompress_work_placed(&scratch->hcompress, scratch->hcompress_cell, pixels);
        }
    }
    if (!FITS_CHECK((scratch->values != NULL) && (scratch->offsets != NULL) && (scratch->coded != NULL) &&
                        (scratch->raw != NULL) && (scratch->list != NULL) && (placed != 0u),
                    scratch, error, ENGINE_ERROR_RESOURCE))
    {
        fits_scratch_release(scratch);
        return 0u;
    }
    return 1u;
}

// A tile's two dimensions as cfitsio hands them to H-compress. The first extent above 1 is the row's length, and
// the product of the others the rows
static void fits_tile_plane(const FitsTiling *tiling, const unsigned long long reach[ENGINE_ARRAY_RANK],
                            unsigned int *rows, unsigned int *columns)
{
    unsigned long long length = 0ULL;
    unsigned long long count = 1ULL;
    for (unsigned int axis = 0u; axis < tiling->rank; axis += 1u)
    {
        if (reach[axis] > 1ULL)
        {
            if (length == 0ULL)
            {
                length = reach[axis];
            }
            else
            {
                count *= reach[axis];
            }
        }
    }
    *columns = (unsigned int)((length == 0ULL) ? 1ULL : length);
    *rows = (unsigned int)count;
}

// the PLIO list's words, big-endian in the heap, as the coder's shorts, and back
static void fits_list_in(const unsigned char *bytes, unsigned long long words, short *list)
{
    for (unsigned long long word = 0ULL; word < words; word += 1ULL)
    {
        const unsigned int value = ((unsigned int)bytes[2ULL * word] << 8u) | (unsigned int)bytes[(2ULL * word) + 1ULL];
        list[word] = (short)((value >= 0x8000u) ? ((int)value - 0x10000) : (int)value);
    }
}

static void fits_list_out(const short *list, unsigned long long words, unsigned char *bytes)
{
    for (unsigned long long word = 0ULL; word < words; word += 1ULL)
    {
        const unsigned int value = (unsigned int)list[word] & 0xFFFFu;
        bytes[2ULL * word] = (unsigned char)(value >> 8u);
        bytes[(2ULL * word) + 1ULL] = (unsigned char)(value & 0xFFu);
    }
}

// The integers of one tile coded again with the unit's algorithm into `out`, and the bytes it took. -1 where the
// coder refuses them or `capacity` is short
static long long fits_tile_coded(const FitsTiling *tiling, FitsTileScratch *scratch,
                                 const unsigned long long reach[ENGINE_ARRAY_RANK], unsigned long long count,
                                 unsigned char *out, unsigned long long capacity)
{
    if (tiling->codec == FITS_CODEC_RICE)
    {
        return rice_encode(scratch->values, count, tiling->bytepix, tiling->block, out, capacity);
    }
    if (tiling->codec == FITS_CODEC_HCOMPRESS)
    {
        // only a lossless stream, scale 0, comes back from its pixels; a quantized one stays in the file
        unsigned int rows = 0u;
        unsigned int columns = 0u;
        fits_tile_plane(tiling, reach, &rows, &columns);
        return hcompress_encode(scratch->values, rows, columns, 0, &scratch->hcompress, out, capacity);
    }
    if (tiling->codec == FITS_CODEC_PLIO)
    {
        const unsigned long long room = (capacity / 2ULL < scratch->list_capacity) ? (capacity / 2ULL)
                                                                                    : scratch->list_capacity;
        const long long words = plio_encode(scratch->values, count, scratch->list, room);
        if (words < 0LL)
        {
            return -1LL;
        }
        fits_list_out(scratch->list, (unsigned long long)words, out);
        return 2LL * words;
    }
    return -1LL;
}

// One tile from the heap into the image, and its kind. The tile's words come from the column that holds them. Raw
// words are kind 0, as is a tile the coder gives back byte for byte from its integers; every other stays in the
// file, kind 1
static unsigned int fits_tile_decoded(const FitsTiling *tiling, const FitsCards *cards, const unsigned char *data,
                                      unsigned long long row, unsigned int flip, FitsTileScratch *scratch,
                                      unsigned char *image, unsigned char *kind)
{
    unsigned long long start[ENGINE_ARRAY_RANK];
    unsigned long long reach[ENGINE_ARRAY_RANK];
    const unsigned long long count = fits_tile_placed(tiling, row, start, reach);
    fits_tile_offsets(tiling, start, reach, count, scratch->offsets);
    const unsigned char *const heap = data + tiling->heap_at;
    unsigned long long elements = 0ULL;
    unsigned long long offset = 0ULL;
    const int stored_in = fits_tile_stored(tiling, cards, data, row, &elements, &offset);
    if (stored_in < 0)
    {
        return 0u;
    }
    const FitsColumn *const column = &cards->columns[stored_in];
    *kind = FITS_TILE_KEPT;
    unsigned long long bytes = 0ULL;
    if (!fits_multiply(elements, column->array_bytes, &bytes) || (offset > tiling->heap_bytes) ||
        (bytes > (tiling->heap_bytes - offset)))
    {
        return 0u;
    }
    const unsigned char *const stored = heap + offset;
    if (fits_tile_is_raw(tiling, stored_in))
    {
        if (!fits_tile_words(tiling, stored, bytes, scratch->offsets, count, flip, image))
        {
            return 0u;
        }
        *kind = FITS_TILE_CODED;
        return 1u;
    }
    if (stored_in == tiling->gzip)
    {
        // gzip of the raw words, whatever the unit's algorithm; it stays in the file until deflate replays
        const EngineBytesRequest inflate = {stored, bytes, scratch->raw, scratch->raw_capacity};
        const long long got = inflate_gzip_decode(&inflate);
        return (got >= 0LL) &&
               fits_tile_words(tiling, scratch->raw, (unsigned long long)got, scratch->offsets, count, flip, image);
    }
    if ((tiling->codec == FITS_CODEC_GZIP) || (tiling->codec == FITS_CODEC_GZIP_SHUFFLED))
    {
        const EngineBytesRequest inflate = {stored, bytes, scratch->raw, scratch->raw_capacity};
        const long long got = inflate_gzip_decode(&inflate);
        if ((got < 0LL) || (((unsigned long long)got % count) != 0ULL))
        {
            return 0u;
        }
        const unsigned long long width = (unsigned long long)got / count;
        if ((width != 1ULL) && (width != 2ULL) && (width != 4ULL) && (width != 8ULL))
        {
            return 0u;
        }
        unsigned char *words = scratch->raw;
        if (tiling->codec == FITS_CODEC_GZIP_SHUFFLED)
        {
            fits_unshuffle(scratch->raw, count, (unsigned int)width, scratch->coded);
            words = scratch->coded;
        }
        if (width == tiling->element_bytes)
        {
            return fits_tile_words(tiling, words, (unsigned long long)got, scratch->offsets, count, flip, image);
        }
        // cfitsio gzips an integer tile at the width it converted the pixels to, which may be wider than the
        // image's element. The integers must then fit the element
        if ((cards->zbitpix < 0LL) || (width > 8ULL))
        {
            return 0u;
        }
        const unsigned int bits = 8u * tiling->element_bytes;
        const long long least = -(1LL << (bits - 1u));
        const long long most = (1LL << (bits - 1u)) - 1LL;
        for (unsigned long long pixel = 0ULL; pixel < count; pixel += 1ULL)
        {
            unsigned long long word = 0ULL;
            for (unsigned long long byte = 0ULL; byte < width; byte += 1ULL)
            {
                word = (word << 8u) | (unsigned long long)words[(pixel * width) + byte];
            }
            const unsigned long long top = 1ULL << ((8ULL * width) - 1ULL);
            const unsigned long long span = (width == 8ULL) ? 0ULL : (1ULL << (8ULL * width));
            const long long value =
                ((word & top) != 0ULL) ? (long long)(word - span) : (long long)word;
            if ((tiling->element_bytes < 8u) && ((value < least) || (value > most)))
            {
                return 0u;
            }
            fits_element_put(image, scratch->offsets[pixel], tiling->element_bytes, flip, value);
        }
        return 1u;
    }
    unsigned int replayable = 1u;
    if (tiling->codec == FITS_CODEC_RICE)
    {
        if (!rice_decode(stored, bytes, tiling->bytepix, tiling->block, scratch->values, count))
        {
            return 0u;
        }
    }
    else if (tiling->codec == FITS_CODEC_HCOMPRESS)
    {
        unsigned int rows = 0u;
        unsigned int columns = 0u;
        int scale = 0;
        if (!hcompress_decode(stored, bytes, tiling->smooth, &scratch->hcompress, scratch->values, count, &rows,
                              &columns, &scale))
        {
            return 0u;
        }
        replayable = (scale == 0) ? 1u : 0u;
    }
    else
    {
        if (elements > scratch->list_capacity)
        {
            return 0u;
        }
        fits_list_in(stored, elements, scratch->list);
        if (!plio_decode(scratch->list, elements, scratch->values, count))
        {
            return 0u;
        }
    }
    for (unsigned long long pixel = 0ULL; pixel < count; pixel += 1ULL)
    {
        fits_element_put(image, scratch->offsets[pixel], tiling->element_bytes, flip,
                         (long long)scratch->values[pixel]);
    }
    const long long coded =
        (replayable != 0u) ? fits_tile_coded(tiling, scratch, reach, count, scratch->coded, scratch->coded_capacity)
                           : -1LL;
    if ((coded >= 0LL) && ((unsigned long long)coded == bytes) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = scratch->coded, .other = stored, .bytes = (size_t)bytes) == 0))
    {
        *kind = FITS_TILE_CODED;
    }
    return 1u;
}

// The holes of the kind 0 tiles in the order of their place in the file, each within the heap and none over
// another. `holes` has room for every row
static unsigned int fits_holes(const FitsTiling *tiling, const FitsCards *cards, const unsigned char *data,
                               const unsigned char *kinds, unsigned long long file_heap_at, FitsHole *holes,
                               FitsHole *scratch, unsigned long long *count, unsigned long long *total)
{
    unsigned long long found = 0ULL;
    for (unsigned long long row = 0ULL; row < tiling->rows; row += 1ULL)
    {
        if (kinds[row] != FITS_TILE_CODED)
        {
            continue;
        }
        unsigned long long elements = 0ULL;
        unsigned long long offset = 0ULL;
        unsigned long long bytes = 0ULL;
        const int stored_in = fits_tile_stored(tiling, cards, data, row, &elements, &offset);
        if ((stored_in < 0) || !fits_multiply(elements, cards->columns[stored_in].array_bytes, &bytes) ||
            (offset > tiling->heap_bytes) || (bytes > (tiling->heap_bytes - offset)))
        {
            return 0u;
        }
        holes[found].offset = file_heap_at + offset;
        holes[found].bytes = bytes;
        holes[found].row = row;
        holes[found].raw = fits_tile_is_raw(tiling, stored_in);
        found += 1ULL;
    }
    if (found > 1ULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = holes, .scratch = scratch, .count = (size_t)found,
                         .bytes = sizeof(FitsHole), .order = &fits_hole_order);
    }
    unsigned long long sum = 0ULL;
    for (unsigned long long hole = 0ULL; hole < found; hole += 1ULL)
    {
        if ((hole > 0ULL) && (holes[hole].offset < (holes[hole - 1ULL].offset + holes[hole - 1ULL].bytes)))
        {
            return 0u;
        }
        sum += holes[hole].bytes;
    }
    *count = found;
    *total = sum;
    return 1u;
}

// the bytes of `from` into `to` less the holes, which are in file order and start at or after `file_at`; the CRC-32
// runs over every byte. Gives the bytes written
static unsigned long long fits_less_holes(const unsigned char *from, unsigned long long file_at,
                                          unsigned long long bytes, const FitsHole *holes, unsigned long long count,
                                          unsigned long long *hole, unsigned char *to, unsigned long long *crc)
{
    *crc = zip_crc32_continue(*crc, from, bytes);
    unsigned long long written = 0ULL;
    unsigned long long at = 0ULL;
    while (at < bytes)
    {
        const unsigned long long position = file_at + at;
        while ((*hole < count) && ((holes[*hole].offset + holes[*hole].bytes) <= position))
        {
            *hole += 1ULL;
        }
        const unsigned int inside = (*hole < count) && (holes[*hole].offset <= position);
        const unsigned long long run_end = inside ? (holes[*hole].offset + holes[*hole].bytes)
                                                  : ((*hole < count) ? holes[*hole].offset : (file_at + bytes));
        const unsigned long long run =
            ((run_end - position) < (bytes - at)) ? (run_end - position) : (bytes - at);
        if (!inside)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + written, .src = from + at, .bytes = (size_t)run);
            written += run;
        }
        at += run;
    }
    return written;
}

long long fits_tiled_read(const FitsSource *source, const FitsUnit *unit, const EngineArrayExtent *extent,
                          unsigned int flip, unsigned char *out, unsigned long long capacity, EngineSideBytes *side,
                          EngineError *error)
{
    FitsTiling tiling;
    unsigned long long image_bytes = 0ULL;
    if (!FITS_CHECK(fits_tiling(unit, &tiling) && (tiling.element_bytes == extent->element_bytes) &&
                        fits_multiply(tiling.pixels, tiling.element_bytes, &image_bytes) && (image_bytes <= capacity),
                    unit, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const FitsCards *const cards = &unit->cards;
    // the unit's data whole: the table of descriptors and the heap of tiles
    unsigned char *const data = (unsigned char *)platform_cell_taken(unit->data_bytes + 1ULL,
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    unsigned char *const kinds = (unsigned char *)platform_cell_taken(tiling.rows + 1ULL,
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY);
    FitsTileScratch scratch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = sizeof(scratch), .val = 0);
    unsigned int ok = FITS_CHECK((data != NULL) && (kinds != NULL), &data, error, ENGINE_ERROR_RESOURCE) &&
                      fits_scratch_taken(&tiling, &scratch, error) &&
                      FITS_CHECK(fits_fetch(source, unit->data_at, unit->data_bytes, data), unit, error,
                                 ENGINE_ERROR_RESOURCE);
    for (unsigned long long row = 0ULL; ok && (row < tiling.rows); row += 1ULL)
    {
        ok = FITS_CHECK(fits_tile_decoded(&tiling, cards, data, row, flip, &scratch, out, &kinds[row]), &row, error,
                        ENGINE_ERROR_REQUEST);
    }
    fits_scratch_release(&scratch);
    if (ok && (side != NULL))
    {
        FitsHole *const holes = (FitsHole *)platform_cell_taken((2ULL * tiling.rows * sizeof(FitsHole)) + 1ULL,
                                                                platform_place_g_program_owner,
                                                                PLATFORM_TIER_TEMPORARY);
        unsigned long long count = 0ULL;
        unsigned long long total = 0ULL;
        const unsigned long long file_heap_at = unit->data_at + tiling.heap_at;
        ok = FITS_CHECK(holes != NULL, &holes, error, ENGINE_ERROR_RESOURCE) &&
             FITS_CHECK(fits_holes(&tiling, cards, data, kinds, file_heap_at, holes, holes + tiling.rows, &count,
                                   &total),
                        unit, error, ENGINE_ERROR_REQUEST) &&
             fits_side_taken(source, tiling.rows + (source->length - total), side, error);
        if (ok)
        {
            const unsigned long long after_at = unit->data_at + unit->data_bytes;
            const unsigned long long after = source->length - after_at;
            unsigned char *const bytes = side->bytes;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes, .src = kinds, .bytes = (size_t)tiling.rows);
            unsigned long long written = tiling.rows;
            unsigned long long crc = 0ULL;
            unsigned long long hole = 0ULL;
            // the bytes before the unit's data and after it come straight from the file: the holes are in the heap
            ok = FITS_CHECK(fits_fetch(source, 0ULL, unit->data_at, bytes + written), side, error,
                            ENGINE_ERROR_RESOURCE);
            crc = zip_crc32_continue(crc, bytes + written, unit->data_at);
            written += unit->data_at;
            written += fits_less_holes(data, unit->data_at, unit->data_bytes, holes, count, &hole, bytes + written,
                                       &crc);
            ok = ok && FITS_CHECK(fits_fetch(source, after_at, after, bytes + written), side, error,
                                  ENGINE_ERROR_RESOURCE);
            crc = zip_crc32_continue(crc, bytes + written, after);
            written += after;
            ok = ok && FITS_CHECK(written == side->byte_start[1], side, error, ENGINE_ERROR_LOGIC);
            side->pixel_at[0] = unit->data_at;
            // the kind bytes come first, and the count plus one marks the leaf as a tiled one
            side->pixel_stored[0] = tiling.rows + 1ULL;
            side->member_crc[0] = crc;
            if (!ok)
            {
                fits_side_release(side);
            }
        }
        platform_cell_released(holes, platform_place_g_program_owner);
    }
    platform_cell_released(kinds, platform_place_g_program_owner);
    platform_cell_released(data, platform_place_g_program_owner);
    return ok ? (long long)image_bytes : -1LL;
}

long long fits_tiled_write(const EngineSideBytes *side, unsigned long long leaf, const FitsUnit *unit,
                           const EngineArrayExtent *extent, unsigned int flip, const unsigned char *pixels,
                           unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                           EngineError *error)
{
    FitsTiling tiling;
    unsigned long long image_bytes = 0ULL;
    const unsigned long long whole = side->member_bytes[leaf];
    const unsigned long long records = side->pixel_stored[leaf] - 1ULL;
    const unsigned char *const kinds = side->bytes + side->byte_start[leaf];
    const unsigned char *const literal = kinds + records;
    const unsigned long long literal_bytes = side->byte_start[leaf + 1ULL] - side->byte_start[leaf] - records;
    if (!FITS_CHECK(fits_tiling(unit, &tiling) && (tiling.element_bytes == extent->element_bytes) &&
                        fits_multiply(tiling.pixels, tiling.element_bytes, &image_bytes) &&
                        (image_bytes == pixel_bytes) && (records == tiling.rows) && (whole <= capacity) &&
                        ((unit->data_at + unit->data_bytes) <= whole),
                    unit, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const FitsCards *const cards = &unit->cards;
    // the table of descriptors has no holes: it comes whole, and the holes of the heap follow from it
    const unsigned long long file_heap_at = unit->data_at + tiling.heap_at;
    if (!FITS_CHECK(file_heap_at <= literal_bytes, side, error, ENGINE_ERROR_LOGIC))
    {
        return -1LL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + unit->data_at, .src = literal + unit->data_at,
               .bytes = (size_t)tiling.heap_at);
    FitsHole *const holes = (FitsHole *)platform_cell_taken((2ULL * tiling.rows * sizeof(FitsHole)) + 1ULL,
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    FitsTileScratch scratch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = sizeof(scratch), .val = 0);
    unsigned long long count = 0ULL;
    unsigned long long total = 0ULL;
    unsigned int ok = FITS_CHECK(holes != NULL, &holes, error, ENGINE_ERROR_RESOURCE) &&
                      fits_scratch_taken(&tiling, &scratch, error) &&
                      FITS_CHECK(fits_holes(&tiling, cards, out + unit->data_at, kinds, file_heap_at, holes,
                                            holes + tiling.rows, &count, &total),
                                 side, error, ENGINE_ERROR_LOGIC) &&
                      FITS_CHECK((literal_bytes + total) == whole, side, error, ENGINE_ERROR_LOGIC);
    unsigned long long file_at = file_heap_at;
    unsigned long long literal_at = file_heap_at;
    for (unsigned long long hole = 0ULL; ok && (hole < count); hole += 1ULL)
    {
        const unsigned long long gap = holes[hole].offset - file_at;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + file_at, .src = literal + literal_at, .bytes = (size_t)gap);
        file_at += gap;
        literal_at += gap;
        unsigned long long start[ENGINE_ARRAY_RANK];
        unsigned long long reach[ENGINE_ARRAY_RANK];
        const unsigned long long pixels_in = fits_tile_placed(&tiling, holes[hole].row, start, reach);
        fits_tile_offsets(&tiling, start, reach, pixels_in, scratch.offsets);
        for (unsigned long long pixel = 0ULL; ok && (holes[hole].raw == 0u) && (pixel < pixels_in); pixel += 1ULL)
        {
            ok = FITS_CHECK(fits_element_got(pixels, scratch.offsets[pixel], tiling.element_bytes, flip,
                                             &scratch.values[pixel]),
                            pixels, error, ENGINE_ERROR_LOGIC);
        }
        // the coded tile must be as many bytes as the descriptor says, since the read saw the coder give them back
        const long long coded =
            !ok                    ? -1LL
            : (holes[hole].raw != 0u) ? fits_tile_raw(&tiling, pixels, scratch.offsets, pixels_in, flip, out + file_at,
                                                      holes[hole].bytes)
                                   : fits_tile_coded(&tiling, &scratch, reach, pixels_in, out + file_at,
                                                     holes[hole].bytes);
        ok = ok && FITS_CHECK((coded >= 0LL) && ((unsigned long long)coded == holes[hole].bytes), &holes[hole], error,
                              ENGINE_ERROR_LOGIC);
        file_at += holes[hole].bytes;
    }
    if (ok)
    {
        const unsigned long long rest = whole - file_at;
        ok = FITS_CHECK((literal_at + rest) == literal_bytes, side, error, ENGINE_ERROR_LOGIC);
        if (ok)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + file_at, .src = literal + literal_at, .bytes = (size_t)rest);
        }
    }
    fits_scratch_release(&scratch);
    platform_cell_released(holes, platform_place_g_program_owner);
    return ok ? (long long)whole : -1LL;
}
