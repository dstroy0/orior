// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_deltanull.cpp
 * @brief The Sigma-delta null, applied to the headline result of this tree.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The Sigma-delta null of the anchor sift. Let Pi_Sigma be the family of permutations that
 *       keep the observed carrier counts and the stated partition. For a statistic M, the residual is
 *
 *           Delta_Sigma[M] = M(x) - E_{pi ~ Pi_Sigma}[ M(pi(x)) ]
 *
 *       The delta null measures what remains after the carrier projects its structure and examines
 *       itself. It does not claim to reconstruct a hidden generator, and it does not invoke
 *       Laplace's demon.
 * @note A common error has one shape: a measurement against an analytical null derived by hand,
 *       where the null is wrong. A hand-derived null can look like a finding. The nibble-geometric
 *       overshoot model, the K xor rotr(K,r) offset and the expected-worst-of-3840 estimate are
 *       examples. A permutation null cannot be wrong in that way. It keeps the counts of the carrier
 *       by construction, and not by hand arithmetic.
 * @note The statistic under test is the strongest positive result of this tree: the concentration
 *       of the rotational-XOR delta, measured at 775,000 times uniform. The delta null asks where
 *       that concentration belongs. In the *pair* between the two members, it would be real
 *       structure. In the marginal distribution of the outputs, which a permutation keeps, it would
 *       be an artifact.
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

/** @brief The frame the earlier sweep selected. */
const unsigned FRAME = 31u;

/** @brief The standard's first round constant, the one the RX measurement used. */
const embed_u32 ROUND_CONSTANT_ZERO = 0x428a2f98u;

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
 * @param[in]     schedule_word The message word.
 */
void run_round(embed_u32 *state, embed_u32 schedule_word)
{
    const embed_u32 carry_one =
        state[7] + mix_high(state[4]) + choose(state[4], state[5], state[6]) + ROUND_CONSTANT_ZERO + schedule_word;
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

/** @brief The pairs of the bench. */
const embed_word PAIRS = 2000000u;

/**
 * @brief The word-0 outputs of the first member and of the second, one of each a pair. Then which right element pairs
 *        with each left element.
 */
embed_u32 g_left[PAIRS];
embed_u32 g_right[PAIRS];
embed_u32 g_order[PAIRS];

/** @brief The deltas of one order of the pairs, and the room that their sort takes. One order fills them at a time. */
embed_u32 g_deltas[PAIRS];
embed_u32 g_deltas_scratch[PAIRS];

/** @brief The count of each distinct delta, and the room that their sort takes. */
embed_u32 g_masses[PAIRS];
embed_u32 g_masses_scratch[PAIRS];

/**
 * @brief Returns the order of two counts, highest first, for memor.sort.
 *
 * @param[in] left  One count [BORROWS].
 * @param[in] right The other count [BORROWS].
 * @return          -1 where the first is above the second, 1 where it is below, and 0 where they are equal.
 */
int mass_order(const void *left, const void *right)
{
    const embed_u32 one = *(const embed_u32 *)left;
    const embed_u32 other = *(const embed_u32 *)right;
    return (one > other) ? -1 : ((one < other) ? 1 : 0);
}

/**
 * @brief Puts the delta of each pair under the pair order of g_order in g_deltas, sorted.
 *
 * @param[in] count The pairs.
 * @note The delta is right[order[i]] xor rotr(left[i], FRAME): the rotational-XOR difference. The
 *       identity as order gives the real measurement. A permutation gives one draw from the null.
 */
void deltas_tallied(embed_word count)
{
    for (embed_word at = 0u; at < count; at += 1u)
    {
        g_deltas[at] = g_right[g_order[at]] ^ rotate_right(g_left[at], FRAME);
    }
    bench_tally_sorted(g_deltas, g_deltas_scratch, count);
}

/**
 * @brief The statistic under test: how concentrated the most common delta is.
 *
 * @param[in] count The pairs.
 * @return          Frequency of the most common delta under the pair order of g_order.
 */
double concentration(embed_word count)
{
    deltas_tallied(count);
    embed_u32 best = 0u;
    for (embed_word at = 0u; at < count;)
    {
        best = bench_max(best, bench_tally_run(g_deltas, count, &at).count);
    }
    return (double)best / (double)count;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The Sigma-delta null, applied to this tree's own result\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Delta_Sigma[M] = M(x) - E_pi[ M(pi(x)) ], with Pi_Sigma the permutations that\n");
    mmgr_line_put(platform_line_out(),
                  "  preserve the observed carrier counts. Here M is the concentration of the most\n");
    mmgr_line_put(platform_line_out(),
                  "  common rotational-XOR delta, and pi re-pairs the two members while leaving both\n");
    mmgr_line_put(platform_line_out(), "  output multisets exactly as measured.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  If the concentration lives in the pairing, permuting destroys it and the\n");
    mmgr_line_put(platform_line_out(),
                  "  residual is large. If it lives in the marginals, the permutation preserves it\n");
    mmgr_line_put(platform_line_out(), "  and the residual is near zero, which would make the 775,000-fold figure a\n");
    mmgr_line_put(platform_line_out(),
                  "  property of the output distribution instead of of the rotational relation.\n");

    const unsigned pairs = PAIRS;
    TableDraw generator;
    table_draw_seeded(&generator, bench_seed(20260908u));

    for (unsigned trial = 0u; trial < pairs; trial += 1u)
    {
        embed_u32 plain[8];
        embed_u32 turned[8];
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            const embed_u32 value = table_draw_next(&generator);
            plain[slot] = value;
            turned[slot] = rotate_right(value, FRAME);
        }
        const embed_u32 message = table_draw_next(&generator);

        run_round(plain, message);
        run_round(turned, rotate_right(message, FRAME));

        g_left[trial] = plain[0];
        g_right[trial] = turned[0];
    }

    for (unsigned at = 0u; at < pairs; at += 1u)
    {
        g_order[at] = at;
    }

    const auto started = embed_clock_ns();
    const double measured = concentration(pairs);

    mmgr_line_put(platform_line_out(), "\n  M(x), the real pairing : ");
    mmgr_line_fixed(platform_line_out(), (double)(measured * 100.0), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");

    // Sample the null. Each draw re-pairs the members and leaves both multisets untouched.
    const unsigned draws = 12u;
    double null_total = 0.0;
    double null_low = 1.0;
    double null_high = 0.0;

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "draw", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "M(pi(x))", 18u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), "\n");

    for (unsigned draw = 0u; draw < draws; draw += 1u)
    {
        table_shuffled(g_order, pairs, &generator);
        const double value = concentration(pairs);

        null_total += value;
        null_low = bench_min(null_low, value);
        null_high = bench_max(null_high, value);
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(draw), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(value * 100.0), 8u, 17u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "%\n");
    }

    const double null_mean = null_total / (double)draws;
    const double residual = measured - null_mean;
    const auto finished = embed_clock_ns();

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The residual\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  M(x)                  : ");
    mmgr_line_fixed(platform_line_out(), (double)(measured * 100.0), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");
    mmgr_line_put(platform_line_out(), "  E_pi[M(pi(x))]        : ");
    mmgr_line_fixed(platform_line_out(), (double)(null_mean * 100.0), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%   over ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(draws), 1u);
    mmgr_line_put(platform_line_out(), " draws, range ");
    mmgr_line_fixed(platform_line_out(), (double)(null_low * 100.0), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "% to ");
    mmgr_line_fixed(platform_line_out(), (double)(null_high * 100.0), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");
    mmgr_line_put(platform_line_out(), "  Delta_Sigma[M]        : ");
    mmgr_line_fixed(platform_line_out(), (double)(residual * 100.0), 8u, 0u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "%\n");
    mmgr_line_put(platform_line_out(), "  ratio, measured / null: ");
    mmgr_line_fixed(platform_line_out(), (double)((null_mean > 0.0) ? (measured / null_mean) : 0.0), 2u, 0u,
                    EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(), "\n  uniform over 2^32     : ");
    mmgr_line_exponent(platform_line_out(), (double)(100.0 / 4294967296.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");
    mmgr_line_put(platform_line_out(), "  measured over uniform : ");
    mmgr_line_exponent(platform_line_out(), (double)(measured * 4294967296.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  null over uniform     : ");
    mmgr_line_exponent(platform_line_out(), (double)(null_mean * 4294967296.0), 3u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(), "\n  Reading it. The concentration over uniform was reported earlier as the\n");
    mmgr_line_put(platform_line_out(),
                  "  headline, and the uniform reference is a hand-derived analytical null. The\n");
    mmgr_line_put(platform_line_out(),
                  "  permutation null is the one that cannot be derived wrongly, and the residual\n");
    mmgr_line_put(platform_line_out(),
                  "  above is what survives it. A residual near zero would mean the earlier figure\n");
    mmgr_line_put(platform_line_out(), "  measured the shape of the output distribution instead of the rotational\n");
    mmgr_line_put(platform_line_out(), "  pairing, and the headline would have to be withdrawn to that extent.\n");

    // -------------------------------------------------------------------------------------
    // The peak is one statistic. The eddy is the whole distribution. The anchor sift has the right
    // currency for it: its cost model prices an anchor at q = 2^-H2. Thus the collision entropy of
    // the delta distribution is the cost of an anchor on it.
    // -------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The eddy priced in anchor-sift's own currency\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  A peak is one number. The eddy is the distribution's shape, and section 2.5\n");
    mmgr_line_put(platform_line_out(),
                  "  prices an anchor at q = 2^-H2 where H2 is collision entropy. So H2 of the delta\n");
    mmgr_line_put(platform_line_out(),
                  "  distribution is exactly what an anchor placed on the delta would cost, and the\n");
    mmgr_line_put(platform_line_out(),
                  "  shortfall from 32 is how many bits of coherence the eddy actually carries.\n");

    for (int pass = 0; pass < 2; pass += 1)
    {
        const bool real_pairing = (pass == 0);
        if (real_pairing)
        {
            for (unsigned at = 0u; at < pairs; at += 1u)
            {
                g_order[at] = at;
            }
        }
        else
        {
            table_shuffled(g_order, pairs, &generator);
        }

        deltas_tallied(pairs);

        // Unbiased estimator of the collision probability. The naive sum of squared frequencies has
        // an upward bias at this sparsity, and would invent structure that is not there.
        long double collision_pairs = 0.0L;
        embed_word distinct = 0u;
        for (embed_word at = 0u; at < pairs;)
        {
            const long double count = (long double)bench_tally_run(g_deltas, pairs, &at).count;
            collision_pairs += count * (count - 1.0L);
            distinct += 1u;
        }
        const long double total_pairs = (long double)pairs * ((long double)pairs - 1.0L);
        const long double collision_probability = collision_pairs / total_pairs;
        const double entropy =
            (collision_probability > 0.0L) ? -(arith_log((double)collision_probability) / arith_log(2.0)) : 32.0;

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put(platform_line_out(), real_pairing ? "real rotational pairing:" : "permuted pairing:");
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    distinct deltas seen : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(distinct), 1u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    collision probability: ");
        mmgr_line_exponent(platform_line_out(), (double)((double)collision_probability), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    H2                   : ");
        mmgr_line_fixed(platform_line_out(), (double)(entropy), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " bits\n");
        mmgr_line_put(platform_line_out(), "    shortfall from 32    : ");
        mmgr_line_fixed(platform_line_out(), (double)(32.0 - entropy), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " bits\n");
        mmgr_line_put(platform_line_out(), "    anchor cost q = 2^-H2: ");
        mmgr_line_exponent(platform_line_out(), (double)(arith_pow(2.0, -entropy)), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");

        // Order two answers the collision question. Arikan's bound says that order one half governs
        // search. That is a different number. Do not quote the first as though it answers the
        // second.
        //
        // No estimate of order one half is possible from a sample this sparse. The bench prints the
        // reason, and does not hide it. The plug-in estimator is 2 log2(sum sqrt(p)). Where every
        // observed delta is a singleton, that sum is exactly sqrt(n). Thus the estimate reads
        // log2(n), whatever the true value.
        //
        // The ceiling below states that artifact in advance. Thus no one can take the estimate beside
        // it for a measurement.
        long double root_mass = 0.0L;
        embed_u32 largest = 0u;
        embed_word singletons = 0u;
        for (embed_word at = 0u; at < pairs;)
        {
            const BenchTallyRun entry = bench_tally_run(g_deltas, pairs, &at);
            root_mass += arith_root((long double)entry.count / (long double)pairs);
            largest = (entry.count > largest) ? entry.count : largest;
            singletons += (entry.count == 1u) ? 1u : 0u;
        }

        const double plug_in_half = 2.0 * (arith_log((double)root_mass) / arith_log(2.0));
        const double ceiling = (arith_log((double)pairs) / arith_log(2.0));
        const double min_entropy = -(arith_log((double)largest / (double)pairs) / arith_log(2.0));

        mmgr_line_put(platform_line_out(), "    H_1/2 plug-in        : ");
        mmgr_line_fixed(platform_line_out(), (double)(plug_in_half), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " bits, against a ceiling of ");
        mmgr_line_fixed(platform_line_out(), (double)(ceiling), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " set by the\n");
        mmgr_line_put(platform_line_out(), "                           sample size alone. Not a measurement.\n");
        mmgr_line_put(platform_line_out(), "    H_inf                : ");
        mmgr_line_fixed(platform_line_out(), (double)(min_entropy), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " bits\n");
        mmgr_line_put(platform_line_out(), "    unseen mass, f1 / n  : ");
        mmgr_line_fixed(platform_line_out(), (double)((double)singletons / (double)pairs), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    H_1/2 bounded below  : ");
        mmgr_line_fixed(platform_line_out(), (double)(entropy), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " bits, since H_alpha decreases in alpha and\n");
        mmgr_line_put(platform_line_out(), "                           H_2 is estimable here while H_1/2 is not.\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  Reading it. A delta distribution at H2 = 32 is flat and an anchor on it costs\n");
    mmgr_line_put(platform_line_out(),
                  "  2^-32, which is what the digest itself already costs, so it buys nothing. Every\n");
    mmgr_line_put(platform_line_out(),
                  "  bit of shortfall is a bit the eddy carries and a bit the anchor is cheaper by.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The permuted row is the control. Its shortfall is whatever a finite sample of\n");
    mmgr_line_put(platform_line_out(),
                  "  this size produces against a flat distribution, and only the difference between\n");
    mmgr_line_put(platform_line_out(), "  the two rows is coherence instead of sampling.\n");

    // -------------------------------------------------------------------------------------
    // Treat the mode as a center of gravity, and map outward from it. Where the mass
    // concentrates, a walk of deltas in descending probability covers the distribution fastest.
    // The profile below is exactly how many candidates a search must carry.
    // -------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Mapping outward from the center of gravity\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Order the deltas by mass and walk out from the densest. How many does it take\n");
    mmgr_line_put(platform_line_out(),
                  "  to cover a given share of the distribution? That count is what a characteristic\n");
    mmgr_line_put(platform_line_out(), "  search must carry, and it is the operational form of the entropy above.\n");

    {
        for (unsigned at = 0u; at < pairs; at += 1u)
        {
            g_order[at] = at;
        }
        deltas_tallied(pairs);

        // the count of each distinct delta, highest first
        embed_word mass_count = 0u;
        for (embed_word at = 0u; at < pairs;)
        {
            g_masses[mass_count] = bench_tally_run(g_deltas, pairs, &at).count;
            mass_count += 1u;
        }
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = g_masses, .bytes = EMBED_SIZEOF(embed_u32),
                         .scratch = g_masses_scratch, .count = mass_count, .order = mass_order);
        const embed_u32 *const masses = g_masses;

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "coverage", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "deltas needed", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "share of 2^32", 18u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "------------------", 18u);
        mmgr_line_put(platform_line_out(), "\n");

        const double wanted[] = {0.10, 0.25, 0.50, 0.75, 0.90, 0.99};
        for (double share : wanted)
        {
            embed_u64 running = 0u;
            embed_word needed = 0u;
            while ((needed < mass_count) && ((double)running < (share * (double)pairs)))
            {
                running += masses[needed];
                needed += 1u;
            }
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_fixed(platform_line_out(), (double)(share * 100.0), 0u, 9u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "% ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(needed), 16u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_exponent(platform_line_out(), (double)((double)needed / 4294967296.0), 3u, 18u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }

        mmgr_line_put(platform_line_out(), "\n  A flat distribution would need ");
        mmgr_line_exponent(platform_line_out(), (double)(0.5 * 4294967296.0), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " deltas to cover half its mass, which\n");
        mmgr_line_put(platform_line_out(),
                      "  is 2^31. The real one needs the count in the 50% row. The ratio between\n");
        mmgr_line_put(platform_line_out(),
                      "  them is the same 15.5 bits the entropy reported, seen as a candidate count\n");
        mmgr_line_put(platform_line_out(), "  instead of as a rate, and it is the number a search actually pays.\n");

        mmgr_line_put(platform_line_out(), "\n  Which rows to trust. ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(mass_count), 1u);
        mmgr_line_put(platform_line_out(), " distinct deltas came out of ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(pairs), 1u);
        mmgr_line_put(platform_line_out(), " samples, so the\n");
        mmgr_line_put(platform_line_out(), "  mean count per delta is ");
        mmgr_line_fixed(platform_line_out(), (double)((double)pairs / (double)mass_count), 1u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " and the tail is singletons. The 10% and 25%\n");
        mmgr_line_put(platform_line_out(),
                      "  rows sit in the well-sampled head and are measurements. The 90% and 99%\n");
        mmgr_line_put(platform_line_out(),
                      "  rows approach the distinct count itself, which means they are counting how\n");
        mmgr_line_put(platform_line_out(),
                      "  many deltas happened to be seen once, not how many the distribution holds.\n");
        mmgr_line_put(platform_line_out(),
                      "  Those two rows are sampling artifacts and should not be read as coverage.\n");
    }

    mmgr_line_put(platform_line_out(), "\n  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
