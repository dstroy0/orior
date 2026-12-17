// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef INFLATE_H
#define INFLATE_H

#include "../../ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long long inflate_raw_decode(const EngineBytesRequest *request);

    long long inflate_zlib_decode(const EngineBytesRequest *request);

    long long inflate_gzip_decode(const EngineBytesRequest *request);

#ifdef __cplusplus
}
#endif

#endif
