// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ZARR_H
#define ZARR_H

#include "../../../src/cu/engine/engine_config.h"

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
    } ZarrReadRequest;

    long long zarr_read(const ZarrReadRequest *request);

    // A shard of a zarr store holds a crystal for each image and the store's files as the members of its
    // construction set. An image is one array of the store at one channel. A chunk member's side bytes hold its record,
    // from which the writer codes the chunk again out of its image's elements. The side bytes of every other member
    // are its file's bytes.
    //
    // A record is little-endian 64-bit words. The first is the kind, then the zstd level as a two's complement word.
    // The checksum flag, the big-endian flag, the image and the bytes of an element follow. Then come the fill value's
    // bits, the rank and the c axis, or the rank where the array has none. Each axis then gives three words: its size,
    // its chunk's size and the chunk's first place on it. A blosc chunk's record then holds the chunk's parse
    // (blosc.h), from which the writer writes the chunk again out of its elements
#define ZARR_SHARD_RAW 1ULL
#define ZARR_SHARD_ZSTD 2ULL
#define ZARR_SHARD_BLOSC 3ULL
#define ZARR_SHARD_HEAD_WORDS 9u
#define ZARR_SHARD_AXIS_WORDS 3u

    // One of the store's arrays as a shard takes it. It holds its path under the store's root, empty at the root. It
    // also holds its layout, its first image and its c axis, or -1. Each channel of the c axis is an image, in order
    typedef struct
    {
        const char *path;
        const ZarrLayout *layout;
        unsigned long long image;
        int channel_axis;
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

    // A writer of a store from its construction set and its images in order. `chunks` counts the chunk members it
    // gave, and `bytes` the bytes of every member it gave
    typedef struct
    {
        const EngineSideBytes *side;
        ZarrShardSink sink;
        void *context;
        unsigned long long image;
        unsigned long long chunks;
        unsigned long long bytes;
    } ZarrShardWriter;

    // The writer begun over `side` with `sink` and its `context`, or NULL where the writer only checks. 0, or -1 with
    // the error set
    long zarr_shard_begun(ZarrShardWriter *writer, const EngineSideBytes *side, ZarrShardSink sink, void *context,
                          EngineError *error);

    // The next image from its elements, the `count` bytes of its array at its channel. They lie in the array's order
    // with the c axis 1 long, each element least byte first. The writer codes each chunk of the image again. It checks
    // the chunk against its member's CRC-32 and bytes before the sink takes it. 0, or -1 with the error set
    long zarr_shard_image(ZarrShardWriter *writer, const unsigned char *elements, unsigned long long count,
                          EngineError *error);

    // The members outside the chunks checked and written, and each chunk found written. The bytes of every member, or
    // -1 with the error set
    long long zarr_shard_ended(ZarrShardWriter *writer, EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
