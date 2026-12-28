// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_symmetry.h: the symmetry operations that a deposit publishes, and its sites carried through each of them.
//
// A CIF file lists the smallest part of a cell, and the operations that make the others. Two elements can be on sites
// that come to one place only after an operation. The loop of the sites alone does not show those.
//
// A translation of 1/3 has no decimal at any count of places. The coordinates here are thus whole numbers of
// 1/24 of the last decimal place. 24 is a multiple of 2, 3, 4, 6 and 8, which are all of the parts that the space
// groups use in their usual settings. An operation with another part is a refusal
#ifndef CRYSTAL_SYMMETRY_H
#define CRYSTAL_SYMMETRY_H
#include "../crystal_deposit/crystal_deposit.h"

EMBED_BEGIN_DECLS

#define CRYSTAL_UNITS 24
// The most operations of a deposit. The largest of the space groups has 192
#define CRYSTAL_OPERATIONS 384u
// the most decimal places of a site that the units of an operation leave room for
#define CRYSTAL_SYMMETRY_PLACES 15u

// For each axis, how often each coordinate goes into it, and the translation in units of 1/CRYSTAL_UNITS
typedef struct
{
    int turns[EXACT_PERIOD_AXES][EXACT_PERIOD_AXES];
    int shift[EXACT_PERIOD_AXES];
} CrystalOperation;

typedef enum
{
    CRYSTAL_OPERATION_PART = -1, // a translation whose part does not divide CRYSTAL_UNITS
    CRYSTAL_OPERATION_OTHER = 0, // a text that is no operation
    CRYSTAL_OPERATION_READ = 1
} CrystalOperationAnswer;

// One operation from a text such as "-y,x-y,z+1/3"
CrystalOperationAnswer crystal_operation_read(const char *text, unsigned int length, CrystalOperation *operation);

// The different operations of a deposit in the order that it has them. Where it has none, the answer is the identity
// alone. The answer is their count, or 0 where one of them has another part or the table has no room
unsigned int crystal_operations(const CrystalDeposit *deposit, CrystalOperation operations[CRYSTAL_OPERATIONS]);

// Each site through each operation, inside one cell, in units of 1/CRYSTAL_UNITS of the scale of the sites. `moved` has
// room for the sites times the operations. 1, or 0 where the scale has more than CRYSTAL_SYMMETRY_PLACES places
int crystal_expanded(const CrystalSites *sites, const CrystalOperation *operations, unsigned int count,
                     ExactPoint *moved);

EMBED_END_DECLS
#endif
