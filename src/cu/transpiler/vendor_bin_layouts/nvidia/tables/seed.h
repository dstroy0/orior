// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// seed.h: the seeds that the vendor's instruction set gives where a listing of its compiler writes none. A seed is a
// choice of an instruction to query, and no fact of the part. A form enters the machine file only where the part
// answers for it (P8, Q17).
#ifndef TABLES_SEED_H
#define TABLES_SEED_H

#include "read.h"

#ifdef __cplusplus
extern "C"
{
#endif

// the class of the seed of a wide parameter: the vendor's LDC with no register in its address
#define TABLES_SEED_PARAMETER_CLASS "ldc__RaRZ"

// the place in bank 0 that the seed of a wide parameter reads, c[0x0][0x160]. It is the first parameter of a kernel on
// the part of the listing, the address of the cases of a question
#define TABLES_SEED_PARAMETER_PLACE 0x160ULL

// the register that the seed of a wide parameter writes, the low register of the pair of the wide arrangement
// (WIDE_LOW_REGISTER)
#define TABLES_SEED_PARAMETER_REGISTER 6ULL

// the bytes that the seed of a wide parameter reads, two words
#define TABLES_SEED_PARAMETER_BYTES 8u

    // The seed of a wide parameter, LDC.64 R6, c[0x0][0x160], encoded from the class of `set` into `low` and `high`.
    // Its size is the choice of the size operand of the class that reads 8 bytes. Every other operand takes its
    // default (tables_class_encoded).
    //
    // The return is 1. It is 0 where the set has no such class or the class has no size of 8 bytes. It is also 0
    // where tables_class_encoded refuses the encoding. Then `low` and `high` stay as they were. Where `failed` is not
    // EMBED_NULL, it then points at the name of the class, or at the field or the condition that refused the encoding
    int tables_wide_parameter_seeded(const TablesSet *set, unsigned long long *low, unsigned long long *high,
                                     const char **failed);

#ifdef __cplusplus
}
#endif

#endif
