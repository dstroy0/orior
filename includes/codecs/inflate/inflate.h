// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef INFLATE_H
#define INFLATE_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long long inflate_raw_decode(const EngineBytesRequest *request);

    long long inflate_zlib_decode(const EngineBytesRequest *request);

    long long inflate_gzip_decode(const EngineBytesRequest *request);

    // The bytes that damaged zlib data gives, into `out` of `request`. The read goes up to the first fault of the data,
    // or to the end of the room. The answer is the count of the bytes, 0 for data with no zlib header. The call does
    // not test the sum of the data
    long long inflate_zlib_part(const EngineBytesRequest *request);

#ifdef __cplusplus
}
#endif

#endif
