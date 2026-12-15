// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef TIFF_H
#define TIFF_H

#include "../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long tiff_describe(const EngineDescribeRequest *request);

    long long tiff_read(const EngineArrayRead *request);

    // The file of leaf `leaf` written again from the array that tiff_read gave and the side bytes that it filled.
    // Returns the file's bytes, or -1
    long long tiff_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                                unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                                EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
