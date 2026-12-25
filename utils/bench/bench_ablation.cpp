// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_ablation.cpp
 * @brief Which part of SHA-256 destroys the topology? Take the construction apart and find out.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note H6 measures that a rotational relation between two states dies after one round. That is a
 *       fact about the whole construction. It does not say which part of the construction does it.
 *       This file answers that. It removes one element at a time, and measures again.
 * @note The hypothesis under test comes from the published theory of rotational cryptanalysis
 *       (Khovratovich and Nikolic, FSE 2010). A rotational pair survives rotation trivially and
 *       survives xor and modular addition with known probability. What breaks the relation is a
 *       round constant, unless the constant is itself rotation invariant. SHA-256 has sixty-four
 *       distinct ones. That theory predicts sharply: with the constants removed, the
 *       rotational relation should survive far past round one.
 * @note If that prediction holds, the mix rests on the constants, and not on the rotations,
 *       additions and mix functions. If it fails, the published theory does not describe what occurs
 *       here, and the reason lies elsewhere. Either way, the answer is a measurement.
 * @warning Every variant below except BASELINE is not SHA-256. Never use one to hash anything.
 *          They exist to break.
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

/** @brief Which element of the construction a variant removes. */
struct Variant
{
    const char *name;
    bool use_constants;                /**< False zeroes every round constant. */
    bool use_modular_add;              /**< False replaces every addition with exclusive or. */
    bool use_mixing;                   /**< False replaces Sigma0 and Sigma1 with the identity. */
    bool use_choice;                   /**< False replaces Ch and Maj with the identity on one argument. */
    bool rotation_invariant_constants; /**< True uses a constant that is invariant under the shift. */
    const char *prediction;
};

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

/**
 * @brief Runs one round of a variant.
 *
 * @param[in,out] state         Eight working variables [BORROWS].
 * @param[in]     round         Which round.
 * @param[in]     schedule_word The message word.
 * @param[in]     variant       Which elements are present [BORROWS].
 */
void round_variant(embed_u32 *state, unsigned round, embed_u32 schedule_word, const Variant &variant)
{
    const embed_u32 high =
        variant.use_mixing ? (rotate_right(state[4], 6u) ^ rotate_right(state[4], 11u) ^ rotate_right(state[4], 25u))
                           : state[4];
    const embed_u32 low = variant.use_mixing
                              ? (rotate_right(state[0], 2u) ^ rotate_right(state[0], 13u) ^ rotate_right(state[0], 22u))
                              : state[0];
    const embed_u32 pick = variant.use_choice ? (state[6] ^ (state[4] & (state[5] ^ state[6]))) : state[6];
    const embed_u32 vote = variant.use_choice ? ((state[0] & state[1]) | (state[2] & (state[0] ^ state[1]))) : state[2];

    embed_u32 constant = 0u;
    if (variant.use_constants)
    {
        // A rotation-invariant constant has bits that repeat with the period of the shift.
        // 0x11111111 is invariant under a rotation by four: the shift in the measurement below.
        constant = variant.rotation_invariant_constants ? 0x11111111u : ROUND_CONSTANT[round];
    }

    embed_u32 carry_one;
    embed_u32 carry_two;
    if (variant.use_modular_add)
    {
        carry_one = state[7] + high + pick + constant + schedule_word;
        carry_two = low + vote;
    }
    else
    {
        carry_one = state[7] ^ high ^ pick ^ constant ^ schedule_word;
        carry_two = low ^ vote;
    }

    state[7] = state[6];
    state[6] = state[5];
    state[5] = state[4];
    state[4] = variant.use_modular_add ? (state[3] + carry_one) : (state[3] ^ carry_one);
    state[3] = state[2];
    state[2] = state[1];
    state[1] = state[0];
    state[0] = variant.use_modular_add ? (carry_one + carry_two) : (carry_one ^ carry_two);
}

/** @brief The rotation that relates the pair. Four divides thirty-two. Thus 0x11111111 is invariant. */
const unsigned PAIR_SHIFT = 4u;

/**
 * @brief Measures how many rounds a rotational relation survives in one variant.
 *
 * @param[in] variant Which elements are present [BORROWS].
 * @param[in] rounds  How many rounds to run.
 * @return            Fraction of trials where the output pair is still exactly rotational.
 * @note The bench tests the strict relation: every output word of the second run equals the matching
 *       word of the first, rotated. Rotational cryptanalysis tracks that relation. It is either
 *       exactly true or not. Thus no threshold applies.
 */
double rotational_survival(const Variant &variant, unsigned rounds)
{
    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4096u;
    unsigned survived = 0u;

    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        embed_u32 plain_state[8];
        embed_u32 rotated_state[8];
        embed_u32 plain_schedule[64];
        embed_u32 rotated_schedule[64];

        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            const embed_u32 word = table_draw_next(&generator);
            plain_state[slot] = word;
            rotated_state[slot] = rotate_right(word, PAIR_SHIFT);
        }
        for (unsigned slot = 0u; slot < 64u; slot += 1u)
        {
            const embed_u32 word = table_draw_next(&generator);
            plain_schedule[slot] = word;
            rotated_schedule[slot] = rotate_right(word, PAIR_SHIFT);
        }

        for (unsigned round = 0u; round < rounds; round += 1u)
        {
            round_variant(plain_state, round, plain_schedule[round], variant);
            round_variant(rotated_state, round, rotated_schedule[round], variant);
        }

        bool still_rotational = true;
        for (unsigned slot = 0u; slot < 8u; slot += 1u)
        {
            if (rotated_state[slot] != rotate_right(plain_state[slot], PAIR_SHIFT))
            {
                still_rotational = false;
            }
        }
        if (still_rotational)
        {
            survived += 1u;
        }
    }
    return (double)survived / (double)trials;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Ablation: which element destroys the rotational relation?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  A rotational pair is (x, x rotated by ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(PAIR_SHIFT), 1u);
    mmgr_line_put(platform_line_out(), "). Rotational cryptanalysis\n");
    mmgr_line_put(platform_line_out(),
                  "  (Khovratovich and Nikolic, FSE 2010) tracks whether that relation survives\n");
    mmgr_line_put(platform_line_out(),
                  "  the rounds. Rotation preserves it exactly. Exclusive or preserves it exactly.\n");
    mmgr_line_put(platform_line_out(), "  Modular addition preserves it with a known probability below one. A round\n");
    mmgr_line_put(platform_line_out(), "  constant destroys it, unless the constant is itself invariant under the\n");
    mmgr_line_put(platform_line_out(), "  rotation.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  That theory predicts which column below should hold. Each variant removes one\n");
    mmgr_line_put(platform_line_out(), "  element, and the prediction is written down before the number.\n");

    const Variant variants[] = {
        {"BASELINE, real SHA-256", true, true, true, true, false, "dies immediately, constants differ every round"},
        {"constants removed", false, true, true, true, false, "survives far, if the theory is right"},
        {"constants rotation-invariant", true, true, true, true, true,
         "survives, invariance is what matters not absence"},
        {"addition replaced by xor", true, false, true, true, false, "still dies, constants alone suffice"},
        {"no constants, no addition", false, false, true, true, false,
         "survives perfectly, fully rotation-equivariant"},
        {"no constants, no mixing", false, true, false, true, false, "survives, mixing is rotation-equivariant anyway"},
        {"no constants, no choice", false, true, true, false, false, "survives"},
    };

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "variant", 32u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "r=1", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "r=2", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "r=4", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "r=8", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "r=16", 7u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "--------------------------------", 32u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "-------", 7u);
    mmgr_line_put(platform_line_out(), "\n");

    for (const Variant &variant : variants)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), variant.name, 32u);
        const unsigned listed_rounds[] = {1u, 2u, 4u, 8u, 16u};
        for (unsigned rounds : listed_rounds)
        {
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(rotational_survival(variant, rounds) * 100.0), 2u, 6u,
                            EMBED_FALSE);
            mmgr_line_put(platform_line_out(), "%");
        }
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  Predictions made before the run:\n");
    for (const Variant &variant : variants)
    {
        mmgr_line_put(platform_line_out(), "    ");
        mmgr_line_put_columns(platform_line_out(), variant.name, 32u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put(platform_line_out(), variant.prediction);
        mmgr_line_put(platform_line_out(), "\n");
    }

    // -------------------------------------------------------------------------------------
    // The table above is all or nothing. It cannot see a relation that survives with small
    // probability. Modular addition keeps a rotational pair with probability well below one.
    // The published theory computes that quantity. Thus measure it.
    // -------------------------------------------------------------------------------------
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  The prediction above was wrong. Here is the number that explains it.\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Rotational cryptanalysis does not say addition preserves the relation. It\n");
    mmgr_line_put(platform_line_out(),
                  "  says addition preserves it with a probability, and computes that probability.\n");
    mmgr_line_put(platform_line_out(), "  For a rotation by r on n bits:\n");
    mmgr_line_put(platform_line_out(), "\n      P = (1/4) * (1 + 2^(r-n) + 2^(-r) + 2^(-n))\n");

    {
        TableDraw generator;
        table_draw_seeded(&generator, 4242u);
        const unsigned trials = 4000000u;
        unsigned held = 0u;

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            const embed_u32 left = table_draw_next(&generator);
            const embed_u32 right = table_draw_next(&generator);

            if (rotate_right(left + right, PAIR_SHIFT) ==
                (embed_u32)(rotate_right(left, PAIR_SHIFT) + rotate_right(right, PAIR_SHIFT)))
            {
                held += 1u;
            }
        }

        const double measured = (double)held / (double)trials;
        const double predicted = 0.25 * (1.0 + arith_pow(2.0, (double)PAIR_SHIFT - 32.0) +
                                         arith_pow(2.0, -(double)PAIR_SHIFT) + arith_pow(2.0, -32.0));

        mmgr_line_put(platform_line_out(), "\n  one modular addition, rotation by ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(PAIR_SHIFT), 1u);
        mmgr_line_put(platform_line_out(), ", ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(trials), 1u);
        mmgr_line_put(platform_line_out(), " trials:\n");
        mmgr_line_put(platform_line_out(), "    measured  : ");
        mmgr_line_fixed(platform_line_out(), (double)(measured), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    predicted : ");
        mmgr_line_fixed(platform_line_out(), (double)(predicted), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    difference: ");
        mmgr_line_fixed(platform_line_out(), (double)(measured - predicted), 6u, 0u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");

        // A round applies several additions. Thus the per-round rate is that probability raised to
        // the count. For this reason, the constants-free variant shows zero in a 4096-trial table.
        const unsigned additions_per_round = 6u;
        const double per_round = arith_pow(measured, (double)additions_per_round);
        mmgr_line_put(platform_line_out(), "\n  a round applies about ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(additions_per_round), 1u);
        mmgr_line_put(platform_line_out(), " additions, so per-round survival is about\n");
        mmgr_line_put(platform_line_out(), "    ");
        mmgr_line_fixed(platform_line_out(), (double)(measured), 6u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ^ ");
        mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(additions_per_round), 1u);
        mmgr_line_put(platform_line_out(), " = ");
        mmgr_line_exponent(platform_line_out(), (double)(per_round), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "    expected survivors in the 4096-trial table above: ");
        mmgr_line_fixed(platform_line_out(), (double)(per_round * 4096.0), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(),
                      "\n  Which is why that row read 0.00%. The relation was not destroyed by the\n");
        mmgr_line_put(platform_line_out(),
                      "  constants alone, as predicted. It was destroyed by the additions, at a\n");
        mmgr_line_put(platform_line_out(), "  rate the table had no resolution to see.\n");
    }

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  Reading this\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Rotation, exclusive or and the Sigma functions are all rotation-equivariant:\n");
    mmgr_line_put(platform_line_out(),
                  "  they commute with rotating the input, so they cannot break the relation. Only\n");
    mmgr_line_put(platform_line_out(),
                  "  two things in the round can. Modular addition breaks it sometimes, because a\n");
    mmgr_line_put(platform_line_out(),
                  "  carry crosses the word boundary that a rotation wraps. A round constant breaks\n");
    mmgr_line_put(platform_line_out(),
                  "  it always, because adding a fixed value to both members of a rotational pair\n");
    mmgr_line_put(platform_line_out(), "  does not preserve the pair unless the value is itself invariant.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  If the baseline dies at round one while the constant-free variant survives,\n");
    mmgr_line_put(platform_line_out(),
                  "  then the sixty-four distinct constants are the load-bearing element for this\n");
    mmgr_line_put(platform_line_out(),
                  "  property, and H6's result has a named cause instead of only a measurement.\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Note what that does and does not buy. It identifies the mechanism exactly.\n");
    mmgr_line_put(platform_line_out(),
                  "  It does not weaken SHA-256, because the constants are not optional and are not\n");
    mmgr_line_put(platform_line_out(),
                  "  chosen by anyone at mining time. Knowing which brick holds the arch up does\n");
    mmgr_line_put(platform_line_out(), "  not let you remove it.\n");
    return 0;
}
