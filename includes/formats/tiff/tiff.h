// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef TIFF_H
#define TIFF_H

#include "../../../src/cu/engine/engine_config.h"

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
    // The construction set takes its own bytes of the budget for the whole run. tiff_grid_cut then cuts the grid from
    // the rest of the budget. 0, or -1 with the error set
    typedef struct
    {
        const char *path;
        const EngineIngestTools *tools;
        unsigned long long side;
        EngineSideBytes *side_bytes;
        int *gridded;
        EngineError *error;
    } TiffShardRequest;

    long tiff_shard_side(const TiffShardRequest *request);

    // The grid leaf's word in the side's pixel_stored: this bit, and the bytes of its record. The record leads the
    // leaf's bytes.
    //
    // Its head holds 8 words of 8 bytes, least first. They give a tile's rows and columns, 0 until the cut, then the
    // array's bytes and a chunk's columns and rows. The chunks across and down a page and the pages follow. Next comes
    // a kind for each chunk, page after page in each page's order. Each chunk's first element in the image comes last,
    // least byte first as the read gives it. A tile holds one value where each of its chunks holds the same one
#define TIFF_STORED_GRID (1ULL << 63u)
#define TIFF_GRID_HEAD 64ULL
    // a chunk or tile that a crystal holds, and one of one element throughout, which the record alone gives back
#define TIFF_GRID_CRYSTAL 0u
#define TIFF_GRID_CONSTANT 1u

    // The grid of the construction set `side` cut into tiles of at most `side` squared samples of a page, written in
    // its record. 0, or -1 with the error set where not one row of chunks fits
    long tiff_grid_cut(EngineSideBytes *side, unsigned long long tile_side, EngineError *error);

    // the crystals the shard holds for the grid leaf `leaf`: its tiles less its constant ones, and 0 for another leaf
    unsigned long long tiff_leaf_crystals(const EngineSideBytes *side, unsigned long long leaf);

    // A grid of an array: a tile's rows and columns, its tiles along y and x, and the axes above y as one count.
    // `kinds` and `values` give each tile's kind and first element. They point into a writer's cells
    typedef struct
    {
        unsigned long long side_y;
        unsigned long long side_x;
        unsigned long long tiles_y;
        unsigned long long tiles_x;
        unsigned long long outer;
        unsigned long long rows;
        unsigned long long columns;
        EngineArrayExtent extent;
        const unsigned char *kinds;
        const unsigned char *values;
    } TiffGrid;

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
    // tile and hands it to `sink` where not NULL, then the bytes outside the chunks at the end. It checks the file's
    // CRC-32 over the pieces in the file's order. A shard's bridge thus holds one tile and one chunk at a time
    typedef struct
    {
        const EngineSideBytes *side;
        TiffShardSink sink;
        void *context;
        TiffGrid grid;
        unsigned long long tile;
        TiffShardState *state;
    } TiffShardWriter;

    // The writer begun over `side`, a grid leaf, with `sink` and its `context` or NULL. Its grid is in `writer->grid`.
    // 0, or -1 with the error set
    long tiff_shard_begun(TiffShardWriter *writer, const EngineSideBytes *side, TiffShardSink sink, void *context,
                          EngineError *error);

    // The next tile written from its elements, the `elements_bytes` that tiff_grid_tile_extent gives, least byte first.
    // A constant tile takes NULL and comes from the record. 0, or -1 with the error set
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
