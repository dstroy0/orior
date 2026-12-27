// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ZARR_H
#define ZARR_H

#include "../../base/ingest/ingest.h"
#include "../../codecs/zstd/zstd.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define ZARR_ERROR (-1LL)

#define ZARR_CODECS 4u

    typedef enum
    {
        ZARR_FORMAT_V2 = 2,
        ZARR_FORMAT_V3 = 3,
        ZARR_FORMAT_N5 = 5
    } ZarrFormat;

    // A chain of codecs. A zstd codec keeps the level and checksum flag of its configuration. A bridge codes each chunk
    // again under them. libzstd's frame comes back byte for byte only under the settings that wrote it. A blosc codec
    // keeps the codec its configuration names for the streams inside it
    typedef struct
    {
        unsigned int count;
        EngineCodec codec[ZARR_CODECS];
        unsigned int crc32c;
        int zstd_level;
        unsigned int zstd_checksum;
        EngineCodec blosc_inner;
        unsigned int blosc_acceleration;
    } ZarrChain;

    typedef struct
    {
        ZarrFormat format;
        EngineArrayExtent extent;
        unsigned long long chunk[ENGINE_ARRAY_RANK];
        char separator;
        unsigned int prefixed;
        unsigned int big_endian;
        unsigned int order[ENGINE_ARRAY_RANK];
        ZarrChain chain;
        unsigned int sharded;
        unsigned long long inner[ENGINE_ARRAY_RANK];
        ZarrChain inner_chain;
        ZarrChain index_chain;
        unsigned int index_big_endian;
        unsigned int index_at_start;
        unsigned char fill[8];
    } ZarrLayout;

    typedef struct
    {
        const char *root;
        const ZarrLayout *layout;
        const EngineIngestTools *tools;
        unsigned long long first;
        unsigned long long end;
        unsigned char *out;
        unsigned long long out_capacity;
        // A box of the array, or EMBED_NULL. Where not EMBED_NULL, `low` and `high` give the first place of the box and
        // its end on each axis, and the read ignores `first` and `end`. The box's elements fill `out` in the array's
        // order
        const unsigned long long *low;
        const unsigned long long *high;
    } ZarrReadRequest;

    long long zarr_read(const ZarrReadRequest *request);

    // A read of boxes of one chunk that keeps the chunk's decode open between them. It holds the chunk file's path and
    // bytes, its zstd stream, and the count of the content's bytes that the stream gave
    typedef struct
    {
        char path[ENGINE_PATH_CAPACITY];
        unsigned long long file_bytes;
        ZstdStream stream;
        unsigned long long at;
        int open;
    } ZarrCursor;

    // The box of `request` into its `out`, as zarr_read gives it. Some boxes read through the cursor: a box inside
    // one chunk that is one run of its bytes. The chunk must be zstd with no checksum, and lie whole in its array. A
    // box at or past the cursor's place in the same chunk reads on from that place. A chunk's runs in order thus
    // decode it once.
    //
    // Each other box goes to zarr_read. The bytes of the box, or ZARR_ERROR
    long long zarr_cursor_read(ZarrCursor *cursor, const ZarrReadRequest *request);

    // The cursor open on the chunk of the box of `request`, as zarr_cursor_read opens it, with no byte read. A caller
    // opens it before it takes the cells of the box's read, and so the cursor's cells lie under them
    void zarr_cursor_opened(ZarrCursor *cursor, const ZarrReadRequest *request);

    // The cursor's cells back to the pool
    void zarr_cursor_released(ZarrCursor *cursor);

    // A shard of a zarr store holds a crystal for each image and the store's files as the members of its
    // construction set. An image is one array of the store at one channel. A chunk member's side bytes hold its record,
    // from which the writer codes the chunk again out of its image's elements. The side bytes of every other member
    // are its file's bytes.
    //
    // A record is little-endian 64-bit words. The first is the kind, then the zstd level as a two's complement word.
    // The checksum flag, the big-endian flag, the image and the bytes of an element follow. Then come the fill value's
    // bits, the rank and the c axis, or the rank where the array has none.
    //
    // Each axis then gives four words. They are its size, its chunk's size, the chunk's first place on it and the size
    // of a tile of the image on it. A blosc chunk's
    // record then holds the chunk's parse (blosc.h), from which the writer writes the chunk again out of its elements.
    //
    // The tile is 0 on every axis where the image goes whole. Else each axis but the c axis has a tile. The image
    // then goes as the grid of its tiles in the array's order, the last axis the fastest
#define ZARR_SHARD_RAW 1ULL
#define ZARR_SHARD_ZSTD 2ULL
#define ZARR_SHARD_BLOSC 3ULL
#define ZARR_SHARD_HEAD_WORDS 9u
#define ZARR_SHARD_AXIS_WORDS 4u

    // One of the store's arrays as a shard takes it. It holds its path under the store's root, empty at the root. It
    // also holds its layout, its first image and its c axis, or -1. Each channel of the c axis is an image, in order.
    // `tile` holds the size of a tile of its images on each axis, or 0 on each axis where they go whole
    typedef struct
    {
        const char *path;
        const ZarrLayout *layout;
        unsigned long long image;
        int channel_axis;
        unsigned long long tile[ENGINE_ARRAY_RANK];
    } ZarrShardArray;

    typedef struct
    {
        const char *root;
        const ZarrShardArray *arrays;
        unsigned int count;
        EngineSideBytes *side;
        EngineError *error;
    } ZarrShardRequest;

    // The construction set of the store at `root` into `side`: each file under the root a member, in the order of the
    // bytes of their names. A file whose name is the key of a chunk of an array takes a record, and every other file
    // its bytes. 0, or -1 with the error set
    long zarr_shard_side(const ZarrShardRequest *request);

    // The bytes of member `member` of the store, whole, as a writer gives them: 1 to go on, 0 to stop with the error
    // the callee set
    typedef int (*ZarrShardSink)(void *context, unsigned long long member, const unsigned char *bytes,
                                 unsigned long long count);

    // The tile size of each array of `arrays` put in the records of its chunks in `side`. 0, or -1 with the error set
    long zarr_shard_tiled(EngineSideBytes *side, const ZarrShardArray *arrays, unsigned int count, EngineError *error);

    // The most bytes that the streamed chunks of a tiled image hold at one time. Each chunk holds its frame, its
    // coder's stream and the stream of its read. A slab's row meets each chunk across the axes after its cut. Each
    // of those chunks thus streams at one time. 0 where no chunk of the side streams
    unsigned long long zarr_shard_working(const EngineSideBytes *side);

    // The chunks that the tiles of one image keep open at one time: their count, and the bytes of their elements or of
    // their streams. Of all the images, it takes that whose open chunks hold the most bytes. `tile_elements` and
    // `element_bytes` are of a tile of that image
    typedef struct
    {
        unsigned long long chunks;
        unsigned long long bytes;
        unsigned long long tile_elements;
        unsigned long long element_bytes;
    } ZarrShardHeld;

    // The most that the open chunks of a tiled image hold. Each count is 0 where every image goes whole. A chunk that
    // streams holds what zarr_shard_working counts, and each other chunk its elements
    ZarrShardHeld zarr_shard_open_held(const EngineSideBytes *side);

    // A chunk that the writer fills from the tiles of its image: its member, and the count of its elements that the
    // tiles gave. A chunk whose tiles come as runs of its bytes in order goes to its coder as they come, and `frame`
    // takes its coded bytes. Each other chunk holds its elements in `raw` until the last of them comes
    typedef struct
    {
        unsigned long long member;
        unsigned char *raw;
        unsigned long long held;
        unsigned char *frame;
        ZstdLibzstdStream stream;
    } ZarrShardOpen;

    // The grid of the writer's image, from the record of its first chunk. It holds the image, its rank, c axis and
    // channel, and the bytes of an element. It also holds the size and the tile of each axis, and the count of tiles,
    // 0 where the image goes whole
    typedef struct
    {
        unsigned long long image;
        unsigned int found;
        unsigned int rank;
        unsigned int channel_axis;
        unsigned long long channel;
        unsigned long long element_bytes;
        unsigned long long size[ENGINE_ARRAY_RANK];
        unsigned long long tile[ENGINE_ARRAY_RANK];
        unsigned long long tiles;
    } ZarrShardGrid;

    // A writer of a store from its construction set and its images in order. `chunks` counts the chunk members it
    // gave, and `bytes` the bytes of every member it gave. `tile` is the next tile of a tiled image, and `open` holds
    // the `opened` chunks that its tiles fill. The table has room for `open_most`, the most that the grids of the side
    // keep open at one time. It is a cell of the writer's own, which zarr_shard_released gives back
    typedef struct
    {
        const EngineSideBytes *side;
        ZarrShardSink sink;
        void *context;
        unsigned long long image;
        unsigned long long chunks;
        unsigned long long bytes;
        ZarrShardGrid grid;
        unsigned long long tile;
        ZarrShardOpen *open;
        unsigned long long open_most;
        unsigned long long opened;
    } ZarrShardWriter;

    // The writer begun over `side` with `sink` and its `context`, or EMBED_NULL where the writer only checks. 0, or -1
    // with the error set
    long zarr_shard_begun(ZarrShardWriter *writer, const EngineSideBytes *side, ZarrShardSink sink, void *context,
                          EngineError *error);

    // The next image from its elements, the `count` bytes of its array at its channel. They lie in the array's order
    // with the c axis 1 long, each element least byte first. The writer codes each chunk of the image again. It checks
    // the chunk against its member's CRC-32 and bytes before the sink takes it. 0, or -1 with the error set
    long zarr_shard_image(ZarrShardWriter *writer, const unsigned char *elements, unsigned long long count,
                          EngineError *error);

    // The tiles of the writer's next image, or 0 where it goes whole
    unsigned long long zarr_shard_tiles(ZarrShardWriter *writer);

    // The crystals of the `images` images of the store in `side`: each image's tiles, or 1 where it goes whole
    unsigned long long zarr_shard_crystals(const EngineSideBytes *side, unsigned long long images);

    // The box of the tile `ahead` tiles after the writer's next tile, in the array's places. Its first place on each
    // axis goes into `low`, and its end into `high`. On the c axis the box holds the image's channel alone. The grid
    // comes from zarr_shard_tiles for the image
    void zarr_shard_tile_box(const ZarrShardWriter *writer, unsigned long long ahead, unsigned long long *low,
                             unsigned long long *high);

    // The cells of each chunk that streams from the writer's next tile, taken before that tile. A chunk's cells last
    // for all of its tiles. Taken first, they lie under the cells that its tiles take and give back, and so leave no
    // hole in the pool. 0, or -1 with the error set
    long zarr_shard_ahead_opened(ZarrShardWriter *writer, EngineError *error);

    // The tiles from the writer's next tile up to the next tile that starts a chunk that streams. A batch of these
    // tiles takes no chunk's cells while it holds its own. 0 where the image has no tile left
    unsigned long long zarr_shard_tiles_open(ZarrShardWriter *writer);

    // The next tile of the writer's image from its elements, the `count` bytes of its box (zarr_shard_tile_box) in the
    // array's order with the c axis 1 long. Each chunk that the tile meets takes its part. A chunk that its tiles fill
    // whole goes as zarr_shard_image writes a chunk. The image ends with its last tile. 0, or -1 with the error set
    long zarr_shard_tile(ZarrShardWriter *writer, const unsigned char *elements, unsigned long long count,
                         EngineError *error);

    // The members outside the chunks checked and written, and each chunk found written. The bytes of every member, or
    // -1 with the error set
    long long zarr_shard_ended(ZarrShardWriter *writer, EngineError *error);

    // Each chunk that the writer still fills goes back to its pool, and then the writer's table, ended or not
    void zarr_shard_released(ZarrShardWriter *writer);

#ifdef __cplusplus
}
#endif

#endif
