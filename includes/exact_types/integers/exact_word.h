// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_word.h: counts over the bits of one word. The count of the set bits sums the pairs, then the nibbles, then the
// bytes, and one multiply adds the bytes into the top byte. The count is exact on every target, with no instruction of
// any one target
#ifndef EXACT_WORD_H
#define EXACT_WORD_H
#include "embed_compiler_directives.h"

// the count of the set bits of `word`, 0 to 64
EMBED_HOST_DEVICE EMBED_INLINE unsigned int exact_word_population(unsigned long long word)
{
    const unsigned long long pairs = word - ((word >> 1u) & 0x5555555555555555ULL);
    const unsigned long long nibbles = (pairs & 0x3333333333333333ULL) + ((pairs >> 2u) & 0x3333333333333333ULL);
    const unsigned long long bytes = (nibbles + (nibbles >> 4u)) & 0x0F0F0F0F0F0F0F0FULL;
    return (unsigned int)((bytes * 0x0101010101010101ULL) >> 56u);
}

#endif
