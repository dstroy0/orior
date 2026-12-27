// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_shard.c: a TIFF array over the memory budget as a grid of tiles in a shard, and its bridge. The bridge writes
// the file one tile at a time
//
// A tile is a block of whole chunks on every page. The construction set holds the file less its chunks, as a whole
// read's does (tiff_bridge.c). It holds a part for each chunk too, with the grid's record ahead of them. The parts and
// the record's chunks lie in the file's own order, page after page. No part of the construction set thus depends on
// the grid.
//
// Overviews that rules derive from the array are no tiles (tiff_derived.c). Their parts follow page 0's, and the end
// writes their chunks after the last tile. The first level builds tile by tile and the later ones at the end. The
// record's ninth word gives the bytes the levels hold, which the ingest takes from the budget.
//
// The ingest builds the construction set first and cuts the grid from the rest of the budget. The bridge parses the
// file's tags from the kept bytes, finds each chunk's part, and never holds the whole file
#include "../../codecs/zip/zip.h"
#include "../../platform/platform.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "tiff_internal.h"

// A chunk the bridge wrote: its place in the file, its bytes and their CRC-32. The end folds the CRC-32 of each in
// the file's order
typedef struct
{
    unsigned long long offset;
    unsigned long long bytes;
    unsigned long long crc;
} TiffPiece;

// The record of a grid leaf, its head read: the tile's sides, the array's bytes and the chunks' shape. `side_t` is the
// pages of a tile, and `head_bytes` the bytes of the head. `kinds` and `values` hold each chunk's kind and first
// element, page after page
typedef struct
{
    unsigned long long side_y;
    unsigned long long side_x;
    unsigned long long side_t;
    unsigned long long head_bytes;
    unsigned long long array_bytes;
    unsigned long long chunk_width;
    unsigned long long chunk_height;
    unsigned long long chunks_across;
    unsigned long long chunks_down;
    unsigned long long pages;
    unsigned long long working;
    unsigned long long chunks;
    unsigned long long element_bytes;
    unsigned char *head;
    const unsigned char *kinds;
    const unsigned char *values;
} TiffRecord;

struct TiffShardState
{
    TiffFile file;
    TiffPage first;
    TiffLayout layout;
    TiffChain chain;
    TiffScratch scratch;
    TiffHole *holes;
    unsigned long long hole_count;
    unsigned long long held;
    const unsigned char *kept;
    unsigned char *out;
    unsigned long long out_capacity;
    TiffPiece *pieces;
    unsigned long long piece_count;
    unsigned long long piece_capacity;
    // each chunk's part, by its place in the record's order, and each tile's kind and first element
    unsigned long long *part_at;
    unsigned char *tile_kinds;
    unsigned char *tile_values;
    // The pages the bridge rebuilds from the array, and where their parts start, past the array's. The tiles build the
    // first level, and the end writes the pages
    TiffDerived derived;
    unsigned long long derived_parts_at;
    // The runner of items on the workers, EMBED_NULL where the caller gives none. The zlib settings of the first
    // Deflate chunk are the first that each later chunk's search tries, where `hinted` is 1. The settings that a chunk
    // finds thus do not depend on the workers
    EngineEach each;
    DeflateZlibRecipe hint;
    unsigned int hinted;
};

// the chunks of one batch on the workers at max
#define TIFF_BATCH_CHUNKS 64u

// 1 where `page` cuts its chunks as `first` does, under the same compression. A grid's tiles hold whole chunks, and so
// every page must share their shape
static unsigned int tiff_chunks_alike(const TiffPage *first, const TiffPage *page)
{
    return tiff_page_same(first, page) && (page->chunk_width == first->chunk_width) &&
           (page->chunk_height == first->chunk_height) && (page->compression == first->compression) &&
           (page->predictor == first->predictor) && (page->bits == first->bits);
}

// The file's pages: the first in `first`, the IFD of each in `chain`, and the layout of the array. `*alike` takes 1
// where every page cuts its chunks as the first does
static int tiff_shard_pages(TiffFile *file, TiffPage *first, TiffChain *chain, TiffLayout *layout, unsigned int *alike)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = first, .bytes = EMBED_SIZEOF(*first), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0);
    *alike = 1u;
    for (unsigned long long offset = file->first_ifd; (file->reason == EMBED_NULL) && (offset != 0ULL);)
    {
        TiffPage page;
        tiff_chain_add(file, chain, offset);
        tiff_page(file, offset, &page);
        if (file->reason != EMBED_NULL)
        {
            break;
        }
        if (chain->count == 1ULL)
        {
            *first = page;
        }
        else if (!tiff_page_same(first, &page))
        {
            return tiff_fail(file, "the pages differ in width, height or sample type");
        }
        *alike = (*alike != 0u) && tiff_chunks_alike(first, &page);
        offset = page.next;
    }
    char *const text = tiff_description(file, &first->description);
    tiff_layout(file, first, text, chain->count, 1u, layout);
    platform_cell_released(text, platform_place_g_program_owner);
    return file->reason == EMBED_NULL;
}

// the pages of the array: the product of the layout's leading axes, 1 for a single page
static unsigned long long tiff_planes_count(const TiffLayout *layout)
{
    unsigned long long planes = 1ULL;
    for (unsigned int axis = 0u; axis < layout->leading; axis += 1u)
    {
        planes *= layout->extent[axis];
    }
    return planes;
}

// The grid of tiles of `side_t` pages, `side_y` rows and `side_x` columns over the array of `first` and `layout`. Each
// side of a page is whole chunks, within the chunks the page holds. A tile holds every page, or a group of pages of
// an array with one axis above y. A side from a damaged record may be any word. The bound keeps the count of tiles
// from a wrap.
static unsigned int tiff_grid_shape(const TiffPage *first, const TiffLayout *layout, unsigned long long side_y,
                                    unsigned long long side_x, unsigned long long side_t, TiffGrid *grid)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = grid, .bytes = EMBED_SIZEOF(*grid), .val = 0);
    const unsigned long long outer = tiff_planes_count(layout);
    if ((first->chunk_width == 0ULL) || (first->chunk_height == 0ULL) || (side_y == 0ULL) || (side_x == 0ULL) ||
        ((side_y % first->chunk_height) != 0ULL) || ((side_x % first->chunk_width) != 0ULL) ||
        ((side_y / first->chunk_height) > first->chunks_down) ||
        ((side_x / first->chunk_width) > first->chunks_across) || (side_t == 0ULL) || (side_t > outer) ||
        ((side_t < outer) && (layout->leading != 1u)))
    {
        return 0u;
    }
    grid->side_y = side_y;
    grid->side_x = side_x;
    grid->side_t = side_t;
    grid->outer = outer;
    grid->rows = first->height;
    grid->columns = first->width;
    grid->tiles_y = (first->height + side_y - 1ULL) / side_y;
    grid->tiles_x = (first->width + side_x - 1ULL) / side_x;
    grid->tiles_t = (outer + side_t - 1ULL) / side_t;
    tiff_extent(first, layout, &grid->extent);
    return 1u;
}

// The place of `tile` in its grid. It gives the first page, row and column of the tile. It also gives the tile's
// pages, rows and columns.
static void tiff_tile_place(const TiffGrid *grid, unsigned long long tile, unsigned long long *plane,
                            unsigned long long *planes, unsigned long long *row, unsigned long long *column,
                            unsigned long long *rows, unsigned long long *columns)
{
    const unsigned long long page_tiles = grid->tiles_y * grid->tiles_x;
    const unsigned long long within = tile % page_tiles;
    *plane = (tile / page_tiles) * grid->side_t;
    *planes = ((grid->outer - *plane) < grid->side_t) ? (grid->outer - *plane) : grid->side_t;
    *row = (within / grid->tiles_x) * grid->side_y;
    *column = (within % grid->tiles_x) * grid->side_x;
    *rows = ((grid->rows - *row) < grid->side_y) ? (grid->rows - *row) : grid->side_y;
    *columns = ((grid->columns - *column) < grid->side_x) ? (grid->columns - *column) : grid->side_x;
}

unsigned long long tiff_grid_tiles(const TiffGrid *grid)
{
    return grid->tiles_t * grid->tiles_y * grid->tiles_x;
}

// One chunk of a tile on one page: its index in the page's table and its rows and columns inside the image. The
// last two give where they start in the tile
typedef struct
{
    unsigned long long index;
    unsigned long long rows;
    unsigned long long columns;
    unsigned long long tile_row;
    unsigned long long tile_column;
} TiffTileChunk;

// the rows and columns inside the image of the chunk at `index` on `page`
static void tiff_chunk_inside(const TiffPage *page, unsigned long long index, unsigned long long *rows,
                              unsigned long long *columns)
{
    const unsigned long long top = (index / page->chunks_across) * page->chunk_height;
    const unsigned long long left = (index % page->chunks_across) * page->chunk_width;
    *rows = ((page->height - top) < page->chunk_height) ? (page->height - top) : page->chunk_height;
    *columns = ((page->width - left) < page->chunk_width) ? (page->width - left) : page->chunk_width;
}

// The `at`-th chunk of the tile at `row` and `column`, `columns` wide, on `page`, row of chunks after row
static void tiff_tile_chunk(const TiffPage *page, unsigned long long row, unsigned long long column,
                            unsigned long long columns, unsigned long long at, TiffTileChunk *walk)
{
    const unsigned long long across = (columns + page->chunk_width - 1ULL) / page->chunk_width;
    const unsigned long long down = (row / page->chunk_height) + (at / across);
    const unsigned long long over = (column / page->chunk_width) + (at % across);
    walk->index = (down * page->chunks_across) + over;
    tiff_chunk_inside(page, walk->index, &walk->rows, &walk->columns);
    walk->tile_row = (down * page->chunk_height) - row;
    walk->tile_column = (over * page->chunk_width) - column;
}

// the count of chunks of a tile of `rows` by `columns` on `page`
static unsigned long long tiff_tile_chunks(const TiffPage *page, unsigned long long rows, unsigned long long columns)
{
    return ((rows + page->chunk_height - 1ULL) / page->chunk_height) *
           ((columns + page->chunk_width - 1ULL) / page->chunk_width);
}

// The page of `plane` parsed, checked against the first, with its table of chunks. The caller lets the table go
static int tiff_plane_opened(TiffFile *file, const TiffShardState *state, unsigned long long plane, TiffPage *page,
                             unsigned long long **offsets, unsigned long long **counts)
{
    *offsets = EMBED_NULL;
    *counts = EMBED_NULL;
    tiff_page(file, tiff_chain_at(&state->chain, tiff_plane_page(&state->layout, plane)), page);
    if ((file->reason == EMBED_NULL) && !tiff_chunks_alike(&state->first, page))
    {
        return tiff_fail(file, "the pages differ in their chunks");
    }
    return tiff_page_chunks(file, page, offsets, counts);
}

// The record's head read from the grid leaf `leaf`, its counts checked against its bytes. 0 for any other leaf
static unsigned int tiff_record_read(const EngineSideBytes *side, unsigned long long leaf, TiffRecord *record)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = EMBED_SIZEOF(*record), .val = 0);
    if ((side == EMBED_NULL) || (leaf >= side->leaves) || (side->pixel_stored == EMBED_NULL) ||
        ((side->pixel_stored[leaf] & TIFF_STORED_GRID) == 0ULL))
    {
        return 0u;
    }
    const unsigned long long bytes = side->pixel_stored[leaf] & ~TIFF_STORED_FLAGS;
    const unsigned long long length = side->byte_start[leaf + 1ULL] - side->byte_start[leaf];
    unsigned char *const head = side->bytes + side->byte_start[leaf];
    const unsigned int paged = (side->pixel_stored[leaf] & TIFF_STORED_PAGED) != 0ULL;
    record->head_bytes = paged ? TIFF_GRID_PAGED_HEAD : TIFF_GRID_HEAD;
    if ((bytes > length) || (bytes < record->head_bytes))
    {
        return 0u;
    }
    record->side_y = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head, .width = MMGR_ENDIAN_64);
    record->side_x = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 8u, .width = MMGR_ENDIAN_64);
    record->array_bytes = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 16u, .width = MMGR_ENDIAN_64);
    record->chunk_width = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 24u, .width = MMGR_ENDIAN_64);
    record->chunk_height = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 32u, .width = MMGR_ENDIAN_64);
    record->chunks_across = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 40u, .width = MMGR_ENDIAN_64);
    record->chunks_down = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 48u, .width = MMGR_ENDIAN_64);
    record->pages = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 56u, .width = MMGR_ENDIAN_64);
    record->working = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 64u, .width = MMGR_ENDIAN_64);
    // a grid with no word of pages holds every page in each tile
    record->side_t =
        paged ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 72u, .width = MMGR_ENDIAN_64) : record->pages;
    // each chunk has a kind and an element of at least a byte, and so each count stays under the record's bytes
    const unsigned long long room = (bytes - record->head_bytes) / 2ULL;
    const unsigned int sized = (record->chunks_across != 0ULL) && (record->chunks_down != 0ULL) &&
                               (record->pages != 0ULL) && (record->chunks_across <= room) &&
                               (record->chunks_down <= (room / record->chunks_across)) &&
                               (record->pages <= (room / (record->chunks_across * record->chunks_down)));
    record->chunks = sized ? (record->pages * record->chunks_across * record->chunks_down) : 0ULL;
    const unsigned long long rest = sized ? (bytes - record->head_bytes - record->chunks) : 0ULL;
    record->element_bytes = sized ? (rest / record->chunks) : 0ULL;
    if (!sized || ((rest % record->chunks) != 0ULL) || (record->element_bytes == 0ULL) ||
        (record->element_bytes > 8ULL) || (record->chunk_width == 0ULL) || (record->chunk_height == 0ULL) ||
        (record->side_t > record->pages))
    {
        return 0u;
    }
    record->head = head;
    record->kinds = head + record->head_bytes;
    record->values = record->kinds + record->chunks;
    return 1u;
}

// The tiles of the record's grid, from its sides in whole chunks. It gives the groups of pages, and the tiles along y
// and x. Each is 0 before tiff_grid_cut.
static void tiff_record_tiles(const TiffRecord *record, unsigned long long *tiles_t, unsigned long long *tiles_y,
                              unsigned long long *tiles_x)
{
    const unsigned long long down = record->side_y / record->chunk_height;
    const unsigned long long across = record->side_x / record->chunk_width;
    const unsigned int cut = (down != 0ULL) && (across != 0ULL) && ((record->side_y % record->chunk_height) == 0ULL) &&
                             ((record->side_x % record->chunk_width) == 0ULL) && (down <= record->chunks_down) &&
                             (across <= record->chunks_across) && (record->side_t != 0ULL);
    *tiles_t = cut ? ((record->pages + record->side_t - 1ULL) / record->side_t) : 0ULL;
    *tiles_y = cut ? ((record->chunks_down + down - 1ULL) / down) : 0ULL;
    *tiles_x = cut ? ((record->chunks_across + across - 1ULL) / across) : 0ULL;
}

// 1 where `tile` of the record's cut grid holds one value throughout: every chunk of it on each of its pages holds
// one, and the same. `*value` takes the first chunk's element
static unsigned int tiff_record_constant(const TiffRecord *record, unsigned long long tiles_y,
                                         unsigned long long tiles_x, unsigned long long tile,
                                         const unsigned char **value)
{
    const unsigned long long down = record->side_y / record->chunk_height;
    const unsigned long long across = record->side_x / record->chunk_width;
    const unsigned long long within = tile % (tiles_y * tiles_x);
    const unsigned long long first_page = (tile / (tiles_y * tiles_x)) * record->side_t;
    const unsigned long long end_page =
        ((first_page + record->side_t) < record->pages) ? (first_page + record->side_t) : record->pages;
    const unsigned long long first_down = (within / tiles_x) * down;
    const unsigned long long first_over = (within % tiles_x) * across;
    const unsigned long long end_down =
        ((first_down + down) < record->chunks_down) ? (first_down + down) : record->chunks_down;
    const unsigned long long end_over =
        ((first_over + across) < record->chunks_across) ? (first_over + across) : record->chunks_across;
    const unsigned long long per_page = record->chunks_across * record->chunks_down;
    const unsigned long long element_bytes = record->element_bytes;
    *value =
        &record->values[((first_page * per_page) + (first_down * record->chunks_across) + first_over) * element_bytes];
    unsigned int constant = 1u;
    for (unsigned long long page = first_page; constant && (page < end_page); page += 1ULL)
    {
        for (unsigned long long line = first_down; constant && (line < end_down); line += 1ULL)
        {
            for (unsigned long long over = first_over; constant && (over < end_over); over += 1ULL)
            {
                const unsigned long long chunk = (page * per_page) + (line * record->chunks_across) + over;
                const unsigned char *const element = &record->values[chunk * element_bytes];
                constant = (record->kinds[chunk] == TIFF_GRID_CONSTANT) &&
                           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = element, .other = *value,
                                       .bytes = (embed_word)element_bytes) == 0);
            }
        }
    }
    return constant;
}

// The grid a budget of `side` squared samples a page gives the chunks of `first`. A tile takes as many chunks across
// as the side holds, one at the least. It takes as many rows of chunks as the rest of the square holds. `*down`
// and `*across` take the tile's chunks, 0 where not one row of chunks fits
static void tiff_grid_fitted(unsigned long long chunk_width, unsigned long long chunk_height,
                             unsigned long long chunks_across, unsigned long long chunks_down, unsigned long long side,
                             unsigned long long *down, unsigned long long *across)
{
    const unsigned long long room = side * side;
    const unsigned long long fit = side / chunk_width;
    *across = (fit == 0ULL) ? 1ULL : ((fit < chunks_across) ? fit : chunks_across);
    const unsigned long long row_samples = *across * chunk_width;
    // a row of chunks over the room is no tile at all, and the division below stays within it
    const unsigned long long chunk_rows =
        (row_samples <= (room / chunk_height)) ? (room / (row_samples * chunk_height)) : 0ULL;
    *down = (chunk_rows < chunks_down) ? chunk_rows : chunks_down;
}

// One chunk of a batch that a worker decodes: its place, room for its samples, and what the decode gave. A Deflate
// chunk of the side pass also gives its zlib settings, where `known` is 1
typedef struct
{
    TiffTileChunk place;
    unsigned char *chunk;
    unsigned long long produced;
    DeflateZlibRecipe recipe;
    unsigned char decoded;
    unsigned char known;
} TiffDecodeJob;

// A batch of a page's chunks, which the workers decode at once from their streams. The main thread fetches each
// stream into `packed` first, and `packed_at` gives where each starts. Where `search` is 1, each job searches its
// zlib settings from `hint` before it turns its samples. Where `out` is not EMBED_NULL, each job puts its rows into the
// tile there, page `plane` of `tile_rows` by `tile_columns`
typedef struct
{
    const TiffFile *file;
    const TiffPage *page;
    EngineBytesDecode decoder;
    const unsigned char *packed;
    unsigned long long packed_at[TIFF_BATCH_CHUNKS + 1u];
    unsigned long long capacity;
    unsigned int search;
    DeflateZlibRecipe hint;
    unsigned char *out;
    unsigned long long plane;
    unsigned long long tile_rows;
    unsigned long long tile_columns;
    TiffDecodeJob jobs[TIFF_BATCH_CHUNKS];
} TiffDecodeBatch;

// The decode of one job, on a worker. It writes only its own job and its own rows of the tile. A job whose stream
// does not decode to its rows keeps 0 in `decoded`, and the main thread then decodes it again on its own
static int tiff_chunk_decoded(void *context, unsigned long long item)
{
    // Explicit cast takes the pointer that the batch gave as the batch
    TiffDecodeBatch *const batch = (TiffDecodeBatch *)context;
    TiffDecodeJob *const job = &batch->jobs[item];
    const TiffPage *const page = batch->page;
    const unsigned long long element_bytes = page->element_bytes;
    const unsigned long long at = batch->packed_at[item];
    const unsigned long long bytes = batch->packed_at[item + 1u] - at;
    const EngineBytesRequest request = {&batch->packed[at], bytes, job->chunk, batch->capacity};
    const long long produced = batch->decoder(&request);
    job->decoded = (unsigned char)((produced >= 0LL) && ((unsigned long long)produced >=
                                                         (job->place.rows * page->chunk_width * element_bytes)));
    job->produced = (job->decoded != 0u) ? (unsigned long long)produced : 0ULL;
    job->known = (unsigned char)((job->decoded != 0u) && (batch->search != 0u) &&
                                 tiff_deflate_searched(page, job->chunk, job->produced, &batch->packed[at], bytes,
                                                       &batch->hint, &job->recipe));
    if (job->decoded == 0u)
    {
        return 1;
    }
    tiff_chunk_turned(batch->file, page, job->chunk, job->place.rows);
    for (unsigned long long line = 0ULL; (batch->out != EMBED_NULL) && (line < job->place.rows); line += 1ULL)
    {
        const unsigned long long place =
            (((batch->plane * batch->tile_rows) + job->place.tile_row + line) * batch->tile_columns) +
            job->place.tile_column;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &batch->out[place * element_bytes],
                   .src = &job->chunk[line * page->chunk_width * element_bytes],
                   .bytes = (embed_word)(job->place.columns * element_bytes));
    }
    return 1;
}

// Room for the samples of `*count` jobs and their streams, fetched, in one temporary cell that the caller gives
// back. The caller sets each job's place first. A count the pool refuses goes down by half. The answer is the
// cell, or EMBED_NULL where not one job fits
static unsigned char *tiff_batch_taken(TiffFile *file, const unsigned long long *offsets,
                                       const unsigned long long *counts, TiffDecodeBatch *batch,
                                       unsigned long long *count)
{
    unsigned char *cell = EMBED_NULL;
    while ((cell == EMBED_NULL) && (*count != 0ULL))
    {
        batch->packed_at[0] = 0ULL;
        for (unsigned long long item = 0ULL; item < *count; item += 1ULL)
        {
            batch->packed_at[item + 1u] = batch->packed_at[item] + counts[batch->jobs[item].place.index];
        }
        cell = (unsigned char *)platform_cell_taken(
            (embed_word)((*count * batch->capacity) + batch->packed_at[*count]) + 1u, platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        *count = (cell != EMBED_NULL) ? *count : (*count / 2ULL);
    }
    unsigned char *const packed = (cell != EMBED_NULL) ? &cell[*count * batch->capacity] : EMBED_NULL;
    for (unsigned long long item = 0ULL; (cell != EMBED_NULL) && (item < *count); item += 1ULL)
    {
        TiffDecodeJob *const job = &batch->jobs[item];
        job->chunk = &cell[item * batch->capacity];
        job->decoded = 0u;
        job->known = 0u;
        (void)tiff_fetch(file, offsets[job->place.index], counts[job->place.index], &packed[batch->packed_at[item]]);
    }
    batch->packed = packed;
    return cell;
}

// The batch of a page set to decode: its page, its decoder and the room each chunk takes. The answer is 1 where the
// page's chunks decode on the workers: streams of LZW, PackBits, zstd or Deflate, with a decoder and a runner
static unsigned int tiff_batch_begun(const TiffFile *file, const TiffPage *page, EngineEach each,
                                     TiffDecodeBatch *batch)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = batch, .bytes = EMBED_SIZEOF(*batch), .val = 0);
    batch->file = file;
    batch->page = page;
    batch->capacity = page->chunk_width * page->chunk_height * page->element_bytes;
    const unsigned int streamed = (page->compression != 1ULL) && (page->compression != 7ULL);
    batch->decoder = streamed ? tiff_chunk_decoder(file, page->compression) : EMBED_NULL;
    return (each != EMBED_NULL) && (batch->decoder != EMBED_NULL) && (batch->capacity != 0ULL);
}

// the chunks of one batch at max: the processors, within the jobs that a batch holds
static unsigned long long tiff_batch_most(void)
{
    const unsigned int processors = platform_processors();
    return (processors < TIFF_BATCH_CHUNKS) ? processors : TIFF_BATCH_CHUNKS;
}

// One chunk of the scan, in the page's order: its samples from its job, or decoded here where it has none. Its part
// goes to the scratch, and its kind and first element to `kinds` and `values`. 0 where the record ends
static int tiff_chunk_scanned(TiffFile *file, TiffShardState *read, const TiffPage *page, unsigned long long plane,
                              const unsigned long long *offsets, const unsigned long long *counts,
                              const TiffDecodeJob *job, unsigned long long index, unsigned char *kinds,
                              unsigned char *values)
{
    const unsigned long long element_bytes = page->element_bytes;
    const unsigned long long per_page = page->chunks_across * page->chunks_down;
    unsigned long long rows = 0ULL;
    unsigned long long columns = 0ULL;
    tiff_chunk_inside(page, index, &rows, &columns);
    // A Deflate chunk whose settings the worker did not find decodes here. Its record then searches the stream that
    // the decode fetched, and gives the file's reason
    const unsigned int deflated = (page->compression == 8ULL) || (page->compression == 32946ULL);
    const unsigned int done = (job != EMBED_NULL) && (job->decoded != 0u) && (!deflated || (job->known != 0u));
    if (done && tiff_reserve(file, &read->scratch.chunk, &read->scratch.chunk_capacity,
                             page->chunk_width * page->chunk_height * element_bytes))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = read->scratch.chunk, .src = job->chunk,
                   .bytes = (embed_word)job->produced);
        read->scratch.chunk_bytes = job->produced;
    }
    if ((file->reason != EMBED_NULL) ||
        (!done && !tiff_chunk_decode(file, page, &read->scratch, offsets[index], counts[index], rows)))
    {
        return 0;
    }
    tiff_derived_chunk(read->scratch.derived, page, read->scratch.chunk, index, rows, columns);
    // Each search after the first tries the first chunk's settings first. A chunk that a worker searched takes its
    // settings
    read->scratch.recipe_known = done && (job->known != 0u);
    if (read->scratch.recipe_known != 0u)
    {
        read->scratch.deflate_recipe = job->recipe;
    }
    else if (read->hinted != 0u)
    {
        read->scratch.deflate_recipe = read->hint;
    }
    // a Deflate chunk that zlib did not write ends the record, and with it the grid
    const int recorded = tiff_chunk_record(file, page, &read->scratch, offsets[index], counts[index], rows, columns);
    read->scratch.recipe_known = 0u;
    if (!recorded || (read->scratch.record == 0u))
    {
        return 0;
    }
    if (deflated && (read->hinted == 0u))
    {
        read->hint = read->scratch.deflate_recipe;
        read->hinted = 1u;
    }
    const unsigned long long chunk = (plane * per_page) + index;
    unsigned char *const value = &values[chunk * element_bytes];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value, .src = read->scratch.chunk, .bytes = (embed_word)element_bytes);
    // a row holds one value where its first element is the value and each element after it equals the one before
    const embed_word row_bytes = (embed_word)(columns * element_bytes);
    unsigned int constant = 1u;
    for (unsigned long long line = 0ULL; constant && (line < rows); line += 1ULL)
    {
        const unsigned char *const source = &read->scratch.chunk[line * page->chunk_width * element_bytes];
        constant = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = source, .other = value,
                               .bytes = (embed_word)element_bytes) == 0) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = source + element_bytes, .other = source,
                               .bytes = row_bytes - (embed_word)element_bytes) == 0);
    }
    kinds[chunk] = (unsigned char)(constant ? TIFF_GRID_CONSTANT : TIFF_GRID_CRYSTAL);
    return 1;
}

// The chunks of the page of `plane` in the page's order. The workers decode them a batch at a time where the read
// has them, and a Deflate batch searches its zlib settings too. The first Deflate chunk of the scan goes alone, since
// each later search tries its settings first. The scan then takes each chunk in turn (tiff_chunk_scanned)
static int tiff_plane_scanned(TiffFile *file, TiffShardState *read, unsigned long long plane, unsigned char *kinds,
                              unsigned char *values)
{
    TiffPage page;
    unsigned long long *offsets = EMBED_NULL;
    unsigned long long *counts = EMBED_NULL;
    tiff_plane_opened(file, read, plane, &page, &offsets, &counts);
    const unsigned long long per_page = page.chunks_across * page.chunks_down;
    const unsigned int deflated = (page.compression == 8ULL) || (page.compression == 32946ULL);
    TiffDecodeBatch batch;
    const unsigned int batched = (file->reason == EMBED_NULL) && tiff_batch_begun(file, &page, read->each, &batch);
    const unsigned long long most = tiff_batch_most();
    unsigned int going = 1u;
    for (unsigned long long index = 0ULL; going && (file->reason == EMBED_NULL) && (index < per_page);)
    {
        unsigned long long count = (deflated && (read->hinted == 0u)) ? 1ULL : (per_page - index);
        count = batched ? ((count < most) ? count : most) : 0ULL;
        for (unsigned long long item = 0ULL; item < count; item += 1ULL)
        {
            tiff_chunk_inside(&page, index + item, &batch.jobs[item].place.rows, &batch.jobs[item].place.columns);
            batch.jobs[item].place.index = index + item;
        }
        unsigned char *const cell =
            (count != 0ULL) ? tiff_batch_taken(file, offsets, counts, &batch, &count) : EMBED_NULL;
        if ((cell != EMBED_NULL) && (file->reason == EMBED_NULL))
        {
            batch.search = deflated;
            batch.hint = read->hint;
            (void)read->each(count, tiff_chunk_decoded, &batch);
        }
        count = (cell != EMBED_NULL) ? count : 1ULL;
        for (unsigned long long item = 0ULL; going && (file->reason == EMBED_NULL) && (item < count); item += 1ULL)
        {
            going = (unsigned int)tiff_chunk_scanned(file, read, &page, plane, offsets, counts,
                                                     (cell != EMBED_NULL) ? &batch.jobs[item] : EMBED_NULL,
                                                     index + item, kinds, values);
        }
        platform_cell_released(cell, platform_place_g_program_owner);
        index += count;
    }
    platform_cell_released(offsets, platform_place_g_program_owner);
    platform_cell_released(counts, platform_place_g_program_owner);
    return file->reason == EMBED_NULL;
}

// the bridge's cells let go: the parse, the scratch, the holes, the chunk it writes, its pieces and its tables
static void tiff_state_released(TiffShardState *state)
{
    if (state == EMBED_NULL)
    {
        return;
    }
    platform_array_ended(&state->chain.offsets);
    tiff_scratch_release(&state->scratch);
    platform_cell_released(state->holes, platform_place_g_program_owner);
    platform_cell_released(state->out, platform_place_g_program_owner);
    platform_cell_released(state->pieces, platform_place_g_program_owner);
    platform_cell_released(state->part_at, platform_place_g_program_owner);
    platform_cell_released(state->tile_kinds, platform_place_g_program_owner);
    platform_cell_released(state->tile_values, platform_place_g_program_owner);
    tiff_derived_release(&state->derived);
    platform_cell_released(state, platform_place_g_program_owner);
}

long tiff_shard_side(const TiffShardRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL) || (request->gridded == EMBED_NULL))
    {
        return -1L;
    }
    EngineError *const error = request->error;
    *request->gridded = 0;
    if (!TIFF_CHECK((request->path != EMBED_NULL) && (request->tools != EMBED_NULL), request, error,
                    ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    // the read's cells share the bridge's record, which the walks of a page take
    TiffShardState read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
    TiffFile *const file = &read.file;
    unsigned int alike = 0u;
    tiff_open(file, request->path, EMBED_NULL, request->tools);
    read.each = request->tools->each;
    tiff_shard_pages(file, &read.first, &read.chain, &read.layout, &alike);
    // Only chunks the bridge writes again take a grid, and only where every page cuts them alike. One tile must also
    // hold less than the whole array. A stack of pages along one axis can fail to fit one row of chunks of every page.
    // Its grid then has tiles of groups of pages.
    const TiffPage *const first = &read.first;
    const unsigned int bridged = tiff_compression_bridged(first->compression);
    unsigned long long down = 0ULL;
    unsigned long long across = 0ULL;
    const unsigned int chunked = (file->reason == EMBED_NULL) && bridged && alike && (first->chunk_width != 0ULL) &&
                                 (first->chunk_height != 0ULL);
    if (chunked)
    {
        tiff_grid_fitted(first->chunk_width, first->chunk_height, first->chunks_across, first->chunks_down,
                         request->side, &down, &across);
    }
    const unsigned int paged =
        chunked && (down == 0ULL) && (read.layout.leading == 1u) && (tiff_planes_count(&read.layout) > 1ULL);
    const unsigned int fitted =
        paged || ((down != 0ULL) && ((down < first->chunks_down) || (across < first->chunks_across)));
    const unsigned long long head_bytes = paged ? TIFF_GRID_PAGED_HEAD : TIFF_GRID_HEAD;
    *request->gridded = (int)fitted;
    unsigned char *record = EMBED_NULL;
    if (fitted && (request->side_bytes != EMBED_NULL))
    {
        const unsigned long long planes = tiff_planes_count(&read.layout);
        const unsigned long long chunks = planes * first->chunks_across * first->chunks_down;
        const unsigned long long element_bytes = first->element_bytes;
        const unsigned long long record_bytes = head_bytes + (chunks * (1ULL + element_bytes));
        record = (unsigned char *)platform_cell_cleared((embed_word)record_bytes + 1u, 1u,
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        if (record == EMBED_NULL)
        {
            tiff_fail(file, "out of memory");
        }
        // The scan decodes each chunk once, in the file's own order, and keeps its part, its kind and first element.
        // The overviews of a one-page array derive from it, and the scan builds the first one (tiff_derived.c)
        read.scratch.record = 1u;
        read.scratch.derived = &read.derived;
        if ((request->derive != 0u) && (planes == 1ULL))
        {
            tiff_derived_begun(file, first, file->first_ifd, &read.derived);
        }
        for (unsigned long long plane = 0ULL;
             (file->reason == EMBED_NULL) && (read.scratch.record != 0u) && (plane < planes); plane += 1ULL)
        {
            tiff_plane_scanned(file, &read, plane, record + head_bytes, record + head_bytes + chunks);
        }
        if ((file->reason == EMBED_NULL) && (read.scratch.record != 0u))
        {
            tiff_derived_record(file, &read.scratch, &read.derived);
        }
        // A file with no bridge takes no grid, and the whole read then reads it as one crystal, as a file of
        // another compression
        if (read.scratch.record == 0u)
        {
            *request->gridded = 0;
        }
        else if (file->reason == EMBED_NULL)
        {
            // the tile's sides stay 0 until tiff_grid_cut
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 16u,
                             .val = planes * first->height * first->width * element_bytes, .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 24u, .val = first->chunk_width,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 32u, .val = first->chunk_height,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 40u, .val = first->chunks_across,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 48u, .val = first->chunks_down,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 56u, .val = planes,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 64u,
                             .val = (read.derived.count != 0u) ? read.derived.working : 0ULL, .width = MMGR_ENDIAN_64);
            // the pages of a tile stay 0 until tiff_grid_cut, and the stored word names the head of a paged grid
            if (tiff_side_fill(file, &read.scratch, tiff_leaf_name(request->path), record, record_bytes,
                               request->side_bytes) &&
                paged)
            {
                request->side_bytes->pixel_stored[0] |= TIFF_STORED_PAGED;
            }
        }
        // chunks that share bytes leave no side bytes, and a grid without its bridge is no grid
        if ((file->reason == EMBED_NULL) && (read.scratch.record != 0u) && (request->side_bytes->leaves != 1ULL))
        {
            tiff_fail(file, "the file's chunks share bytes, and its grid has no bridge");
        }
    }
    platform_cell_released(record, platform_place_g_program_owner);
    platform_array_ended(&read.chain.offsets);
    tiff_derived_release(&read.derived);
    tiff_scratch_release(&read.scratch);
    if (file->reason != EMBED_NULL)
    {
        *request->gridded = 0;
        tiff_report(file);
    }
    return TIFF_CHECK(file->reason == EMBED_NULL, request->path, error, ENGINE_ERROR_REQUEST) ? 0L : -1L;
}

// The pages of a tile of a paged grid, and its chunks down and across, under `page_room` samples. Where whole pages
// fit, a tile takes as many as fit, each whole. Else a tile takes one page, cut to the largest square of a power of two
// within the room. The pages are 0 where not one row of chunks fits
static unsigned long long tiff_grid_paged(const TiffRecord *record, unsigned long long page_room,
                                          unsigned long long *down, unsigned long long *across)
{
    const unsigned long long page_samples = record->array_bytes / (record->pages * record->element_bytes);
    if ((page_samples != 0ULL) && (page_samples <= page_room))
    {
        const unsigned long long fit = page_room / page_samples;
        *down = record->chunks_down;
        *across = record->chunks_across;
        return (fit < record->pages) ? fit : record->pages;
    }
    unsigned long long square = 1ULL;
    while ((square * 2ULL) <= (page_room / (square * 2ULL)))
    {
        square *= 2ULL;
    }
    tiff_grid_fitted(record->chunk_width, record->chunk_height, record->chunks_across, record->chunks_down, square,
                     down, across);
    return (*down != 0ULL) ? 1ULL : 0ULL;
}

long tiff_grid_cut(const EngineSideBytes *side, unsigned long long tile_side, unsigned long long page_room,
                   EngineError *error)
{
    TiffRecord record;
    if ((error == EMBED_NULL) || !TIFF_CHECK(tiff_record_read(side, 0ULL, &record), side, error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    unsigned long long down = 0ULL;
    unsigned long long across = 0ULL;
    tiff_grid_fitted(record.chunk_width, record.chunk_height, record.chunks_across, record.chunks_down, tile_side,
                     &down, &across);
    const unsigned int paged = record.head_bytes == TIFF_GRID_PAGED_HEAD;
    // a tile of a paged grid holds every page where a row of chunks of each fits
    const unsigned long long pages =
        (down != 0ULL) ? record.pages : (paged ? tiff_grid_paged(&record, page_room, &down, &across) : 0ULL);
    if (!TIFF_CHECK(pages != 0ULL, side, error, ENGINE_ERROR_RESOURCE))
    {
        return -1L;
    }
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record.head, .val = down * record.chunk_height,
                     .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record.head + 8u, .val = across * record.chunk_width,
                     .width = MMGR_ENDIAN_64);
    if (paged)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record.head + 72u, .val = pages,
                         .width = MMGR_ENDIAN_64);
    }
    return 0L;
}

unsigned long long tiff_leaf_crystals(const EngineSideBytes *side, unsigned long long leaf)
{
    TiffRecord record;
    unsigned long long tiles_t = 0ULL;
    unsigned long long tiles_y = 0ULL;
    unsigned long long tiles_x = 0ULL;
    if (tiff_record_read(side, leaf, &record))
    {
        tiff_record_tiles(&record, &tiles_t, &tiles_y, &tiles_x);
    }
    unsigned long long crystals = 0ULL;
    for (unsigned long long tile = 0ULL; tile < (tiles_t * tiles_y * tiles_x); tile += 1ULL)
    {
        const unsigned char *value = EMBED_NULL;
        crystals += tiff_record_constant(&record, tiles_y, tiles_x, tile, &value) ? 0ULL : 1ULL;
    }
    return crystals;
}

unsigned long long tiff_grid_working(const EngineSideBytes *side, unsigned long long leaf)
{
    TiffRecord record;
    return tiff_record_read(side, leaf, &record) ? record.working : 0ULL;
}

void tiff_grid_tile_extent(const TiffGrid *grid, unsigned long long tile, EngineArrayExtent *extent,
                           unsigned long long *bytes)
{
    unsigned long long plane = 0ULL;
    unsigned long long planes = 0ULL;
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    unsigned long long rows = 0ULL;
    unsigned long long columns = 0ULL;
    tiff_tile_place(grid, tile, &plane, &planes, &row, &column, &rows, &columns);
    *extent = grid->extent;
    // a grid of groups of pages has one axis above y, and the tile holds its own pages of it
    if (grid->side_t < grid->outer)
    {
        extent->sizes[0] = planes;
    }
    extent->sizes[extent->rank - 2u] = rows;
    extent->sizes[extent->rank - 1u] = columns;
    *bytes = planes * rows * columns * grid->extent.element_bytes;
}

long tiff_grid_tile_read(const TiffGrid *grid, const char *path, const EngineIngestTools *tools,
                         unsigned long long tile, unsigned char *out, EngineError *error)
{
    if ((error == EMBED_NULL) || !TIFF_CHECK((grid != EMBED_NULL) && (path != EMBED_NULL) && (tools != EMBED_NULL) &&
                                                 (out != EMBED_NULL) && (tile < tiff_grid_tiles(grid)),
                                             grid, error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    TiffShardState read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
    TiffFile *const file = &read.file;
    unsigned int alike = 0u;
    tiff_open(file, path, EMBED_NULL, tools);
    tiff_shard_pages(file, &read.first, &read.chain, &read.layout, &alike);
    TiffGrid parsed;
    if ((file->reason == EMBED_NULL) &&
        (!alike || !tiff_grid_shape(&read.first, &read.layout, grid->side_y, grid->side_x, grid->side_t, &parsed) ||
         (parsed.outer != grid->outer) || (parsed.rows != grid->rows) || (parsed.columns != grid->columns) ||
         (parsed.extent.element_bytes != grid->extent.element_bytes)))
    {
        tiff_fail(file, "the file is not the one its grid was cut from");
    }
    unsigned long long first_plane = 0ULL;
    unsigned long long planes = 0ULL;
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    unsigned long long rows = 0ULL;
    unsigned long long columns = 0ULL;
    tiff_tile_place(grid, tile, &first_plane, &planes, &row, &column, &rows, &columns);
    const unsigned long long element_bytes = grid->extent.element_bytes;
    // `plane` counts the tile's own pages, and the file's page is `first_plane` past it
    for (unsigned long long plane = 0ULL; (file->reason == EMBED_NULL) && (plane < planes); plane += 1ULL)
    {
        TiffPage page;
        unsigned long long *offsets = EMBED_NULL;
        unsigned long long *counts = EMBED_NULL;
        tiff_plane_opened(file, &read, first_plane + plane, &page, &offsets, &counts);
        const unsigned long long chunks = (file->reason == EMBED_NULL) ? tiff_tile_chunks(&page, rows, columns) : 0ULL;
        // the workers decode the tile's chunks a batch at a time into their rows, where the tools give a runner
        TiffDecodeBatch batch;
        const unsigned int batched = (file->reason == EMBED_NULL) && tiff_batch_begun(file, &page, tools->each, &batch);
        batch.out = out;
        batch.plane = plane;
        batch.tile_rows = rows;
        batch.tile_columns = columns;
        const unsigned long long most = tiff_batch_most();
        for (unsigned long long at = 0ULL; (file->reason == EMBED_NULL) && (at < chunks);)
        {
            unsigned long long count = batched ? (((chunks - at) < most) ? (chunks - at) : most) : 0ULL;
            for (unsigned long long item = 0ULL; item < count; item += 1ULL)
            {
                tiff_tile_chunk(&page, row, column, columns, at + item, &batch.jobs[item].place);
            }
            unsigned char *const cell =
                (count != 0ULL) ? tiff_batch_taken(file, offsets, counts, &batch, &count) : EMBED_NULL;
            if ((cell != EMBED_NULL) && (file->reason == EMBED_NULL))
            {
                (void)tools->each(count, tiff_chunk_decoded, &batch);
            }
            count = (cell != EMBED_NULL) ? count : 1ULL;
            // a chunk with no job, or whose job did not decode, decodes here and gives the file's reason
            for (unsigned long long item = 0ULL; (file->reason == EMBED_NULL) && (item < count); item += 1ULL)
            {
                TiffTileChunk chunk;
                tiff_tile_chunk(&page, row, column, columns, at + item, &chunk);
                if (((cell != EMBED_NULL) && (batch.jobs[item].decoded != 0u)) ||
                    !tiff_chunk_decode(file, &page, &read.scratch, offsets[chunk.index], counts[chunk.index],
                                       chunk.rows))
                {
                    continue;
                }
                for (unsigned long long line = 0ULL; line < chunk.rows; line += 1ULL)
                {
                    const unsigned long long place =
                        (((plane * rows) + chunk.tile_row + line) * columns) + chunk.tile_column;
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[place * element_bytes],
                               .src = &read.scratch.chunk[line * page.chunk_width * element_bytes],
                               .bytes = (embed_word)(chunk.columns * element_bytes));
                }
            }
            platform_cell_released(cell, platform_place_g_program_owner);
            at += count;
        }
        platform_cell_released(offsets, platform_place_g_program_owner);
        platform_cell_released(counts, platform_place_g_program_owner);
    }
    platform_array_ended(&read.chain.offsets);
    tiff_scratch_release(&read.scratch);
    if (file->reason != EMBED_NULL)
    {
        tiff_report(file);
    }
    return TIFF_CHECK(file->reason == EMBED_NULL, path, error, ENGINE_ERROR_REQUEST) ? 0L : -1L;
}

// Each chunk's part found by a walk of the parts in the record's order, page after page, its place into `part_at`
static int tiff_parts_found(TiffShardState *state, unsigned long long planes)
{
    TiffFile *const file = &state->file;
    const TiffPage *const first = &state->first;
    const unsigned long long per_page = first->chunks_across * first->chunks_down;
    unsigned long long at = state->scratch.parts_in_at;
    for (unsigned long long chunk = 0ULL; (file->reason == EMBED_NULL) && (chunk < (planes * per_page)); chunk += 1ULL)
    {
        unsigned long long rows = 0ULL;
        unsigned long long columns = 0ULL;
        tiff_chunk_inside(first, chunk % per_page, &rows, &columns);
        state->part_at[chunk] = at;
        tiff_part_skipped(file, first, state->scratch.parts_in, state->scratch.parts_in_bytes, &at, rows, columns);
    }
    // the derived pages' parts follow, which the end takes in their order
    state->derived_parts_at = at;
    return file->reason == EMBED_NULL;
}

// The grid of the writer from the record: its shape checked against the pages, and each tile's kind and first element
static int tiff_writer_grid(TiffShardWriter *writer, const TiffRecord *record)
{
    TiffShardState *const state = writer->state;
    TiffFile *const file = &state->file;
    TiffGrid *const grid = &writer->grid;
    const TiffPage *const first = &state->first;
    const unsigned int shaped =
        tiff_grid_shape(first, &state->layout, record->side_y, record->side_x, record->side_t, grid);
    unsigned long long tiles_t = 0ULL;
    unsigned long long tiles_y = 0ULL;
    unsigned long long tiles_x = 0ULL;
    tiff_record_tiles(record, &tiles_t, &tiles_y, &tiles_x);
    if (!shaped || (tiles_t != grid->tiles_t) || (tiles_y != grid->tiles_y) || (tiles_x != grid->tiles_x) ||
        (record->pages != grid->outer) || (record->chunk_width != first->chunk_width) ||
        (record->chunk_height != first->chunk_height) || (record->chunks_across != first->chunks_across) ||
        (record->chunks_down != first->chunks_down) || (record->element_bytes != first->element_bytes) ||
        (record->array_bytes != (grid->outer * grid->rows * grid->columns * record->element_bytes)))
    {
        return tiff_fail(file, "the grid's record does not match the file's pages");
    }
    const unsigned long long tiles = tiles_t * tiles_y * tiles_x;
    // The ingest gives the state back before its call returns. It outlasts this call, and so it is on the persistent
    // tier
    state->tile_kinds = (unsigned char *)platform_cell_cleared(
        (embed_word)tiles + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    state->tile_values = (unsigned char *)platform_cell_cleared(
        (embed_word)(tiles * record->element_bytes) + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if ((state->tile_kinds == EMBED_NULL) || (state->tile_values == EMBED_NULL))
    {
        return tiff_fail(file, "out of memory");
    }
    for (unsigned long long tile = 0ULL; tile < tiles; tile += 1ULL)
    {
        const unsigned char *value = EMBED_NULL;
        const unsigned int constant = tiff_record_constant(record, tiles_y, tiles_x, tile, &value);
        state->tile_kinds[tile] = (unsigned char)(constant ? TIFF_GRID_CONSTANT : TIFF_GRID_CRYSTAL);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &state->tile_values[tile * record->element_bytes], .src = value,
                   .bytes = (embed_word)record->element_bytes);
    }
    grid->kinds = state->tile_kinds;
    grid->values = state->tile_values;
    return file->reason == EMBED_NULL;
}

long tiff_shard_begun(TiffShardWriter *writer, const EngineSideBytes *side, TiffShardSink sink, void *context,
                      EngineEach each, EngineError *error)
{
    if ((writer == EMBED_NULL) || (error == EMBED_NULL))
    {
        return -1L;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer, .bytes = EMBED_SIZEOF(*writer), .val = 0);
    TiffRecord record;
    const unsigned int read = (side != EMBED_NULL) && (side->leaves == 1ULL) && tiff_record_read(side, 0ULL, &record);
    // The ingest begins and ends the writer within its call. It outlasts this call, and so it is on the persistent tier
    TiffShardState *const state =
        read ? (TiffShardState *)platform_cell_cleared(1u, EMBED_SIZEOF(TiffShardState), platform_place_g_program_owner,
                                                       PLATFORM_TIER_PERSISTENT)
             : EMBED_NULL;
    if (!TIFF_CHECK(state != EMBED_NULL, side, error, read ? ENGINE_ERROR_RESOURCE : ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    writer->state = state;
    const unsigned long long record_bytes = side->pixel_stored[0] & ~TIFF_STORED_FLAGS;
    const unsigned char *const bytes = side->bytes + side->byte_start[0];
    const unsigned long long whole = side->member_bytes[0];
    const unsigned long long length = side->byte_start[1] - side->byte_start[0];
    TiffFile laid;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &laid, .bytes = EMBED_SIZEOF(laid), .val = 0);
    unsigned long long at = record_bytes;
    tiff_holes_read(&laid, bytes, length, whole, &at, &state->holes, &state->hole_count, &state->held);
    const unsigned long long kept_bytes = whole - state->held;
    if ((laid.reason == EMBED_NULL) && (kept_bytes > (length - at)))
    {
        tiff_fail(&laid, "the side bytes hold fewer bytes than the file less its chunks");
    }
    TiffFile *const file = &state->file;
    unsigned int alike = 0u;
    if (laid.reason == EMBED_NULL)
    {
        state->kept = bytes + at;
        tiff_open_kept(file, state->kept, state->holes, state->hole_count, state->held, whole);
        tiff_shard_pages(file, &state->first, &state->chain, &state->layout, &alike);
        if ((file->reason == EMBED_NULL) && !alike)
        {
            tiff_fail(file, "the pages differ in their chunks");
        }
        tiff_writer_grid(writer, &record);
        // A piece for each hole, which the tiles and then the derived pages write in turn, and each array chunk's part
        const unsigned long long chunks = record.chunks;
        state->pieces = (TiffPiece *)platform_cell_cleared((embed_word)state->hole_count + 1u, EMBED_SIZEOF(TiffPiece),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        state->part_at =
            (unsigned long long *)platform_cell_cleared((embed_word)chunks + 1u, EMBED_SIZEOF(unsigned long long),
                                                        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        if ((file->reason == EMBED_NULL) && ((state->pieces == EMBED_NULL) || (state->part_at == EMBED_NULL)))
        {
            tiff_fail(file, "out of memory");
        }
        // The samples of a chunk and its stream last across the tiles, on the persistent tier. Each hole is a chunk of
        // the file, and so the largest hole bounds each stream. The two cells thus never grow
        unsigned long long stream_bytes = 0ULL;
        for (unsigned long long hole = 0ULL; hole < state->hole_count; hole += 1ULL)
        {
            stream_bytes = (state->holes[hole].bytes > stream_bytes) ? state->holes[hole].bytes : stream_bytes;
        }
        const unsigned long long chunk_bytes =
            state->first.chunk_width * state->first.chunk_height * state->first.element_bytes;
        if (file->reason == EMBED_NULL)
        {
            state->scratch.chunk = (unsigned char *)platform_cell_taken(chunk_bytes, platform_place_g_program_owner,
                                                                        PLATFORM_TIER_PERSISTENT);
            state->scratch.chunk_capacity = (state->scratch.chunk != EMBED_NULL) ? chunk_bytes : 0ULL;
            state->out = (unsigned char *)platform_cell_taken(stream_bytes + 1ULL, platform_place_g_program_owner,
                                                              PLATFORM_TIER_PERSISTENT);
            state->out_capacity = (state->out != EMBED_NULL) ? (stream_bytes + 1ULL) : 0ULL;
            if ((state->scratch.chunk == EMBED_NULL) || (state->out == EMBED_NULL))
            {
                tiff_fail(file, "out of memory");
            }
        }
        state->piece_capacity = state->hole_count;
        state->scratch.write = 1u;
        state->scratch.parts_in = bytes;
        state->scratch.parts_in_at = at + kept_bytes;
        state->scratch.parts_in_bytes = length;
        // the head of the derived pages leads the parts where the stored word names it, and the tiles build the first
        // derived level
        if ((side->pixel_stored[0] & TIFF_STORED_DERIVED) != 0ULL)
        {
            tiff_derived_head_read(file, bytes, length, &state->scratch.parts_in_at, &state->first, file->first_ifd,
                                   &state->derived);
        }
        if ((file->reason == EMBED_NULL) && (state->derived.count != 0u) && (record.pages != 1ULL))
        {
            tiff_fail(file, "the side bytes derive pages from an array of more than one page");
        }
        state->scratch.derived = &state->derived;
        if (file->reason == EMBED_NULL)
        {
            tiff_parts_found(state, record.pages);
        }
        laid.reason = file->reason;
    }
    if (laid.reason != EMBED_NULL)
    {
        tiff_report(&laid);
        tiff_shard_released(writer);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = writer, .bytes = EMBED_SIZEOF(*writer), .val = 0);
        return TIFF_CHECK(0, side, error, ENGINE_ERROR_LOGIC) ? 0L : -1L;
    }
    writer->side = side;
    writer->sink = sink;
    state->each = each;
    writer->context = context;
    return 0L;
}

// A tile's walk of one page. It holds the page's table of chunks, the tile's elements or its one value, and the
// tile's place. `plane` is the file's page, and `tile_plane` the same page among the tile's own
typedef struct
{
    const TiffPage *page;
    const unsigned long long *offsets;
    const unsigned long long *counts;
    const unsigned char *elements;
    const unsigned char *value;
    unsigned long long plane;
    unsigned long long row;
    unsigned long long column;
    unsigned long long rows;
    unsigned long long columns;
    unsigned long long tile_plane;
} TiffTileWalk;

// The chunk's image samples into `target`, row by row: the tile's elements, or its one value
static void tiff_chunk_filled(const TiffTileWalk *walk, const TiffTileChunk *chunk, unsigned char *target)
{
    const unsigned long long element_bytes = walk->page->element_bytes;
    for (unsigned long long line = 0ULL; line < chunk->rows; line += 1ULL)
    {
        unsigned char *const row = &target[line * walk->page->chunk_width * element_bytes];
        if (walk->elements != EMBED_NULL)
        {
            const unsigned long long place =
                (((walk->tile_plane * walk->rows) + chunk->tile_row + line) * walk->columns) + chunk->tile_column;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = row, .src = &walk->elements[place * element_bytes],
                       .bytes = (embed_word)(chunk->columns * element_bytes));
            continue;
        }
        for (unsigned long long sample = 0ULL; sample < chunk->columns; sample += 1ULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &row[sample * element_bytes], .src = walk->value,
                       .bytes = (embed_word)element_bytes);
        }
    }
}

// The chunk that the bridge wrote, its `bytes` at `out` with their CRC-32, kept as a piece and given to the sink
static int tiff_piece_put(TiffShardWriter *writer, unsigned long long offset, const unsigned char *out,
                          unsigned long long bytes, unsigned long long crc)
{
    TiffShardState *const state = writer->state;
    TiffFile *const file = &state->file;
    if (state->piece_count >= state->piece_capacity)
    {
        return tiff_fail(file, "the tiles write more chunks than the file holds");
    }
    state->pieces[state->piece_count] = (TiffPiece){offset, bytes, crc};
    state->piece_count += 1ULL;
    if ((writer->sink != EMBED_NULL) && !writer->sink(writer->context, offset, out, bytes))
    {
        return tiff_fail(file, "the sink refused a chunk");
    }
    return file->reason == EMBED_NULL;
}

// One chunk written on the main thread through the state's scratch. Where `derive` is 1, the first derived level
// takes the chunk's samples before the encode turns them to the file's order
static int tiff_chunk_written(TiffShardWriter *writer, const TiffTileWalk *walk, const TiffTileChunk *chunk,
                              unsigned int derive)
{
    TiffShardState *const state = writer->state;
    TiffFile *const file = &state->file;
    const TiffPage *const page = walk->page;
    const unsigned long long bytes = walk->counts[chunk->index];
    const unsigned long long per_page = page->chunks_across * page->chunks_down;
    if (!tiff_reserve(file, &state->scratch.chunk, &state->scratch.chunk_capacity,
                      page->chunk_width * page->chunk_height * page->element_bytes) ||
        !tiff_reserve(file, &state->out, &state->out_capacity, bytes + 1ULL))
    {
        return 0;
    }
    tiff_chunk_filled(walk, chunk, state->scratch.chunk);
    state->scratch.parts_in_at = state->part_at[(walk->plane * per_page) + chunk->index];
    if (derive != 0u)
    {
        tiff_derived_chunk(state->scratch.derived, page, state->scratch.chunk, chunk->index, chunk->rows,
                           chunk->columns);
    }
    return tiff_chunk_encode(file, page, &state->scratch, state->out, bytes, chunk->rows, chunk->columns) &&
           tiff_piece_put(writer, walk->offsets[chunk->index], state->out, bytes, zip_crc32(state->out, bytes));
}

// One chunk of a batch on the workers: its samples, where its stream goes, its place and its part, and what the
// encode gave
typedef struct
{
    unsigned char *chunk;
    unsigned char *out;
    TiffTileChunk place;
    unsigned long long part_at;
    unsigned long long crc;
    unsigned int done;
} TiffChunkJob;

// A batch of a tile's chunks, which the workers encode at once. Each encode reads the file and the parts, and writes
// only its own job
typedef struct
{
    const TiffFile *file;
    const TiffPage *page;
    const TiffScratch *scratch;
    const unsigned long long *counts;
    unsigned long long capacity;
    TiffChunkJob jobs[TIFF_BATCH_CHUNKS];
} TiffEncodeBatch;

// The encode of one job, on a worker, through a scratch and a file of its own. A job that fails keeps 0 in `done`
static int tiff_chunk_encoded(void *context, unsigned long long item)
{
    // Explicit cast takes the pointer that the batch gave as the batch
    TiffEncodeBatch *const batch = (TiffEncodeBatch *)context;
    TiffChunkJob *const job = &batch->jobs[item];
    const unsigned long long bytes = batch->counts[job->place.index];
    TiffFile file = *batch->file;
    TiffScratch scratch;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &scratch, .bytes = EMBED_SIZEOF(scratch), .val = 0);
    scratch.chunk = job->chunk;
    scratch.chunk_capacity = batch->capacity;
    scratch.write = 1u;
    scratch.parts_in = batch->scratch->parts_in;
    scratch.parts_in_bytes = batch->scratch->parts_in_bytes;
    scratch.parts_in_at = job->part_at;
    job->done = (unsigned int)tiff_chunk_encode(&file, batch->page, &scratch, job->out, bytes, job->place.rows,
                                                job->place.columns);
    job->crc = (job->done != 0u) ? zip_crc32(job->out, bytes) : 0ULL;
    // the job owns the samples, and the scratch gives back any cell of its own
    scratch.chunk = EMBED_NULL;
    tiff_scratch_release(&scratch);
    return 1;
}

// The tile's chunks from `at` on, `count` of them at max, written on the workers at once. The main thread fills each
// chunk and adds it to the first derived level in turn. It then hands the streams to the sink in turn, and writes a
// chunk that a worker failed again on its own. The answer is the chunks it wrote, 0 where the pool has no room
static unsigned long long tiff_chunks_batched(TiffShardWriter *writer, const TiffTileWalk *walk, unsigned long long at,
                                              unsigned long long count, TiffEncodeBatch *batch)
{
    TiffShardState *const state = writer->state;
    const TiffFile *const file = &state->file;
    const TiffPage *const page = walk->page;
    const unsigned long long per_page = page->chunks_across * page->chunks_down;
    const unsigned long long capacity = page->chunk_width * page->chunk_height * page->element_bytes;
    // each job's cells, its samples and then its stream, in one temporary cell. A count the pool refuses goes down
    // by half
    unsigned char *cell = EMBED_NULL;
    while ((cell == EMBED_NULL) && (count != 0ULL))
    {
        unsigned long long total = 0ULL;
        for (unsigned long long item = 0ULL; item < count; item += 1ULL)
        {
            tiff_tile_chunk(page, walk->row, walk->column, walk->columns, at + item, &batch->jobs[item].place);
            total += capacity + walk->counts[batch->jobs[item].place.index] + 1ULL;
        }
        cell = (unsigned char *)platform_cell_taken((embed_word)total + 1u, platform_place_g_program_owner,
                                                    PLATFORM_TIER_TEMPORARY);
        count = (cell != EMBED_NULL) ? count : (count / 2ULL);
    }
    if (cell == EMBED_NULL)
    {
        return 0ULL;
    }
    unsigned long long put = 0ULL;
    for (unsigned long long item = 0ULL; item < count; item += 1ULL)
    {
        TiffChunkJob *const job = &batch->jobs[item];
        job->chunk = &cell[put];
        job->out = &cell[put + capacity];
        put += capacity + walk->counts[job->place.index] + 1ULL;
        job->done = 0u;
        job->part_at = state->part_at[(walk->plane * per_page) + job->place.index];
        tiff_chunk_filled(walk, &job->place, job->chunk);
        tiff_derived_chunk(state->scratch.derived, page, job->chunk, job->place.index, job->place.rows,
                           job->place.columns);
    }
    batch->file = file;
    batch->page = page;
    batch->scratch = &state->scratch;
    batch->counts = walk->counts;
    batch->capacity = capacity;
    (void)state->each(count, tiff_chunk_encoded, batch);
    for (unsigned long long item = 0ULL; (file->reason == EMBED_NULL) && (item < count); item += 1ULL)
    {
        const TiffChunkJob *const job = &batch->jobs[item];
        const unsigned long long index = job->place.index;
        (void)((job->done != 0u) ? tiff_piece_put(writer, walk->offsets[index], job->out, walk->counts[index], job->crc)
                                 : tiff_chunk_written(writer, walk, &job->place, 0u));
    }
    platform_cell_released(cell, platform_place_g_program_owner);
    return count;
}

// The chunks of the writer's tile on the page of `plane`, each coded again from the tile's elements or its one value.
// Each goes to the sink and stays as a piece. The chunks of a Deflate page go on the workers a batch at a time, where
// the writer has them
static int tiff_tile_written(TiffShardWriter *writer, unsigned long long plane, const unsigned char *elements)
{
    TiffShardState *const state = writer->state;
    TiffFile *const file = &state->file;
    const TiffGrid *const grid = &writer->grid;
    const unsigned long long tile = writer->tile;
    TiffPage page;
    unsigned long long *offsets = EMBED_NULL;
    unsigned long long *counts = EMBED_NULL;
    tiff_plane_opened(file, state, plane, &page, &offsets, &counts);
    TiffTileWalk walk = {&page, offsets, counts, elements, EMBED_NULL, plane, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long first_plane = 0ULL;
    unsigned long long planes = 0ULL;
    tiff_tile_place(grid, tile, &first_plane, &planes, &walk.row, &walk.column, &walk.rows, &walk.columns);
    walk.tile_plane = plane - first_plane;
    walk.value = &grid->values[tile * page.element_bytes];
    const unsigned long long chunks =
        (file->reason == EMBED_NULL) ? tiff_tile_chunks(&page, walk.rows, walk.columns) : 0ULL;
    const unsigned int deflated = (page.compression == 8ULL) || (page.compression == 32946ULL);
    const unsigned int batched = deflated && (state->each != EMBED_NULL) && (chunks > 1ULL);
    const unsigned int processors = platform_processors();
    const unsigned long long most = (processors < TIFF_BATCH_CHUNKS) ? processors : TIFF_BATCH_CHUNKS;
    TiffEncodeBatch batch;
    for (unsigned long long at = 0ULL; (file->reason == EMBED_NULL) && (at < chunks);)
    {
        const unsigned long long left = chunks - at;
        unsigned long long done =
            batched ? tiff_chunks_batched(writer, &walk, at, (left < most) ? left : most, &batch) : 0ULL;
        if (done == 0ULL)
        {
            TiffTileChunk chunk;
            tiff_tile_chunk(&page, walk.row, walk.column, walk.columns, at, &chunk);
            (void)tiff_chunk_written(writer, &walk, &chunk, 1u);
            done = 1ULL;
        }
        at += done;
    }
    platform_cell_released(offsets, platform_place_g_program_owner);
    platform_cell_released(counts, platform_place_g_program_owner);
    return file->reason == EMBED_NULL;
}

long tiff_shard_tile(TiffShardWriter *writer, const unsigned char *elements, unsigned long long elements_bytes,
                     EngineError *error)
{
    if ((writer == EMBED_NULL) || (error == EMBED_NULL))
    {
        return -1L;
    }
    const TiffGrid *const grid = &writer->grid;
    const unsigned long long tile = writer->tile;
    const unsigned int known = (writer->state != EMBED_NULL) && (tile < tiff_grid_tiles(grid));
    const unsigned int constant = known && (grid->kinds[tile] == TIFF_GRID_CONSTANT);
    EngineArrayExtent extent;
    unsigned long long bytes = 0ULL;
    if (known)
    {
        tiff_grid_tile_extent(grid, tile, &extent, &bytes);
    }
    if (!TIFF_CHECK(known &&
                        (constant ? (elements == EMBED_NULL) : ((elements != EMBED_NULL) && (elements_bytes == bytes))),
                    writer, error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    const TiffFile *const file = &writer->state->file;
    // the tile's pages run from the first page of its group
    const unsigned long long first_plane = (tile / (grid->tiles_y * grid->tiles_x)) * grid->side_t;
    const unsigned long long end_plane =
        ((first_plane + grid->side_t) < grid->outer) ? (first_plane + grid->side_t) : grid->outer;
    for (unsigned long long plane = first_plane; (file->reason == EMBED_NULL) && (plane < end_plane); plane += 1ULL)
    {
        tiff_tile_written(writer, plane, elements);
    }
    writer->tile += 1ULL;
    if (file->reason != EMBED_NULL)
    {
        tiff_report(file);
    }
    return TIFF_CHECK(file->reason == EMBED_NULL, writer, error, ENGINE_ERROR_LOGIC) ? 0L : -1L;
}

void tiff_shard_released(TiffShardWriter *writer)
{
    if (writer != EMBED_NULL)
    {
        tiff_state_released(writer->state);
        writer->state = EMBED_NULL;
    }
}

// The derived pages written once the tiles built the first level. Each level comes from the one above. Each chunk codes
// again from it with its part, goes to the sink and stays as a piece. The file's order puts the overviews before the
// array, and the sink takes each chunk at its own place
static int tiff_derived_written(TiffShardWriter *writer)
{
    TiffShardState *const state = writer->state;
    TiffFile *const file = &state->file;
    TiffDerived *const derived = &state->derived;
    state->scratch.parts_in_at = state->derived_parts_at;
    for (unsigned int page_at = 0u; (file->reason == EMBED_NULL) && (page_at < derived->count); page_at += 1u)
    {
        TiffPage page;
        unsigned long long *offsets = EMBED_NULL;
        unsigned long long *counts = EMBED_NULL;
        tiff_derived_next(file, derived, &page);
        tiff_page_chunks(file, &page, &offsets, &counts);
        const unsigned long long chunks = (file->reason == EMBED_NULL) ? (page.chunks_across * page.chunks_down) : 0ULL;
        for (unsigned long long index = 0ULL; (file->reason == EMBED_NULL) && (index < chunks); index += 1ULL)
        {
            unsigned long long rows = 0ULL;
            unsigned long long columns = 0ULL;
            tiff_chunk_inside(&page, index, &rows, &columns);
            const unsigned long long bytes = counts[index];
            // A call that fails sets file->reason. Thus the conditions of both loops end the walk after it
            const int encoded = tiff_derived_fill(file, derived, &page, &state->scratch, index, rows, columns) &&
                                tiff_reserve(file, &state->out, &state->out_capacity, bytes + 1ULL) &&
                                tiff_chunk_encode(file, &page, &state->scratch, state->out, bytes, rows, columns);
            if (encoded && (state->piece_count >= state->piece_capacity))
            {
                tiff_fail(file, "the derived pages write more chunks than the file holds");
            }
            else if (encoded)
            {
                state->pieces[state->piece_count] = (TiffPiece){offsets[index], bytes, zip_crc32(state->out, bytes)};
                state->piece_count += 1ULL;
                if ((writer->sink != EMBED_NULL) && !writer->sink(writer->context, offsets[index], state->out, bytes))
                {
                    tiff_fail(file, "the sink refused a chunk");
                }
            }
        }
        platform_cell_released(offsets, platform_place_g_program_owner);
        platform_cell_released(counts, platform_place_g_program_owner);
    }
    if ((file->reason == EMBED_NULL) && (state->scratch.parts_in_at != state->scratch.parts_in_bytes))
    {
        tiff_fail(file, "the side bytes hold more parts than the file has chunks");
    }
    return file->reason == EMBED_NULL;
}

static int tiff_piece_order(const void *left, const void *right)
{
    const unsigned long long left_offset = ((const TiffPiece *)left)->offset;
    const unsigned long long right_offset = ((const TiffPiece *)right)->offset;
    return (left_offset < right_offset) ? -1 : ((left_offset > right_offset) ? 1 : 0);
}

long long tiff_shard_ended(TiffShardWriter *writer, EngineError *error)
{
    if ((writer == EMBED_NULL) || (error == EMBED_NULL) ||
        !TIFF_CHECK(writer->state != EMBED_NULL, writer, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    TiffShardState *const state = writer->state;
    TiffFile *const file = &state->file;
    const unsigned long long whole = file->file_bytes;
    const unsigned long long tiles = tiff_grid_tiles(&writer->grid);
    if ((file->reason == EMBED_NULL) && (writer->tile == tiles))
    {
        tiff_derived_written(writer);
    }
    // every tile written, and a chunk for each hole
    if ((writer->tile != tiles) || (state->piece_count != state->hole_count))
    {
        tiff_fail(file, "the tiles did not write every chunk of the file");
    }
    TiffPiece *const merge =
        (file->reason == EMBED_NULL)
            ? (TiffPiece *)platform_cell_taken((embed_word)(state->piece_count + 1ULL) * EMBED_SIZEOF(TiffPiece),
                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    if ((file->reason == EMBED_NULL) && (merge == EMBED_NULL))
    {
        tiff_fail(file, "out of memory");
    }
    if (file->reason == EMBED_NULL)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = state->pieces, .scratch = merge,
                         .count = (embed_word)state->piece_count, .bytes = EMBED_SIZEOF(TiffPiece),
                         .order = &tiff_piece_order);
    }
    platform_cell_released(merge, platform_place_g_program_owner);
    // The bytes outside the chunks go to the sink in the gaps between them. The CRC-32 folds each gap's and each
    // chunk's in the file's order
    unsigned long long crc = 0ULL;
    unsigned long long at = 0ULL;
    for (unsigned long long hole = 0ULL; (file->reason == EMBED_NULL) && (hole <= state->hole_count); hole += 1ULL)
    {
        const unsigned int last = hole == state->hole_count;
        const unsigned long long gap_end = last ? whole : state->holes[hole].offset;
        const unsigned long long held = last ? state->held : state->holes[hole].held_before;
        const unsigned char *const gap = state->kept + (at - held);
        crc = zip_crc32_continue(crc, gap, gap_end - at);
        // A failure sets file->reason, and the last hole ends the count. Thus the loop condition ends the walk
        if ((writer->sink != EMBED_NULL) && (gap_end > at) && !writer->sink(writer->context, at, gap, gap_end - at))
        {
            tiff_fail(file, "the sink refused the bytes outside the chunks");
        }
        else if (last)
        {
            at = whole;
        }
        else if ((state->pieces[hole].offset != state->holes[hole].offset) ||
                 (state->pieces[hole].bytes != state->holes[hole].bytes))
        {
            tiff_fail(file, "a chunk the tiles wrote is not the hole its place names");
        }
        else
        {
            crc = zip_crc32_combined(crc, state->pieces[hole].crc, state->pieces[hole].bytes);
            at = state->pieces[hole].offset + state->pieces[hole].bytes;
        }
    }
    if ((file->reason == EMBED_NULL) && ((at != whole) || (crc != writer->side->member_crc[0])))
    {
        tiff_fail(file, "the file written again fails its CRC-32");
    }
    if (file->reason != EMBED_NULL)
    {
        tiff_report(file);
    }
    const int ok = file->reason == EMBED_NULL;
    tiff_shard_released(writer);
    return TIFF_CHECK(ok, writer, error, ENGINE_ERROR_LOGIC) ? (long long)whole : -1LL;
}
