// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef TIFF_H
#define TIFF_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long tiff_describe(const EngineDescribeRequest *request);

    long long tiff_read(const EngineArrayRead *request);

    // The file of leaf `leaf` written again from the array that tiff_read gave and the side bytes that it filled.
    // Returns the file's bytes, or -1
    long long tiff_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                                unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                                EngineError *error);

    // The construction set of a shard's TIFF parent, an array over the ingest's memory budget as a grid of tiles.
    // Each tile is a block of the file's strips or tiles (its chunks) on every page, and a crystal of its own. The
    // bridge then writes each chunk again from one tile and holds no more. Only chunks that the bridge writes again
    // take a grid: uncompressed ones and lossless JPEG ones. `*gridded` takes 1 where the file takes a grid whose tile
    // holds at most `side` squared samples of a page, `side` the square tile's side that the budget gives.
    //
    // With no `side_bytes` the call asks only that. With them it fills the construction set, and its grid stays uncut.
    // The construction set takes its own bytes of the budget for the whole run. The levels of its derived pages take
    // theirs too (tiff_grid_working). tiff_grid_cut then cuts the grid from the rest of the budget.
    //
    // Where `derive` is 1, the overviews that a rule rebuilds come back from the array. The construction set then
    // holds the rule in place of their bytes. A caller whose budget cannot hold their levels asks again with 0. 0, or
    // -1 with the error set
    typedef struct
    {
        const char *path;
        const EngineIngestTools *tools;
        unsigned long long side;
        EngineSideBytes *side_bytes;
        int *gridded;
        EngineError *error;
        unsigned int derive;
    } TiffShardRequest;

    long tiff_shard_side(const TiffShardRequest *request);

    // The grid leaf's word in the side's pixel_stored: this bit, and the bytes of its record. The record leads the
    // leaf's bytes.
    //
    // Its head holds 9 words of 8 bytes, least first. They give a tile's rows and columns, 0 until the cut, then the
    // array's bytes and a chunk's columns and rows. The chunks across and down a page and the pages follow, and then
    // the bytes the levels of the derived pages hold at once. Next comes a kind for each chunk, page after page in
    // each page's order. Each chunk's first element in the image comes last, least byte first as the read gives it.
    // A tile holds one value where each of its chunks holds the same one
#define TIFF_STORED_GRID (1ULL << 63u)
    // The bit of a leaf's stored word that names derived pages, whose head then leads the parts (tiff_derived.c). The
    // word is 8 bytes in every crystal. A file with no derived pages thus holds no byte for them
#define TIFF_STORED_DERIVED (1ULL << 62u)
    // The bit of a grid's stored word that names a grid whose tiles hold groups of pages. Its head then holds a tenth
    // word, the pages of a tile. A grid without the bit holds every page in each tile
#define TIFF_STORED_PAGED (1ULL << 61u)
    // the bits of the stored word that name no bytes
#define TIFF_STORED_FLAGS (TIFF_STORED_GRID | TIFF_STORED_DERIVED | TIFF_STORED_PAGED)
#define TIFF_GRID_HEAD 72ULL
#define TIFF_GRID_PAGED_HEAD 80ULL
    // a chunk or tile that a crystal holds, and one of one element throughout, which the record alone gives back
#define TIFF_GRID_CRYSTAL 0u
#define TIFF_GRID_CONSTANT 1u

    // The grid of the construction set `side` cut into tiles of at most `side` squared samples of a page, written in
    // its record. A tile of a paged grid, where not one row of chunks of every page fits, holds a group of pages
    // instead. The group holds at most `page_room` samples. 0, or -1 with the error set where not one row of chunks
    // fits
    long tiff_grid_cut(const EngineSideBytes *side, unsigned long long tile_side, unsigned long long page_room,
                       EngineError *error);

    // the crystals the shard holds for the grid leaf `leaf`: its tiles less its constant ones, and 0 for another leaf
    unsigned long long tiff_leaf_crystals(const EngineSideBytes *side, unsigned long long leaf);

    // The bytes the bridge of the grid leaf `leaf` holds past its tile for the levels of its derived pages, and 0 for
    // another leaf. The budget holds them for the whole run, as it does the construction set
    unsigned long long tiff_grid_working(const EngineSideBytes *side, unsigned long long leaf);

    // A grid of an array: a tile's rows and columns, its tiles along y and x, and the axes above y as one count. A
    // tile holds `side_t` pages of `outer`, and the grid holds `tiles_t` groups of pages. A tile's number runs over
    // the groups of pages, then y, then x. `kinds` and `values` give each tile's kind and first element. They point
    // into a writer's cells
    typedef struct
    {
        unsigned long long side_y;
        unsigned long long side_x;
        unsigned long long side_t;
        unsigned long long tiles_y;
        unsigned long long tiles_x;
        unsigned long long tiles_t;
        unsigned long long outer;
        unsigned long long rows;
        unsigned long long columns;
        EngineArrayExtent extent;
        const unsigned char *kinds;
        const unsigned char *values;
    } TiffGrid;

    // the count of tiles of the grid: its groups of pages, its tiles along y and its tiles along x
    unsigned long long tiff_grid_tiles(const TiffGrid *grid);

    // The extent of `tile` of the grid, the array's with y and x cut to the tile, and the bytes of its elements
    void tiff_grid_tile_extent(const TiffGrid *grid, unsigned long long tile, EngineArrayExtent *extent,
                               unsigned long long *bytes);

    // The elements of `tile` read from the file at `path` into `out`, the tile's bytes, least byte first in C order.
    // The read decodes the tile's chunks alone. 0, or -1 with the error set
    long tiff_grid_tile_read(const TiffGrid *grid, const char *path, const EngineIngestTools *tools,
                             unsigned long long tile, unsigned char *out, EngineError *error);

    // The bytes a writer gives, `count` of them that lie at `at` in the file: 1 to go on, 0 to stop with the error the
    // callee set
    typedef int (*TiffShardSink)(void *context, unsigned long long at, const unsigned char *bytes,
                                 unsigned long long count);

    // the writer's own cells: the file parsed from the side bytes, its scratch and the chunks it wrote
    typedef struct TiffShardState TiffShardState;

    // The writer of a TIFF file from its side bytes and the grid's tiles in turn. It writes each chunk again from its
    // tile and hands it to `sink` where not EMBED_NULL, then the bytes outside the chunks at the end. It checks the
    // file's CRC-32 over the pieces in the file's order. A shard's bridge thus holds one tile and one chunk at a time
    typedef struct
    {
        const EngineSideBytes *side;
        TiffShardSink sink;
        void *context;
        TiffGrid grid;
        unsigned long long tile;
        TiffShardState *state;
    } TiffShardWriter;

    // The writer begun over `side`, a grid leaf, with `sink` and its `context` or EMBED_NULL. Its grid is in
    // `writer->grid`. `each` runs the chunks of a batch on the workers, and where it is EMBED_NULL the writer codes one
    // chunk at a time. 0, or -1 with the error set
    long tiff_shard_begun(TiffShardWriter *writer, const EngineSideBytes *side, TiffShardSink sink, void *context,
                          EngineEach each, EngineError *error);

    // The next tile written from its elements, the `elements_bytes` that tiff_grid_tile_extent gives, least byte first.
    // A constant tile takes EMBED_NULL and comes from the record. 0, or -1 with the error set
    long tiff_shard_tile(TiffShardWriter *writer, const unsigned char *elements, unsigned long long elements_bytes,
                         EngineError *error);

    // the writer's cells let go, where a caller stops before the last tile, and after the end
    void tiff_shard_released(TiffShardWriter *writer);

    // The bytes outside the chunks written, the file's CRC-32 checked, and its bytes given, or -1 with the error set
    long long tiff_shard_ended(TiffShardWriter *writer, EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
