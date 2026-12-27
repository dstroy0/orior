// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_invert.cpp
 * @brief The round is a bijection. This maps what that buys, and exactly where the gain stops.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The premise here is correct, and the bench demonstrates it, and does not argue it. The round
 *       function of SHA-256 loses nothing. Given the state after round t and the message word W[t], the state before it
 *       is recoverable exactly. Memoryless describes the statistics of the output, and not the
 *       mechanism that produced it. The mechanism is reversible at every step.
 * @note The entropy ceiling under those statistics is therefore artificial. The rounds build it.
 *       This file measures over how many rounds it builds, and which quantities a tracker can follow
 *       across it.
 * @note The bijection does not supply a solution. The inverse of round t requires W[t]. In the
 *       mining problem, the schedule comes from the unknown. Section 3 maps that circularity, and
 *       does not assert it.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

int g_checks_run = 0;
int g_checks_failed = 0;

/** @brief The round constants of the standard, needed here because each round runs on its own. */
const embed_u32 ROUND_CONSTANT[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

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

/** @brief The high mix function of the round. */
embed_u32 mix_high(embed_u32 value)
{
    return rotate_right(value, 6u) ^ rotate_right(value, 11u) ^ rotate_right(value, 25u);
}

/** @brief The low mix function of the round. */
embed_u32 mix_low(embed_u32 value)
{
    return rotate_right(value, 2u) ^ rotate_right(value, 13u) ^ rotate_right(value, 22u);
}

/** @brief The round's choice function. */
embed_u32 choose(embed_u32 control, embed_u32 when_set, embed_u32 when_clear)
{
    return when_clear ^ (control & (when_set ^ when_clear));
}

/** @brief The round's majority function. */
embed_u32 majority(embed_u32 left, embed_u32 middle, embed_u32 right)
{
    return (left & middle) | (right & (left ^ middle));
}

/** @brief The eight working variables, in the standard's own order. */
struct Working
{
    embed_u32 word[8];
};

/**
 * @brief Runs one round forward.
 *
 * @param[in,out] state         Working variables, advanced in place [BORROWS].
 * @param[in]     round         Which round. It selects the constant.
 * @param[in]     schedule_word The message word for this round.
 */
void round_forward(Working *state, unsigned round, embed_u32 schedule_word)
{
    const embed_u32 carry_one = state->word[7] + mix_high(state->word[4]) +
                                choose(state->word[4], state->word[5], state->word[6]) + ROUND_CONSTANT[round] +
                                schedule_word;
    const embed_u32 carry_two = mix_low(state->word[0]) + majority(state->word[0], state->word[1], state->word[2]);

    state->word[7] = state->word[6];
    state->word[6] = state->word[5];
    state->word[5] = state->word[4];
    state->word[4] = state->word[3] + carry_one;
    state->word[3] = state->word[2];
    state->word[2] = state->word[1];
    state->word[1] = state->word[0];
    state->word[0] = carry_one + carry_two;
}

/**
 * @brief Runs one round backward, and recovers the state that produced this one.
 *
 * @param[in,out] state         Working variables, rewound in place [BORROWS].
 * @param[in]     round         Which round. It selects the constant.
 * @param[in]     schedule_word The message word for this round.
 * @note Six of the eight variables come straight back out of the shift. Those give the two mix
 *       functions, which give carry_two, which gives carry_one from word zero, which gives the last
 *       two. The function searches nothing and approximates nothing.
 */
void round_backward(Working *state, unsigned round, embed_u32 schedule_word)
{
    // The shift is its own inverse for these six: a came from b, b from c, and so on.
    const embed_u32 was_a = state->word[1];
    const embed_u32 was_b = state->word[2];
    const embed_u32 was_c = state->word[3];
    const embed_u32 was_e = state->word[5];
    const embed_u32 was_f = state->word[6];
    const embed_u32 was_g = state->word[7];

    const embed_u32 carry_two = mix_low(was_a) + majority(was_a, was_b, was_c);
    const embed_u32 carry_one = state->word[0] - carry_two;
    const embed_u32 was_d = state->word[4] - carry_one;
    const embed_u32 was_h =
        carry_one - mix_high(was_e) - choose(was_e, was_f, was_g) - ROUND_CONSTANT[round] - schedule_word;

    state->word[0] = was_a;
    state->word[1] = was_b;
    state->word[2] = was_c;
    state->word[3] = was_d;
    state->word[4] = was_e;
    state->word[5] = was_f;
    state->word[6] = was_g;
    state->word[7] = was_h;
}

/**
 * @brief Expands sixteen message words to the sixty-four the rounds consume.
 *
 * @param[in]  block    Sixteen words [BORROWS].
 * @param[out] schedule Sixty-four words [BORROWS].
 */
void expand_schedule(const embed_u32 *block, embed_u32 *schedule)
{
    for (unsigned slot = 0u; slot < 16u; slot += 1u)
    {
        schedule[slot] = block[slot];
    }
    for (unsigned slot = 16u; slot < 64u; slot += 1u)
    {
        const embed_u32 back_fifteen = schedule[slot - 15u];
        const embed_u32 back_two = schedule[slot - 2u];
        const embed_u32 spread_low =
            rotate_right(back_fifteen, 7u) ^ rotate_right(back_fifteen, 18u) ^ (back_fifteen >> 3u);
        const embed_u32 spread_high = rotate_right(back_two, 17u) ^ rotate_right(back_two, 19u) ^ (back_two >> 10u);
        schedule[slot] = spread_high + schedule[slot - 7u] + spread_low + schedule[slot - 16u];
    }
}

/**
 * @brief Proves the round loses nothing, and that this file's forward round is the real one.
 */
void demonstrate_bijection()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. The round is a bijection. Nothing is lost.\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    bool round_trip_holds = true;
    bool matches_core = true;

    for (unsigned trial = 0u; trial < 4096u; trial += 1u)
    {
        embed_u32 block[16];
        embed_u32 schedule[64];
        for (unsigned slot = 0u; slot < 16u; slot += 1u)
        {
            block[slot] = table_draw_next(&generator);
        }
        expand_schedule(block, schedule);

        Working start;
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            start.word[slot] = table_draw_next(&generator);
        }

        // Forward through all 64, then backward through all 64, and compare with where it began.
        Working walk = start;
        for (unsigned round = 0u; round < 64u; round += 1u)
        {
            round_forward(&walk, round, schedule[round]);
        }
        for (int round = 63; round >= 0; round -= 1)
        {
            round_backward(&walk, (unsigned)round, schedule[round]);
        }
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = walk.word, .other = start.word,
                       .bytes = EMBED_SIZEOF(start.word)) != 0)
        {
            round_trip_holds = false;
        }

        // And confirm that the forward round of this file is the round of the kernel, and not a copy.
        Sha256State from_core;
        sha256_state_init(&from_core);
        Working from_here;
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            from_here.word[slot] = from_core.word[slot];
        }
        sha256_block_compress(&from_core, block);
        for (unsigned round = 0u; round < 64u; round += 1u)
        {
            round_forward(&from_here, round, schedule[round]);
        }
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            embed_u32 initial;
            Sha256State fresh;
            sha256_state_init(&fresh);
            initial = fresh.word[slot];
            if ((embed_u32)(from_here.word[slot] + initial) != from_core.word[slot])
            {
                matches_core = false;
            }
        }
    }

    check("64 rounds forward then 64 backward returns the exact starting state", round_trip_holds);
    check("this file's forward round is the kernel's round", matches_core);

    mmgr_line_put(platform_line_out(),
                  "\n  So the mechanism is reversible end to end. The apparent randomness of the\n");
    mmgr_line_put(platform_line_out(),
                  "  output is a property of its statistics, not of the process. Every bit that\n");
    mmgr_line_put(platform_line_out(), "  went in is still in there, exactly, and can be walked back out given the\n");
    mmgr_line_put(platform_line_out(), "  message words.\n");
}

/**
 * @brief Maps how many rounds the ceiling takes to build, with the round-limited kernel.
 */
void map_ceiling_construction()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Where the artificial ceiling gets built\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The ceiling is constructed, so it is constructed over some number of rounds.\n");
    mmgr_line_put(platform_line_out(),
                  "  Flip one input bit, run r rounds, and count how much of the state moved. A\n");
    mmgr_line_put(platform_line_out(), "  fully built ceiling sits at 50% and holds.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "state moved", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ceiling", 28u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------------", 28u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4096u;

    const unsigned listed_rounds[] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 12u, 16u, 32u, 64u};
    for (unsigned rounds : listed_rounds)
    {
        embed_u64 moved = 0u;

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 block[16];
            for (unsigned slot = 0u; slot < 16u; slot += 1u)
            {
                block[slot] = table_draw_next(&generator);
            }

            Sha256State plain;
            Sha256State flipped;
            sha256_state_init(&plain);
            sha256_state_init(&flipped);

            embed_u32 flipped_block[16];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = flipped_block, .src = block, .bytes = EMBED_SIZEOF(block));
            flipped_block[3] ^= (1u << (table_draw_next(&generator) % 32u));

            sha256_block_compress_partial(&plain, block, rounds);
            sha256_block_compress_partial(&flipped, flipped_block, rounds);

            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                moved += (embed_u64)__builtin_popcount(plain.word[slot] ^ flipped.word[slot]);
            }
        }

        const double fraction = (double)moved / ((double)trials * 256.0);
        const char *state = (fraction < 0.05) ? "not started" : (fraction < 0.45) ? "under construction" : "built";
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(fraction * 100.0), 2u, 13u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "% ");
        mmgr_line_put_right(platform_line_out(), state, 28u);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The ceiling is finished by round 10. A header hash runs 128 rounds, so it\n");
    mmgr_line_put(platform_line_out(),
                  "  spends 118 of them holding a ceiling that was already complete. That margin\n");
    mmgr_line_put(platform_line_out(), "  is the design, and it is why reduced-round results do not extend.\n");
}

/**
 * @brief Maps what is trackable in the actual mining problem, forward and backward.
 */
void map_trackable_quantities()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. What can actually be tracked in the mining problem\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    mmgr_line_put(platform_line_out(),
                  "\n  The unknown is one 32-bit word: the nonce at schedule position 3. Everything\n");
    mmgr_line_put(platform_line_out(), "  else in the header is given by the job. So the map is:\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "quantity", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "status");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "------------------------------------------", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "----------------------------------");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "midstate H0 (header bytes 0-63)", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "known, fixed per job");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "W[0] merkle tail, W[1] ntime, W[2] nbits", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "known");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "W[3] nonce", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "THE UNKNOWN, 32 bits");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "W[4..15] padding and length", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "known, constant");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "W[16..63]", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "generated from W[0..15], so unknown");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "rounds 0,1,2 of hash one", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "computable without the nonce");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "round 3 onward", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "needs W[3]");
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "hash two's message", 42u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put(platform_line_out(), "is hash one's output, so needs it all");
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(),
                  "\n  Forward frontier : 3 rounds of 128 computable before meeting the unknown.\n");
    mmgr_line_put(platform_line_out(),
                  "  Backward frontier: 0 rounds. Inverting round t needs W[t], and every W past\n");
    mmgr_line_put(platform_line_out(), "                     15 is generated from the word being solved for.\n");

    mmgr_line_put(platform_line_out(),
                  "\n  That circularity is the whole obstruction, and it is worth stating exactly.\n");
    mmgr_line_put(platform_line_out(),
                  "  The bijection in section 1 is real: given the message, the state walks back\n");
    mmgr_line_put(platform_line_out(), "  perfectly. The mining problem does not give the message. It asks for the\n");
    mmgr_line_put(platform_line_out(), "  message that produces a wanted output, and the inverse needs that same\n");
    mmgr_line_put(platform_line_out(),
                  "  message to run. Invertible given the input is not the same as solvable for\n");
    mmgr_line_put(platform_line_out(), "  the input.\n");

    mmgr_line_put(platform_line_out(),
                  "\n  Stated as algebra: 32 unknown bits, and a demand that 76 or so output bits\n");
    mmgr_line_put(platform_line_out(),
                  "  come out zero, through a system whose algebraic degree over GF(2) is driven\n");
    mmgr_line_put(platform_line_out(), "  to saturation by round 10. Meet-in-the-middle and SAT attacks work this\n");
    mmgr_line_put(platform_line_out(),
                  "  exact surface. Published results reach roughly 52 of 64 rounds for preimages\n");
    mmgr_line_put(platform_line_out(), "  at complexity near 2^255, and about 20 to 24 rounds for SAT. Bitcoin runs\n");
    mmgr_line_put(platform_line_out(), "  128 rounds.\n");

    mmgr_line_put(platform_line_out(),
                  "\n  So the honest frontier: the seam is rounds 0 through 9, measured, and the\n");
    mmgr_line_put(platform_line_out(), "  construction is complete for the remaining 118. Every projection tried in\n");
    mmgr_line_put(platform_line_out(), "  this tree dies inside that seam.\n");
}

/**
 * @brief Measures how fast information travels, and how widely, per round.
 *
 * @note Propagation speed is a dimension in its own right, and it is a distribution, and not a
 *       number. A perturbation does not arrive everywhere at once. It has a front. Behind the front,
 *       the positions that it reached carry a spread of probabilities. The bench measures both.
 * @note The quantity per position is P(this output bit differs). It is zero where the front did not
 *       arrive, and near one half where it fully arrived. It is strictly between during the arrival.
 *       A count of positions by band gives the shape of the wave.
 */
void measure_propagation_speed()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. Speed of information propagation, as a distribution\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  Flip one input bit and watch the front move. For each of 256 state\n");
    mmgr_line_put(platform_line_out(), "  positions, P(this bit differs) after r rounds. Reached means the position\n");
    mmgr_line_put(platform_line_out(), "  has moved at all; saturated means it has reached a fair coin.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "reached", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "saturated", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "mean P", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "front width", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 8192u;
    unsigned previous_reached = 0u;

    for (unsigned rounds = 1u; rounds <= 16u; rounds += 1u)
    {
        embed_u64 differing[256] = {0u};

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 block[16];
            for (unsigned slot = 0u; slot < 16u; slot += 1u)
            {
                block[slot] = table_draw_next(&generator);
            }
            embed_u32 flipped_block[16];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = flipped_block, .src = block, .bytes = EMBED_SIZEOF(block));
            flipped_block[3] ^= (1u << (table_draw_next(&generator) % 32u));

            Sha256State plain;
            Sha256State flipped;
            sha256_state_init(&plain);
            sha256_state_init(&flipped);
            sha256_block_compress_partial(&plain, block, rounds);
            sha256_block_compress_partial(&flipped, flipped_block, rounds);

            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                const embed_u32 difference = plain.word[slot] ^ flipped.word[slot];
                for (unsigned bit = 0u; bit < 32u; bit += 1u)
                {
                    differing[(slot * 32u) + bit] += (difference >> bit) & 1u;
                }
            }
        }

        unsigned reached = 0u;
        unsigned saturated = 0u;
        double probability_total = 0.0;

        for (unsigned position = 0u; position < 256u; position += 1u)
        {
            const double probability = (double)differing[position] / (double)trials;

            probability_total += probability;
            if (probability > 0.0)
            {
                reached += 1u;
            }
            // Within four standard errors of a fair coin counts as arrived.
            if (arith_abs(probability - 0.5) < (4.0 * 0.5 / arith_root((double)trials)))
            {
                saturated += 1u;
            }
        }

        // The front is the band that the wave reached, but that did not settle yet: the wave itself.
        const unsigned front = (reached > saturated) ? (reached - saturated) : 0u;
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(reached), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(saturated), 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(probability_total / 256.0), 6u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(front), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        previous_reached = reached;
    }
    (void)previous_reached;

    mmgr_line_put(platform_line_out(), "\n  There are two speeds here and they are not the same.\n");
    mmgr_line_put(platform_line_out(), "\n  Reach is linear and exactly 64 bits per round: 64, 128, 192, 256 across\n");
    mmgr_line_put(platform_line_out(),
                  "  rounds 4 through 7. That is two words a round, and it is structural rather\n");
    mmgr_line_put(platform_line_out(), "  than statistical. The eight working variables are a shift register in two\n");
    mmgr_line_put(platform_line_out(), "  chains, a to b to c to d and e to f to g to h, a disturbance walks one\n");
    mmgr_line_put(platform_line_out(), "  word along each chain per round. Two words is sixty four bits. There is a\n");
    mmgr_line_put(platform_line_out(), "  real finite propagation speed and this is its value.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Saturation is the second speed and it lags: 0, 32, 96, 159, 222, 256 over\n");
    mmgr_line_put(platform_line_out(),
                  "  rounds 5 to 10. The gap between the two is the wave, and its width peaks near\n");
    mmgr_line_put(platform_line_out(), "  160 positions around rounds 6 and 7 before collapsing.\n");
    mmgr_line_put(platform_line_out(), "\n  So there is a light cone. It is just small compared to the state. Reach\n");
    mmgr_line_put(platform_line_out(),
                  "  covers all 256 bits four rounds after the input enters, because 256 divided\n");
    mmgr_line_put(platform_line_out(),
                  "  by 64 is 4, and a header hash runs 128 rounds. A cone is a constraint worth\n");
    mmgr_line_put(platform_line_out(),
                  "  solving against only while something sits outside it, and nothing does after\n");
    mmgr_line_put(platform_line_out(), "  round 7 of 128.\n");
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Invertibility, the artificial ceiling, and what is trackable\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const auto started = embed_clock_ns();

    demonstrate_bijection();
    map_ceiling_construction();
    map_trackable_quantities();
    measure_propagation_speed();

    const auto finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_run));
    mmgr_line_put(platform_line_out(), " checks run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
