// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pack_ground.c: the search of a place for a mask. A trial of a place tests a word of pixels at once. A pixel that the
// ground and the mask both have refuses the place. The mask has a run of pixels up to that pixel, and each place that
// keeps the pixel inside the run refuses too. Thus the next trial is past all of them.
//
// A trial begins at the row of the mask that refused the last one, as that row refuses the next place most often
#include "pack_ground.h"

#include "memoria_operor/memoria_operor.h"

// a word with each bit
#define GROUND_WHOLE 0xffffffffffffffffULL

// the bits of a word below the bit `count`, which is from 0 to 64
static embed_u64 ground_below(unsigned int count)
{
    return (count >= PACK_GROUND_BITS) ? GROUND_WHOLE : ((1ULL << count) - 1ULL);
}

// the word `word` of the row `row` of `mask`
static embed_u64 ground_mask_word(const PackMask *mask, unsigned int row, unsigned int word)
{
    if (mask->bits != EMBED_NULL)
    {
        return mask->bits[((embed_word)row * PACK_GROUND_WORDS(mask->width)) + word];
    }
    return ground_below(mask->width - (word * PACK_GROUND_BITS));
}

// the first pixel of the run of `mask` that has the pixel `at` of the row `row`
static unsigned int ground_run(const PackMask *mask, unsigned int row, unsigned int at)
{
    unsigned int word = at / PACK_GROUND_BITS;
    embed_u64 clear = ~ground_mask_word(mask, row, word) & ground_below(at % PACK_GROUND_BITS);
    while ((clear == 0ULL) && (word != 0u))
    {
        word -= 1u;
        clear = ~ground_mask_word(mask, row, word);
    }
    // the count of the zeros over a bit is below 64
    const unsigned int last = (clear != 0ULL) ? (PACK_GROUND_BITS - (unsigned int)__builtin_clzll(clear)) : 0u;
    return (word * PACK_GROUND_BITS) + last;
}

// The pixels that the place `x`, `y` moves on for the row `row` of `mask`, 0 where the row fits there
static unsigned int ground_row_step(const PackGround *ground, const PackMask *mask, unsigned int row, unsigned int x,
                                    unsigned int y)
{
    const unsigned int shift = x % PACK_GROUND_BITS;
    // the row is inside the ground, and the product fits a size
    const embed_u64 *const under =
        ground->bits + ((embed_word)(y + row) * PACK_GROUND_STRIDE(ground->width)) + (x / PACK_GROUND_BITS);
    for (unsigned int word = PACK_GROUND_WORDS(mask->width); word != 0u; word -= 1u)
    {
        // C gives no value for a shift by 64, and thus the high part goes in two shifts
        const embed_u64 taken =
            (under[word - 1u] >> shift) | ((under[word] << 1u) << ((PACK_GROUND_BITS - 1u) - shift));
        const embed_u64 both = taken & ground_mask_word(mask, row, word - 1u);
        if (both != 0ULL)
        {
            // the count of the zeros over the last bit is below 64
            const unsigned int last = (word * PACK_GROUND_BITS) - 1u - (unsigned int)__builtin_clzll(both);
            return (last - ground_run(mask, row, last)) + 1u;
        }
    }
    return 0u;
}

// The pixels that the place `x`, `y` moves on for `mask`, 0 where the mask fits there. `first` is the row that the
// trial begins at, and the row that refuses goes back into it
static unsigned int ground_step(const PackGround *ground, const PackMask *mask, unsigned int x, unsigned int y,
                                unsigned int *first)
{
    unsigned int step = 0u;
    unsigned int row = *first;
    for (unsigned int count = 0u; (step == 0u) && (count < mask->height); count += 1u)
    {
        step = ground_row_step(ground, mask, row, x, y);
        *first = (step != 0u) ? row : *first;
        row = ((row + 1u) < mask->height) ? (row + 1u) : 0u;
    }
    return step;
}

void pack_ground_cleared(const PackGroundCfg *args)
{
    PackGround *const ground = args->ground;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ground->bits, .val = 0u,
               .bytes = (embed_word)ground->height * PACK_GROUND_STRIDE(ground->width) * EMBED_SIZEOF(embed_u64));
}

int pack_ground_fit(const PackGroundCfg *args)
{
    const PackGround *const ground = args->ground_read;
    const PackMask *const mask = &args->mask;
    if ((mask->width > ground->width) || (mask->height > ground->height))
    {
        return 0;
    }
    unsigned int row = 0u;
    for (unsigned int y = 0u; y <= (ground->height - mask->height); y += 1u)
    {
        unsigned int x = 0u;
        while (x <= (ground->width - mask->width))
        {
            const unsigned int step = ground_step(ground, mask, x, y, &row);
            if (step == 0u)
            {
                *args->x_out = x;
                *args->y_out = y;
                return 1;
            }
            x += step;
        }
    }
    return 0;
}

void pack_ground_filled(const PackGroundCfg *args)
{
    const unsigned int first = args->from / PACK_GROUND_BITS;
    const unsigned int last = (args->to - 1u) / PACK_GROUND_BITS;
    for (unsigned int word = first; word <= last; word += 1u)
    {
        const embed_u64 low = (word == first) ? ~ground_below(args->from % PACK_GROUND_BITS) : GROUND_WHOLE;
        const embed_u64 high = (word == last) ? ground_below(args->to - (last * PACK_GROUND_BITS)) : GROUND_WHOLE;
        args->bits[word] |= low & high;
    }
}

// the pixels `from` up to `to` of the row `row` of the mask at `x`, `y` taken from the ground, with their padding
static void ground_run_taken(const PackGroundCfg *args, unsigned int row, unsigned int from, unsigned int to)
{
    PackGround *const ground = args->ground;
    const unsigned int across = ground->padding[0];
    const unsigned int down = ground->padding[1];
    const unsigned int left = args->x + from;
    const unsigned int right = args->x + to + across;
    const unsigned int top = args->y + row;
    // each side is REDDO2D_PNG_SIDE at most, and a padding far below it
    const unsigned int foot = ((top + down + 1u) < ground->height) ? (top + down + 1u) : ground->height;
    for (unsigned int line = (top > down) ? (top - down) : 0u; line < foot; line += 1u)
    {
        EMBED_CALL(pack_ground_filled, PackGroundCfg,
                   .bits = ground->bits + ((embed_word)line * PACK_GROUND_STRIDE(ground->width)),
                   .from = (left > across) ? (left - across) : 0u,
                   .to = (right < ground->width) ? right : ground->width);
    }
}

void pack_ground_taken(const PackGroundCfg *args)
{
    const PackMask *const mask = &args->mask;
    const unsigned int words = PACK_GROUND_WORDS(mask->width);
    for (unsigned int row = 0u; row < mask->height; row += 1u)
    {

        for (unsigned int word = 0u; word < words; word += 1u)
        {
            embed_u64 left = ground_mask_word(mask, row, word);
            while (left != 0ULL)
            {
                // the first run of the word: its first bit, and the first clear bit after it
                const unsigned int from = (unsigned int)__builtin_ctzll(left);
                const embed_u64 after = ~(left >> from);
                const unsigned int run = (after != 0ULL) ? (unsigned int)__builtin_ctzll(after) : PACK_GROUND_BITS;
                const unsigned int to = ((from + run) < PACK_GROUND_BITS) ? (from + run) : PACK_GROUND_BITS;
                ground_run_taken(args, row, (word * PACK_GROUND_BITS) + from, (word * PACK_GROUND_BITS) + to);
                left &= ~ground_below(to);
            }
        }
    }
}

// the count of the bits of `word`, by sums of pairs, of nibbles and of bytes
static unsigned int ground_bits(embed_u64 word)
{
    const embed_u64 pairs = word - ((word >> 1u) & 0x5555555555555555ULL);
    const embed_u64 nibbles = (pairs & 0x3333333333333333ULL) + ((pairs >> 2u) & 0x3333333333333333ULL);
    const embed_u64 bytes = (nibbles + (nibbles >> 4u)) & 0x0f0f0f0f0f0f0f0fULL;
    // the product wraps past its high byte, which has the sum of the bytes, 64 at most
    return (unsigned int)((bytes * 0x0101010101010101ULL) >> 56u);
}

unsigned long long pack_ground_counted(const PackGroundCfg *args)
{
    const PackMask *const mask = &args->mask;
    if (mask->bits == EMBED_NULL)
    {
        return (unsigned long long)mask->width * mask->height;
    }
    unsigned long long count = 0ULL;
    const embed_word words = (embed_word)PACK_GROUND_WORDS(mask->width) * mask->height;
    for (embed_word word = 0u; word < words; word += 1u)
    {
        count += ground_bits(mask->bits[word]);
    }
    return count;
}
