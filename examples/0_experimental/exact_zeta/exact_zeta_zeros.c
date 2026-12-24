// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-021
/**
 * @file exact_zeta_zeros.c
 * @brief The zeros of the Riemann zeta function, counted and placed by verdicts that are true or false.
 *
 * @note Run build_exact_zeta.sh zeros [height] [bits], beside this file.
 * @note This reads no corpus. It sits in 0_experimental, and is an entry in the workbook of analytic number
 *       theory, on its rail: it claims nothing about the Riemann hypothesis. It counts the zeros below the height
 *       that it walks to, and stops there.
 * @note The values: zeta_exact.h states them. Zeta is a sum by Euler-Maclaurin. The sum holds the terms below N,
 *       the integral of the rest N^(1-s)/(s-1), half the last term, and N corrections of Bernoulli. Each coefficient is
 * an exact rational, and zeta' comes from the same sum, term by term. Two routes run, one at N and one at 2N.
 * @note The verdicts at a point: whether the two routes agree, and the signs of Re zeta, Im zeta and
 *       |Re zeta| - |Im zeta|. Where the routes disagree, N doubles. Where they agree and a sign is zero, the
 *       places double. The search decides a point where every verdict is not zero. Its three signs give the eighth of a
 *       turn that zeta sits in.
 * @note The count: the eighth turns along a closed path of points sum to eight times the zeros inside. That is
 *       the argument principle. zeta_search.h states the verdicts on each edge.
 * @note The line, by symmetry: every box is symmetric about Re(s) = 1/2. zeta_zero_symmetry.py checks the group
 *       behind this. The map s -> 1 - conj(s) takes a zero to a zero, and its fixed set is the critical line. A zero
 * off the line brings its mirror into the same box. Thus a symmetric box that counts one holds a zero on the line.
 * @note The walk: the boxes climb the strip from t = 1, with Re(s) from 0 to 1. A box that counts zero doubles the
 *       next step. A box that counts one is a zero. A box that counts two or more splits into halves, and halves the
 *       step. Each zero gets one bit per pass, in squares centred on the line. The lower half counts one or zero,
 *       and that verdict gates which half the next pass reads.
 * @note Positive control: zeta(2) against pi^2/6, and the zeros against the first ordinates of the published table
 *       of Odlyzko. The null: the integral of the rest left out of both routes. Then the two routes move apart as
 *       N doubles, and no point is ever decided.
 */
#include "../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "zeta_search.h"

/**
 * @brief The text of a truth value, as Python prints it.
 *
 * @param[in] value The value.
 * @return          "True" or "False".
 */
static const char *truth(embed_i64 value)
{
    return value ? "True" : "False";
}

/**
 * @brief Writes a list of integers as Python prints a list.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 * @param[in] out    The stream [BORROWS].
 */
static void print_list(const OriorExactInteger *values, size_t count, PlatformFile *out)
{
    platform_file_text_put("[", out);
    for (size_t at = 0u; at < count; at += 1u)
    {
        if (at > 0u)
        {
            platform_file_text_put(", ", out);
        }
        z_print(&values[at], out);
    }
    platform_file_text_put("]", out);
}

// The pool of the program. Its cells of exact integers grow with the count of the run, and they pass the 64 MB default
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

int program_main(int argument_count, char **arguments)
{
    PlatformFile *const out = platform_file_output();
    DecimalPair height;
    pair_units((argument_count > 1) ? arguments[1] : "50", &height);
    const int bits =
        (argument_count > 2) ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[2], .end = NULL) : 16;
    platform_file_text_put("  zeros of zeta counted and placed by truthy and falsy verdicts, in exact integers\n", out);
    platform_file_text_put("  this counts the zeros it reaches and claims nothing about the Riemann hypothesis\n\n",
                           out);

    const embed_i32 places = 30;
    ZetaPoint two;
    pair_small(2, 0, &two.sigma);
    pair_small(0, 0, &two.t);
    OriorExactInteger value[2];
    OriorExactInteger gaps[64];
    size_t gap_count = 0u;
    const embed_i64 n_sum = zeta_agreed_value(&two, places, value, gaps, &gap_count);
    const embed_i32 digits = places + ZETA_GUARD;
    OriorExactInteger pi_value;
    zeta_pi(digits, &pi_value);
    OriorExactInteger sixth;
    z_mul(&pi_value, &pi_value, &sixth);
    OriorExactInteger under;
    z_ten_to(digits, &under);
    z_mul_small(&under, 6, &under);
    z_floor_div(&sixth, &under, &sixth);
    z_ten_to(ZETA_GUARD, &under);
    z_floor_div(&sixth, &under, &sixth);
    const embed_i64 zeta_two = orior_exact_equal(&value[0], &sixth) && (value[1].sign == 0);
    {
        mmgr_line_put(platform_file_line(out), "  zeta(2) at ");
        mmgr_line_decimal_signed(platform_file_line(out), (int)places);
        mmgr_line_put(platform_file_line(out), " places, routes agreeing at N = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)n_sum);
        mmgr_line_put(platform_file_line(out), ", equals pi^2/6 from Machin and Euler: ");
        mmgr_line_put(platform_file_line(out), truth(zeta_two));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    platform_file_flush(out);

    Steering steering;
    steering_begin(&steering);
    BoxList found;
    steering_walk(&steering, &height, &found);
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)found.count, 1u);
        mmgr_line_put(platform_file_line(out), " zeros with 1 < t < ");
    }
    pair_print(&height, height.places, out);
    platform_file_text_put(", each alone in a box symmetric about Re(s) = 1/2\n", out);

    DecimalPair *const lows = (DecimalPair *)platform_cell_taken((found.count + 1u) * sizeof(DecimalPair),
                                                                 platform_place_g_program_owner,
                                                                 PLATFORM_TIER_TEMPORARY);
    DecimalPair *const highs = (DecimalPair *)platform_cell_taken((found.count + 1u) * sizeof(DecimalPair),
                                                                  platform_place_g_program_owner,
                                                                  PLATFORM_TIER_TEMPORARY);
    char **const paths = (char **)platform_cell_taken((found.count + 1u) * sizeof(char *),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((lows == NULL) || (highs == NULL) || (paths == NULL))
    {
        zeta_stop("out of memory");
    }
    steering_place(&steering, &found, bits, lows, highs, paths);
    char label[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(label, sizeof(label));
        mmgr_line_put(&buffer_line, "placed by ");
        mmgr_line_decimal_signed(&buffer_line, bits);
        mmgr_line_put(&buffer_line, " bits");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_put_columns(platform_file_line(out), label, 36u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "published", 14u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put(platform_file_line(out), "holds");
        mmgr_line_put(platform_file_line(out), "\n");
    }
    embed_i64 every = found.count >= 1u;
    for (size_t at = 0u; at < found.count; at += 1u)
    {
        platform_file_text_put("  [", out);
        pair_print(&lows[at], 8, out);
        platform_file_text_put(", ", out);
        pair_print(&highs[at], 8, out);
        if (at < 40u)
        {
            const int held = pair_holds(&lows[at], &highs[at], ZETA_PUBLISHED_ZEROS[at]);
            every *= held;
            {
                mmgr_line_put(platform_file_line(out), "]  ");
                mmgr_line_put_columns(platform_file_line(out), ZETA_PUBLISHED_ZEROS[at], 14u);
                mmgr_line_put(platform_file_line(out), " ");
                mmgr_line_put(platform_file_line(out), truth(held));
                mmgr_line_put(platform_file_line(out), "   ");
                mmgr_line_put(platform_file_line(out), paths[at]);
                mmgr_line_put(platform_file_line(out), "\n");
            }
        }
        else
        {
            mmgr_line_put(platform_file_line(out), "]  ");
            mmgr_line_put_columns(platform_file_line(out), "-", 14u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put(platform_file_line(out), "-");
            mmgr_line_put(platform_file_line(out), "   ");
            mmgr_line_put(platform_file_line(out), paths[at]);
            mmgr_line_put(platform_file_line(out), "\n");
        }
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)steering.asked, 1u);
        mmgr_line_put(platform_file_line(out), " values asked, the deepest point at ");
        mmgr_line_decimal_signed(platform_file_line(out), (int)steering.deepest);
        mmgr_line_put(platform_file_line(out), " places, the widest at N = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)steering.widest);
        mmgr_line_put(platform_file_line(out), "\n\n");
    }

    ZetaPoint point;
    pair_small(5, 1, &point.sigma);
    pair_small(20, 0, &point.t);
    size_t true_count = 0u;
    const embed_i64 n_true = zeta_agreed_value(&point, 4, value, gaps, &true_count);
    // Four doublings past the agreement, and N = 2^j stays at or below 2^62, the most an embed_i64 shifts to. The
    // agreement ends by 63 gaps, and so the null run has 4 at least
    OriorExactInteger null_gaps[68];
    const size_t null_count = ((true_count + 4u) < 63u) ? (true_count + 4u) : 63u;
    for (size_t j = 0u; j < null_count; j += 1u)
    {
        OriorExactInteger ignored[2];
        zeta_gap(&point, 4, (embed_i64)1 << j, 0, &null_gaps[j], ignored);
    }
    platform_file_text_put(
        "  drawn null at s = 1/2 + 20i, 4 places: the gap between the two routes as N doubles from 1\n", out);
    platform_file_text_put("    with N^(1-s)/(s-1):    ", out);
    print_list(gaps, true_count, out);
    {
        mmgr_line_put(platform_file_line(out), ", agreeing at N = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)n_true);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_text_put("    without it:            ", out);
    print_list(null_gaps, null_count, out);
    platform_file_text_put("\n", out);
    const embed_i64 apart =
        (z_cmp(&null_gaps[null_count - 1u], &null_gaps[null_count - 2u]) > 0) && (null_gaps[null_count - 2u].sign > 0);
    {
        mmgr_line_put(platform_file_line(out),
                      "  without the integral of the rest the routes move apart and nothing is decided: ");
        mmgr_line_put(platform_file_line(out), truth(apart));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_flush(out);

    size_t published_below = 0u;
    for (size_t at = 0u; at < 40u; at += 1u)
    {
        DecimalPair ordinate;
        pair_units(ZETA_PUBLISHED_ZEROS[at], &ordinate);
        published_below += pair_below(&ordinate, &height) ? 1u : 0u;
    }
    DecimalPair last_ordinate;
    pair_units(ZETA_PUBLISHED_ZEROS[39], &last_ordinate);
    const embed_i64 covered = pair_below(&height, &last_ordinate);
    const embed_i64 counted = (covered * (found.count == published_below)) + ((1 - covered) * (found.count >= 40u));
    platform_file_text_put("  the count against the published table below t = ", out);
    pair_print(&height, height.places, out);
    {
        mmgr_line_put(platform_file_line(out), ": ");
        mmgr_line_put(platform_file_line(out), truth(counted));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_flush(out);
    for (size_t at = 0u; at < found.count; at += 1u)
    {
        platform_cell_released(paths[at], platform_place_g_program_owner);
    }
    platform_cell_released(paths, platform_place_g_program_owner);
    platform_cell_released(highs, platform_place_g_program_owner);
    platform_cell_released(lows, platform_place_g_program_owner);
    return (int)(1 - (zeta_two * every * apart * counted));
}
