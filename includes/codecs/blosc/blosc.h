// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef BLOSC_H
#define BLOSC_H

#include "../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct
    {
        EngineBytesRequest bytes;
        const EngineBytesDecode *decode;
    } BloscDecodeRequest;

    long long blosc_decode(const BloscDecodeRequest *request);

    long long blosclz_decode(const EngineBytesRequest *request);

    // The parse of a Blosc1 chunk of LZ4 streams, which blosc_replay writes again from the bytes the chunk decodes to.
    // The record holds the chunk's 16-byte header and its blocks' starts as the chunk holds them. Each stream of each
    // block then gives its 4-byte size. A stream that LZ4 coded follows its size with a 4-byte acceleration.
    //
    // Blosc codes a stream by LZ4's fast compressor at the acceleration its level gives. Where lz4_block_fast at the
    // acceleration writes the stream again, the record holds no more of it. After an acceleration of 0 comes the
    // stream's LZ4 record (lz4.h). A stream that Blosc kept raw has neither, and nor has a chunk that Blosc copied
    // whole. The parse tries `acceleration`, and 0 tries none
    typedef struct
    {
        const unsigned char *chunk;
        unsigned long long chunk_bytes;
        unsigned int acceleration;
        unsigned char *record;
        unsigned long long record_capacity;
    } BloscParseRequest;

    // The record of the chunk into `record`, or its count of bytes alone where `record` is NULL. The blocks of a coded
    // chunk must lie over the chunk past their starts with no gap. The record's bytes, or ENGINE_BYTES_ERROR for a
    // chunk of another codec or one that does not decode
    long long blosc_parse(const BloscParseRequest *request);

    typedef struct
    {
        const unsigned char *data;
        unsigned long long data_bytes;
        const unsigned char *record;
        unsigned long long record_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
    } BloscReplayRequest;

    // The chunk written again to `out` from its record and the `data_bytes` bytes it decodes to. The chunk's bytes, or
    // ENGINE_BYTES_ERROR where the record does not fit the data or the room
    long long blosc_replay(const BloscReplayRequest *request);

#ifdef __cplusplus
}
#endif

#endif
