// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_frame.cpp
 * @brief Ride the frame that rotates. A sweep of every possible frame, with nothing assumed in advance.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The thought experiment: rotr is not a thing done to the data. It is the field, which turns
 *       beneath the observer. In a frame that turns with the field, rotr becomes the identity.
 *       Everything else must then take a new form in that frame.
 * @note This file assumes nothing about which frame is best, or whether any is. It sweeps all
 *       thirty-two of them and reports the spectrum. A frame in which the construction is cheaper
 *       would appear as a peak. The sweep decides whether one exists.
 * @note Three passes. First, what an addition costs in each frame. Second, what a full round costs
 *       in each frame, with the constants present and absent. The ablation shows that both the
 *       additions and the constants matter. Third, how many rounds survive in the frame that the
 *       sweep picks, and not in a frame chosen by hand.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

namespace
{

/** @brief The standard's round constants. */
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

/**
 * @brief Runs one round, optionally without its constant.
 *
 * @param[in,out] state         Eight working variables [BORROWS].
 * @param[in]     round         Which round.
 * @param[in]     schedule_word The message word.
 * @param[in]     use_constant  False zeroes the round constant.
 */
void run_round(embed_u32 *state, unsigned round, embed_u32 schedule_word, bool use_constant)
{
    const embed_u32 constant = use_constant ? ROUND_CONSTANT[round] : 0u;
    const embed_u32 carry_one =
        state[7] + mix_high(state[4]) + choose(state[4], state[5], state[6]) + constant + schedule_word;
    const embed_u32 carry_two = mix_low(state[0]) + majority(state[0], state[1], state[2]);

    state[7] = state[6];
    state[6] = state[5];
    state[5] = state[4];
    state[4] = state[3] + carry_one;
    state[3] = state[2];
    state[2] = state[1];
    state[1] = state[0];
    state[0] = carry_one + carry_two;
}

/**
 * @brief Sweeps every frame and reports what an addition costs in each.
 *
 * @param[out] best_frame Where the strongest frame lands [BORROWS].
 * @return                The probability in that frame.
 */
double sweep_addition_frames(unsigned *best_frame)
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Every frame, one addition\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  In a frame turning by r, does a sum still look like a sum? Measured for all\n");
    mmgr_line_put(platform_line_out(), "  thirty-one non-trivial frames, 2,000,000 pairs each. Nothing assumed.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 2000000u;
    double best = 0.0;

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "frame", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "holds", 14u);
    mmgr_line_put(platform_line_out(), "   ");
    mmgr_line_put_right(platform_line_out(), "frame", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "holds", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "   ");
    mmgr_line_put_right(platform_line_out(), "------", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    double rates[32] = {0.0};
    for (unsigned frame = 1u; frame < 32u; frame += 1u)
    {
        unsigned held = 0u;
        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            const embed_u32 left = table_draw_next(&generator);
            const embed_u32 right = table_draw_next(&generator);

            if (rotate_right(left + right, frame) ==
                (embed_u32)(rotate_right(left, frame) + rotate_right(right, frame)))
            {
                held += 1u;
            }
        }
        rates[frame] = (double)held / (double)trials;
        if (rates[frame] > best)
        {
            best = rates[frame];
            *best_frame = frame;
        }
    }

    for (unsigned frame = 1u; frame <= 16u; frame += 1u)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(frame), 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(rates[frame]), 6u, 13u, EMBED_FALSE);
        if ((frame + 16u) < 32u)
        {
            mmgr_line_put(platform_line_out(), "   ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(frame + 16u), 6u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(rates[frame + 16u]), 6u, 13u, EMBED_FALSE);
        }
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  strongest frame: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(*best_frame), 1u);
    mmgr_line_put(platform_line_out(), " at ");
    mmgr_line_fixed(platform_line_out(), (double)(best), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    // the weakest rate past frame 0, the first of the smallest
    double weakest = rates[1];
    for (unsigned frame = 2u; frame < 32u; frame += 1u)
    {
        weakest = (rates[frame] < weakest) ? rates[frame] : weakest;
    }
    mmgr_line_put(platform_line_out(), "  weakest        : ");
    mmgr_line_fixed(platform_line_out(), (double)(weakest), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ratio          : ");
    mmgr_line_fixed(platform_line_out(), (double)(best / weakest), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    return best;
}

/**
 * @brief Sweeps every frame and reports what a full round costs in each.
 *
 * @param[in]  use_constant Whether the round constant is present.
 * @param[out] best_frame   Where the strongest frame lands [BORROWS].
 * @return                  The probability in that frame.
 */
double sweep_round_frames(bool use_constant, unsigned *best_frame)
{
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put(platform_line_out(),
                  use_constant ? "with the round constants present:" : "with the round constants removed:");
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 400000u;
    double best = 0.0;
    *best_frame = 0u;

    double rates[32] = {0.0};
    for (unsigned frame = 1u; frame < 32u; frame += 1u)
    {
        unsigned held = 0u;
        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 plain[8];
            embed_u32 turned[8];
            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                const embed_u32 word = table_draw_next(&generator);
                plain[slot] = word;
                turned[slot] = rotate_right(word, frame);
            }
            const embed_u32 word = table_draw_next(&generator);

            run_round(plain, 0u, word, use_constant);
            run_round(turned, 0u, rotate_right(word, frame), use_constant);

            bool matches = true;
            for (unsigned slot = 0u; slot < 8u; slot += 1u)
            {
                if (turned[slot] != rotate_right(plain[slot], frame))
                {
                    matches = false;
                }
            }
            held += matches ? 1u : 0u;
        }
        rates[frame] = (double)held / (double)trials;
        if (rates[frame] > best)
        {
            best = rates[frame];
            *best_frame = frame;
        }
    }

    mmgr_line_put(platform_line_out(), "    ");
    mmgr_line_put_right(platform_line_out(), "frame", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "holds", 14u);
    mmgr_line_put(platform_line_out(), "   ");
    mmgr_line_put_right(platform_line_out(), "frame", 6u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "holds", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    for (unsigned frame = 1u; frame <= 16u; frame += 1u)
    {
        mmgr_line_put(platform_line_out(), "    ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(frame), 6u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(rates[frame]), 6u, 13u, EMBED_FALSE);
        if ((frame + 16u) < 32u)
        {
            mmgr_line_put(platform_line_out(), "   ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(frame + 16u), 6u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(rates[frame + 16u]), 6u, 13u, EMBED_FALSE);
        }
        mmgr_line_put(platform_line_out(), "\n");
    }
    mmgr_line_put(platform_line_out(), "\n    strongest frame: ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(*best_frame), 1u);
    mmgr_line_put(platform_line_out(), " at ");
    mmgr_line_fixed(platform_line_out(), (double)(best), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    return best;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Riding the rotating frame\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Treat rotr not as an operation on the data but as the field turning under\n");
    mmgr_line_put(platform_line_out(),
                  "  the observer. Sit in the turning frame and rotr is the identity. The question\n");
    mmgr_line_put(platform_line_out(),
                  "  is what the rest of the construction costs once expressed there, and whether\n");
    mmgr_line_put(platform_line_out(), "  any of the thirty-two available frames is cheaper than the others.\n");

    unsigned best_addition_frame = 0u;
    const double best_addition = sweep_addition_frames(&best_addition_frame);

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. Every frame, one full round\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    unsigned best_open_frame = 0u;
    unsigned best_real_frame = 0u;
    const double best_open = sweep_round_frames(false, &best_open_frame);
    const double best_real = sweep_round_frames(true, &best_real_frame);

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. Riding the strongest frame, round by round\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    if (best_open <= 0.0)
    {
        mmgr_line_put(platform_line_out(),
                      "\n  No frame survives even one round without constants, so there is nothing\n");
        mmgr_line_put(platform_line_out(), "  to ride and section 3 does not apply.\n");
    }
    else
    {
        mmgr_line_put(platform_line_out(), "\n  The sweep picked frame ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(best_open_frame), 1u);
        mmgr_line_put(platform_line_out(), ", not a frame chosen by hand. Ride it and count\n");
        mmgr_line_put(platform_line_out(),
                      "  how far the relation holds, constants removed so the ride is given every\n");
        mmgr_line_put(platform_line_out(), "  advantage the construction allows.\n");

        TableDraw generator;
        table_draw_seeded(&generator, 4242u);
        const unsigned trials = 2000000u;

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "rounds", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "holds", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "predicted p^n", 18u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "--------", 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------------", 18u);
        mmgr_line_put(platform_line_out(), "\n");

        const unsigned listed_rounds[] = {1u, 2u, 3u, 4u, 5u, 6u};
        for (unsigned rounds : listed_rounds)
        {
            unsigned held = 0u;
            for (unsigned trial = 0u; trial < trials; trial += 1u)
            {
                embed_u32 plain[8];
                embed_u32 turned[8];
                for (unsigned slot = 0u; slot < 8u; slot += 1u)
                {
                    const embed_u32 word = table_draw_next(&generator);
                    plain[slot] = word;
                    turned[slot] = rotate_right(word, best_open_frame);
                }

                bool matches = true;
                for (unsigned round = 0u; round < rounds; round += 1u)
                {
                    const embed_u32 word = table_draw_next(&generator);
                    run_round(plain, round, word, false);
                    run_round(turned, round, rotate_right(word, best_open_frame), false);
                }
                for (unsigned slot = 0u; slot < 8u; slot += 1u)
                {
                    if (turned[slot] != rotate_right(plain[slot], best_open_frame))
                    {
                        matches = false;
                    }
                }
                held += matches ? 1u : 0u;
            }

            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)held / (double)trials), 6u, 15u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "% ");
            mmgr_line_fixed(platform_line_out(), (double)(100.0 * arith_pow(best_open, (double)rounds)), 6u, 17u,
                            EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "%\n");
        }

        mmgr_line_put(platform_line_out(),
                      "\n  Extrapolating the measured per-round rate to the depth a header hash\n");
        mmgr_line_put(platform_line_out(), "  actually runs:\n");
        mmgr_line_put(platform_line_out(), "    per round      : ");
        mmgr_line_fixed(platform_line_out(), (double)(best_open), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    over 64 rounds : ");
        mmgr_line_exponent(platform_line_out(), (double)(arith_pow(best_open, 64.0)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    over 128       : ");
        mmgr_line_exponent(platform_line_out(), (double)(arith_pow(best_open, 128.0)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    brute force    : ");
        mmgr_line_exponent(platform_line_out(), (double)(arith_pow(2.0, -256.0)), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "   (2^-256)\n");
        mmgr_line_put(platform_line_out(),
                      "\n  And with the constants present, which is the real function, the strongest\n");
        mmgr_line_put(platform_line_out(), "  frame holds at ");
        mmgr_line_fixed(platform_line_out(), (double)(best_real), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " per round.\n");
    }

    mmgr_line_put(platform_line_out(), "\n  best addition frame ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(best_addition_frame), 1u);
    mmgr_line_put(platform_line_out(), " at ");
    mmgr_line_fixed(platform_line_out(), (double)(best_addition), 6u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ", best round frame ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(best_open_frame), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    return 0;
}
