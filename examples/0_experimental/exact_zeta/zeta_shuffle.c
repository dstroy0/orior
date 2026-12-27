// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file zeta_shuffle.c
 * @brief MT19937 and the shuffle of CPython. zeta_shuffle.h states the rules.
 */
#include "zeta_shuffle.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"

/**
 * @brief Fills the state from one word, by the linear recurrence of MT19937.
 *
 * @param[out] twister The generator [BORROWS].
 * @param[in]  word    The word.
 */
static void twister_init(ZetaTwister *twister, embed_u32 word)
{
    twister->state[0] = word;
    for (int at = 1; at < ZETA_TWISTER_WORDS; at += 1)
    {
        const embed_u32 previous = twister->state[at - 1];
        // The index is below 624, and fits an embed_u32.
        twister->state[at] = (1812433253u * (previous ^ (previous >> 30u))) + (embed_u32)at;
    }
    twister->index = ZETA_TWISTER_WORDS;
}

void twister_seed(ZetaTwister *twister, embed_u32 seed)
{
    // CPython seeds from an int by init_by_array over its 32-bit words. A seed of at most 32 bits is one word.
    const embed_u32 key[1] = {seed};
    const int key_length = 1;
    twister_init(twister, 19650218u);
    int at = 1;
    int key_at = 0;
    for (int count = (ZETA_TWISTER_WORDS > key_length) ? ZETA_TWISTER_WORDS : key_length; count > 0; count -= 1)
    {
        const embed_u32 previous = twister->state[at - 1];
        // The key index is below the key length, and fits an embed_u32.
        twister->state[at] =
            (twister->state[at] ^ ((previous ^ (previous >> 30u)) * 1664525u)) + key[key_at] + (embed_u32)key_at;
        at += 1;
        key_at += 1;
        if (at >= ZETA_TWISTER_WORDS)
        {
            twister->state[0] = twister->state[ZETA_TWISTER_WORDS - 1];
            at = 1;
        }
        if (key_at >= key_length)
        {
            key_at = 0;
        }
    }
    for (int count = ZETA_TWISTER_WORDS - 1; count > 0; count -= 1)
    {
        const embed_u32 previous = twister->state[at - 1];
        // The index is below 624, and fits an embed_u32.
        twister->state[at] = (twister->state[at] ^ ((previous ^ (previous >> 30u)) * 1566083941u)) - (embed_u32)at;
        at += 1;
        if (at >= ZETA_TWISTER_WORDS)
        {
            twister->state[0] = twister->state[ZETA_TWISTER_WORDS - 1];
            at = 1;
        }
    }
    twister->state[0] = 0x80000000u;
    twister->index = ZETA_TWISTER_WORDS;
}

/**
 * @brief The next 32-bit word of the generator, with the temper of MT19937.
 *
 * @param[in,out] twister The generator [BORROWS].
 * @return                The word.
 */
static embed_u32 twister_next(ZetaTwister *twister)
{
    static const embed_u32 matrix[2] = {0u, 0x9908B0DFu};
    if (twister->index >= ZETA_TWISTER_WORDS)
    {
        for (int at = 0; at < ZETA_TWISTER_WORDS; at += 1)
        {
            const embed_u32 word =
                (twister->state[at] & 0x80000000u) | (twister->state[(at + 1) % ZETA_TWISTER_WORDS] & 0x7FFFFFFFu);
            twister->state[at] = twister->state[(at + 397) % ZETA_TWISTER_WORDS] ^ (word >> 1u) ^ matrix[word & 1u];
        }
        twister->index = 0;
    }
    embed_u32 value = twister->state[twister->index];
    twister->index += 1;
    value ^= value >> 11u;
    value ^= (value << 7u) & 0x9D2C5680u;
    value ^= (value << 15u) & 0xEFC60000u;
    value ^= value >> 18u;
    return value;
}

double twister_random(ZetaTwister *twister)
{
    const embed_u32 high = twister_next(twister) >> 5u;
    const embed_u32 low = twister_next(twister) >> 6u;
    return (((double)high * 67108864.0) + (double)low) * (1.0 / 9007199254740992.0);
}

embed_u32 twister_below(ZetaTwister *twister, embed_u32 bound)
{
    // No draw lies below 0, and the shift below would be by the word's 32 bits. The shuffle links apart from
    // zeta_exact.c. It stops through the platform itself
    if (bound == 0u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  a draw below 0 asked of the twister");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        platform_process_ended(2);
    }
    embed_u32 bits = 0u;
    for (embed_u32 rest = bound; rest != 0u; rest >>= 1u)
    {
        bits += 1u;
    }
    for (;;)
    {
        const embed_u32 draw = twister_next(twister) >> (32u - bits);
        if (draw < bound)
        {
            return draw;
        }
    }
}

void zeta_permuted(unsigned char *symbols, embed_word count, embed_u32 seed)
{
    ZetaTwister twister;
    twister_seed(&twister, seed);
    twister_shuffle(&twister, symbols, count);
}

void twister_shuffle(ZetaTwister *twister, unsigned char *symbols, embed_word count)
{
    for (embed_word at = count - 1u; (count > 1u) && (at > 0u); at -= 1u)
    {
        // The count of symbols here is small, and the index fits an embed_u32.
        const embed_word other = twister_below(twister, (embed_u32)(at + 1u));
        const unsigned char held = symbols[at];
        symbols[at] = symbols[other];
        symbols[other] = held;
    }
}

embed_word zeta_agreement(const unsigned char *symbols, embed_word count, embed_word lag)
{
    embed_word agreed = 0u;
    for (embed_word at = 0u; (at + lag) < count; at += 1u)
    {
        agreed += (symbols[at] == symbols[at + lag]) ? 1u : 0u;
    }
    return agreed;
}
