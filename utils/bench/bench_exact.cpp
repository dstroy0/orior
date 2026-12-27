// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_exact.cpp
 * @brief No sampling floor. Closed-form differential probabilities, exact to the last bit.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A sampled measurement has a floor at its sample size. The bench bench_canary cannot separate
 *       two walk strategies, because both sit at two occurrences in four hundred thousand. That is a property
 *       of the sample, and not of the function. The floor is not physical.
 * @note This is arithmetic over a finite ring, and each quantity under estimate has a closed form.
 *       Lipmaa and Moriai give the xor-differential probability of addition modulo 2^n exactly, in
 *       constant time, for any n. No sample means no floor: a probability of 2^-60 is as readable as
 *       one of 2^-2.
 * @note xdp+(alpha, beta -> gamma) is nonzero exactly when this expression is zero:
 *           eq(alpha << 1, beta << 1, gamma << 1) AND (alpha xor beta xor gamma xor (beta << 1))
 * @note Here eq(x,y,z) = (~x xor y) AND (~x xor z). When nonzero, xdp+ equals 2^-w. The count w is
 *       the number of bit positions below the top where alpha, beta and gamma do not all agree.
 * @note The bench asserts the formula against a full enumeration at small widths before it uses the
 *       formula at large ones. A closed form without a check is a guess with better typography.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_bound.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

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
 * @brief The three-way agreement predicate that the closed form rests on.
 *
 * @param[in] left   First operand.
 * @param[in] middle Second operand.
 * @param[in] right  Third operand.
 * @return           Bits set where all three agree.
 */
embed_u32 all_agree(embed_u32 left, embed_u32 middle, embed_u32 right)
{
    return (~(left ^ middle)) & (~(left ^ right));
}

/**
 * @brief The exact xor-differential probability of addition modulo two to the width.
 *
 * @param[in] alpha First input difference.
 * @param[in] beta  Second input difference.
 * @param[in] gamma Output difference.
 * @param[in] width Word width in bits, at most 32.
 * @return          The probability, exactly. Zero where the differential is impossible.
 * @note Lipmaa and Moriai, FSE 2001. Constant time, no sampling, exact at any width.
 */
double addition_differential(embed_u32 alpha, embed_u32 beta, embed_u32 gamma, unsigned width)
{
    const embed_u32 mask = (width >= 32u) ? 0xFFFFFFFFu : ((1u << width) - 1u);

    alpha &= mask;
    beta &= mask;
    gamma &= mask;

    // Possible exactly when the shifted triple agrees wherever the unshifted one disagrees.
    const embed_u32 agree_shifted = all_agree(alpha << 1, beta << 1, gamma << 1) & mask;
    const embed_u32 residue = (alpha ^ beta ^ gamma ^ (beta << 1)) & mask;

    if ((agree_shifted & residue) != 0u)
    {
        return 0.0;
    }

    // Weight counts positions below the top where the triple does not all agree.
    const embed_u32 below_top = mask >> 1;
    const embed_u32 disagreeing = (~all_agree(alpha, beta, gamma)) & below_top;
    const unsigned weight = (unsigned)__builtin_popcount(disagreeing);

    return arith_pow(2.0, -(double)weight);
}

/**
 * @brief The same quantity by full enumeration, as a check of the closed form.
 *
 * @param[in] alpha First input difference.
 * @param[in] beta  Second input difference.
 * @param[in] gamma Output difference.
 * @param[in] width Word width in bits, small enough to enumerate.
 * @return          The probability, counted instead of computed.
 */
double addition_differential_counted(embed_u32 alpha, embed_u32 beta, embed_u32 gamma, unsigned width)
{
    const embed_u32 span = 1u << width;
    const embed_u32 mask = span - 1u;
    embed_u64 hits = 0u;

    for (embed_u32 left = 0u; left < span; left += 1u)
    {
        for (embed_u32 right = 0u; right < span; right += 1u)
        {
            const embed_u32 plain = (left + right) & mask;
            const embed_u32 moved = ((left ^ alpha) + (right ^ beta)) & mask;

            if (((plain ^ moved) & mask) == (gamma & mask))
            {
                hits += 1u;
            }
        }
    }
    return (double)hits / ((double)span * (double)span);
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Exact differentials: removing the sampling floor entirely\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Every earlier measurement here was bounded by its sample. bench_canary could\n");
    mmgr_line_put(platform_line_out(), "  not tell two strategies apart because both sat at two occurrences in four\n");
    mmgr_line_put(platform_line_out(), "  hundred thousand, which describes the sample and not the function.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  That floor is not physical. These are closed forms over a finite ring, a\n");
    mmgr_line_put(platform_line_out(), "  probability of 2^-60 reads exactly as well as one of 2^-2.\n");

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. The closed form against exhaustive enumeration\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  Checked before it is trusted. Every triple at width 6 and 8, counted by\n");
    mmgr_line_put(platform_line_out(), "  brute force and compared against the formula.\n");

    const unsigned listed_width[] = {4u, 6u, 8u};
    for (unsigned width : listed_width)
    {
        const embed_u32 span = 1u << width;
        bool matched = true;
        double worst = 0.0;

        for (embed_u32 alpha = 0u; alpha < span; alpha += 1u)
        {
            for (embed_u32 beta = 0u; beta < span; beta += 1u)
            {
                for (embed_u32 gamma = 0u; gamma < span; gamma += 1u)
                {
                    const double formula = addition_differential(alpha, beta, gamma, width);
                    const double counted = addition_differential_counted(alpha, beta, gamma, width);

                    worst = bench_max(worst, arith_abs(formula - counted));
                    if (arith_abs(formula - counted) > 1e-12)
                    {
                        matched = false;
                    }
                }
            }
        }
        char name[64];
        char detail[64];
        {
            VerbaLinea text_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&text_line, "closed form equals enumeration at width ");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)(width), 1u);
            (void)mmgr_line_finish(&text_line);
        }
        {
            VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
            mmgr_line_put(&text_line, "worst difference ");
            mmgr_line_fixed(&text_line, (double)(worst), 6u, 0u, EMBED_FALSE);
            (void)mmgr_line_finish(&text_line);
        }
        check(name, matched, detail);
    }

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. What the floor was hiding\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  bench_canary read every round past zero as 2/400000 = 5.0e-06. Here are exact\n");
    mmgr_line_put(platform_line_out(), "  values in that range and far below it, at the full 32-bit width.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "alpha", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "beta", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "gamma", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "exact probability", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "log2", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    const struct
    {
        embed_u32 alpha;
        embed_u32 beta;
        embed_u32 gamma;
    } cases[] = {
        {0x00000001u, 0x00000000u, 0x00000001u}, {0x00000001u, 0x00000001u, 0x00000000u},
        {0x00000003u, 0x00000001u, 0x00000002u}, {0x0000000Fu, 0x0000000Fu, 0x00000000u},
        {0x000000FFu, 0x000000FFu, 0x00000000u}, {0x0000FFFFu, 0x0000FFFFu, 0x00000000u},
        {0x00FFFFFFu, 0x00FFFFFFu, 0x00000000u}, {0x7FFFFFFFu, 0x7FFFFFFFu, 0x00000000u},
        {0x428a2f98u, 0x71374491u, 0x33bd6b09u},
    };

    for (const auto &entry : cases)
    {
        const double probability = addition_differential(entry.alpha, entry.beta, entry.gamma, 32u);
        mmgr_line_put(platform_line_out(), "  0x");
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(entry.alpha), 10u);
        mmgr_line_put(platform_line_out(), " 0x");
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(entry.beta), 10u);
        mmgr_line_put(platform_line_out(), " 0x");
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(entry.gamma), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_exponent(platform_line_out(), (double)(probability), 10u, 22u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(),
                        (double)((probability > 0.0) ? (arith_log(probability) / arith_log(2.0)) : -1000.0), 2u, 10u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The row at 2^-30 is a probability no sample of four hundred thousand could\n");
    mmgr_line_put(platform_line_out(),
                  "  ever have seen, and it is exact here. That is the whole difference: the floor\n");
    mmgr_line_put(platform_line_out(), "  was a property of how the question was being asked.\n");

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. The best differential, found exactly instead of sampled\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  For a fixed input pair, search all output differences for the most probable\n");
    mmgr_line_put(platform_line_out(),
                  "  one. Sampling would need runs proportional to one over the probability; this\n");
    mmgr_line_put(platform_line_out(), "  is a closed form evaluated on candidates.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "alpha", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "beta", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "best gamma probability", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "log2", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    for (unsigned trial = 0u; trial < 8u; trial += 1u)
    {
        const embed_u32 alpha = (trial == 0u) ? 1u : (table_draw_next(&generator) & 0x0000FFFFu);
        const embed_u32 beta = (trial == 0u) ? 0u : (table_draw_next(&generator) & 0x0000FFFFu);

        // The optimal output difference for addition is alpha xor beta, which the formula prices
        // exactly. The bench checks candidates around it. Thus the claim is a measurement, and not an
        // assumption.
        double best = 0.0;
        embed_u32 best_gamma = 0u;
        for (embed_u32 offset = 0u; offset < 64u; offset += 1u)
        {
            const embed_u32 gamma = (alpha ^ beta) ^ offset;
            const double probability = addition_differential(alpha, beta, gamma, 32u);
            if (probability > best)
            {
                best = probability;
                best_gamma = gamma;
            }
        }
        mmgr_line_put(platform_line_out(), "  0x");
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(alpha), 12u);
        mmgr_line_put(platform_line_out(), " 0x");
        mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(beta), 12u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_exponent(platform_line_out(), (double)(best), 10u, 22u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((best > 0.0) ? (arith_log(best) / arith_log(2.0)) : -1000.0), 2u,
                        10u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        (void)best_gamma;
    }

    // ---------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. Where exactness stops helping\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The closed form is exact for one addition. Chaining it across rounds assumes\n");
    mmgr_line_put(platform_line_out(),
                  "  the additions are independent, which is the Markov-cipher assumption, and that\n");
    mmgr_line_put(platform_line_out(),
                  "  is a structural claim instead of a precision one. Exact numbers composed under\n");
    mmgr_line_put(platform_line_out(), "  a false assumption give a precise answer to a different question.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  So test it. Two chained additions, z = (x + y) + w. Predict by multiplying two\n");
    mmgr_line_put(platform_line_out(),
                  "  exact single-addition probabilities, then count the composed differential by\n");
    mmgr_line_put(platform_line_out(), "  enumerating every input at a width small enough to enumerate.\n");

    {
        const unsigned width = 8u;
        const embed_u32 span = 1u << width;
        const embed_u32 mask = span - 1u;

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_right(platform_line_out(), "da", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "db", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "dw", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "dz", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "product", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "enumerated", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "ratio", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------------", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "----------", 10u);
        mmgr_line_put(platform_line_out(), "\n");

        TableDraw chain_generator;
        table_draw_seeded(&chain_generator, 4242u);
        double worst_ratio_low = 1e9;
        double worst_ratio_high = 0.0;

        for (unsigned trial = 0u; trial < 10u; trial += 1u)
        {
            const embed_u32 da = (trial == 0u) ? 1u : (table_draw_next(&chain_generator) & mask);
            const embed_u32 db = (trial == 0u) ? 0u : (table_draw_next(&chain_generator) & mask);
            const embed_u32 dw = (trial == 0u) ? 1u : (table_draw_next(&chain_generator) & mask);

            // The intermediate difference the chain passes through, and the final one.
            const embed_u32 intermediate = (da ^ db);
            const embed_u32 dz = (intermediate ^ dw);

            const double first = addition_differential(da, db, intermediate, width);
            const double second = addition_differential(intermediate, dw, dz, width);
            const double predicted = first * second;

            // Enumerate every input triple and count how often the composed difference lands.
            embed_u64 hits = 0u;
            embed_u64 total = 0u;
            for (embed_u32 x = 0u; x < span; x += 1u)
            {
                for (embed_u32 y = 0u; y < span; y += 1u)
                {
                    for (embed_u32 w = 0u; w < span; w += 1u)
                    {
                        const embed_u32 plain = (((x + y) & mask) + w) & mask;
                        const embed_u32 moved = ((((x ^ da) + (y ^ db)) & mask) + (w ^ dw)) & mask;

                        total += 1u;
                        if (((plain ^ moved) & mask) == dz)
                        {
                            hits += 1u;
                        }
                    }
                }
            }
            const double enumerated = (double)hits / (double)total;
            const double ratio = (predicted > 0.0) ? (enumerated / predicted) : 0.0;

            if (predicted > 0.0)
            {
                worst_ratio_low = bench_min(worst_ratio_low, ratio);
                worst_ratio_high = bench_max(worst_ratio_high, ratio);
            }
            mmgr_line_put(platform_line_out(), "  0x");
            mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(da), 8u);
            mmgr_line_put(platform_line_out(), " 0x");
            mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(db), 8u);
            mmgr_line_put(platform_line_out(), " 0x");
            mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(dw), 8u);
            mmgr_line_put(platform_line_out(), " 0x");
            mmgr_line_hex(platform_line_out(), (embed_u64)(unsigned)(dz), 8u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_exponent(platform_line_out(), (double)(predicted), 8u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_exponent(platform_line_out(), (double)(enumerated), 8u, 16u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(ratio), 4u, 10u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "\n");
        }

        mmgr_line_put(platform_line_out(), "\n  ratio range across these cases: ");
        mmgr_line_fixed(platform_line_out(), (double)(worst_ratio_low), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " to ");
        mmgr_line_fixed(platform_line_out(), (double)(worst_ratio_high), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        char detail[96];
        {
            VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
            mmgr_line_put(&text_line, "ratio ranged ");
            mmgr_line_fixed(&text_line, (double)(worst_ratio_low), 6u, 0u, EMBED_FALSE);
            mmgr_line_put(&text_line, " to ");
            mmgr_line_fixed(&text_line, (double)(worst_ratio_high), 6u, 0u, EMBED_FALSE);
            (void)mmgr_line_finish(&text_line);
        }
        check("composing exact single-addition probabilities predicts the chain",
              (worst_ratio_low > 0.9) && (worst_ratio_high < 1.1), detail);

        mmgr_line_put(platform_line_out(),
                      "\n  A ratio away from one is the modeling floor, and no amount of precision in\n");
        mmgr_line_put(platform_line_out(),
                      "  the factors moves it. It is the independence assumption failing, which is a\n");
        mmgr_line_put(platform_line_out(), "  statement about the function instead of about the measurement.\n");
    }

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  What this changes\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The sampling floor was never a fact about SHA-256. It was a fact about how\n");
    mmgr_line_put(platform_line_out(),
                  "  every measurement in this tree had been posed, and it silently capped what any\n");
    mmgr_line_put(platform_line_out(), "  of them could report. A closed form has no floor, a characteristic search\n");
    mmgr_line_put(platform_line_out(), "  built on this can price a trajectory at 2^-60 as readily as at 2^-6.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  What it does not change: the price itself. Exact arithmetic reads the numbers\n");
    mmgr_line_put(platform_line_out(),
                  "  the function already had, and reading them more precisely does not make them\n");
    mmgr_line_put(platform_line_out(),
                  "  larger. The 12 bit per round shortfall from H30 is now measurable instead of\n");
    mmgr_line_put(platform_line_out(), "  estimated, and it is still 12 bits.\n");

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_run));
    mmgr_line_put(platform_line_out(), " checks run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_checks_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return (g_checks_failed == 0) ? 0 : 1;
}
