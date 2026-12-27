// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_tail.cpp
 * @brief The tail as error, and the hypothesis of a periodic disturbance on a co-arm.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The sparse part of the delta distribution is not a sample artifact that more samples would
 *       resolve. The tail is the error term, by definition. The task is to drive it down, and not to
 *       sample it better. The chapter on wants in theory/workbooks/orior states the tail error as a
 *       recursive function of the tail, with a target of 10^-26.
 * @note The claim under test is in theory/thought_experiments/orior, under tail error under a
 *       periodic disturbance. A periodic disturbance on one arm lowers the joint error on an
 *       undisturbed co-arm by several orders of magnitude. It is the most concrete positive
 *       prediction available, and this bench tests it.
 * @note The mechanism, if it works, is decorrelation. Co-arms that estimate one quantity from the
 *       same type of sample carry correlated error. Correlated error does not average out across
 *       arms. A disturbance that is periodic, and not random, decorrelates one arm from the others
 *       in a way that the joint estimator can cancel.
 * @note That is dither. The theory of signals gives it a sound basis. Thus the prediction is not
 *       exotic.
 * @note Three conditions, because two would not separate the mechanism from the disturbance: no
 *       disturbance, periodic disturbance, and random disturbance of the same magnitude. If periodic
 *       beats random, the periodicity does the work. If both beat none equally, any dither does.
 *       If neither beats none, the claim does not hold here.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_seed.h"
#include "bench_tally.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

/** @brief The frame the sweep selected. */
const unsigned FRAME = 31u;

/** @brief The standard's first round constant. */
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

/**
 * @brief Draws one rotational-XOR delta.
 *
 * @param[in,out] generator  Random source [BORROWS].
 * @param[in]     disturbance Applied to the turned member's message word, zero for none.
 * @return                   The output delta on word zero.
 */
embed_u32 draw_delta(TableDraw &generator, embed_u32 disturbance)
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
    run_round(turned, rotate_right(message, FRAME) ^ disturbance);

    return turned[0] ^ rotate_right(plain[0], FRAME);
}

/** @brief The draws of one run at max: the reference run's. */
const embed_word DRAWS_MAX = 8000000u;

/** @brief The deltas of a run, and the room that their sort takes. One run fills them at a time. */
embed_u32 g_deltas[DRAWS_MAX];
embed_u32 g_deltas_scratch[DRAWS_MAX];

/**
 * @brief Sorts the first `drawn` deltas of g_deltas, and so groups each delta with its repeats.
 *
 * @param[in] drawn How many draws g_deltas holds.
 */
void deltas_sorted(embed_word drawn)
{
    bench_tally_sorted(g_deltas, g_deltas_scratch, drawn);
}

/**
 * @brief The quantity under estimate: the collision probability of the delta distribution.
 *
 * @param[in] drawn How many draws g_deltas holds, sorted.
 * @return          The unbiased collision probability.
 * @note Unbiased form, because the naive sum of squared frequencies runs high at this sparsity and
 *       would report structure that is not there.
 */
double collision_probability(embed_u64 drawn)
{
    long double colliding = 0.0L;

    for (embed_word at = 0u; at < drawn;)
    {
        const long double count = (long double)bench_tally_run(g_deltas, drawn, &at).count;
        colliding += count * (count - 1.0L);
    }
    const long double total = (long double)drawn * ((long double)drawn - 1.0L);
    return (total > 0.0L) ? (double)(colliding / total) : 0.0;
}

/** @brief The type of disturbance on a co-arm. */
enum class Disturbance
{
    None,
    Periodic,
    Random
};

/**
 * @brief Estimates the target from co-arms. One of them may carry a disturbance.
 *
 * @param[in,out] generator Random source [BORROWS].
 * @param[in]     arms      How many co-arms.
 * @param[in]     per_arm   Draws per arm.
 * @param[in]     type      Which disturbance the first arm carries.
 * @param[in]     period    Period of the disturbance where it is periodic.
 * @param[in]     magnitude The disturbance value.
 * @return                  The joint estimate: the mean across arms.
 */
double joint_estimate(TableDraw &generator, unsigned arms, unsigned per_arm, Disturbance type, unsigned period,
                      embed_u32 magnitude)
{
    double total = 0.0;

    for (unsigned arm = 0u; arm < arms; arm += 1u)
    {
        for (unsigned draw = 0u; draw < per_arm; draw += 1u)
        {
            embed_u32 disturbance = 0u;

            // Only the first arm is ever disturbed. The rest are the undisturbed co-arms whose
            // joint error the claim is about.
            if (arm == 0u)
            {
                if (type == Disturbance::Periodic)
                {
                    disturbance = ((draw % period) == 0u) ? magnitude : 0u;
                }
                else if (type == Disturbance::Random)
                {
                    // Same expected rate as the periodic case. Thus magnitude is not the variable.
                    disturbance = ((table_draw_next(&generator) % period) == 0u) ? magnitude : 0u;
                }
            }
            g_deltas[draw] = draw_delta(generator, disturbance);
        }
        deltas_sorted(per_arm);
        total += collision_probability(per_arm);
    }
    return total / (double)arms;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The tail as error, and periodic disturbance on a co-arm\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    TableDraw generator;
    table_draw_seeded(&generator, bench_seed(20260908u));
    const auto started = embed_clock_ns();

    // -------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Head and tail, separated\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  The tail is the error term instead of an undersampled part of the signal, so\n");
    mmgr_line_put(platform_line_out(), "  it gets separated and measured instead of apologised for.\n");

    {
        const unsigned drawn = 4000000u;
        for (unsigned draw = 0u; draw < drawn; draw += 1u)
        {
            g_deltas[draw] = draw_delta(generator, 0u);
        }
        deltas_sorted(drawn);

        embed_u64 singleton_mass = 0u;
        embed_u64 head_mass = 0u;
        embed_word singletons = 0u;
        embed_word doubletons = 0u;
        embed_word head = 0u;
        embed_word distinct = 0u;

        for (embed_word at = 0u; at < drawn;)
        {
            const BenchTallyRun entry = bench_tally_run(g_deltas, drawn, &at);
            distinct += 1u;
            if (entry.count == 1u)
            {
                singletons += 1u;
            }
            if (entry.count == 2u)
            {
                doubletons += 1u;
            }
            if (entry.count <= 2u)
            {
                singleton_mass += entry.count;
            }
            else
            {
                head_mass += entry.count;
                head += 1u;
            }
        }

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "deltas", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "mass", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "----------------------------------", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "--------------", 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "head, count above two", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(head), 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)head_mass / (double)drawn), 4u, 13u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "%\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "tail, count at or below two", 34u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(singletons + doubletons), 14u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(100.0 * (double)singleton_mass / (double)drawn), 4u, 13u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "%\n");

        // The code keeps the tail here, and must keep it. The unbiased collision estimator below
        // weights a delta by c(c-1), which is exactly zero for a singleton. Thus that estimator
        // throws the whole tail away by construction. The tail is the most sensitive part of the
        // distribution. Only the singleton and doubleton counts carry information about the part
        // that the sample never saw.
        const double coverage = 1.0 - ((double)singletons / (double)drawn); // Good-Turing coverage.
        const double unseen_mass = (double)singletons / (double)drawn;
        const double chao_total =
            (double)distinct +
            ((doubletons > 0u) ? (((double)singletons * (double)singletons) / (2.0 * (double)doubletons)) : 0.0);

        mmgr_line_put(platform_line_out(), "\n  Read through the tail instead of past it:\n");
        mmgr_line_put(platform_line_out(), "    singletons f1              : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(singletons), 1u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    doubletons f2              : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(doubletons), 1u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    Good-Turing coverage       : ");
        mmgr_line_fixed(platform_line_out(), (double)(coverage), 8u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    unseen mass, f1/N          : ");
        mmgr_line_exponent(platform_line_out(), (double)(unseen_mass), 8u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    distinct deltas observed   : ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(distinct), 1u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    Chao1 estimate of the total: ");
        mmgr_line_fixed(platform_line_out(), (double)(chao_total), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    never observed             : ");
        mmgr_line_fixed(platform_line_out(), (double)(chao_total - (double)distinct), 0u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");

        mmgr_line_put(platform_line_out(),
                      "\n  Those last four lines exist only because the tail was kept. f1 and f2 are\n");
        mmgr_line_put(platform_line_out(),
                      "  the sole part of a sample that says anything about what the sample missed,\n");
        mmgr_line_put(platform_line_out(),
                      "  and an estimator that zeroes them can report a distribution it has barely\n");
        mmgr_line_put(platform_line_out(), "  seen as though it had seen all of it.\n");
    }

    // -------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. hourly_supposition item 1, tested\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Claim: introducing a periodic disturbance adjusts the joint error toward zero\n");
    mmgr_line_put(platform_line_out(), "  by several orders of magnitude on an undisturbed co-arm.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Eight co-arms estimate the collision probability of the delta distribution.\n");
    mmgr_line_put(platform_line_out(),
                  "  Only arm zero is ever disturbed. The reference is a single large run, and the\n");
    mmgr_line_put(platform_line_out(),
                  "  error is the distance from it. Three conditions, so periodicity is separable\n");
    mmgr_line_put(platform_line_out(), "  from the mere presence of a disturbance.\n");

    // The reference, from one large undisturbed run.
    double reference = 0.0;
    {
        const unsigned drawn = 8000000u;
        for (unsigned draw = 0u; draw < drawn; draw += 1u)
        {
            g_deltas[draw] = draw_delta(generator, 0u);
        }
        deltas_sorted(drawn);
        reference = collision_probability(drawn);
    }
    mmgr_line_put(platform_line_out(), "\n  reference collision probability : ");
    mmgr_line_exponent(platform_line_out(), (double)(reference), 8u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "   (8,000,000 draws)\n");

    const unsigned repeats = 24u;
    const unsigned arms = 8u;
    const unsigned per_arm = 60000u;
    const unsigned period = 64u;
    const embed_u32 magnitude = 0x00000001u;

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "condition", 24u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "mean |error|", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "vs undisturbed", 18u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "------------------------", 24u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------------", 18u);
    mmgr_line_put(platform_line_out(), "\n");

    double baseline = 0.0;

    for (int condition = 0; condition < 3; condition += 1)
    {
        const Disturbance type = (condition == 0)   ? Disturbance::None
                                 : (condition == 1) ? Disturbance::Periodic
                                                    : Disturbance::Random;
        const char *name = (condition == 0)   ? "no disturbance"
                           : (condition == 1) ? "periodic, period 64"
                                              : "random, same rate";

        double error_total = 0.0;
        for (unsigned repeat = 0u; repeat < repeats; repeat += 1u)
        {
            const double estimate = joint_estimate(generator, arms, per_arm, type, period, magnitude);
            error_total += arith_abs(estimate - reference);
        }
        const double mean_error = error_total / (double)repeats;
        if (condition == 0)
        {
            baseline = mean_error;
        }

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), name, 24u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_exponent(platform_line_out(), (double)(mean_error), 8u, 18u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((mean_error > 0.0) ? (baseline / mean_error) : 0.0), 4u, 17u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "x\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  Reading it. A ratio above one means the disturbance reduced the joint error,\n");
    mmgr_line_put(platform_line_out(), "  which is the claim. Several orders of magnitude would be a ratio in the\n");
    mmgr_line_put(platform_line_out(), "  thousands. A ratio near one means the disturbance did nothing here, and a\n");
    mmgr_line_put(platform_line_out(), "  ratio below one means it hurt.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  If periodic and random come out together, any dither is doing the work and\n");
    mmgr_line_put(platform_line_out(),
                  "  the periodicity is not the mechanism. If periodic wins alone, the period is.\n");

    const auto finished = embed_clock_ns();
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  elapsed ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)(finished - started) / 1.0e9)), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " s\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    return 0;
}
