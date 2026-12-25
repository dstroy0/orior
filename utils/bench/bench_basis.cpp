// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_basis.cpp
 * @brief The two module structures that SHA-256 alternates between, and how long each keeps a signal.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The premise: addition modulo two to the thirty-second is not the nonlinear operation. It is
 *       linear, over a different module. The set {0,1}^32 carries two structures at once.
 *       GF(2)^32 under exclusive or: there, rotation is a permutation matrix, and addition is not
 *       linear. Z/2^32 under integer addition: there, addition is linear, and rotation is not.
 *       Every SHA-256 operation is linear in exactly one of them.
 * @note The carry is the lift. The bit z_i = x_i xor y_i xor c_i keeps the exclusive or in basis.
 *       The carry c_{i+1} = MAJ(x_i, y_i, c_i) is the part that leaves it, and it recurses upward through
 *       every lower bit. That recursion is one gate, repeated thirty-two times inside a round that
 *       repeats sixty-four times: a pattern inside a pattern.
 * @note This bench measures whether either basis keeps a signal longer than the other. It also
 *       measures the actual carry bias, and does not assume it.
 */

#include "../../includes/base/arith/arith.h"
#include "../../includes/platform/platform.h"
#include "../../src/cu/transpiler/lstar/protocol/table/table_draw.h"
#include "bench_bound.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

int g_checks_run = 0;
int g_checks_failed = 0;

/** @brief Bits in the machine word both structures sit on. */
const unsigned WORD_BITS = 32u;

/** @brief Words in a chaining value. */
const unsigned STATE_WORDS = 8u;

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

/**
 * @brief Confirms empirically which operation is linear in which module.
 *
 * @note The rest of the file rests on the table that this produces. Thus the bench measures it,
 *       and does not state it. A linear map satisfies f(x op y) == f(x) op f(y) op f(0) for the op its
 *       module carries.
 */
void measure_basis_linearity()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  1. Which operation is linear in which module?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  For each operation, the fraction of random pairs satisfying linearity in\n");
    mmgr_line_put(platform_line_out(), "  each of the two structures. 100% means linear, near 0% means not.\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 100000u;

    unsigned rotate_xor_linear = 0u;
    unsigned rotate_add_linear = 0u;
    unsigned xor_xor_linear = 0u;
    unsigned xor_add_linear = 0u;
    unsigned add_xor_linear = 0u;
    unsigned add_add_linear = 0u;

    const embed_u32 constant = 0x428a2f98u;

    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        const embed_u32 left = table_draw_next(&generator);
        const embed_u32 right = table_draw_next(&generator);

        // Rotation by seven, the schedule's own.
        if (rotate_right(left ^ right, 7u) == (rotate_right(left, 7u) ^ rotate_right(right, 7u)))
        {
            rotate_xor_linear += 1u;
        }
        if (rotate_right(left + right, 7u) == (embed_u32)(rotate_right(left, 7u) + rotate_right(right, 7u)))
        {
            rotate_add_linear += 1u;
        }

        // Exclusive or with a round constant.
        if (((left ^ right) ^ constant) == ((left ^ constant) ^ (right ^ constant) ^ constant))
        {
            xor_xor_linear += 1u;
        }
        if (((left + right) ^ constant) == (embed_u32)(((left ^ constant) + (right ^ constant)) - constant))
        {
            xor_add_linear += 1u;
        }

        // Addition of a round constant.
        if (((left ^ right) + constant) == (embed_u32)((left + constant) ^ (right + constant) ^ constant))
        {
            add_xor_linear += 1u;
        }
        if ((embed_u32)((left + right) + constant) == (embed_u32)((left + constant) + (right + constant) - constant))
        {
            add_add_linear += 1u;
        }
    }

    const double scale = 100.0 / (double)trials;
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "operation", 24u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "GF(2)^32 (xor basis)", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "Z/2^32 (add basis)", 20u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "------------------------", 24u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "rotate right by 7", 24u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)((double)rotate_xor_linear * scale), 2u, 21u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "% ");
    mmgr_line_fixed(platform_line_out(), (double)((double)rotate_add_linear * scale), 2u, 19u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "xor a constant", 24u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)((double)xor_xor_linear * scale), 2u, 21u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "% ");
    mmgr_line_fixed(platform_line_out(), (double)((double)xor_add_linear * scale), 2u, 19u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "add a constant", 24u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)((double)add_xor_linear * scale), 2u, 21u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "% ");
    mmgr_line_fixed(platform_line_out(), (double)((double)add_add_linear * scale), 2u, 19u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "%\n");

    check("rotation is linear over GF(2)^32", rotate_xor_linear == trials);
    check("rotation is not linear over Z/2^32", rotate_add_linear < (trials / 2u));
    check("adding a constant is linear over Z/2^32", add_add_linear == trials);
    check("adding a constant is not linear over GF(2)^32", add_xor_linear < (trials / 2u));

    mmgr_line_put(platform_line_out(),
                  "\n  So the set carries two structures and each operation is linear in one of\n");
    mmgr_line_put(platform_line_out(), "  them. A projection that diagonalises one necessarily fails on the other.\n");
}

/**
 * @brief Measures the carry bias: the lift made concrete.
 *
 * @note Only here, in this file, does the bench find structure, and not only bound it. The carry
 *       into position i is not a fair coin at low i. The exact figures are below.
 */
void measure_carry_structure()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  2. The lift. What does the carry actually do?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  z_i = x_i xor y_i xor c_i, with c_0 = 0 and c_{i+1} = MAJ(x_i, y_i, c_i).\n");
    mmgr_line_put(platform_line_out(), "  The exclusive or stays in the GF(2) basis. The carry is what leaves it.\n");
    mmgr_line_put(platform_line_out(), "\n  P(carry into position i) for uniform random x and y:\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "position", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "measured", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "exact", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "bias from 1/2", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "------------", 12u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4000000u;
    embed_u64 carry_set[WORD_BITS + 1u] = {0u};

    for (unsigned trial = 0u; trial < trials; trial += 1u)
    {
        const embed_u32 left = table_draw_next(&generator);
        const embed_u32 right = table_draw_next(&generator);
        unsigned carry = 0u;

        for (unsigned position = 0u; position < WORD_BITS; position += 1u)
        {
            const unsigned left_bit = (left >> position) & 1u;
            const unsigned right_bit = (right >> position) & 1u;

            carry_set[position] += carry;
            carry = ((left_bit & right_bit) | (left_bit & carry) | (right_bit & carry));
        }
        carry_set[WORD_BITS] += carry;
    }

    // The exact recursion for uniform independent bits: p_{i+1} = p_i/2 + 1/4, fixed point 1/2.
    double exact = 0.0;
    bool all_close = true;

    for (unsigned position = 0u; position <= 8u; position += 1u)
    {
        const double measured = (double)carry_set[position] / (double)trials;
        const double deviation = measured - 0.5;

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(position), 10u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(measured), 6u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(exact), 6u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(deviation), 6u, 12u, EMBED_TRUE);
        mmgr_line_put(platform_line_out(), "\n");
        if (arith_abs(measured - exact) > 0.002)
        {
            all_close = false;
        }
        exact = (exact / 2.0) + 0.25;
    }
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "...", 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "", 14u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "", 12u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(31u), 10u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)((double)carry_set[31] / (double)trials), 6u, 14u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(0.5), 6u, 14u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(((double)carry_set[31] / (double)trials) - 0.5), 6u, 12u, EMBED_TRUE);
    mmgr_line_put(platform_line_out(), "\n");

    check("carry probability follows p_{i+1} = p_i/2 + 1/4", all_close);

    mmgr_line_put(platform_line_out(), "\n  The carry into position 1 is a quarter, not a half, and the bias halves\n");
    mmgr_line_put(platform_line_out(),
                  "  each position upward. This is real structure and it is exactly the surface\n");
    mmgr_line_put(platform_line_out(), "  that differential cryptanalysis of ARX constructions works on.\n");
    mmgr_line_put(platform_line_out(), "\n  It is also local. By position 8 the deviation is under 0.2%, and one\n");
    mmgr_line_put(platform_line_out(),
                  "  addition is followed by a rotation that moves those low positions somewhere\n");
    mmgr_line_put(platform_line_out(), "  the next addition treats as high ones.\n");
}

/**
 * @brief Builds a header tail block around one nonce.
 *
 * @param[out] block Sixteen words [BORROWS].
 * @param[in]  nonce The nonce to carry.
 */
void fill_tail_block(embed_u32 *block, embed_u32 nonce)
{
    block[0] = 0xc7f5d74du;
    block[1] = 0xf2b9441au;
    block[2] = 0x42a14695u;
    block[3] = nonce;
    block[4] = 0x80000000u;
    for (unsigned slot = 5u; slot < 15u; slot += 1u)
    {
        block[slot] = 0u;
    }
    block[15] = 0x00000280u;
}

/**
 * @brief Races the two bases: does either hold a difference longer than the other?
 *
 * @note This is the decisive comparison. A difference introduced in the basis where an operation is
 *       linear should, if anything survives, survive further in that basis. The bench measures both
 *       against the same round counts on the same function.
 */
void measure_difference_survival()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  3. Racing the bases. Which difference survives more rounds?\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  Introduce a difference in one basis, run r rounds, read the output\n");
    mmgr_line_put(platform_line_out(), "  difference back in the same basis, and measure the largest per-bit bias\n");
    mmgr_line_put(platform_line_out(),
                  "  across all 256 state bits. A function with nothing left to leak sits at 0.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "xor difference", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "modular difference", 22u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------------", 22u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 8192u;
    const embed_u32 difference = 1u;

    unsigned xor_last_alive = 0u;
    unsigned add_last_alive = 0u;

    const unsigned listed_rounds[] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 12u, 16u, 24u, 64u};
    for (unsigned rounds : listed_rounds)
    {
        embed_u64 xor_ones[256] = {0u};
        embed_u64 add_ones[256] = {0u};

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 block[SHA256_BLOCK_WORDS];
            fill_tail_block(block, table_draw_next(&generator));

            Sha256State base_state;
            for (unsigned slot = 0u; slot < STATE_WORDS; slot += 1u)
            {
                base_state.word[slot] = table_draw_next(&generator);
            }

            Sha256State plain = base_state;
            Sha256State xor_variant = base_state;
            Sha256State add_variant = base_state;
            xor_variant.word[0] = base_state.word[0] ^ difference;
            add_variant.word[0] = base_state.word[0] + difference;

            sha256_block_compress_partial(&plain, block, rounds);
            sha256_block_compress_partial(&xor_variant, block, rounds);
            sha256_block_compress_partial(&add_variant, block, rounds);

            for (unsigned slot = 0u; slot < STATE_WORDS; slot += 1u)
            {
                const embed_u32 xor_delta = plain.word[slot] ^ xor_variant.word[slot];
                const embed_u32 add_delta = add_variant.word[slot] - plain.word[slot];

                for (unsigned bit = 0u; bit < WORD_BITS; bit += 1u)
                {
                    xor_ones[(slot * WORD_BITS) + bit] += (xor_delta >> bit) & 1u;
                    add_ones[(slot * WORD_BITS) + bit] += (add_delta >> bit) & 1u;
                }
            }
        }

        const double standard_error = 0.5 / arith_root((double)trials);
        double xor_worst = 0.0;
        double add_worst = 0.0;

        for (unsigned position = 0u; position < 256u; position += 1u)
        {
            xor_worst = bench_max(xor_worst, arith_abs(((double)xor_ones[position] / (double)trials) - 0.5));
            add_worst = bench_max(add_worst, arith_abs(((double)add_ones[position] / (double)trials) - 0.5));
        }

        const double xor_score = xor_worst / standard_error;
        const double add_score = add_worst / standard_error;
        if (xor_score > 5.0)
        {
            xor_last_alive = rounds;
        }
        if (add_score > 5.0)
        {
            add_last_alive = rounds;
        }

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(xor_worst), 4u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(xor_score), 1u, 6u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "s ");
        mmgr_line_fixed(platform_line_out(), (double)(add_worst), 4u, 14u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(add_score), 1u, 6u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "s\n");
    }

    mmgr_line_put(platform_line_out(), "\n  Last round with a bias above five sigma:\n");
    mmgr_line_put(platform_line_out(), "    xor basis     : round ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(xor_last_alive), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "    modular basis : round ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(add_last_alive), 1u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Neither basis carries a difference far. Choosing the structure an operation\n");
    mmgr_line_put(platform_line_out(),
                  "  is linear in does not help, because the next operation is linear in the other\n");
    mmgr_line_put(platform_line_out(), "  one and the round applies both.\n");
}

/**
 * @brief Transforms a boundary row by Walsh-Hadamard, the exclusive-or basis dual of the Fourier one.
 *
 * @param[in,out] row Thirty-two values, transformed in place [BORROWS].
 * @note The workbook flagged this as the obvious next projection, because the Fourier transform is
 *       diagonal for rotation and wrong for exclusive or. This is the other side.
 */
void walsh_hadamard(double *row)
{
    for (unsigned span = 1u; span < WORD_BITS; span *= 2u)
    {
        for (unsigned start = 0u; start < WORD_BITS; start += (span * 2u))
        {
            for (unsigned offset = 0u; offset < span; offset += 1u)
            {
                const double left = row[start + offset];
                const double right = row[start + offset + span];

                row[start + offset] = left + right;
                row[start + offset + span] = left - right;
            }
        }
    }
}

/**
 * @brief Measures the Walsh-Hadamard flatness of the boundary, round by round.
 */
void measure_walsh_flatness()
{
    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  4. The other projection. Walsh-Hadamard instead of Fourier.\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "\n  Sequency power across the 8 by 32 boundary. Flat is 1.0.\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_right(platform_line_out(), "rounds", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "sequency flatness", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "peak / mean", 14u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_right(platform_line_out(), "--------", 8u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------------", 20u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "--------------", 14u);
    mmgr_line_put(platform_line_out(), "\n");

    TableDraw generator;
    table_draw_seeded(&generator, 20260908u);
    const unsigned trials = 4096u;

    const unsigned listed_rounds[] = {0u, 1u, 2u, 4u, 8u, 16u, 32u, 64u};
    for (unsigned rounds : listed_rounds)
    {
        double power[WORD_BITS];
        for (unsigned frequency = 0u; frequency < WORD_BITS; frequency += 1u)
        {
            power[frequency] = 0.0;
        }

        for (unsigned trial = 0u; trial < trials; trial += 1u)
        {
            embed_u32 block[SHA256_BLOCK_WORDS];
            fill_tail_block(block, table_draw_next(&generator));

            Sha256State state;
            sha256_state_init(&state);
            sha256_block_compress_partial(&state, block, rounds);

            for (unsigned slot = 0u; slot < STATE_WORDS; slot += 1u)
            {
                double row[WORD_BITS];

                for (unsigned bit = 0u; bit < WORD_BITS; bit += 1u)
                {
                    row[bit] = (((state.word[slot] >> bit) & 1u) != 0u) ? 1.0 : -1.0;
                }
                walsh_hadamard(row);
                for (unsigned frequency = 0u; frequency < WORD_BITS; frequency += 1u)
                {
                    power[frequency] += row[frequency] * row[frequency];
                }
            }
        }

        double log_sum = 0.0;
        double linear_sum = 0.0;
        double peak = 0.0;
        for (unsigned frequency = 1u; frequency < WORD_BITS; frequency += 1u)
        {
            const double value = power[frequency];
            log_sum += arith_log(bench_max(value, 1e-300));
            linear_sum += value;
            peak = bench_max(peak, value);
        }
        const double count = (double)(WORD_BITS - 1u);
        const double geometric = arith_exp(log_sum / count);
        const double arithmetic = linear_sum / count;

        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(rounds), 8u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((arithmetic > 0.0) ? (geometric / arithmetic) : 0.0), 6u, 19u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)((arithmetic > 0.0) ? (peak / arithmetic) : 0.0), 4u, 14u,
                        EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }

    mmgr_line_put(platform_line_out(), "\n  Same shape as the Fourier result in bench_transform. Neither projection\n");
    mmgr_line_put(platform_line_out(), "  leaves a bin standing by the depth a real hash reaches.\n");
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  Two module structures on one set\n");
    mmgr_line_put(platform_line_out(), "  What a mod does dimensionally, and how far the lift carries\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    const auto started = embed_clock_ns();

    measure_basis_linearity();
    measure_carry_structure();
    measure_difference_survival();
    measure_walsh_flatness();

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
