// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// family_rules.c: the table of the families, and the cell of two angles
#include "family_rules.h"
#include "base/arith/arith.h"
#include "embed_types.h"
#include "family_rules_table.h"

#define RULES_HALF_TURN 180.0

const unsigned int family_rules_count = (unsigned int)(EMBED_SIZEOF(family_rules) / EMBED_SIZEOF(family_rules[0]));

static unsigned int family_along(double angle, double degrees, unsigned int side)
{
    // Explicit casts of a cell: an angle here is from -180 to 180 degrees, or some deviations past it
    const long long cell = (long long)arith_floor((angle + RULES_HALF_TURN) / degrees) % (long long)side;
    return (unsigned int)((cell < 0LL) ? (cell + (long long)side) : cell);
}

unsigned int family_cell(double phi, double psi, double degrees, unsigned int side)
{
    return (family_along(phi, degrees, side) * side) + family_along(psi, degrees, side);
}
