// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef DICOM_H
#define DICOM_H

#include "../../../src/cu/engine/engine_config.h"
#include "../../exact_types/integers/exact_integer.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // mantissa times ten to the exponent, exactly as the text wrote it
    typedef struct
    {
        OriorExactInteger mantissa;
        long long exponent;
    } DicomDecimal;

    // the bytes of a DICOM file's preamble, before its prefix "DICM" (PS3.10 Sect. 7.1)
#define DICOM_PREAMBLE_BYTES 128u

    int dicom_zip_has_member(const EngineIngestTools *tools, const char *path, const char *member);

    long dicom_describe(const EngineDescribeRequest *request);

    long long dicom_read(const EngineArrayRead *request);

    // the `want` decimals of element (group, tag) in one leaf of a construction set's side bytes; `found` is 0 where
    // the leaf does not contain it. Returns 0 only on an error
    int dicom_side_decimal_list(const EngineSideBytes *side, unsigned long long leaf, unsigned int group,
                                unsigned int tag, unsigned int want, DicomDecimal *out, unsigned int *found,
                                EngineError *error);

    // Writes member `leaf` of a construction set's side bytes again into `out`, byte for byte. The member gets its
    // bytes before its pixels, then the slice's `pixel_bytes` of `pixels` as dicom_read gave them, then its bytes
    // after. A member that the side bytes keep whole takes no pixels. Returns the member's bytes, or -1. The caller
    // checks the CRC-32
    long long dicom_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                                 unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                                 EngineError *error);

#ifdef __cplusplus
}
#endif

#endif
