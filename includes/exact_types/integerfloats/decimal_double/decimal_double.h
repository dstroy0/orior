// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef DECIMAL_DOUBLE_H
#define DECIMAL_DOUBLE_H

#include "../../../../src/cu/engine/engine_config.h"
#include "../../integers/exact_integer.h"

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct
    {
        long long e2;
        int fits;
        int terminates;
        unsigned long long needed_bits;
    } DecimalDoubleResult;

    typedef struct
    {
        const char *digits;
        size_t digit_count;
        int ex;
        int neg;
        OriorExactInteger *candidate;
        DecimalDoubleResult *result;
        EngineError *error;
    } DecimalDoubleRequest;

    int decimal_double_expand(const DecimalDoubleRequest *request);

#ifdef __cplusplus
}
#endif

#endif
