// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef ZSTD_H
#define ZSTD_H

#include "../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long long zstd_decode(const EngineBytesRequest *request);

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
    // `against`, where not NULL, holds the frame the writer must give, and bytes past it may follow. The writer then
    // stops at the first block that differs, and `out` may be NULL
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

#ifdef __cplusplus
}
#endif

#endif
