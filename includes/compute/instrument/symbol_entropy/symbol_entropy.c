// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_entropy.c: sums over the counts. A block is a number in the base of the alphabet, and its count is at that
// place
#include "symbol_entropy.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

int symbol_collision(const unsigned int *counts, unsigned int width, SymbolCollision *collision)
{
    unsigned long long total = 0ULL;
    unsigned int most = 0u;
    double sum = 0.0;
    *collision = (SymbolCollision){0};
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        total += counts[at];
        most = (counts[at] > most) ? counts[at] : most;
        collision->distinct += (counts[at] != 0u) ? 1u : 0u;
    }
    if (total == 0ULL)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < width; at += 1u)
    {
        const double share = (double)counts[at] / (double)total;
        sum += share * share;
    }
    collision->bits = -arith_log2(sum);
    collision->cut = 1.0 / sum;
    collision->top = (double)most / (double)total;
    return 1;
}

int symbol_blocks(const SymbolBlocksCfg *args, double *bits, unsigned int *seen)
{
    if ((args->order == 0u) || (args->count <= args->order))
    {
        return 0;
    }
    unsigned int places = 1u;
    for (unsigned int at = 0u; at < args->order; at += 1u)
    {
        places *= args->width;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->counts, .bytes = (embed_word)places * EMBED_SIZEOF(unsigned int),
               .val = 0u);
    // The number of a block is that of the block before it, less its first symbol, times the base, and the next symbol
    const unsigned int leading = places / args->width;
    const unsigned int blocks = args->count - args->order + 1u;
    unsigned int number = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        number = ((number % leading) * args->width) + args->symbols[at];
        if ((at + 1u) >= args->order)
        {
            args->counts[number] += 1u;
        }
    }
    double sum = 0.0;
    *seen = 0u;
    for (unsigned int at = 0u; at < places; at += 1u)
    {
        if (args->counts[at] != 0u)
        {
            const double share = (double)args->counts[at] / (double)blocks;
            sum -= share * arith_log2(share);
            *seen += 1u;
        }
    }
    *bits = sum;
    return 1;
}
