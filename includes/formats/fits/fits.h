// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// FITS (Flexible Image Transport System, FITS Standard 4.0): the image of one header and data unit as an array. The
// request's member names the unit by its place in the file, 0 the primary. Without a member the reader takes the
// first image unit that holds data of an element it reads
#ifndef FITS_H
#define FITS_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long fits_describe(const EngineDescribeRequest *request);

    long long fits_read(const EngineArrayRead *request);

    // The bridge from a crystal to its FITS parent. It writes the file again from its side bytes and the image's
    // elements, little-endian as the read gave them. The call walks the file's units again from the headers in the side
    // bytes
    long long fits_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                                unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                                EngineError *error);

    // The image units of a FITS file, plain or tile-compressed, by their places in file order. A shard holds each as a
    // lattice of its own, since a transform across two images of other scenes costs bytes and gains none. `count`
    // takes every image; `places` takes the first `capacity` of them, and may be EMBED_NULL to count alone
    typedef struct
    {
        const char *path;
        const EngineIngestTools *tools;
        unsigned long long *places;
        unsigned long long capacity;
        unsigned long long *count;
        EngineError *error;
    } FitsImagesRequest;

    long fits_images(const FitsImagesRequest *request);

    // The construction set of a shard's FITS parent: a leaf for each image unit at `places`, in file order. The first
    // leaf's bytes hold the file less every image, and each leaf's record says how its tiles come back. Where `sides`
    // is not EMBED_NULL, an image with a side not 0 there goes into a grid of square tiles of that side. Each tile is a
    // lattice of its own. A memory budget thus holds one tile, however large the image
    typedef struct
    {
        const char *path;
        const EngineIngestTools *tools;
        const unsigned long long *places;
        unsigned long long count;
        EngineSideBytes *side;
        EngineError *error;
        const unsigned long long *sides;
    } FitsShardRequest;

    long fits_shard_side(const FitsShardRequest *request);

    // A grid leaf's word in the side's pixel_stored: this bit, and the bytes of its record. The record opens with the
    // tile's side, the image's bytes and the count of tiles, 8 bytes each, least first. Then a kind for each tile in
    // the order of y then x, and last the first element of each tile in the file's words
#define FITS_STORED_GRID (1ULL << 63u)
#define FITS_GRID_HEAD 24ULL
    // a tile the shard holds as a crystal, and a tile of one element throughout, which the record alone gives back
#define FITS_GRID_CRYSTAL 0u
#define FITS_GRID_CONSTANT 1u

    // the tile side of `leaf` where the side holds it as a grid, else 0
    unsigned long long fits_leaf_grid(const EngineSideBytes *side, unsigned long long leaf);

    // the crystals the shard holds for `leaf`: 1 for an image whole, and a grid's tiles less its constant ones
    unsigned long long fits_leaf_crystals(const EngineSideBytes *side, unsigned long long leaf);

    // A grid of an image: its tiles along y and x and the axes above y as one count. It also holds its data's place.
    // `kinds` and `values` point into the side's record of the leaf
    typedef struct
    {
        unsigned long long side;
        unsigned long long tiles_y;
        unsigned long long tiles_x;
        unsigned long long outer;
        unsigned long long rows;
        unsigned long long columns;
        unsigned long long data_at;
        unsigned long long data_bytes;
        unsigned int flip;
        EngineArrayExtent extent;
        const unsigned char *kinds;
        const unsigned char *values;
    } FitsGrid;

    // The extent of `tile` of the grid, the image's with y and x cut to the tile, and the bytes of its elements
    void fits_grid_tile_extent(const FitsGrid *grid, unsigned long long tile, EngineArrayExtent *extent,
                               unsigned long long *bytes);

    // The elements of `tile` read from the file at `path`, little-endian in C order into `out`, the tile's bytes. Each
    // of its rows is a range of the file, and so the read holds the tile alone. 0, or -1 with the error set
    long fits_grid_tile_read(const FitsGrid *grid, const char *path, const EngineIngestTools *tools,
                             unsigned long long tile, unsigned char *out, EngineError *error);

    // The bytes a writer gives, `count` of them that lie at `at` in the file: 1 to go on, 0 to stop with the error the
    // callee set. A grid's tiles come in their own order, and so each piece names its place
    typedef int (*FitsShardSink)(void *context, unsigned long long at, const unsigned char *bytes,
                                 unsigned long long count);

    // The writer of a FITS file from its side bytes and each leaf's elements in turn, little-endian as each crystal
    // gives them. With `out` it writes the whole file there, and the caller checks it. With no `out` it writes one
    // leaf's span at a time into a cell it lets go. It hands each span to `sink` where not EMBED_NULL, and checks the
    // file's CRC-32 as it goes. A shard's bridge thus holds one image's elements at a time, however many images the
    // file holds. A grid leaf takes one tile at a time, and only a writer with no `out` takes one
    typedef struct
    {
        const EngineSideBytes *side;
        unsigned char *out;
        FitsShardSink sink;
        void *context;
        const unsigned char *literal;
        unsigned long long literal_bytes;
        unsigned long long whole;
        unsigned long long leaf;
        unsigned long long file_at;
        unsigned long long literal_at;
        unsigned long long walk_at;
        unsigned long long crc;
        // the grid of the leaf the writer is in, the next of its tiles, and each row piece's CRC-32 in file order
        FitsGrid grid;
        unsigned long long tile;
        unsigned long long *piece_crc;
    } FitsShardWriter;

    // the writer begun over `side`, `out` of `capacity` bytes or EMBED_NULL, and `sink` with its `context` or
    // EMBED_NULL. 0, or -1 with the error set
    long fits_shard_begun(FitsShardWriter *writer, const EngineSideBytes *side, unsigned char *out,
                          unsigned long long capacity, FitsShardSink sink, void *context, EngineError *error);

    // the next leaf written from its elements, `slice_bytes` of them. 0, or -1 with the error set
    long fits_shard_leaf(FitsShardWriter *writer, const unsigned char *slice, unsigned long long slice_bytes,
                         EngineError *error);

    // The next leaf, a grid, begun: the bytes before its data written and its grid in `writer->grid`. Its tiles follow
    // through fits_shard_tile. 0, or -1 with the error set
    long fits_shard_grid(FitsShardWriter *writer, EngineError *error);

    // The next tile of the grid written from its elements, `element_count` bytes as fits_grid_tile_extent gives them,
    // little-endian as its crystal gives them. The call turns them to the file's words in place. A constant tile takes
    // EMBED_NULL and comes from the record. Each row of the tile goes to its place in the file. After the last tile the
    // writer folds the rows' CRC-32 into the file's in file order, and the leaf ends. 0, or -1 with the error set
    long fits_shard_tile(FitsShardWriter *writer, unsigned char *elements, unsigned long long element_count,
                         EngineError *error);

    // the cell of a grid the writer left open lets go, where a caller stops before the grid's last tile
    void fits_shard_released(FitsShardWriter *writer);

    // the file's bytes after its last leaf written, and its bytes given, or -1 with the error set
    long long fits_shard_ended(FitsShardWriter *writer, EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
