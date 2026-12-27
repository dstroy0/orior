// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ingest.h: what a reader of a source format gets and gives. It gets the decoders of the codecs, the file's read and
// size, and a way to run items on workers. It gives the array's extent, its samples and the side bytes that rebuild
// the file. The readers of includes/formats and the engine both use it, and so it lies below both
#ifndef INGEST_H
#define INGEST_H

#include "../error_frame/error_frame.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the bytes of the longest path, as the platform bounds a path of the environment
#define ENGINE_PATH_CAPACITY PLATFORM_ENVIRONMENT_PATH_BYTES

#define ENGINE_BYTES_ERROR (-1LL)

    typedef struct
    {
        const unsigned char *in;
        unsigned long long in_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
    } EngineBytesRequest;

    typedef long long (*EngineBytesDecode)(const EngineBytesRequest *request);

    typedef enum
    {
        ENGINE_CODEC_RAW = 0,
        ENGINE_CODEC_ZSTD = 1,
        ENGINE_CODEC_ZLIB = 2,
        ENGINE_CODEC_GZIP = 3,
        ENGINE_CODEC_DEFLATE = 4,
        ENGINE_CODEC_LZ4 = 5,
        ENGINE_CODEC_LZ4_FRAME = 6,
        ENGINE_CODEC_SNAPPY = 7,
        ENGINE_CODEC_BLOSCLZ = 8,
        ENGINE_CODEC_BLOSC = 9,
        ENGINE_CODEC_LZ4_SIZED = 10,
        ENGINE_CODECS = 11
    } EngineCodec;

    typedef struct
    {
        const char *path;
        unsigned long long offset;
        unsigned long long bytes;
        unsigned char *out;
    } EngineFileRange;

    typedef long long (*EngineFileRead)(const EngineFileRange *range);

    typedef long long (*EngineFileSize)(const char *path);

    // one item of `items` independent ones: 1 where it is complete, 0 where it failed
    typedef int (*EngineEachWork)(void *context, unsigned long long item);

    // runs `work` on every item, on as many workers as the process has processors. The count comes from
    // $TESSERA_RUN_PROCESSORS, or from the machine's processors where the environment does not set it. It returns 1
    // where every item is complete. After an item fails, the call starts no item after it
    typedef int (*EngineEach)(unsigned long long items, EngineEachWork work, void *context);

    // `each` can be EMBED_NULL, and a module that gets none runs its items one at a time
    typedef struct
    {
        EngineBytesDecode decode[ENGINE_CODECS];
        EngineFileRead read;
        EngineFileSize size;
        EngineEach each;
    } EngineIngestTools;

#define ENGINE_ARRAY_RANK 8u

    typedef enum
    {
        ENGINE_ELEMENT_UNSIGNED = 0,
        ENGINE_ELEMENT_SIGNED = 1,
        ENGINE_ELEMENT_FLOAT = 2
    } EngineElementType;

    typedef struct
    {
        unsigned int rank;
        unsigned long long sizes[ENGINE_ARRAY_RANK];
        char axes[ENGINE_ARRAY_RANK];
        unsigned int element_bytes;
        EngineElementType element_type;
    } EngineArrayExtent;

    typedef struct
    {
        const char *path;
        const char *member;
        const EngineIngestTools *tools;
        EngineArrayExtent *extent;
        EngineError *error;
    } EngineDescribeRequest;

    typedef struct
    {
        unsigned long long leaves;
        unsigned long long *pixel_at;
        unsigned long long *byte_start;
        unsigned char *bytes;
        unsigned long long *name_start;
        char *names;
        unsigned long long *member_crc;
        unsigned long long *member_bytes;
        unsigned long long *pixel_stored;
        unsigned long long lane_offset;
    } EngineSideBytes;

    typedef struct
    {
        const char *path;
        const char *member;
        const EngineIngestTools *tools;
        const EngineArrayExtent *extent;
        unsigned long long first;
        unsigned long long end;
        unsigned char *out;
        unsigned long long out_capacity;
        EngineSideBytes *side;
        EngineError *error;
    } EngineArrayRead;

#ifdef __cplusplus
}
#endif

#endif
