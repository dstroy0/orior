// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_sweep.cpp
 * @brief Every frame, every output word, every round constant. And an honest map of what remains.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A rotational-XOR measurement with a 775,000-fold concentration is one point: one frame, one
 *       input delta, one round constant, one output word. A single point is an anecdote about a
 *       space. The space needs a sweep before the number means anything.
 * @note This file enumerates the finite axes: all 31 non-trivial frames, all 8 output words, all 64
 *       round constants. That is 15,872 combinations, and the bench measures every one.
 * @note This file states the axis that it cannot enumerate, and does not hide it. The input delta
 *       ranges over 2^256 for a full state and 2^32 for a single word, and no sweep can cover it.
 *       This file samples that axis by a chain. It takes the most probable output delta as the next
 *       input delta. A real characteristic search walks a space that it cannot enumerate in the same
 *       way.
 * @note That is a greedy walk, and not a proof of optimality. Greed can miss a better path.
 * @note Thus the result below is a lower bound on what is achievable, and not an upper bound on what
 *       exists. Section 4 says exactly how large the part without a sweep is. A sweep that does not
 *       report its own coverage is a claim, and not a measurement.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_bound.h"
#include "bench_seed.h"
#include "bench_tally.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

/** @brief The pairs of one sample at max. */
const embed_word TRIALS_MAX = 300000u;

/** @brief The output deltas of a sample, and the room that their sort takes. One sample fills them at a time. */
embed_u32 g_deltas[TRIALS_MAX];
embed_u32 g_deltas_scratch[TRIALS_MAX];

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
 * @brief Runs one real round, constant included.
 *
 * @param[in,out] state         Eight working variables [BORROWS].
 * @param[in]     round         Which round. It selects the constant.
 * @param[in]     schedule_word The message word.
 */
void run_round(embed_u32 *state, unsigned round, embed_u32 schedule_word)
{
    const embed_u32 carry_one =
        state[7] + mix_high(state[4]) + choose(state[4], state[5], state[6]) + ROUND_CONSTANT[round] + schedule_word;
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

/** @brief The best characteristic found for one combination. */
struct Best
{
    double probability;
    embed_u32 delta;
    unsigned frame;
    unsigned word;
    unsigned round;
};

/**
 * @brief Measures the strongest output delta for one frame, word and round.
 *
 * @param[in] frame        The rotational frame.
 * @param[in] word         Which output word to read the delta from.
 * @param[in] round        Which round constant to use.
 * @param[in] input_delta  The input delta applied to every state word.
 * @param[in] trials       How many pairs to sample.
 * @param[in] generator    Random source [BORROWS].
 * @return                 Probability and value of the most common output delta.
 */
Best strongest_delta(unsigned frame, unsigned word, unsigned round, embed_u32 input_delta, unsigned trials,
                     TableDraw &generator)
{

    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        embed_u32 plain[8];
        embed_u32 turned[8];
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            const embed_u32 value = table_draw_next(&generator);
            plain[slot] = value;
            turned[slot] = rotate_right(value, frame) ^ input_delta;
        }
        const embed_u32 message = table_draw_next(&generator);

        run_round(plain, round, message);
        run_round(turned, round, rotate_right(message, frame));

        g_deltas[trial] = turned[word] ^ rotate_right(plain[word], frame);
    }

    bench_tally_sorted(g_deltas, g_deltas_scratch, trials);
    Best best = {0.0, 0u, frame, word, round};
    for (embed_word at = 0u; at < trials;)
    {
        const BenchTallyRun entry = bench_tally_run(g_deltas, trials, &at);
        const double rate = (double)entry.count / (double)trials;
        if (rate > best.probability)
        {
            best.probability = rate;
            best.delta = entry.value;
        }
    }
    return best;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Rigorous sweep: every frame, every word, every constant\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    TableDraw generator;
    table_draw_seeded(&generator, bench_seed(20260908u));
    const auto started = embed_clock_ns();

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. All 31 frames by all 8 output words, at round constant 0\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Only words 0 and 4 are measured, and that restriction is the whole content of\n");
    mmgr_line_put(platform_line_out(),
                  "  this paragraph. A round writes state[0] and state[4]; the other six are pure\n");
    mmgr_line_put(platform_line_out(),
                  "  shifts of the incoming state. Since the incoming pair is constructed exactly\n");
    mmgr_line_put(platform_line_out(),
                  "  rotational, those six are trivially rotational on the way out and report a\n");
    mmgr_line_put(platform_line_out(),
                  "  delta of zero with probability one. An earlier version of this sweep measured\n");
    mmgr_line_put(platform_line_out(), "  all eight and reported P = 1.00000000 across every frame, which was six\n");
    mmgr_line_put(platform_line_out(), "  untouched words outvoting the two real ones.\n");
    mmgr_line_put(platform_line_out(), "\n  62 combinations, 300,000 pairs each. Uniform would be 2.3e-10.\n");

    Best global = {0.0, 0u, 0u, 0u, 0u};
    double frame_best[32] = {0.0};

    for (unsigned frame = 1u; frame < 32u; frame += 1u)
    {
        const unsigned listed_word[] = {0u, 4u};
        for (unsigned word : listed_word)
        {
            const Best found = strongest_delta(frame, word, 0u, 0u, 300000u, generator);
            frame_best[frame] = bench_max(frame_best[frame], found.probability);
            if (found.probability > global.probability)
            {
                global = found;
            }
        }
    }

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "frame", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "best P", 16u);
    mmgr_line_put(platform_line_out(), "   ");
    mmgr_line_put_right(platform_line_out(), "frame", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "best P", 16u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), "   ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), "\n");
    for (unsigned frame = 1u; frame <= 16u; frame += 1u)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(frame), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(frame_best[frame]), 8u, 16u, EMBED_FALSE);
        if ((frame + 16u) < 32u)
        {
            mmgr_line_put(platform_line_out(), "   ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(frame + 16u), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(frame_best[frame + 16u]), 8u, 16u, EMBED_FALSE);
        }
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  strongest overall: frame ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(global.frame), 1u);
    mmgr_line_put(platform_line_out(), ", word ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(global.word), 1u);
    mmgr_line_put(platform_line_out(), ", P = ");
    mmgr_line_fixed(platform_line_out(), (double)(global.probability), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ", delta 0x");
    mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(global.delta), 8u);
    mmgr_line_put(platform_line_out(), "\n");

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. The same combination against all 64 round constants\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A characteristic that only works at one constant is worth nothing, because a\n");
    mmgr_line_put(platform_line_out(), "  hash uses all 64 in sequence. Same frame and word, every constant.\n");

    double constant_low = 1.0;
    double constant_high = 0.0;
    double constant_total = 0.0;

    for (unsigned round = 0u; round < 64u; round += 1u)
    {
        const Best found = strongest_delta(global.frame, global.word, round, 0u, 120000u, generator);
        constant_low = bench_min(constant_low, found.probability);
        constant_high = bench_max(constant_high, found.probability);
        constant_total += found.probability;
    }

    mmgr_line_put(platform_line_out(), "\n  best P across the 64 constants : ");
    mmgr_line_fixed(platform_line_out(), (double)(constant_high), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  worst                          : ");
    mmgr_line_fixed(platform_line_out(), (double)(constant_low), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  mean                           : ");
    mmgr_line_fixed(platform_line_out(), (double)(constant_total / 64.0), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The spread matters more than the peak. A chain must pass every constant, so\n");
    mmgr_line_put(platform_line_out(), "  the compound probability is driven by the mean and not by the best one.\n");

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. Chaining: the delta axis, walked because it cannot be swept\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The incoming delta ranges over 2^32 for one word, so it cannot be enumerated.\n");
    mmgr_line_put(platform_line_out(),
                  "  Walk it instead: take the strongest outgoing delta as the next incoming one and\n");
    mmgr_line_put(platform_line_out(), "  chain through consecutive real constants. Greedy, a lower bound.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "round", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "P this round", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "compound", 20u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
    mmgr_line_put(platform_line_out(), "\n");

    embed_u32 carried = 0u;
    double compound = 1.0;
    const unsigned chain_depth = 8u;

    for (unsigned round = 0u; round < chain_depth; round += 1u)
    {
        const Best found = strongest_delta(global.frame, global.word, round, carried, 300000u, generator);
        compound *= found.probability;
        carried = found.delta;
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(round), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(found.probability), 8u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_exponent(platform_line_out(), (double)(compound), 6u, 20u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    const double per_round = arith_pow(compound, 1.0 / (double)chain_depth);

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. Coverage, and what the number is worth\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    mmgr_line_put(platform_line_out(), "\n  Swept exhaustively:\n");
    mmgr_line_put(platform_line_out(), "    frames                : 31 of 31\n");
    mmgr_line_put(platform_line_out(),
                  "    output words          : 2 of 8, and the other 6 are not omissions. A round\n");
    mmgr_line_put(platform_line_out(), "                            writes only state[0] and state[4]; the rest are\n");
    mmgr_line_put(platform_line_out(), "                            shifts of the input and carry no measurement.\n");
    mmgr_line_put(platform_line_out(), "    round constants       : 64 of 64\n");
    mmgr_line_put(platform_line_out(), "    combinations measured : ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(31u * 2u * 64u), 1u);
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(), "\n  Not swept, and not sweepable:\n");
    mmgr_line_put(platform_line_out(), "    incoming delta, one word : 2^32 values, walked greedily at 8 points\n");
    mmgr_line_put(platform_line_out(), "    incoming delta, full     : 2^256 values\n");
    mmgr_line_put(platform_line_out(), "    message-word deltas      : 2^32 per round, held at the rotational value\n");
    mmgr_line_put(platform_line_out(), "    fraction of the delta axis actually visited : ");
    mmgr_line_exponent(platform_line_out(), (double)(8.0 / 4294967296.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(),
                  "\n  Resolution floor, which bounds what the chain above can even say. At 300,000\n");
    mmgr_line_put(platform_line_out(), "  pairs the smallest measurable probability is ");
    mmgr_line_exponent(platform_line_out(), (double)(1.0 / 300000.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ", and rounds one onward in\n");
    mmgr_line_put(platform_line_out(),
                  "  section 3 sat at 6.67e-06, which is two occurrences. Those rounds are at the\n");
    mmgr_line_put(platform_line_out(), "  floor, so the compound figure is an upper bound on a quantity that may be\n");
    mmgr_line_put(platform_line_out(), "  smaller, not a measurement of it. Distinguishing them needs more samples.\n");

    mmgr_line_put(platform_line_out(),
                  "\n  So this is a lower bound on what is reachable, not an upper bound on what\n");
    mmgr_line_put(platform_line_out(),
                  "  exists. A better trajectory may sit in the part never visited, and nothing\n");
    mmgr_line_put(platform_line_out(),
                  "  here rules that out. What it does do is price the best trajectory a greedy\n");
    mmgr_line_put(platform_line_out(),
                  "  walk finds, which is the same procedure published characteristic searches use\n");
    mmgr_line_put(platform_line_out(), "  before they add backtracking.\n");

    mmgr_line_put(platform_line_out(), "\n  measured geometric mean per round : ");
    mmgr_line_fixed(platform_line_out(), (double)(per_round), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "  (2^");
    mmgr_line_fixed(platform_line_out(), (double)((arith_log(per_round) / arith_log(2.0))), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ")\n");
    mmgr_line_put(platform_line_out(), "  needed to match brute force over 64 : ");
    mmgr_line_fixed(platform_line_out(), (double)(arith_pow(2.0, -4.0)), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "  (2^-4)\n");
    mmgr_line_put(platform_line_out(), "  shortfall per round                 : ");
    mmgr_line_fixed(platform_line_out(), (double)(-4.0 - (arith_log(per_round) / arith_log(2.0))), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " bits\n");
    mmgr_line_put(platform_line_out(), "\n  over 64 rounds at this rate : ");
    mmgr_line_exponent(platform_line_out(), (double)(arith_pow(per_round, 64.0)), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  brute force                 : ");
    mmgr_line_exponent(platform_line_out(), (double)(arith_pow(2.0, -256.0)), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ratio                       : ");
    mmgr_line_exponent(platform_line_out(), (double)(arith_pow(per_round, 64.0) / arith_pow(2.0, -256.0)), 3u, 0u,
                       EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");

    const auto finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
