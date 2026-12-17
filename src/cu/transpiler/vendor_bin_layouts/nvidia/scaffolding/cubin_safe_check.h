// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cubin_safe_check.h: the groups of cases of cubin_safe_check that live in modules of their own.
#ifndef CUBIN_SAFE_CHECK_H
#define CUBIN_SAFE_CHECK_H

#include "../cubin_safe.h"

// The checks that a group of cases ran, and the checks of them that failed
typedef struct CubinSafeCheckCounts
{
    unsigned int checks;
    unsigned int failed;
} CubinSafeCheckCounts;

// Rules 7 and 8, each checked against what it reports of one launch. Each case adds to `counts` and writes one line
void cubin_safe_check_launches(CubinSafeCheckCounts *counts);

// The offset of a constant, assembled against the forms of `machine`. Each case adds to `counts` and writes one line
void cubin_safe_check_constants(const SassMachine *machine, CubinSafeCheckCounts *counts);

#endif
