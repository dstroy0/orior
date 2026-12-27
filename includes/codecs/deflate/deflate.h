// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef DEFLATE_H
#define DEFLATE_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    unsigned long long deflate_raw_bound(unsigned long long in_bytes);

    // The levels of deflate_raw_encode. A level from 1 to 9 is the work of the matcher, as in zlib. A higher one gives
    // fewer bytes and takes longer. A level of 0 is the work of level 6, and the last one puts the input with no code
#define DEFLATE_LEVEL_NONE 0u
#define DEFLATE_LEVEL_MOST 9u
#define DEFLATE_LEVEL_STORED 10u

    // An input that the caller makes a span at a time. `filled` puts the `bytes` bytes of the input from `from` on into
    // `to`. It runs on the threads of the encoder, many at once. `room` is `room_bytes` bytes that it alone uses for
    // the length of the call [BORROWS]. A span can start a window before its part, and `filled` gives those bytes again
    typedef struct
    {
        void (*filled)(void *context, void *room, unsigned long long from, unsigned long long bytes, unsigned char *to);
        void *context;
        unsigned long long room_bytes;
        unsigned long long in_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
        unsigned int *adler_out;
        unsigned int level;
    } DeflateRequest;

    // The raw deflate stream of the input, and the Adler-32 of the input into `adler_out`. The output has room for
    // deflate_raw_bound bytes, and the stream takes that many at most. The answer is its count of bytes. It is
    // ENGINE_BYTES_ERROR where the output has less room, where the pool has no cell, or where the input passes 2^32 - 2
    // bytes.
    //
    // The input goes in parts of one size, each on a thread. Thus the stream is the same at each count of threads. No
    // cell holds the whole input
    long long deflate_raw_encode(const DeflateRequest *request);

    // The strategies of zlib's deflateInit2, by zlib's own numbers
#define DEFLATE_ZLIB_DEFAULT 0u
#define DEFLATE_ZLIB_FILTERED 1u
#define DEFLATE_ZLIB_HUFFMAN_ONLY 2u
#define DEFLATE_ZLIB_RLE 3u
#define DEFLATE_ZLIB_FIXED 4u

    // the result of deflate_zlib_encode where the stream it writes is not the one it must match
#define DEFLATE_ZLIB_DIFFERS (-2LL)

    // The settings zlib takes in deflateInit2: a level from 1 to 9, a memLevel from 1 to 9, the window's bits from 8
    // to 15, and a strategy. A file's zlib stream comes back byte for byte only from the settings that wrote it
    typedef struct
    {
        unsigned int level;
        unsigned int memory_level;
        unsigned int window_bits;
        unsigned int strategy;
    } DeflateZlibRecipe;

    // The bytes `in` as a zlib stream (RFC 1950) into `out`, as zlib 1.3.1 writes them under `recipe` with the input
    // whole. `against`, where not EMBED_NULL, holds the stream the writer must give, and bytes past it may follow. The
    // writer then stops at the first byte that differs, and `out` may be EMBED_NULL
    typedef struct
    {
        const unsigned char *in;
        unsigned long long in_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
        const unsigned char *against;
        unsigned long long against_bytes;
        DeflateZlibRecipe recipe;
    } DeflateZlibRequest;

    // The bytes of the stream, or DEFLATE_ZLIB_DIFFERS where it is not the start of `against`. ENGINE_BYTES_ERROR
    // marks a request out of range, no memory, or a stream past `out_capacity`
    long long deflate_zlib_encode(const DeflateZlibRequest *request);

#ifdef __cplusplus
}
#endif

#endif
