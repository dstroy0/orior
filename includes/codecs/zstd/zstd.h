// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ZSTD_H
#define ZSTD_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long long zstd_decode(const EngineBytesRequest *request);

    // The bytes of a frame's file from `at` into `into`, `count` of them at most. The answer is the count it gave, or
    // -1 for an error
    typedef long long (*ZstdStreamFetch)(void *context, unsigned long long at, unsigned char *into,
                                         unsigned long long count);

    // A decode of one zstd frame a block at a time. It holds the frame's window, the coded bytes of one block, and the
    // decoder's state alone, and never the frame or its content whole. `fetch` gives the frame's bytes. The content
    // goes out in order: `given` counts the bytes that it gave, and `shift` the bytes that left the window
    typedef struct
    {
        void *state;
        unsigned char *window;
        unsigned long long capacity;
        unsigned char *coded;
        unsigned long long coded_held;
        unsigned long long coded_used;
        ZstdStreamFetch fetch;
        void *context;
        unsigned long long fetched;
        unsigned long long window_bytes;
        unsigned long long given;
        unsigned long long shift;
        int last;
    } ZstdStream;

    // The stream begun on the frame that `fetch` gives from its first byte. A frame with a checksum, a dictionary or
    // a skippable frame has no stream. 0, or -1 where the frame has none or the pool has no room
    long zstd_stream_begun(ZstdStream *stream, ZstdStreamFetch fetch, void *context);

    // The next `count` bytes of the content into `out`, or past them where `out` is EMBED_NULL. The answer is the
    // count, or -1 where the frame ends first or a block is not valid
    long long zstd_stream_read(ZstdStream *stream, unsigned char *out, unsigned long long count);

    // The cells of the stream back to the pool
    void zstd_stream_released(ZstdStream *stream);

    // The most bytes that the frame of `in_bytes` bytes takes, where each block of it goes raw
    unsigned long long zstd_encode_bound(unsigned long long in_bytes);

    // The bytes of `in` as one frame into `out`, its count the answer. ENGINE_BYTES_ERROR where `out` is too small or
    // the pool cannot meet the cells of the search (zstd_encode.c)
    long long zstd_encode(const EngineBytesRequest *request);

    // the result of zstd_libzstd_encode where the frame it writes is not the one it must match
#define ZSTD_LIBZSTD_DIFFERS (-2LL)
    // The settings of libzstd's ZSTD_compress that a frame records: the level, 0 for libzstd's default, and 1 where
    // a checksum ends the frame. A file's frame comes back byte for byte only from the settings that wrote it
    typedef struct
    {
        int level;
        unsigned int checksum;
    } ZstdLibzstdRecipe;
    // The bytes `in` as one zstd frame into `out`, as libzstd 1.5.6 writes them under `recipe` with the input whole.
    // `against`, where not EMBED_NULL, holds the frame the writer must give, and bytes past it may follow. The writer
    // then stops at the first block that differs, and `out` may be EMBED_NULL
    typedef struct
    {
        const unsigned char *in;
        unsigned long long in_bytes;
        unsigned char *out;
        unsigned long long out_capacity;
        const unsigned char *against;
        unsigned long long against_bytes;
        ZstdLibzstdRecipe recipe;
    } ZstdLibzstdRequest;
    // The bytes of the frame, or ZSTD_LIBZSTD_DIFFERS where it is not the start of `against`. ENGINE_BYTES_ERROR marks
    // a request out of range, a level whose search has no writer here, no memory, or a frame past `out_capacity`
    // (zstd_libzstd.c)
    long long zstd_libzstd_encode(const ZstdLibzstdRequest *request);

    // A frame of `in_bytes` bytes as zstd_libzstd_encode writes it, coded as its bytes come a piece at a time. The
    // stream holds the window of the search and one block more, and never the input whole. The frame goes to `out`
    typedef struct
    {
        void *state;
    } ZstdLibzstdStream;

    // The stream begun for an input of `in_bytes` bytes under `recipe`. A recipe with a checksum has no stream, since
    // the checksum covers the input whole. 0, or -1 for a request out of range or no room in the pool
    long zstd_libzstd_stream_begun(ZstdLibzstdStream *stream, unsigned long long in_bytes, ZstdLibzstdRecipe recipe,
                                   unsigned char *out, unsigned long long out_capacity);

    // The next `count` bytes of the input, coded as far as whole blocks reach. 0, or -1 where the input passes
    // `in_bytes`
    long zstd_libzstd_stream_put(ZstdLibzstdStream *stream, const unsigned char *bytes, unsigned long long count);

    // The frame's end after the last byte of the input. The answer is the frame's bytes, or ENGINE_BYTES_ERROR where
    // the input fell short or the frame passed `out_capacity`. The stream's cells go back
    long long zstd_libzstd_stream_ended(ZstdLibzstdStream *stream);

    // The stream's cells back to the pool, ended or not
    void zstd_libzstd_stream_released(ZstdLibzstdStream *stream);

    // The bytes of the cells that a stream of `in_bytes` bytes at `level` takes, and the window of its frame
    unsigned long long zstd_libzstd_stream_held(unsigned long long in_bytes, int level);
    unsigned long long zstd_libzstd_window(unsigned long long in_bytes, int level);

    // The bytes of the cells that a decode stream takes for a frame of the window `window_bytes`
    unsigned long long zstd_stream_held(unsigned long long window_bytes);

#ifdef __cplusplus
}
#endif

#endif
