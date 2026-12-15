// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// FITS (Flexible Image Transport System, FITS Standard 4.0): the image of one header and data unit as an array. The
// request's member names the unit by its place in the file, 0 the primary. Without a member the reader takes the
// first image unit that holds data of an element it reads
#ifndef FITS_H
#define FITS_H

#include "../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long fits_describe(const EngineDescribeRequest *request);

    long long fits_read(const EngineArrayRead *request);

    // The bridge from a crystal to its FITS parent. It writes the file again from its side bytes and the image's
    // elements, little-endian as the read gave them. The call walks the file's units again from the headers in the side
    // bytes
    long long fits_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                                unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                                EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
