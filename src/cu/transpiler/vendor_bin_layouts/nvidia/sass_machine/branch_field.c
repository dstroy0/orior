// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// branch_field.c: the distance field of a branch. The assembler, the writer of the machine file and the gate read it.
#include "../sass_machine.h"

// the last bit of the low word. A run of the distance goes past it into the high word
#define BRANCH_FIELD_LOW_LAST 63u

int sass_branch_run(unsigned int first, unsigned int last)
{
    return (first == SASS_BRANCH_FIRST) && (last >= BRANCH_FIELD_LOW_LAST);
}

long long sass_branch_distance(unsigned long long low, unsigned long long high)
{
    // the distance starts in the low word and goes on into the high word
    const unsigned long long field =
        ((low >> SASS_BRANCH_FIRST) | (high << (64u - SASS_BRANCH_FIRST))) & ((1ULL << SASS_BRANCH_BITS) - 1ULL);
    const unsigned long long sign = 1ULL << (SASS_BRANCH_BITS - 1u);
    // Explicit cast takes the field as a signed count. The subtraction carries its sign bit up through the word
    return (long long)((field ^ sign) - sign) * (long long)SASS_BRANCH_STEP;
}
