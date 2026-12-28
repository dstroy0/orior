// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-x-004
//
// family_rules.h: the families of the corpus on a grid of ten degrees, and the cell of a residue on it.
//
// The table is in family_rules_table.h, and derive_family_rules.c writes that file from the corpus. The families are
// soft parts of one range from proteins with many helices to proteins with many sheets, and no separate kinds
#ifndef FAMILY_RULES_H
#define FAMILY_RULES_H

// the width of a cell in degrees, the cells along an axis, and all of them
#define FAMILY_DEGREES 10.0
#define FAMILY_SIDE 36u
#define FAMILY_CELLS (FAMILY_SIDE * FAMILY_SIDE)
// the most cells of one family in the table
#define FAMILY_QUIRKS 8u

// A cell with more of the family than of the whole corpus. It has the part of the family there, that of the corpus, and
// the first less the second. A family with fewer of them has zeros at its end
typedef struct
{
    unsigned int cell;
    double family;
    double corpus;
    double excess;
} FamilyQuirk;

// how many proteins a family has, and its cells with the largest excess first
typedef struct
{
    unsigned int members;
    FamilyQuirk quirks[FAMILY_QUIRKS];
} ProteinFamily;

extern const ProteinFamily family_rules[];
extern const unsigned int family_rules_count;

// The cell of two angles in degrees on a grid with cells `degrees` wide and `side` of them along an axis
unsigned int family_cell(double phi, double psi, double degrees, unsigned int side);

#endif
