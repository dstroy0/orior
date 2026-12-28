// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// dispersion.c: one walk of the row adds each gap to its symbol
#include "dispersion.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

void dispersion_counted(const unsigned int *symbols, unsigned int count, unsigned int distinct, DispersionUses *uses)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = uses, .bytes = (embed_word)distinct * EMBED_SIZEOF(DispersionUses),
               .val = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        DispersionUses *const one = &uses[symbols[at]];
        const unsigned long long gap = (one->count != 0u) ? (at - one->last) : 0ULL;
        one->gaps += gap;
        one->squares += gap * gap;
        one->last = at;
        one->count += 1u;
    }
}

double dispersion_of(const DispersionUses *uses, unsigned int least)
{
    if ((uses->count < 2u) || (uses->count < least))
    {
        return DISPERSION_NONE;
    }
    const double count = (double)uses->count - 1.0;
    const double mean = (double)uses->gaps / count;
    return arith_root(arith_max(((double)uses->squares / count) - (mean * mean), 0.0)) / mean;
}
