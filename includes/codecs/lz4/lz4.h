// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef LZ4_H
#define LZ4_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long long lz4_block_decode(const EngineBytesRequest *request);

    long long lz4_frame_decode(const EngineBytesRequest *request);

    long long lz4_numcodecs_decode(const EngineBytesRequest *request);

    // The parse of an LZ4 block, which lz4_block_replay writes again from the bytes the block decodes to. A block is
    // its sequences, each a token, literals and a match. The spec gives each length one form of its extension bytes.
    //
    // The literal lengths, match lengths and offsets thus fix the block, with the last token's low 4 bits, which no
    // match reads. The record is LEB128 numbers. The count of sequences comes first, then each one's literal length.
    // Each but the last then gives its match length less 4 and its offset. A byte of the last token's low bits ends it
    typedef struct
    {
        const unsigned char *in;
        unsigned long long in_bytes;
        unsigned long long out_bytes;
        unsigned char *record;
        unsigned long long record_capacity;
    } Lz4ParseRequest;

    // The record of the block `in` into `record`, or its count of bytes alone where `record` is EMBED_NULL. The block
    // must decode to `out_bytes` bytes and reach no byte before its own first. The record's bytes, or
    // ENGINE_BYTES_ERROR
    long long lz4_block_parse(const Lz4ParseRequest *request);

    // A block written again from its record and the `data_bytes` bytes it decodes to. `*record_used` takes the
    // record's bytes that the block read, and so records can lie one after another
    typedef struct
    {
        const unsigned char *data;
        unsigned long long data_bytes;
        const unsigned char *record;
        unsigned long long record_bytes;
        unsigned long long *record_used;
        unsigned char *out;
        unsigned long long out_capacity;
    } Lz4ReplayRequest;

    // The block's bytes written to `out`, or ENGINE_BYTES_ERROR where the record does not fit the data or the room
    long long lz4_block_replay(const Lz4ReplayRequest *request);

    // The block that LZ4's fast compressor writes from `data` at `acceleration`, as LZ4_compress_fast of lz4 1.9 does
    // on a 64-bit little-endian machine with its default table of 2^14 bytes. Its parse is a function of the data and
    // the acceleration alone. A block that it wrote thus needs no record of its sequences
    typedef struct
    {
        const unsigned char *data;
        unsigned long long data_bytes;
        unsigned int acceleration;
        unsigned char *out;
        unsigned long long out_capacity;
    } Lz4FastRequest;

    // The block's bytes written to `out`, or ENGINE_BYTES_ERROR where they pass its room
    long long lz4_block_fast(const Lz4FastRequest *request);

#ifdef __cplusplus
}
#endif

#endif
