// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symbol_entropy.h: the entropy of the symbols of a corpus, from their counts alone and from the counts of their
// blocks.
//
// The collision entropy H2 gives the cost of an anchor. An anchor that knows nothing of its needle lets 2 to the -H2 of
// the places pass. A row of k of them lets 2 to the -k H2 pass.
//
// The entropy of a block of n symbols is a sum of n parts, by the chain rule. Each part is what one order adds to the
// orders below it. The count of the possible blocks outgrows any text, and from some order on the estimate measures the
// size of the sample. A shuffle shows that order, as the entropy of its blocks is n times that of one symbol
#ifndef SYMBOL_ENTROPY_H
#define SYMBOL_ENTROPY_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The bits of H2, 2 to that power, the distinct symbols, and the share of the most common one
typedef struct
{
    double bits;
    double cut;
    unsigned int distinct;
    double top;
} SymbolCollision;

// The collision entropy of the counts of `width` symbols. 1, or 0 where every count is 0
int symbol_collision(const unsigned int *counts, unsigned int width, SymbolCollision *collision);

// Symbols below `width`, and the length of a block. `counts` has room for `width` to the power of the order
typedef struct
{
    const unsigned int *symbols;
    unsigned int count;
    unsigned int width;
    unsigned int order;
    unsigned int *counts;
} SymbolBlocksCfg;

// The entropy of the blocks of one length, in bits, and how many different ones there are. 1, or 0 where the text is no
// longer than a block
int symbol_blocks(const SymbolBlocksCfg *args, double *bits, unsigned int *seen);

EMBED_END_DECLS
#endif
