// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// dispersion.h: how evenly a symbol comes back, as the deviation of the gaps between its uses over their mean.
//
// A symbol at even steps has a low value, and one that comes in bursts has a high one. A value alone says nothing. The
// same symbols in a drawn order keep each count and no place, and the measurement is one value over the other
#ifndef DISPERSION_H
#define DISPERSION_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the uses of one symbol: their count, the last place, the sum of the gaps and that of their squares
typedef struct
{
    unsigned int count;
    unsigned int last;
    unsigned long long gaps;
    unsigned long long squares;
} DispersionUses;

// The uses of each symbol of a row of `count` places into the `distinct` values of `uses`. Each symbol is below
// `distinct`
void dispersion_counted(const unsigned int *symbols, unsigned int count, unsigned int distinct, DispersionUses *uses);

// the value of a symbol with fewer uses than the least
#define DISPERSION_NONE (-1.0)

// The dispersion of one symbol, or DISPERSION_NONE where it has fewer than `least` uses. An estimate from few gaps
// measures how few they are
double dispersion_of(const DispersionUses *uses, unsigned int least);

EMBED_END_DECLS
#endif
