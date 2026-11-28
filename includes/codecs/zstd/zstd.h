// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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

#ifdef __cplusplus
}
#endif

#endif
