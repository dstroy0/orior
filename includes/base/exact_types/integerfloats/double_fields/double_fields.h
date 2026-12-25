// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef DOUBLE_FIELDS_H
#define DOUBLE_FIELDS_H

#include "../../../../compute/engine/record/record.h"

// the fields of an IEEE 754 double: its sign, its biased exponent and its mantissa
#define ENGINE_DOUBLE_SIGN_MASK 0x8000000000000000ULL
#define ENGINE_DOUBLE_EXP_MASK 0x7FF0000000000000ULL
#define ENGINE_DOUBLE_MANT_MASK 0x000FFFFFFFFFFFFFULL
#define ENGINE_DOUBLE_SIGN_SHIFT 63u
#define ENGINE_DOUBLE_MANT_BITS 52u
#define ENGINE_DOUBLE_EXP_BITS 11u
#define ENGINE_DOUBLE_SIGN_ONE 0x1ULL
#define ENGINE_DOUBLE_EXP_ALL 0x7FFULL
#define ENGINE_DOUBLE_BIAS 1023
#define ENGINE_DOUBLE_BITS 64u
#define ENGINE_DOUBLE_SCALE_MAX ((int)(ENGINE_DOUBLE_EXP_ALL - 1u) - ENGINE_DOUBLE_BIAS - (int)ENGINE_DOUBLE_MANT_BITS)
#define ENGINE_DOUBLE_SCALE_MIN (1 - ENGINE_DOUBLE_BIAS - (int)ENGINE_DOUBLE_MANT_BITS)

// the outputs of double_fields_record's program: sign, exponent and mantissa of member 0, and the merge of member 1
#define DOUBLE_FIELDS_RECORD_OUTPUTS 4u

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct
    {
        union {
            const double val;
            const unsigned long long bits;
        };
        const unsigned long long sign;
        const unsigned long long exp;
        const unsigned long long mant;
    } DoubleFieldsRequest;

    unsigned long long double_fields_sign(const DoubleFieldsRequest *request);

    unsigned long long double_fields_exp(const DoubleFieldsRequest *request);

    unsigned long long double_fields_mant(const DoubleFieldsRequest *request);

    unsigned long long double_fields_merge(const DoubleFieldsRequest *request);

    double double_fields_from_bits(const DoubleFieldsRequest *request);

    unsigned long long double_fields_to_bits(const DoubleFieldsRequest *request);

    // the four functions above as one record program, filled into `request` for engine_record_encode
    long double_fields_record(EngineRecordRequest *request);

#ifdef __cplusplus
}
#endif

#endif
