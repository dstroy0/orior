// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_schedule.cpp
 * @brief The message schedule on its own: a linear code with carry corrections, and what it leaks.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A projection on the compression function dies by round 10 of 128. The schedule is a
 *       different and weaker object. The only real structural win in Bitcoin mining lives there.
 *       ASICBoost exploits the independence of the schedule from the chaining value, and not any
 *       property of the digest.
 * @note W[t] = W[t-16] + sigma0(W[t-15]) + W[t-7] + sigma1(W[t-2]) for t in [16,64). Both sigma
 *       functions are rotations, shifts and exclusive or. Thus both are GF(2)-linear. Only the three
 *       modular additions leave that basis. Replace them with exclusive or, and the whole expansion
 *       becomes a linear map from 512 bits to 2048: a code with a weight distribution.
 * @note Four questions. First, is the linearity claim true? Second, how much do the carries
 *       actually matter? Third, what does a single input bit weigh on the output?
 * @note That weight decides whether good differential characteristics exist. Fourth, in the mining case, twelve
 *       of sixteen input words are literal constants. How much of the expansion is then free?
 */

#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_bound.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

int g_checks_run = 0;
int g_checks_failed = 0;

/**
 * @brief Records one check and prints it.
 *
 * @param[in] name   The name of the check.
 * @param[in] passed Whether the check passed.
 * @param[in] detail The observed result, printed on failure.
 */
void check(const char *name, bool passed, const char *detail = "")
{
    g_checks_run += 1;
    if (passed)
    {
        mmgr_line_put(platform_line_out(), "  [PASS] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
    }
    else
    {
        g_checks_failed += 1;
        mmgr_line_put(platform_line_out(), "  [FAIL] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
        if (detail[0] != '\0')
        {
            mmgr_line_put(platform_line_out(), "         ");
            mmgr_line_put(platform_line_out(), detail);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }
}

/**
 * @brief Rotates a word right.
 *
 * @param[in] value    Word to rotate.
 * @param[in] distance How far.
 * @return             The rotated word.
 */
embed_u32 rotate_right(embed_u32 value, unsigned distance)
{
    distance &= 31u;
    return (distance == 0u) ? value : ((value >> distance) | (value << (32u - distance)));
}

/** @brief The schedule's low spreading function. Rotations, a shift and exclusive or only. */
embed_u32 spread_low(embed_u32 value)
{
    return rotate_right(value, 7u) ^ rotate_right(value, 18u) ^ (value >> 3u);
}

/** @brief The schedule's high spreading function. Rotations, a shift and exclusive or only. */
embed_u32 spread_high(embed_u32 value)
{
    return rotate_right(value, 17u) ^ rotate_right(value, 19u) ^ (value >> 10u);
}

/**
 * @brief Expands sixteen words to sixty-four, the way the standard does.
 *
 * @param[in]  block    Sixteen words [BORROWS].
 * @param[out] schedule Sixty-four words [BORROWS].
 */
void expand_real(const embed_u32 *block, embed_u32 *schedule)
{
    for (unsigned slot = 0u; slot < 16u; slot += 1u)
    {
        schedule[slot] = block[slot];
    }
    for (unsigned slot = 16u; slot < 64u; slot += 1u)
    {
        schedule[slot] = spread_high(schedule[slot - 2u]) + schedule[slot - 7u] + spread_low(schedule[slot - 15u]) +
                         schedule[slot - 16u];
    }
}

/**
 * @brief Expands sixteen words to sixty-four with every addition replaced by exclusive or.
 *
 * @param[in]  block    Sixteen words [BORROWS].
 * @param[out] schedule Sixty-four words [BORROWS].
 * @note This is the GF(2)-linear approximation of the schedule. It is not SHA-256, and must never
 *       hash anything. It gives a linear object to measure the real expansion against.
 */
void expand_linear(const embed_u32 *block, embed_u32 *schedule)
{
    for (unsigned slot = 0u; slot < 16u; slot += 1u)
    {
        schedule[slot] = block[slot];
    }
    for (unsigned slot = 16u; slot < 64u; slot += 1u)
    {
        schedule[slot] = spread_high(schedule[slot - 2u]) ^ schedule[slot - 7u] ^ spread_low(schedule[slot - 15u]) ^
                         schedule[slot - 16u];
    }
}

/**
 * @brief Counts set bits across a schedule's expanded portion.
 *
 * @param[in] schedule Sixty-four words [BORROWS].
 * @return             Hamming weight of words 16 through 63.
 */
unsigned expanded_weight(const embed_u32 *schedule)
{
    unsigned weight = 0u;

    for (unsigned slot = 16u; slot < 64u; slot += 1u)
    {
        weight += (unsigned)__builtin_popcount(schedule[slot]);
    }
    return weight;
}

/**
 * @brief Confirms the linearity claim the rest of the file depends on.
 */
void check_linearity()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  0. Control. Are sigma0 and sigma1 really GF(2)-linear?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    bool low_linear = true;
    bool high_linear = true;
    bool expansion_linear = true;

    for (unsigned trial = 0u; trial < 200000u; trial += 1u)
    {
        const embed_u32 left = table_draw_next(&generator);
        const embed_u32 right = table_draw_next(&generator);

        if (spread_low(left ^ right) != (spread_low(left) ^ spread_low(right)))
        {
            low_linear = false;
        }
        if (spread_high(left ^ right) != (spread_high(left) ^ spread_high(right)))
        {
            high_linear = false;
        }
    }

    // The linearized expansion must itself be linear as a whole map, and not only in its parts.
    for (unsigned trial = 0u; trial < 20000u; trial += 1u)
    {
        embed_u32 left_block[16];
        embed_u32 right_block[16];
        embed_u32 sum_block[16];

        for (unsigned slot = 0u; slot < 16u; slot += 1u)
        {
            left_block[slot] = table_draw_next(&generator);
            right_block[slot] = table_draw_next(&generator);
            sum_block[slot] = left_block[slot] ^ right_block[slot];
        }

        embed_u32 left_schedule[64];
        embed_u32 right_schedule[64];
        embed_u32 sum_schedule[64];
        expand_linear(left_block, left_schedule);
        expand_linear(right_block, right_schedule);
        expand_linear(sum_block, sum_schedule);

        for (unsigned slot = 0u; slot < 64u; slot += 1u)
        {
            if (sum_schedule[slot] != (left_schedule[slot] ^ right_schedule[slot]))
            {
                expansion_linear = false;
            }
        }
    }

    check("sigma0 is GF(2)-linear", low_linear);
    check("sigma1 is GF(2)-linear", high_linear);
    check("the xor-linearised expansion is linear as a whole map", expansion_linear);
    mmgr_line_put(platform_line_out(),
                  "\n  So the only thing standing between the schedule and a linear code is the\n");
    mmgr_line_put(platform_line_out(), "  three modular additions per word. Section 2 measures what they are worth.\n");
}

/**
 * @brief Measures how far the real expansion departs from its linear approximation.
 */
void measure_carry_cost()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. How much do the carries actually matter?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Real expansion against the xor-linearised one, same input. Agreement per\n");
    mmgr_line_put(platform_line_out(), "  expanded word, and the Hamming distance between the two full expansions.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 100000u;
    embed_u64 word_matches[64] = {0u};
    embed_u64 distance_total = 0u;

    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        embed_u32 block[16];
        for (unsigned slot = 0u; slot < 16u; slot += 1u)
        {
            block[slot] = table_draw_next(&generator);
        }

        embed_u32 real_schedule[64];
        embed_u32 linear_schedule[64];
        expand_real(block, real_schedule);
        expand_linear(block, linear_schedule);

        for (unsigned slot = 16u; slot < 64u; slot += 1u)
        {
            if (real_schedule[slot] == linear_schedule[slot])
            {
                word_matches[slot] += 1u;
            }
            distance_total += (embed_u64)__builtin_popcount(real_schedule[slot] ^ linear_schedule[slot]);
        }
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "word", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "exact agreement", 18u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), "\n");
    const unsigned listed_slot[] = {16u, 17u, 18u, 20u, 24u, 32u, 48u, 63u};
    for (unsigned slot : listed_slot)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(slot), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)word_matches[slot] / (double)trials), 4u, 17u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "%\n");
    }

    const double mean_distance = (double)distance_total / (double)trials;
    mmgr_line_put(platform_line_out(), "\n  mean Hamming distance over words 16-63 : ");
    mmgr_line_fixed(platform_line_out(), (double)(mean_distance), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " of 1536 bits (");
    mmgr_line_fixed(platform_line_out(), (double)(100.0 * mean_distance / 1536.0), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%)\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Agreement is zero from the very first expanded word, and the mean distance\n");
    mmgr_line_put(platform_line_out(),
                  "  is 50% of the bits, which is what two unrelated values give. W[16] already\n");
    mmgr_line_put(platform_line_out(), "  sums four dense random words, and four random addends almost never sum\n");
    mmgr_line_put(platform_line_out(), "  without a carry anywhere. So on dense inputs the linear approximation is\n");
    mmgr_line_put(platform_line_out(), "  worth nothing, immediately, not gradually.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  That is the wrong test for the question that matters, and section 1b is the\n");
    mmgr_line_put(platform_line_out(),
                  "  right one. Cryptanalysis does not approximate the schedule on dense values.\n");
    mmgr_line_put(platform_line_out(), "  It tracks a sparse difference, and a modular sum carries a low-weight xor\n");
    mmgr_line_put(platform_line_out(), "  difference far more faithfully than it carries a dense value.\n");
}

/**
 * @brief The differential form of the same question: the form that attacks actually ask.
 *
 * @note Section 1 measures whether the real expansion equals its linear approximation on dense
 *       inputs. It does not, at any word. But a differential attack never needs that. It needs the
 *       *difference* of the real expansion, under a sparse input difference, to match the difference
 *       of the linear code. A modular addition keeps a low-weight xor difference with probability
 *       far above chance. This measures where that stops, by difference weight.
 */
void measure_differential_fidelity()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1b. Sparse differences: where the linear code still describes it\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Input difference of weight w applied to W[3], the nonce word. How often does\n");
    mmgr_line_put(platform_line_out(),
                  "  the real expansion's difference equal the linear code's prediction, exactly,\n");
    mmgr_line_put(platform_line_out(),
                  "  across the expanded words? This is the probability a characteristic holds.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 200000u;

    mmgr_line_put(platform_line_out(),
                  "\n  Measured from W[18], which is the first expanded word the nonce reaches.\n");
    mmgr_line_put(platform_line_out(),
                  "  W[16] and W[17] do not depend on W[3] at all, so their difference is zero on\n");
    mmgr_line_put(platform_line_out(),
                  "  both sides and any test including them reports a perfect 100% that is really\n");
    mmgr_line_put(platform_line_out(), "  zero equals zero. An earlier version of this table did exactly that.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "weight", 8u);
    for (unsigned slot = 18u; slot <= 24u; slot += 1u)
    {
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(slot), 8u);
    }
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    for (unsigned slot = 18u; slot <= 24u; slot += 1u)
    {
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------", 8u);
    }
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned weight = 1u; weight <= 4u; weight += 1u)
    {
        unsigned held_at[25] = {0u};
        unsigned held_short = 0u;
        unsigned held_long = 0u;

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 difference = 0u;
            unsigned placed = 0u;
            while (placed < weight)
            {
                const embed_u32 bit = (1u << (table_draw_next(&generator) % 32u));
                if ((difference & bit) == 0u)
                {
                    difference |= bit;
                    placed += 1u;
                }
            }

            embed_u32 block_one[16];
            embed_u32 block_two[16];
            for (unsigned slot = 0u; slot < 16u; slot += 1u)
            {
                block_one[slot] = table_draw_next(&generator);
                block_two[slot] = block_one[slot];
            }
            block_two[3] ^= difference;

            embed_u32 real_one[64];
            embed_u32 real_two[64];
            embed_u32 linear_one[64];
            embed_u32 linear_two[64];
            expand_real(block_one, real_one);
            expand_real(block_two, real_two);
            expand_linear(block_one, linear_one);
            expand_linear(block_two, linear_two);

            // Cumulative: the characteristic holds through this word only if it holds at every word
            // up to it. A multi-round characteristic actually requires that.
            bool still_holding = true;
            for (unsigned slot = 18u; slot <= 24u; slot += 1u)
            {
                if ((real_one[slot] ^ real_two[slot]) != (linear_one[slot] ^ linear_two[slot]))
                {
                    still_holding = false;
                }
                if (still_holding)
                {
                    held_at[slot] += 1u;
                }
            }
        }

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(weight), 8u);
        for (unsigned slot = 18u; slot <= 24u; slot += 1u)
        {
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)held_at[slot] / (double)trials), 3u, 7u,
                            EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "%");
        }
        mmgr_line_put(platform_line_out(), "\n");
        (void)held_short;
        (void)held_long;
    }

    mmgr_line_put(platform_line_out(),
                  "\n  This is the real shape of the object. On dense values the linear code is\n");
    mmgr_line_put(platform_line_out(),
                  "  useless from word 16. On a sparse difference it describes the first couple of\n");
    mmgr_line_put(platform_line_out(),
                  "  expanded words with high probability and then decays. That decay rate is what\n");
    mmgr_line_put(platform_line_out(),
                  "  a characteristic search is fighting, and it is why published attacks reach the\n");
    mmgr_line_put(platform_line_out(), "  round counts they do and no further.\n");
}

/**
 * @brief Measures what one input bit weighs on the expansion, which decides characteristic search.
 */
void measure_weight_profile()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. What does one input bit weigh on the output?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  In the linearised code a single input bit produces a fixed output difference,\n");
    mmgr_line_put(platform_line_out(), "  so its weight is exact instead of sampled. A low weight would be a usable\n");
    mmgr_line_put(platform_line_out(), "  differential characteristic. Random would be about 768 of 1536.\n");

    unsigned lowest = 0xFFFFFFFFu;
    unsigned highest = 0u;
    unsigned lowest_word = 0u;
    unsigned lowest_bit = 0u;
    embed_u64 weight_total = 0u;

    for (unsigned word = 0u; word < 16u; word += 1u)
    {
        for (unsigned bit = 0u; bit < 32u; bit += 1u)
        {
            embed_u32 block[16];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = block, .bytes = EMBED_SIZEOF(block), .val = 0);
            block[word] = (1u << bit);

            embed_u32 schedule[64];
            expand_linear(block, schedule);
            const unsigned weight = expanded_weight(schedule);

            weight_total += weight;
            if (weight < lowest)
            {
                lowest = weight;
                lowest_word = word;
                lowest_bit = bit;
            }
            highest = bench_max(highest, weight);
        }
    }

    mmgr_line_put(platform_line_out(), "\n  over all 512 single-bit input differences:\n");
    mmgr_line_put(platform_line_out(), "    lowest weight  : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(lowest), 1u);
    mmgr_line_put(platform_line_out(), " bits, at word ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(lowest_word), 1u);
    mmgr_line_put(platform_line_out(), " bit ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(lowest_bit), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "    highest weight : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(highest), 1u);
    mmgr_line_put(platform_line_out(), " bits\n");
    mmgr_line_put(platform_line_out(), "    mean weight    : ");
    mmgr_line_fixed(platform_line_out(), (double)((double)weight_total / 512.0), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " bits of 1536\n");
    mmgr_line_put(platform_line_out(), "\n  The lowest-weight entry is the best single-bit characteristic this code\n");
    mmgr_line_put(platform_line_out(), "  admits, and it is the seed a characteristic search would start from. Note\n");
    mmgr_line_put(platform_line_out(),
                  "  which word it sits in: the later input words feed fewer expansion steps, so\n");
    mmgr_line_put(platform_line_out(),
                  "  they weigh less, and that is a property of the recursion's shape instead of\n");
    mmgr_line_put(platform_line_out(), "  of anything cryptographic.\n");
}

/**
 * @brief The mining case, where twelve of sixteen input words are literal constants.
 */
void measure_mining_schedule()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. The mining schedule. Twelve of sixteen words are constants.\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The header's second block is merkle tail, ntime, nbits, nonce, then padding:\n");
    mmgr_line_put(platform_line_out(),
                  "  W[4] = 0x80000000, W[5..14] = 0, W[15] = 0x280. Only W[0..3] carry anything,\n");
    mmgr_line_put(platform_line_out(), "  and within one job only W[3], the nonce, moves per candidate.\n");

    // Trace which expanded words depend on W[3] at all. Dependency is structural. Thus this is exact.
    bool depends[64];
    for (unsigned slot = 0u; slot < 64u; slot += 1u)
    {
        depends[slot] = (slot == 3u);
    }
    for (unsigned slot = 16u; slot < 64u; slot += 1u)
    {
        depends[slot] = depends[slot - 2u] || depends[slot - 7u] || depends[slot - 15u] || depends[slot - 16u];
    }

    unsigned independent = 0u;
    mmgr_line_put(platform_line_out(), "\n  expanded words independent of the nonce: ");
    for (unsigned slot = 16u; slot < 64u; slot += 1u)
    {
        if (!depends[slot])
        {
            mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(slot), 1u);
            mmgr_line_put(platform_line_out(), " ");
            independent += 1u;
        }
    }
    if (independent == 0u)
    {
        mmgr_line_put(platform_line_out(), "(none)");
    }
    mmgr_line_put(platform_line_out(), "\n");

    unsigned first_dependent_round = 64u;
    for (unsigned slot = 0u; slot < 64u; slot += 1u)
    {
        if (depends[slot])
        {
            first_dependent_round = slot;
            break;
        }
    }

    mmgr_line_put(platform_line_out(), "\n  rounds computable before the nonce is needed : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(first_dependent_round), 1u);
    mmgr_line_put(platform_line_out(), " of 64\n");
    mmgr_line_put(platform_line_out(), "  expanded words precomputable per job         : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(independent), 1u);
    mmgr_line_put(platform_line_out(), " of 48\n");
    mmgr_line_put(platform_line_out(), "  total schedule work saved per candidate      : ");
    mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)independent / 48.0), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");

    // Confirm the dependency trace against the real function. Do not trust the recursion alone.
    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    bool trace_correct = true;

    for (unsigned trial = 0u; trial < 4096u; trial += 1u)
    {
        embed_u32 block_one[16];
        embed_u32 block_two[16];
        block_one[0] = table_draw_next(&generator);
        block_one[1] = table_draw_next(&generator);
        block_one[2] = table_draw_next(&generator);
        block_one[3] = table_draw_next(&generator);
        block_one[4] = 0x80000000u;
        for (unsigned slot = 5u; slot < 15u; slot += 1u)
        {
            block_one[slot] = 0u;
        }
        block_one[15] = 0x00000280u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = block_two, .src = block_one, .bytes = EMBED_SIZEOF(block_one));
        block_two[3] = table_draw_next(&generator);

        embed_u32 schedule_one[64];
        embed_u32 schedule_two[64];
        expand_real(block_one, schedule_one);
        expand_real(block_two, schedule_two);

        for (unsigned slot = 16u; slot < 64u; slot += 1u)
        {
            if (!depends[slot] && (schedule_one[slot] != schedule_two[slot]))
            {
                trace_correct = false;
            }
        }
    }
    check("the dependency trace matches the real expansion", trace_correct);

    mmgr_line_put(platform_line_out(),
                  "\n  This is the same structural fact ASICBoost exploits, seen from the other\n");
    mmgr_line_put(platform_line_out(),
                  "  side. ASICBoost holds the whole second block fixed across candidates so the\n");
    mmgr_line_put(platform_line_out(),
                  "  entire expansion is shared. Holding only the nonce variable, as an ordinary\n");
    mmgr_line_put(platform_line_out(), "  miner does, shares whatever the trace above says is independent of it.\n");
}

/**
 * @brief What the finding is worth to the engine in this tree, measured instead of asserted.
 */
void measure_engine_value()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. What this is worth to the engine here\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const unsigned trials = 200000u;
    embed_u32 block[16];
    block[0] = 0xc7f5d74du;
    block[1] = 0xf2b9441au;
    block[2] = 0x42a14695u;
    block[4] = 0x80000000u;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        block[slot] = 0u;
    }
    block[15] = 0x00000280u;

    embed_u32 schedule[64];
    volatile embed_u32 sink = 0u;

    auto started = embed_clock_ns();
    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        block[3] = trial;
        expand_real(block, schedule);
        sink ^= schedule[63];
    }
    auto finished = embed_clock_ns();
    const double full_seconds = ((double)(finished - started) / 1.0e9);

    // Now the same work with the nonce-independent prefix hoisted out of the loop.
    block[3] = 0u;
    expand_real(block, schedule);
    embed_u32 cached[64];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cached, .src = schedule, .bytes = EMBED_SIZEOF(cached));

    started = embed_clock_ns();
    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        embed_u32 working[64];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = working, .src = cached, .bytes = 18u * EMBED_SIZEOF(embed_u32));
        working[3] = trial;
        // Words 16 and 17 are already correct; recompute from 18 onward.
        for (unsigned slot = 18u; slot < 64u; slot += 1u)
        {
            working[slot] = spread_high(working[slot - 2u]) + working[slot - 7u] + spread_low(working[slot - 15u]) +
                            working[slot - 16u];
        }
        sink ^= working[63];
    }
    finished = embed_clock_ns();
    const double hoisted_seconds = ((double)(finished - started) / 1.0e9);

    mmgr_line_put(platform_line_out(), "\n  full expansion per candidate   : ");
    mmgr_line_fixed(platform_line_out(), (double)((full_seconds > 0.0) ? ((double)trials / full_seconds) : 0.0), 0u, 0u,
                    EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " per second\n");
    mmgr_line_put(platform_line_out(), "  with the free prefix hoisted   : ");
    mmgr_line_fixed(platform_line_out(), (double)((hoisted_seconds > 0.0) ? ((double)trials / hoisted_seconds) : 0.0),
                    0u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " per second\n");
    mmgr_line_put(platform_line_out(), "  speedup on the expansion alone : ");
    mmgr_line_fixed(platform_line_out(), (double)((hoisted_seconds > 0.0) ? (full_seconds / hoisted_seconds) : 0.0), 3u,
                    0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "x\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The expansion is roughly half of one compression, and a candidate costs two\n");
    mmgr_line_put(platform_line_out(),
                  "  compressions, so this is worth about a quarter of that speedup end to end.\n");
    mmgr_line_put(platform_line_out(),
                  "  Small, real, and already partly taken by the midstate. It is reported here\n");
    mmgr_line_put(platform_line_out(),
                  "  because a measured small number is worth more than an unmeasured large one.\n");
    (void)sink;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The message schedule as an object in its own right\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    check_linearity();
    measure_carry_cost();
    measure_differential_fidelity();
    measure_weight_profile();
    measure_mining_schedule();
    measure_engine_value();

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_run));
    mmgr_line_put(platform_line_out(), " checks run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
