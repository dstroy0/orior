// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_bits.c: a set of records of a skeleton as one bit for each
#include "skeleton_bits.h"

#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"

int r2d_skeleton_bits_held(const R2dSkeletonBitsCfg *args)
{
    const unsigned int word = args->at / 64u;
    return (word < args->words) && (((args->bits_read[word] >> (args->at % 64u)) & 1ULL) != 0ULL);
}

int r2d_skeleton_bits_any(const R2dSkeletonBitsCfg *args)
{
    unsigned long long any = 0ULL;
    for (unsigned int word = 0u; word < args->words; word += 1u)
    {
        any |= args->bits_read[word];
    }
    return any != 0ULL;
}

int r2d_skeleton_bits_single(const R2dSkeletonBitsCfg *args)
{
    unsigned int filled = 0u;
    unsigned long long pairs = 0ULL;
    for (unsigned int word = 0u; word < args->words; word += 1u)
    {
        const unsigned long long own = args->bits_read[word];
        filled += (own != 0ULL) ? 1u : 0u;
        // A word with its lowest bit gone has a bit left where it had two. A word of 0 wraps, and the mask gives 0
        pairs |= own & (own - 1ULL);
    }
    return (filled == 1u) && (pairs == 0ULL);
}

unsigned int r2d_skeleton_bits_lowest(const R2dSkeletonBitsCfg *args)
{
    unsigned int found = 0xffffffffu;
    for (unsigned int word = args->words; word > 0u; word -= 1u)
    {
        const unsigned long long own = args->bits_read[word - 1u];
        // the count of the zeros under a bit of a word is below 64
        found = (own != 0ULL) ? (((word - 1u) * 64u) + (unsigned int)EMBED_CALL(clz.trail, ClzCfg, .val = own)) : found;
    }
    return found;
}

void r2d_skeleton_bits_moved(const R2dSkeletonBitsCfg *args)
{
    unsigned long long moved[R2D_SKELETON_BITS_WORDS] = {0ULL};
    if (args->words > R2D_SKELETON_BITS_WORDS)
    {
        return;
    }
    for (unsigned int at = 0u; (at < args->count) && ((at / 64u) < args->words); at += 1u)
    {
        const unsigned long long bit = (args->bits[at / 64u] >> (at % 64u)) & 1ULL;
        const unsigned int place = args->places_read[at];
        const int stays = (place / 64u) < args->words;
        moved[stays ? (place / 64u) : 0u] |= stays ? (bit << (place % 64u)) : 0ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->bits, .src = moved,
               .bytes = (embed_word)args->words * EMBED_SIZEOF(moved[0]));
}

void r2d_skeleton_bits_keyed(const R2dSkeletonBitsCfg *args)
{
    for (unsigned int word = 0u; word < args->words; word += 1u)
    {
        args->bits[word] &= ~(args->written ? args->keying[word] : 0ULL);
        args->keying[word] = 0ULL;
    }
}

void r2d_skeleton_bits_alike(const R2dSkeletonBitsCfg *args)
{
    // the words turn where the set does not have the record, and a bit past the last record stays 0
    const unsigned long long turn = r2d_skeleton_bits_held(args) ? 0ULL : ~0ULL;
    for (unsigned int word = 0u; word < args->words; word += 1u)
    {
        const unsigned int before = word * 64u;
        const unsigned int left = (args->count > before) ? (args->count - before) : 0u;
        const unsigned long long own = (left >= 64u) ? ~0ULL : ((1ULL << left) - 1ULL);
        args->bits[word] = (args->bits_read[word] ^ turn) & own;
    }
}
