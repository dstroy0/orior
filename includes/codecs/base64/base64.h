// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// base64.h: the decode and the encode of base64 (RFC 4648, section 4). The decode passes over blanks. It stops its
// digits at the first pad, and a digit after a pad is an error. A data url of an SVG image and the data of a layer of a
// Tiled map come through it. The encode pads its last group, and it puts no line end
#ifndef BASE64_H
#define BASE64_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The most bytes that `in_bytes` bytes of base64 decode to, for the cell of the caller
    unsigned long long base64_decode_bound(unsigned long long in_bytes);

    // The bytes of the base64 of `in` into `out`, their count the answer. ENGINE_BYTES_ERROR for a byte that base64
    // does not hold, a digit after a pad, or an `out` too small (base64.c)
    long long base64_decode(const EngineBytesRequest *request);

    // the bytes of the base64 of `in_bytes` bytes, with its pads
    unsigned long long base64_encode_bound(unsigned long long in_bytes);

    // The bytes of `in` as base64 into `out`, their count the answer. That count is always base64_encode_bound of the
    // input. ENGINE_BYTES_ERROR for an `out` too small, and the call then writes nothing (base64.c)
    long long base64_encode(const EngineBytesRequest *request);

#ifdef __cplusplus
}
#endif

#endif
