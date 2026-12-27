// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-022
/**
 * @file exact_zeta_gram.c
 * @brief The theta function of Riemann and Siegel, the Gram points, and the sign of Z at each, by verdicts.
 *
 * @note Every verdict is a field, zero false and nonzero true. A pass writes its verdicts for the next pass to
 *       read, as in exact_zeta_zeros.c, whose values this reads.
 * @note Run build_exact_zeta.sh gram [height] [bits], beside this file.
 * @note This reads no corpus. It sits in 0_experimental, and is an entry in the workbook of analytic number
 *       theory, on its rail: it claims nothing about the Riemann hypothesis.
 * @note The phase: theta(t) = Im ln Gamma(1/4 + it/2) - (t/2) ln pi. With z = 1/4 + it/2 and w = z + M,
 *       ln Gamma(z) = ln Gamma(w) - sum over k < M of ln(z + k). The series of Stirling with K Bernoulli terms
 *       gives ln Gamma(w).
 * @note Its imaginary part has three parts. The first is (M - 1/4) arg w + (t/4) ln |w|^2 - t/2. The second is
 *       the imaginary parts of B_2j / (2j (2j - 1)) w^(1 - 2j). The third is minus every arg(z + k).
 * @note Each arg is an arctangent of a rational, by two series that must agree. One is the series of Euler, with
 *       its own pi from the identity of Euler. The other is the Taylor series about 1/2, with its own pi from the
 *       identity of Machin.
 * @note ln comes from the two series of zeta_exact.c, and ln pi from the logarithm of the floor of pi. Two routes
 *       run, at M = K = N and at 2N, and where they disagree, N doubles.
 * @note The Gram index: g_n is the point where theta(g_n) = n pi. At a point, the index i is theta, read at its
 *       places, over pi. The search decides the point where theta reads strictly above i pi and strictly below
 *       (i + 1) pi. Each reading is toward zero at the same places. A reading of equal doubles the places.
 * @note The walk: up from t = 10 in cells. theta increases past t = 6.29. The article on the theta function of
 *       Riemann and Siegel on Wikipedia reports that. A cell holds as many Gram points as the indices of its ends
 * differ by. An empty cell doubles the step, a cell that holds one is a bracket, and a cell that holds more splits.
 * @note Each bracket gets one bit per pass: the index at the midpoint gates which half the next pass reads.
 * @note The sign of Z: zeta(1/2 + it) = e^(-i theta) Z(t), with Z real. Just below g_n, Im zeta has the sign of
 *       Re zeta, and just above, the opposite sign. This phase verdict ties theta, from Stirling, to the phase of
 *       zeta, from Euler-Maclaurin. A bracket is final where three things hold at both ends: the phase verdict,
 *       one nonzero sign of Re zeta, and the step verdict. Else the index at its midpoint cuts it in half.
 * @note On a settled bracket, the sign of Re zeta is the sign of (-1)^n Z(g_n). Gram's law is that sign positive.
 * @note Gram's law as an agreement: the signs of Z(g_n) alternate where Gram's law holds. That is agreement at
 *       lag 2 and none at lag 1. The null is the same signs in drawn orders. It counts the draws that reach the
 *       live agreement at lag 2. zeta_shuffle.h states the draws.
 * @note Gram's law is a reading here, and never a steer. It fails for about a quarter of the Gram intervals in the
 *       long run, as the same article reports. The zero walk of exact_zeta_zeros.c steers only by its own verdicts.
 * @note Positive control: the Gram points g_0 to g_15 against the table of that article. Also the first failure
 *       of Gram's law at n = 126, as the same article reports it. The null: the Bernoulli terms left out of both
 *       routes of theta. Then the routes do not meet at the doublings shown, and the search decides no Gram index.
 */
#include "../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "zeta_gram_walk.h"
#include "zeta_search.h"
#include "zeta_shuffle.h"
#include "zeta_theta.h"

#include "memoria_operor/memoria_operor.h"

/** @brief The seed of the drawn orders, as the shuffles of the tree name it. */
#define SHUFFLE_SEED 0x51F7u

/** @brief How many drawn orders. */
#define DRAWS 1000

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
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
static void *gram_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/**
 * @brief Cuts each bracket until zeta settles the sign of Re zeta(1/2 + it) on it.
 *
 * @param[in,out] search   The search of the Gram index [BORROWS].
 * @param[in]     brackets The placed brackets [BORROWS].
 * @param[in]     count    How many.
 * @param[in,out] zeta     The search of zeta [BORROWS].
 * @param[out]    signs    The sign at each index, by index [BORROWS]. Large enough for every index.
 * @param[out]    settled  The settled bracket at each index, by index [BORROWS].
 * @return                 How many further cuts.
 */
static embed_word gram_settle(GramSearch *search, const GramBracket *brackets, embed_word count, Steering *zeta,
                              embed_i64 *signs, GramBracket *settled)
{
    GramBracket *open = (GramBracket *)gram_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(GramBracket), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = open, .src = brackets, .bytes = count * EMBED_SIZEOF(GramBracket));
    embed_word open_count = count;
    embed_word cuts = 0u;
    DecimalPair line;
    pair_small(5, 1, &line);
    while (open_count > 0u)
    {
        embed_word *const ends =
            (embed_word *)gram_memory(platform_cell_taken((2u * open_count + 1u) * EMBED_SIZEOF(embed_word),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        ZetaPoint *const points = (ZetaPoint *)gram_memory(platform_cell_taken(
            (2u * open_count + 1u) * EMBED_SIZEOF(ZetaPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            points[2u * at].sigma = line;
            points[2u * at].t = open[at].low;
            points[(2u * at) + 1u].sigma = line;
            points[(2u * at) + 1u].t = open[at].high;
        }
        steering_interned(zeta, points, 2u * open_count, ends);
        platform_cell_released(points, platform_place_g_program_owner);
        PointList asked;
        point_list_taken(&asked, 2u * open_count, PLATFORM_TIER_TEMPORARY);
        for (embed_word at = 0u; at < (2u * open_count); at += 1u)
        {
            point_list_push(&asked, ends[at]);
        }
        steering_sweep(zeta, &asked);
        point_list_free(&asked);
        embed_word next_count = 0u;
        PointRecord record_a;
        PointRecord record_c;
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            const embed_word a = ends[2u * at];
            const embed_word c = ends[(2u * at) + 1u];
            steering_record(zeta, a, &record_a);
            steering_record(zeta, c, &record_c);
            const embed_i64 sign_a = record_a.value[0].sign;
            const embed_i64 sign_c = record_c.value[0].sign;
            const embed_i64 phase = (record_a.value[1].sign == sign_a) && (record_c.value[1].sign == -sign_c);
            const embed_i64 same = sign_a == sign_c;
            const embed_i64 from_a = steering_step(zeta, a, c, a);
            const embed_i64 from_c = steering_step(zeta, a, c, c);
            const embed_i64 decided = phase * same * ((1 + from_a) / 2) * ((1 + from_c) / 2);
            if (decided)
            {
                signs[open[at].index] = sign_a;
                settled[open[at].index] = open[at];
                continue;
            }
            open[next_count] = open[at];
            next_count += 1u;
        }
        platform_cell_released(ends, platform_place_g_program_owner);
        gram_cut(search, open, next_count);
        open_count = next_count;
        cuts += next_count;
    }
    platform_cell_released(open, platform_place_g_program_owner);
    return cuts;
}

/**
 * @brief The two routes of theta at t, with the Bernoulli terms, as the walk reads them.
 *
 * @param[in]  t      The point [BORROWS].
 * @param[in]  places The places.
 * @param[in]  n_sum  The cut N.
 * @param[out] one    The first route [BORROWS].
 * @param[out] two    The second route [BORROWS].
 */
static void theta_phase(const DecimalPair *t, embed_i32 places, embed_i64 n_sum, OriorExactInteger *one,
                        OriorExactInteger *two)
{
    theta_routes(t, places, n_sum, 1, one, two);
}

/**
 * @brief The gap of the two routes of theta at a cut.
 *
 * @param[in]  t         The point [BORROWS].
 * @param[in]  places    The places.
 * @param[in]  n_sum     The cut N.
 * @param[in]  bernoulli 1 to keep the Bernoulli terms, 0 to drop them.
 * @param[out] gap       The gap [BORROWS].
 */
static void theta_gap(const DecimalPair *t, embed_i32 places, embed_i64 n_sum, int bernoulli, OriorExactInteger *gap)
{
    OriorExactInteger one;
    OriorExactInteger two;
    theta_routes(t, places, n_sum, bernoulli, &one, &two);
    z_sub(&one, &two, gap);
    z_abs(gap, gap);
}

/**
 * @brief Writes a list of integers as Python prints a list.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 * @param[in] out    The stream [BORROWS].
 */
static void print_list(const OriorExactInteger *values, embed_word count, PlatformFile *out)
{
    platform_file_text_put("[", out);
    for (embed_word at = 0u; at < count; at += 1u)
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
    pair_units((argument_count > 1) ? arguments[1] : "285", &height);
    const int bits = (argument_count > 2)
                         ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[2], .end = EMBED_NULL)
                         : 16;
    platform_file_text_put(
        "  the Riemann-Siegel theta function and the Gram points by truthy and falsy verdicts, in exact integers\n",
        out);
    platform_file_text_put(
        "  this reads the sign of Z at the Gram points it reaches and claims nothing about the Riemann hypothesis\n\n",
        out);

    DecimalPair walk_start;
    DecimalPair walk_step;
    pair_small(10, 0, &walk_start);
    pair_small(1, 0, &walk_step);
    GramSearch search;
    gram_search_begun(&search, theta_phase, &walk_start, &walk_step);
    GramBracket *found = EMBED_NULL;
    const embed_word found_count = gram_walk(&search, &height, &found);
    if (found_count == 0u)
    {
        zeta_stop("no Gram point below the height");
    }
    const embed_i64 last_index = found[found_count - 1u].index;
    const embed_i64 consecutive = ((embed_i64)found_count == (last_index + 1)) && (found[0].index == 0);
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)found_count, 1u);
        mmgr_line_put(platform_file_line(out), " Gram points with 10 < t < ");
    }
    pair_print(&height, height.places, out);
    {
        mmgr_line_put(platform_file_line(out), ", indices 0 to ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)last_index);
        mmgr_line_put(platform_file_line(out), ", each alone in its bracket: ");
        mmgr_line_put(platform_file_line(out), truth(consecutive));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_flush(out);

    GramBracket *const placed = (GramBracket *)gram_memory(platform_cell_taken(
        found_count * EMBED_SIZEOF(GramBracket), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = placed, .src = found, .bytes = found_count * EMBED_SIZEOF(GramBracket));
    for (int bit = 0; bit < bits; bit += 1)
    {
        gram_cut(&search, placed, found_count);
    }
    char label[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_put(&buffer_line, "placed by ");
        mmgr_line_decimal_signed(&buffer_line, bits);
        mmgr_line_put(&buffer_line, " bits");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_put_columns(platform_file_line(out), "n", 5u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), label, 34u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "published", 15u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put(platform_file_line(out), "holds");
        mmgr_line_put(platform_file_line(out), "\n");
    }
    embed_i64 every = 1;
    for (embed_word at = 0u; (at < found_count) && (at < 16u); at += 1u)
    {
        const int held = pair_holds(&placed[at].low, &placed[at].high, ZETA_GRAM_PUBLISHED[at]);
        every *= held;
        {
            mmgr_line_put(platform_file_line(out), "  ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)placed[at].index);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(platform_file_line(out), linea_piece, 5u);
            }
            mmgr_line_put(platform_file_line(out), " [");
        }
        pair_print(&placed[at].low, 10, out);
        platform_file_text_put(", ", out);
        pair_print(&placed[at].high, 10, out);
        {
            mmgr_line_put(platform_file_line(out), "]  ");
            mmgr_line_put_columns(platform_file_line(out), ZETA_GRAM_PUBLISHED[at], 15u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put(platform_file_line(out), truth(held));
            mmgr_line_put(platform_file_line(out), "\n");
        }
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)search.asked, 1u);
        mmgr_line_put(platform_file_line(out), " theta values asked, the deepest at ");
        mmgr_line_decimal_signed(platform_file_line(out), (int)search.deepest);
        mmgr_line_put(platform_file_line(out), " places, the widest at N = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)search.widest);
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    platform_file_flush(out);

    Steering zeta;
    steering_begin(&zeta);
    // The indices run 0 to last_index, one bracket each, as the consecutive verdict checks.
    embed_i64 *const signs = (embed_i64 *)gram_memory(platform_cell_cleared(
        (embed_word)last_index + 1u, EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    GramBracket *const settled =
        (GramBracket *)gram_memory(platform_cell_cleared((embed_word)last_index + 1u, EMBED_SIZEOF(GramBracket),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_word cuts = gram_settle(&search, placed, found_count, &zeta, signs, settled);
    embed_i64 *const ordered = (embed_i64 *)gram_memory(platform_cell_taken(
        found_count * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < found_count; at += 1u)
    {
        ordered[at] = signs[found[at].index];
    }
    platform_file_text_put("  the sign of (-1)^n Z(g_n), from Re zeta(1/2 + i g_n) on each settled bracket:\n", out);
    for (embed_word row = 0u; row < found_count; row += 32u)
    {
        {
            mmgr_line_put(platform_file_line(out), "    ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)found[row].index);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(platform_file_line(out), linea_piece, 4u);
            }
            mmgr_line_put(platform_file_line(out), "  ");
        }
        for (embed_word at = row; (at < found_count) && (at < (row + 32u)); at += 1u)
        {
            platform_file_char_put((ordered[at] > 0) ? '+' : '-', out);
        }
        platform_file_text_put("\n", out);
    }
    platform_file_text_put("  Gram's law fails at n = ", out);
    embed_word bad_count = 0u;
    embed_i64 first_bad = -1;
    for (embed_word at = 0u; at < found_count; at += 1u)
    {
        if (ordered[at] == -1)
        {
            {
                mmgr_line_put(platform_file_line(out), (bad_count > 0u) ? ", " : "");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)found[at].index);
            }
            first_bad = (bad_count == 0u) ? found[at].index : first_bad;
            bad_count += 1u;
        }
    }
    platform_file_text_put((bad_count == 0u) ? "none\n" : "\n", out);
    for (embed_word at = 0u; at < found_count; at += 1u)
    {
        if (ordered[at] == -1)
        {
            const GramBracket *const bracket = &settled[found[at].index];
            {
                mmgr_line_put(platform_file_line(out), "    g_");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)found[at].index);
                mmgr_line_put(platform_file_line(out), " in [");
            }
            pair_print(&bracket->low, 10, out);
            platform_file_text_put(", ", out);
            pair_print(&bracket->high, 10, out);
            platform_file_text_put("]\n", out);
        }
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)zeta.asked, 1u);
        mmgr_line_put(platform_file_line(out), " zeta values asked, ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)cuts, 1u);
        mmgr_line_put(platform_file_line(out), " further cuts, the deepest at ");
        mmgr_line_decimal_signed(platform_file_line(out), (int)zeta.deepest);
        mmgr_line_put(platform_file_line(out), " places, the widest at N = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)zeta.widest);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    const embed_i64 reached = last_index >= ZETA_GRAM_FIRST_FAILURE;
    const embed_i64 first = (reached * (first_bad == ZETA_GRAM_FIRST_FAILURE)) + ((1 - reached) * (bad_count == 0u));
    {
        mmgr_line_put(platform_file_line(out), "  the first failure against the reported index ");
        mmgr_line_decimal_signed(platform_file_line(out), ZETA_GRAM_FIRST_FAILURE);
        mmgr_line_put(platform_file_line(out), ": ");
        mmgr_line_put(platform_file_line(out), truth(first));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    platform_file_flush(out);

    unsigned char *const seats = (unsigned char *)gram_memory(
        platform_cell_taken(found_count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word plus_count = 0u;
    for (embed_word at = 0u; at < found_count; at += 1u)
    {
        const embed_i64 value = ordered[at] * (((found[at].index % 2) == 0) ? 1 : -1);
        // The value is -1 or 1, and (1 + value) / 2 is 0 or 1.
        seats[at] = (unsigned char)((1 + value) / 2);
        plus_count += seats[at];
    }
    const embed_word live_one = zeta_agreement(seats, found_count, 1u);
    const embed_word live_two = zeta_agreement(seats, found_count, 2u);
    unsigned char *const drawn = (unsigned char *)gram_memory(
        platform_cell_taken(found_count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word reach = 0u;
    embed_word most = 0u;
    for (unsigned draw = 0u; draw < DRAWS; draw += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = drawn, .src = seats, .bytes = found_count);
        zeta_permuted(drawn, found_count, SHUFFLE_SEED + draw);
        const embed_word agreement = zeta_agreement(drawn, found_count, 2u);
        reach += (agreement >= live_two) ? 1u : 0u;
        most = (agreement > most) ? agreement : most;
    }
    {
        mmgr_line_put(platform_file_line(out), "  the signs of Z(g_n), ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)plus_count, 1u);
        mmgr_line_put(platform_file_line(out), " positive and ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)(found_count - plus_count), 1u);
        mmgr_line_put(platform_file_line(out), " negative, as a sequence\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "    agreement at lag 1: ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)live_one, 1u);
        mmgr_line_put(platform_file_line(out), " of ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)(found_count - 1u), 1u);
        mmgr_line_put(platform_file_line(out), ", at lag 2: ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)live_two, 1u);
        mmgr_line_put(platform_file_line(out), " of ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)(found_count - 2u), 1u);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "    ");
        mmgr_line_decimal_signed(platform_file_line(out), DRAWS);
        mmgr_line_put(platform_file_line(out), " drawn orders of the same signs, ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)reach, 1u);
        mmgr_line_put(platform_file_line(out), " reaching ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)live_two, 1u);
        mmgr_line_put(platform_file_line(out), " at lag 2, the max ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)most, 1u);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    const embed_word fewer = (plus_count < (found_count - plus_count)) ? plus_count : (found_count - plus_count);
    const embed_i64 alternates = (live_two > most) && (fewer >= 32u);
    {
        mmgr_line_put(platform_file_line(out),
                      "  agreement at lag 2 above every drawn order, with 32 or more of each sign: ");
        mmgr_line_put(platform_file_line(out), truth(alternates));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    platform_file_flush(out);

    DecimalPair point;
    pair_small(20, 0, &point);
    const embed_i32 places = 8;
    OriorExactInteger true_gaps[6];
    OriorExactInteger null_gaps[6];
    for (unsigned j = 0u; j < 6u; j += 1u)
    {
        theta_gap(&point, places, (embed_i64)1 << j, 1, &true_gaps[j]);
        theta_gap(&point, places, (embed_i64)1 << j, 0, &null_gaps[j]);
    }
    {
        mmgr_line_put(platform_file_line(out), "  drawn null at t = 20, ");
        mmgr_line_decimal_signed(platform_file_line(out), (int)places);
        mmgr_line_put(platform_file_line(out),
                      " places: the gap between the two routes of theta as N doubles from 1\n");
    }
    platform_file_text_put("    with the Bernoulli terms:     ", out);
    print_list(true_gaps, 6u, out);
    platform_file_text_put("\n    without them:                 ", out);
    print_list(null_gaps, 6u, out);
    platform_file_text_put("\n", out);
    const embed_i64 apart = (true_gaps[5].sign == 0) && (null_gaps[5].sign > 0);
    {
        mmgr_line_put(platform_file_line(out),
                      "  without the Bernoulli terms the routes do not meet at the doublings displayed: ");
        mmgr_line_put(platform_file_line(out), truth(apart));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_flush(out);
    steering_free(&zeta);
    gram_search_ended(&search);
    platform_cell_released(drawn, platform_place_g_program_owner);
    platform_cell_released(seats, platform_place_g_program_owner);
    platform_cell_released(ordered, platform_place_g_program_owner);
    platform_cell_released(settled, platform_place_g_program_owner);
    platform_cell_released(signs, platform_place_g_program_owner);
    platform_cell_released(placed, platform_place_g_program_owner);
    platform_cell_released(found, platform_place_g_program_owner);
    return (int)(1 - (consecutive * every * first * alternates * apart));
}
