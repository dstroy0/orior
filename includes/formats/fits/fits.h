// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// FITS (Flexible Image Transport System, FITS Standard 4.0): the image of one header and data unit as an array. The
// request's member names the unit by its place in the file, 0 the primary. Without a member the reader takes the
// first image unit that holds data of an element it reads
#ifndef FITS_H
#define FITS_H

#include "../../../src/cu/engine/engine_config.h"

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
    // takes every image; `places` takes the first `capacity` of them, and may be NULL to count alone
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
    // leaf's bytes hold the file less every image, and each leaf's record says how its tiles come back
    typedef struct
    {
        const char *path;
        const EngineIngestTools *tools;
        const unsigned long long *places;
        unsigned long long count;
        EngineSideBytes *side;
        EngineError *error;
    } FitsShardRequest;

    long fits_shard_side(const FitsShardRequest *request);

    // the next bytes of a file a writer gives, in order: 1 to go on, 0 to stop with the error the callee set
    typedef int (*FitsShardSink)(void *context, const unsigned char *bytes, unsigned long long count);

    // The writer of a FITS file from its side bytes and each leaf's elements in turn, little-endian as each crystal
    // gives them. With `out` it writes the whole file there, and the caller checks it. With no `out` it writes one
    // leaf's span at a time into a cell it lets go. It hands each span to `sink` where not NULL, and checks the file's
    // CRC-32 as it goes. A shard's bridge thus holds one image's elements at a time, however many images the file holds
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
    } FitsShardWriter;

    // the writer begun over `side`, `out` of `capacity` bytes or NULL, and `sink` with its `context` or NULL. 0, or -1
    // with the error set
    long fits_shard_begun(FitsShardWriter *writer, const EngineSideBytes *side, unsigned char *out,
                          unsigned long long capacity, FitsShardSink sink, void *context, EngineError *error);

    // the next leaf written from its elements, `slice_bytes` of them. 0, or -1 with the error set
    long fits_shard_leaf(FitsShardWriter *writer, const unsigned char *slice, unsigned long long slice_bytes,
                         EngineError *error);

    // the file's bytes after its last leaf written, and its bytes given, or -1 with the error set
    long long fits_shard_ended(FitsShardWriter *writer, EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
