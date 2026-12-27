// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-023
/**
 * @file exact_zeta_riemann_siegel.c
 * @brief Z(t) by the formula of Riemann and Siegel, by truthy and falsy verdicts on exact integers.
 *
 * @note Time is a real, and the delta between 0 and 1 stays free.
 * @note Run build_exact_zeta.sh riemann_siegel [height] [bits], beside this file. The modes are triangle, set,
 *       motion, sphere and omitted, each with its cells first and last after its name.
 * @note This reads no corpus. It sits in 0_experimental, and is an entry in the workbook of analytic number theory,
 *       on its rail. It claims nothing about the Riemann hypothesis.
 * @note The formula, as MathWorld prints it: Z(t) = 2 sum over n <= N of n^(-1/2) cos(theta(t) - t ln n) + R(t).
 *       N is the floor of sqrt(t / 2pi), and p = sqrt(t / 2pi) - N.
 * @note R(t) = (-1)^(N-1) (t / 2pi)^(-1/4) times the sum of c_k(p) (t / 2pi)^(-k/2). Each c_k is a sum of the
 *       derivatives of Psi(p) = cos 2pi(p^2 - p - 1/16) / cos 2pi p over powers of pi. MathWorld prints c_0 to c_5.
 * @note Time as a real: the steer is u, and t = 2pi u^4. The code takes no square root, and divides nothing by 2pi.
 *       N is the floor of u^2, and p = u^2 - N exactly. (t / 2pi)^(-1/4 - k/2) = u^-(2k+1), an exact rational.
 * @note The code holds t as its real and its operator: the floor of pi at the places asked, and pi asked again for
 *       more. The delta p is between 0 and 1, and is never fixed. A deeper reading asks it for more places.
 * @note Two magnitudes for one phase: each term of the sum is the pair n^(-1/2) e^(-it ln n). The phase theta turns
 *       the summed pair by e^(i theta). The code holds Psi as the pair of its numerator and its denominator, each a
 *       power series about p, and never divides them.
 * @note With d the first coefficient of the denominator, Psi^(j)(p) / j! = r_j / d^(j+1). r_j comes from the two
 *       series by products alone. The code carries each c_k times d^16 pi^10, a multiplier that is never negative,
 *       and Z with it. The sign of Z is the sign of the carried product.
 * @note Where d reads zero at the work places, both series lose their first coefficient, and the next one comes in.
 *       The numerator vanishes where the denominator does, at p = 1/4 and p = 3/4.
 * @note The verdicts at a point: theta comes by the two routes of zeta_theta.c, with N doubled where they disagree.
 *       The carried Z reads toward zero at the places asked, and a reading of zero doubles the places.
 * @note The last printed term, c_5 u^-11, reads against Z at the same places. The reading tells whether Z reads past
 *       the own last term of the series there. That is a reading, recorded per point, and the series sets its own
 *       reach at that t.
 * @note The walk: the walk and the placement of zeta_gram_walk.c, with steps in u and theta read at t = 2pi u^4. A
 *       bracket settles where Z has one nonzero sign at both ends. Else the Gram index at its midpoint cuts it.
 * @note The boundary between the two pairs: Riemann-Siegel and Euler-Maclaurin both give Z. Euler-Maclaurin works
 *       over the whole strip, and its two routes meet as N doubles. Riemann-Siegel works on the line, as a series in
 *       u that stops at c_5.
 * @note Inside Riemann-Siegel, the main sum S and the remainder R split Z between them at nu = floor(x). Here
 *       x = u^2 = sqrt(t / 2pi) and t = 2pi x^2. The domain is x, cut into cells [nu, nu + 1]. On each cell,
 *       p = x - nu runs over [0, 1]. Psi is symmetric, Psi(1 - p) = Psi(p), and c_k(1) = (-1)^k c_k(0).
 * @note Where x crosses nu + 1, S gains the term 2 (nu + 1)^(-1/2) cos(theta - t ln(nu + 1)). To its first order,
 *       that is 2 (-1)^(nu+1) cos(pi/8) / u.
 * @note R turns from (-1)^(nu-1) sum c_k(1) u^-(2k+1) to (-1)^nu sum c_k(0) u^-(2k+1). That is a jump of
 *       2 (-1)^nu sum over even k of c_k(0) u^-(2k+1). The two jumps meet, and Z is continuous. The rest of them is
 *       the jump of the terms that R leaves out, the seam that seam() reads.
 * @note Each C_n, kept as its real and its operator: with z = 1 - 2p and F(z) = Psi(p), the generator of Gabcke
 *       gives each coefficient. That is Table III and Satz 2.1.4 of his thesis.
 * @note C_n(z) = 2^(-2n) times the sum over k of d_k^(n) F^(3n-4k)(z) / ((3n - 4k)! pi^(2n-2k)). The rows follow
 *       d_k^(n+1) = (3n + 1 - 4k)(3n + 2 - 4k) d_k^(n) + d_(k-1)^(n), except d_3l^(4l) = lambda_l.
 * @note (l + 1) lambda_(l+1) = sum over k of 2^(4k+1) |E_(2k+2)| lambda_(l-k), on the Euler numbers. Each d is an
 *       integer. F is entire and even, F(z) = sum phi_j z^(2j). Each phi_j is the product of the series of
 *       cos(pi z^2 / 2 + 3pi/8) and of sec(pi z).
 * @note Those are rationals times pi^(2j - m) times sin(pi/8) or cos(pi/8). The two are sqrt(2 -+ sqrt 2) / 2. The
 *       code thus computes each C_n exactly. Only a reading at a point asks for digits.
 * @note A reading of C_n at a dyadic z sums its Taylor series on count and 2 count terms, the second at twice the
 *       extra digits. The two must agree at the places asked. Disagreement doubles count, and a reading of zero
 *       doubles the places. The terms of the sec series grow as 4^j, and cancel to those of F.
 * @note The zeros of C_n on [0, 1] are the sign changes read on 2^m and 2^(m+1) parts. The count m grows until the
 *       two counts agree, and the code then halves each zero to the bits asked.
 * @note An odd C_n is zero at 0 by parity, and its sign just past 0 is the sign of its z coefficient. Each zero z
 *       gives p = (1 - z) / 2 and (1 + z) / 2. The term C_n u^-(2n+1) vanishes at t = 2pi (N + p)^2 in each cell N.
 * @note Positive control: the Gram points g_0 to g_15 against the article on the theta function on Wikipedia, each
 *       compared with 2pi u^4 by multiplication. Also the first failure of the law of Gram at n = 126, as that
 *       article reports it. Also Z against the Re e^(i theta) zeta of Euler-Maclaurin at the same real t, the gap in
 *       units of the last place.
 * @note For each C_n: C_0 to C_5 against the c_0 to c_5 of MathWorld, rational for rational. d_k^(8) against Table
 *       II of Gabcke. C_0(1) to C_10(1) against the sum row of his Table IV at 50 places, within the spread between
 *       his Table IV and Table V. One simple zero each in C_4, C_8 and C_10 on 0 < z < 1, as he reports on p. 59.
 * @note Drawn null: R left out, and the Gram signs and the gap read again.
 * @note This file holds the report and the modes omitted and set. The file
 *       exact_zeta_riemann_siegel_modes.c holds the modes sphere, motion and triangle, and the entry.
 */
#include "exact_zeta_riemann_siegel_internal.h"

/** @brief The points u of the table of gaps, each a decimal pair numerator over 10. */
static const embed_i64 POINTS[6] = {12, 15, 18, 21, 24, 26};

/** @brief Gabcke, Table II: d_k^(8) as printed, in primes. */
static const embed_i64 TABLE_II_ROW_8[7] = {32768LL * 125 * 49 * 121 * 13 * 17 * 19 * 23,
                                            16384LL * 25 * 49 * 11 * 13 * 17 * 19 * 23,
                                            2048LL * 5 * 7 * 11 * 13 * 19 * 587,
                                            512LL * 11 * 88651,
                                            16LL * 25 * 5281,
                                            8LL * 3 * 7 * 61,
                                            2LL * 41};

/** @brief Gabcke, Table IV, the sum row under each C_n: C_n(1) at 50 places, as printed. */
static const char *const TABLE_IV_AT_ONE[11] = {
    "0.92387953251128675612818318939678828682241662586366",  "-0.03059730649970626546068192245966280080837903996856",
    "0.00126887416458910500666051884940376436169297025221",  "-0.00019868520940530243222929405399643439118283446391",
    "-0.00000507858983165002468419342114936835424875429909", "-0.00007396543141241629733408848615411272753191792498",
    "0.00000187256420886912251262001682842629296424868174",  "-0.00001001778245912224981642747644926784077639093882",
    "-0.00000001500360185507754523780375237281525837598888", "-0.00000248337616645216969898765435537919977772834558",
    "0.00000001501251599634484404172738666926505568514695"};

/** @brief The sum rows of Table IV and Table V are two routes to the same C_n(1). They differ by up to 5 units of the
 *         50th place, and that is the bar. */
#define TABLE_SPREAD 5

/** @brief The last curve whose zeros the report reads. */
#define TOP_C 24

/** @brief The bits of each zero of a curve. */
#define ZERO_BITS 128

/**
 * @brief The text of a truth value, as Python prints it.
 *
 * @param[in] value The value.
 * @return          "True" or "False".
 */
const char *truth(embed_i64 value)
{
    return value ? "True" : "False";
}

/**
 * @brief Stops the program where an allocation fails, else returns the block.
 *
 * @param[in] block The block [OWNS].
 * @return          The same block [OWNS].
 */
void *siegel_memory(void *block)
{
    if (block == EMBED_NULL)
    {
        zeta_stop("out of memory");
    }
    return block;
}

/**
 * @brief The milliseconds of the wall clock, for the times that the report prints.
 *
 * @return The milliseconds.
 */
embed_i64 now_ms(void)
{
    // Explicit cast takes the milliseconds of the calendar, which a signed word of 64 bits holds
    return (embed_i64)(platform_epoch_microseconds() / 1000ULL);
}

/**
 * @brief The sign of an integer: -1, 0 or 1.
 *
 * @param[in] value The integer [BORROWS].
 * @return          The sign.
 */
static int sign_of(const OriorExactInteger *value)
{
    return value->sign;
}

/**
 * @brief Writes a list of integers as Python prints a list, into a buffer.
 *
 * @param[in]  values   The values [BORROWS].
 * @param[in]  count    How many.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
static void list_text(const OriorExactInteger *values, embed_word count, char *text, embed_word capacity)
{
    VerbaLinea formed_line_1 = mmgr_line_over(text, capacity);
    mmgr_line_put(&formed_line_1, "[");
    (void)mmgr_line_finish(&formed_line_1);
    embed_word used = (embed_word)(int)formed_line_1.at;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        char number[8192];
        z_text(&values[at], number, EMBED_SIZEOF(number));
        VerbaLinea formed_line_2 = mmgr_line_over(text + used, capacity - used);
        mmgr_line_put(&formed_line_2, (at > 0u) ? ", " : "");
        mmgr_line_put(&formed_line_2, number);
        (void)mmgr_line_finish(&formed_line_2);
        used += (embed_word)(int)formed_line_2.at;
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(text + used, capacity - used);
        mmgr_line_put(&buffer_line, "]");
        (void)mmgr_line_finish(&buffer_line);
    }
}

/* ---------------------------------------------------------------- time as a real */

/**
 * @brief t = 2pi u^4 at the digits: the floor of pi at those places times 2 u^4.
 *
 * @param[in]  u      The steer [BORROWS].
 * @param[in]  digits The places.
 * @param[out] t      The point [BORROWS].
 */
static void time_of(const DecimalPair *u, embed_i32 digits, DecimalPair *t)
{
    OriorExactInteger value;
    z_mul(&u->numerator, &u->numerator, &value);
    z_mul(&value, &value, &value);
    z_mul_small(&value, 2, &value);
    OriorExactInteger big_pi;
    zeta_pi(digits, &big_pi);
    z_mul(&value, &big_pi, &value);
    OriorExactInteger under;
    z_ten_to(4 * u->places, &under);
    z_floor_div(&value, &under, &t->numerator);
    t->places = digits;
}

/**
 * @brief The two routes of theta at t = 2pi u^4, for the walk.
 *
 * @param[in]  u      The steer [BORROWS].
 * @param[in]  places The places.
 * @param[in]  n_sum  The cut N.
 * @param[out] one    The first route [BORROWS].
 * @param[out] two    The second route [BORROWS].
 */
static void u_phase(const DecimalPair *u, embed_i32 places, embed_i64 n_sum, OriorExactInteger *one,
                    OriorExactInteger *two)
{
    DecimalPair t;
    time_of(u, places + ZETA_GUARD, &t);
    theta_routes(&t, places, n_sum, 1, one, two);
}

/* ---------------------------------------------------------------- Z at a point */

/** @brief Z at a point u, carried, with the last term, the multiplier, and the widths of the work. */
typedef struct
{
    OriorExactInteger total;      /**< Z d^16 pi^10. */
    OriorExactInteger last;       /**< c_5 u^-11 times the same. */
    OriorExactInteger multiplier; /**< d^16 pi^10. */
    embed_i64 n_top;              /**< The terms of the main sum. */
} CarriedZ;

/**
 * @brief Z d^16 pi^10, the last term c_5 u^-11 times the same, and that multiplier, at places + ZETA_GUARD.
 *
 * @param[in]  u         The steer [BORROWS].
 * @param[in]  places    The places.
 * @param[in]  remainder 1 to keep R, 0 to leave it out.
 * @param[out] carried   The values [BORROWS].
 * @note The work runs at places + 2 ZETA_GUARD, and the code drops one guard toward zero.
 */
static void z_carried(const DecimalPair *u, embed_i32 places, int remainder, CarriedZ *carried)
{
    const embed_i32 digits = places + (2 * ZETA_GUARD);
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger unit;
    z_ten_to(u->places, &unit);
    OriorExactInteger square;
    z_mul(&u->numerator, &u->numerator, &square);
    OriorExactInteger unit_square;
    z_mul(&unit, &unit, &unit_square);
    OriorExactInteger top;
    z_floor_div(&square, &unit_square, &top);
    const embed_i64 n_top = z_small(&top);
    OriorExactInteger delta;
    z_mul(&top, &unit_square, &delta);
    z_sub(&square, &delta, &delta);
    DecimalPair p;
    pair_make(&delta, 2 * u->places, &p);
    OriorExactInteger inv_root;
    z_mul(&scale, &unit, &inv_root);
    z_floor_div(&inv_root, &u->numerator, &inv_root);
    OriorExactInteger main_sum;
    OriorExactInteger tail[6];
    OriorExactInteger multiplier;
    (void)rs_parts(n_top, &p, &inv_root, digits, &main_sum, tail, &multiplier);
    OriorExactInteger total;
    z_mul(&main_sum, &multiplier, &total);
    z_floor_div(&total, &scale, &total);
    if (remainder)
    {
        for (int k = 0; k < 6; k += 1)
        {
            z_add(&total, &tail[k], &total);
        }
    }
    rs_toward_zero(&total, &carried->total);
    if (remainder)
    {
        rs_toward_zero(&tail[5], &carried->last);
    }
    else
    {
        orior_exact_zero(&carried->last);
    }
    rs_toward_zero(&multiplier, &carried->multiplier);
    carried->n_top = n_top;
}

/**
 * @brief Empty verdicts, with R kept or left out.
 *
 * @param[out] riemann   The verdicts [BORROWS].
 * @param[in]  remainder 1 to keep R, 0 to leave it out.
 */
static void riemann_begun(Riemann *riemann, int remainder)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = riemann, .bytes = EMBED_SIZEOF(*riemann), .val = 0);
    riemann->remainder = remainder;
    // No walk reads the points of the verdicts. Their search takes no phase, and its start and its step are 1
    DecimalPair unit;
    pair_small(1, 0, &unit);
    gram_search_begun(&riemann->points, EMBED_NULL, &unit, &unit);
    // The verdicts grow with the points and last until riemann_ended: the movable tier
    platform_array_begun(&riemann->verdicts, EMBED_SIZEOF(RiemannVerdict), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
}

/**
 * @brief Gives back the points and the verdicts.
 *
 * @param[in,out] riemann The verdicts [BORROWS].
 */
static void riemann_ended(Riemann *riemann)
{
    gram_search_ended(&riemann->points);
    platform_array_ended(&riemann->verdicts);
}

/**
 * @brief The verdict at the point of an index.
 *
 * @param[in]  riemann The verdicts [BORROWS].
 * @param[in]  index   The index.
 * @param[out] verdict The verdict [BORROWS].
 */
static void riemann_verdict_read(const Riemann *riemann, embed_word index, RiemannVerdict *verdict)
{
    if (platform_array_read(&riemann->verdicts, index, verdict) == 0)
    {
        zeta_stop("a verdict of Z did not read");
    }
}

/**
 * @brief The index of each point of a round, with a verdict of zero for each point that is new.
 *
 * @param[in,out] riemann The verdicts [BORROWS].
 * @param[in]     asked   The points [BORROWS].
 * @param[in]     count   How many.
 * @param[out]    indices The index of each point, count of them [BORROWS].
 */
static void riemann_points(Riemann *riemann, const DecimalPair *asked, embed_word count, embed_word *indices)
{
    gram_interned(&riemann->points, asked, count, indices);
    if (platform_array_counted(&riemann->verdicts, riemann->points.points.count) == 0)
    {
        zeta_stop("out of memory");
    }
}

/**
 * @brief Decides the sign of Z at each point, pass by pass. A reading of zero doubles the places.
 *
 * @param[in,out] riemann The verdicts [BORROWS].
 * @param[in]     indices The points [BORROWS].
 * @param[in]     count   How many.
 */
static void riemann_sweep(Riemann *riemann, const embed_word *indices, embed_word count)
{
    embed_word *const open = (embed_word *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_i32 *const places = (embed_i32 *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_i32), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    // The points of the search fit the memory of the machine.
    unsigned char *const seen = (unsigned char *)siegel_memory(platform_cell_cleared(
        (embed_word)riemann->points.points.count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word open_count = 0u;
    RiemannVerdict verdict;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        riemann_verdict_read(riemann, indices[at], &verdict);
        if (!seen[indices[at]] && (verdict.sign == 0))
        {
            open[open_count] = indices[at];
            places[open_count] = 1;
            open_count += 1u;
        }
        seen[indices[at]] = 1u;
    }
    platform_cell_released(seen, platform_place_g_program_owner);
    while (open_count > 0u)
    {
        embed_word next = 0u;
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            riemann->asked += 1u;
            CarriedZ carried;
            GramPoint point;
            gram_point_read(&riemann->points, open[at], &point);
            z_carried(&point.t, places[at], riemann->remainder, &carried);
            OriorExactInteger read;
            OriorExactInteger read_last;
            rs_toward_zero(&carried.total, &read);
            rs_toward_zero(&carried.last, &read_last);
            if (read.sign != 0)
            {
                OriorExactInteger first;
                OriorExactInteger second;
                z_abs(&read, &first);
                z_abs(&read_last, &second);
                verdict.sign = read.sign;
                verdict.reach = z_cmp(&first, &second);
                if (platform_array_written(&riemann->verdicts, open[at], &verdict) == 0)
                {
                    zeta_stop("a verdict of Z did not write");
                }
                riemann->deepest = (places[at] > riemann->deepest) ? places[at] : riemann->deepest;
                riemann->widest = (carried.n_top > riemann->widest) ? carried.n_top : riemann->widest;
                continue;
            }
            open[next] = open[at];
            places[next] = 2 * places[at];
            next += 1u;
        }
        open_count = next;
    }
    platform_cell_released(open, platform_place_g_program_owner);
    platform_cell_released(places, platform_place_g_program_owner);
}

/**
 * @brief Cuts each bracket by the Gram index until Z has one nonzero sign at both ends.
 *
 * @param[in,out] riemann  The verdicts [BORROWS].
 * @param[in]     brackets The placed brackets [BORROWS].
 * @param[in]     count    How many.
 * @param[in,out] walk     The search of the Gram index [BORROWS].
 * @param[out]    signs    The sign of (-1)^n Z at each index [BORROWS].
 * @param[out]    settled  The settled bracket at each index [BORROWS].
 * @return                 How many further cuts.
 */
static embed_word riemann_settle(Riemann *riemann, const GramBracket *brackets, embed_word count, GramSearch *walk,
                                 int *signs, GramBracket *settled)
{
    GramBracket *const open = (GramBracket *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(GramBracket), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = open, .src = brackets, .bytes = count * EMBED_SIZEOF(GramBracket));
    embed_word open_count = count;
    embed_word cuts = 0u;
    while (open_count > 0u)
    {
        embed_word *const ends =
            (embed_word *)siegel_memory(platform_cell_taken((2u * open_count + 1u) * EMBED_SIZEOF(embed_word),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        DecimalPair *const asked =
            (DecimalPair *)siegel_memory(platform_cell_taken((2u * open_count + 1u) * EMBED_SIZEOF(DecimalPair),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            asked[2u * at] = open[at].low;
            asked[(2u * at) + 1u] = open[at].high;
        }
        riemann_points(riemann, asked, 2u * open_count, ends);
        platform_cell_released(asked, platform_place_g_program_owner);
        riemann_sweep(riemann, ends, 2u * open_count);
        embed_word next = 0u;
        RiemannVerdict verdict;
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            riemann_verdict_read(riemann, ends[2u * at], &verdict);
            const int low = verdict.sign;
            riemann_verdict_read(riemann, ends[(2u * at) + 1u], &verdict);
            const int high = verdict.sign;
            if (low == high)
            {
                const embed_i64 n = open[at].index;
                signs[n] = low * (((n % 2) == 0) ? 1 : -1);
                settled[n] = open[at];
                continue;
            }
            open[next] = open[at];
            next += 1u;
        }
        platform_cell_released(ends, platform_place_g_program_owner);
        gram_cut(walk, open, next);
        open_count = next;
        cuts += next;
    }
    platform_cell_released(open, platform_place_g_program_owner);
    return cuts;
}

/* ---------------------------------------------------------------- comparisons by multiplication */

/**
 * @brief The verdict that 2pi u^4 >= value, or 2pi u^4 <= value, by products against the floor of pi at 40 places.
 *
 * @param[in] u     The steer [BORROWS].
 * @param[in] value The value [BORROWS].
 * @param[in] above 1 for 2pi u^4 >= value with the floor of pi, 0 for 2pi u^4 <= value with the floor plus one.
 * @return          The verdict.
 */
static int compare_time(const DecimalPair *u, const DecimalPair *value, int above)
{
    const embed_i32 digits = 40;
    OriorExactInteger left;
    z_mul(&u->numerator, &u->numerator, &left);
    z_mul(&left, &left, &left);
    z_mul_small(&left, 2, &left);
    OriorExactInteger big_pi;
    zeta_pi(digits, &big_pi);
    if (!above)
    {
        OriorExactInteger one;
        z_set(&one, 1);
        z_add(&big_pi, &one, &big_pi);
    }
    z_mul(&left, &big_pi, &left);
    OriorExactInteger power;
    z_ten_to(value->places, &power);
    z_mul(&left, &power, &left);
    OriorExactInteger right;
    z_ten_to((4 * u->places) + digits, &power);
    z_mul(&value->numerator, &power, &right);
    const int order = z_cmp(&left, &right);
    return above ? (order >= 0) : (order <= 0);
}

/**
 * @brief Whether [2pi lo^4, 2pi h^4] meets the own bracket of the published value, half a unit in its last place.
 *
 * @param[in] low       The lower end [BORROWS].
 * @param[in] high      The upper end [BORROWS].
 * @param[in] published The value [BORROWS].
 * @return              The verdict.
 */
int holds(const DecimalPair *low, const DecimalPair *high, const char *published)
{
    DecimalPair value;
    pair_units(published, &value);
    DecimalPair unit;
    pair_small(5, value.places + 1, &unit);
    DecimalPair plus;
    DecimalPair minus;
    pair_plus(&value, &unit, &plus);
    pair_minus(&value, &unit, &minus);
    return compare_time(low, &plus, 0) && compare_time(high, &minus, 1);
}

/**
 * @brief The least u at 4 places with 2pi u^4 >= height, one bit a pass, by products.
 *
 * @param[in]  height The height [BORROWS].
 * @param[out] u      The steer [BORROWS].
 */
static void u_of(const DecimalPair *height, DecimalPair *u)
{
    const embed_i32 places = 4;
    embed_i64 low = 0;
    embed_i64 high = 10000;
    DecimalPair probe;
    pair_small(high, places, &probe);
    probe.places = places;
    z_set(&probe.numerator, high);
    while (!compare_time(&probe, height, 1))
    {
        high *= 2;
        z_set(&probe.numerator, high);
    }
    while ((high - low) > 1)
    {
        const embed_i64 mid = (low + high) / 2;
        z_set(&probe.numerator, mid);
        if (compare_time(&probe, height, 1))
        {
            high = mid;
        }
        else
        {
            low = mid;
        }
    }
    pair_small(high, places, u);
}

/**
 * @brief Re e^(i theta) zeta(1/2 + it) at t = 2pi u^4, by the two routes of Euler-Maclaurin, read at the places.
 *
 * @param[in]  u      The steer [BORROWS].
 * @param[in]  places The places.
 * @param[out] result The reading [BORROWS].
 */
static void euler_maclaurin(const DecimalPair *u, embed_i32 places, OriorExactInteger *result)
{
    const embed_i32 digits = places + ZETA_GUARD;
    DecimalPair t;
    time_of(u, digits + ZETA_GUARD, &t);
    OriorExactInteger theta;
    (void)rs_theta_at(&t, digits + ZETA_GUARD, &theta);
    OriorExactInteger cosine;
    OriorExactInteger sine;
    zeta_cos_sin(&theta, digits + ZETA_GUARD, &cosine, &sine);
    OriorExactInteger guard;
    z_ten_to(ZETA_GUARD, &guard);
    z_floor_div(&cosine, &guard, &cosine);
    z_floor_div(&sine, &guard, &sine);
    ZetaPoint point;
    pair_small(5, 1, &point.sigma);
    point.t = t;
    OriorExactInteger value[2];
    static OriorExactInteger gaps[64];
    embed_word count = 0u;
    (void)zeta_agreed_value(&point, digits, value, gaps, &count);
    OriorExactInteger first;
    OriorExactInteger second;
    z_mul(&cosine, &value[0], &first);
    z_mul(&sine, &value[1], &second);
    z_sub(&first, &second, &first);
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    z_floor_div(&first, &scale, &first);
    rs_toward_zero(&first, result);
}

/**
 * @brief Z by Riemann-Siegel less Z by Euler-Maclaurin at t = 2pi u^4, in units of the last place.
 *
 * @param[in]  u         The steer [BORROWS].
 * @param[in]  places    The places.
 * @param[in]  remainder 1 to keep R, 0 to leave it out.
 * @param[in]  em        Z by Euler-Maclaurin at the places [BORROWS].
 * @param[out] result    The gap [BORROWS].
 */
static void gap_at(const DecimalPair *u, embed_i32 places, int remainder, const OriorExactInteger *em,
                   OriorExactInteger *result)
{
    CarriedZ carried;
    z_carried(u, places, remainder, &carried);
    OriorExactInteger value = carried.total;
    zeta_require(orior_exact_scale_by_ten(&value, (embed_u32)(places + ZETA_GUARD)), "scale");
    z_floor_div(&value, &carried.multiplier, &value);
    rs_toward_zero(&value, &value);
    z_sub(&value, em, result);
}

/* ---------------------------------------------------------------- where each C_n vanishes */

/**
 * @brief The sign of C_n at a / 2^bits, with a reduced while it is even.
 *
 * @param[in] n    The index of the curve.
 * @param[in] a    The numerator [BORROWS].
 * @param[in] bits The bits of the denominator.
 * @return         The sign.
 */
static int sign_at(embed_i64 n, const OriorExactInteger *a, embed_i64 bits)
{
    OriorExactInteger value = *a;
    OriorExactInteger two;
    z_set(&two, 2);
    while ((bits > 0) && ((value.limb[0] & 1u) == 0u))
    {
        z_floor_div(&value, &two, &value);
        bits -= 1;
    }
    embed_i32 places = 24;
    OriorExactInteger read;
    rs_c_verdict(n, &value, bits, &places, &read);
    return sign_of(&read);
}

/**
 * @brief The sign of an odd C_n just past 0: the sign of its z coefficient, read at digits and twice them.
 *
 * @param[in] n The index of the curve.
 * @return      The sign.
 * @note The two readings must agree and read nonzero.
 */
static int past_zero(embed_i64 n)
{
    embed_i32 digits = 40;
    for (;;)
    {
        OriorExactInteger readings[2];
        for (int which = 0; which < 2; which += 1)
        {
            // The curve and its row last for this round alone: the temporary tier
            ZetaCurve curve;
            rs_curve_begin(&curve, digits << which, n, 2, PLATFORM_TIER_TEMPORARY);
            ZetaRow row;
            rs_curve_gamma(&curve, n, 2, &row, PLATFORM_TIER_TEMPORARY);
            rs_read(&row.values[1], digits << which, digits / 2, &readings[which]);
            row_free(&row);
            rs_curve_free(&curve);
        }
        digits *= 2;
        if (orior_exact_equal(&readings[0], &readings[1]) && (readings[1].sign != 0))
        {
            return readings[1].sign;
        }
    }
}

/**
 * @brief The signs of C_n at j / 2^m for j = 0 to 2^m.
 *
 * @param[in]  n       The index of the curve.
 * @param[in]  m       The bits of the parts.
 * @param[in]  coarser The signs at j / 2^(m - 1), 2^(m - 1) + 1 of them, or EMBED_NULL [BORROWS]. Each even j of the
 * row carries the sign at j / 2 of it, and the call reads only each odd j.
 * @param[out] row     The signs [BORROWS]. 2^m + 1 of them.
 */
static void sign_row(embed_i64 n, embed_i64 m, const int *coarser, int *row)
{
    OriorExactInteger a;
    orior_exact_zero(&a);
    row[0] = (coarser != EMBED_NULL) ? coarser[0] : (((n % 2) != 0) ? past_zero(n) : sign_at(n, &a, m));
    for (embed_i64 j = 1; j <= ((embed_i64)1 << m); j += 1)
    {
        if ((coarser != EMBED_NULL) && ((j % 2) == 0))
        {
            row[j] = coarser[j / 2];
            continue;
        }
        z_set(&a, j);
        row[j] = sign_at(n, &a, m);
    }
}

/**
 * @brief The places where a row of signs changes: j where row[j] differs from row[j + 1].
 *
 * @param[in]  row     The signs [BORROWS].
 * @param[in]  count   How many signs.
 * @param[out] changes The places [BORROWS], or EMBED_NULL for the count alone.
 * @return             How many changes.
 */
embed_word sign_changes(const int *row, embed_word count, embed_i64 *changes)
{
    embed_word found = 0u;
    for (embed_word j = 0u; (j + 1u) < count; j += 1u)
    {
        if (row[j] != row[j + 1u])
        {
            if (changes != EMBED_NULL)
            {
                // The place is below the count of the row, and fits a machine integer.
                changes[found] = (embed_i64)j;
            }
            found += 1u;
        }
    }
    return found;
}

/**
 * @brief The zeros of C_n on [0, 1]: the sign changes on 2^m and 2^(m+1) parts, each halved to the bits.
 *
 * @param[in,out] signs The table [BORROWS].
 * @param[in]     n     The index of the curve.
 * @param[in]     bits  The bits of each zero.
 * @param[out]    found The left ends, each a over 2^bits [BORROWS]. At most 64.
 * @param[out]    parts The m of the finer row, m + 1 [BORROWS].
 * @return              How many zeros.
 * @note The count m grows from 6 until the two counts agree.
 */
static embed_word curve_zeros(embed_i64 n, embed_i64 bits, OriorExactInteger *found, embed_i64 *parts)
{
    embed_i64 m = 6;
    int *row = (int *)siegel_memory(platform_cell_taken((((embed_word)1 << m) + 1u) * EMBED_SIZEOF(int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    int *finer = (int *)siegel_memory(platform_cell_taken((((embed_word)1 << (m + 1)) + 1u) * EMBED_SIZEOF(int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    sign_row(n, m, EMBED_NULL, row);
    sign_row(n, m + 1, row, finer);
    while (sign_changes(row, ((embed_word)1 << m) + 1u, EMBED_NULL) !=
           sign_changes(finer, ((embed_word)1 << (m + 1)) + 1u, EMBED_NULL))
    {
        m += 1;
        platform_cell_released(row, platform_place_g_program_owner);
        row = finer;
        finer = (int *)siegel_memory(platform_cell_taken((((embed_word)1 << (m + 1)) + 1u) * EMBED_SIZEOF(int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        sign_row(n, m + 1, row, finer);
    }
    const embed_word length = ((embed_word)1 << (m + 1)) + 1u;
    embed_i64 *const changes = (embed_i64 *)siegel_memory(
        platform_cell_taken(length * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_word count = sign_changes(finer, length, changes);
    if (count > 64u)
    {
        zeta_stop("more than 64 zeros of one curve");
    }
    for (embed_word at = 0u; at < count; at += 1u)
    {
        OriorExactInteger low;
        z_set(&low, changes[at]);
        embed_i64 depth = m + 1;
        // the sign at the change, which the finer row holds. At 0 of an odd curve the row holds the sign past 0, and
        // the loop reads the sign at 0 itself
        const int left = ((changes[at] == 0) && ((n % 2) != 0)) ? sign_at(n, &low, depth) : finer[changes[at]];
        while (depth < bits)
        {
            z_mul_small(&low, 2, &low);
            depth += 1;
            OriorExactInteger probe;
            OriorExactInteger one;
            z_set(&one, 1);
            z_add(&low, &one, &probe);
            if (sign_at(n, &probe, depth) == left)
            {
                low = probe;
            }
        }
        found[at] = low;
    }
    platform_cell_released(changes, platform_place_g_program_owner);
    platform_cell_released(row, platform_place_g_program_owner);
    platform_cell_released(finer, platform_place_g_program_owner);
    *parts = m + 1;
    return count;
}

/**
 * @brief The count of sign changes on [1 - 2^-6, 1] at 2^parts and 2^(parts+1) parts of [0, 1].
 *
 * @param[in,out] signs  The table [BORROWS].
 * @param[in]     n      The index of the curve.
 * @param[out]    counts The two counts [BORROWS].
 * @note The zeros of the even C_n crowd toward z = 1. Two zeros between adjacent points of the coarse grid do not
 *       show there.
 */
static void curve_edge(embed_i64 n, embed_i64 counts[2])
{
    // the row at 2^-14 first, then the row at 2^-15, whose even places are the places of the first
    int *rows[2] = {EMBED_NULL, EMBED_NULL};
    for (embed_i64 m = 14; m <= 15; m += 1)
    {
        const embed_i64 base = ((embed_i64)1 << m) - ((embed_i64)1 << (m - 6));
        const embed_word length = ((embed_word)1 << (m - 6)) + 1u;
        int *const row = (int *)siegel_memory(
            platform_cell_taken(length * EMBED_SIZEOF(int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word j = 0u; j < length; j += 1u)
        {
            if ((m == 15) && ((j % 2u) == 0u))
            {
                row[j] = rows[0][j / 2u];
                continue;
            }
            OriorExactInteger a;
            // j is below 2^9, and fits a machine integer.
            z_set(&a, base + (embed_i64)j);
            row[j] = sign_at(n, &a, m);
        }
        // The count of changes is below the length of the row.
        counts[m - 14] = (embed_i64)sign_changes(row, length, EMBED_NULL);
        rows[m - 14] = row;
    }
    platform_cell_released(rows[1], platform_place_g_program_owner);
    platform_cell_released(rows[0], platform_place_g_program_owner);
}

/**
 * @brief a / 2^bits at the places, as "0." and the digits, zero-padded.
 *
 * @param[in]  a        The numerator [BORROWS].
 * @param[in]  bits     The bits of the denominator.
 * @param[in]  places   The places.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
static void dyadic(const OriorExactInteger *a, embed_i64 bits, embed_i32 places, char *text, embed_word capacity)
{
    OriorExactInteger value = *a;
    zeta_require(orior_exact_scale_by_ten(&value, (embed_u32)places), "scale");
    OriorExactInteger power;
    z_two_to(bits, &power);
    z_floor_div(&value, &power, &value);
    char digits[4096];
    z_text(&value, digits, EMBED_SIZEOF(digits));
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = digits, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // The places are small, and the pad fits an int.
    const int pad = (length < (embed_word)places) ? (int)((embed_word)places - length) : 0;
    if (pad == 0)
    {
        VerbaLinea buffer_line = mmgr_line_over(text, capacity);
        mmgr_line_put(&buffer_line, "0.");
        mmgr_line_put_max(&buffer_line, digits, 200u);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea formed_line_3 = mmgr_line_over(text, capacity);
        mmgr_line_put(&formed_line_3, "0.");
        (void)mmgr_line_finish(&formed_line_3);
        embed_word used = (embed_word)(int)formed_line_3.at;
        for (int at = 0; (at < pad) && ((used + 1u) < capacity); at += 1)
        {
            text[used] = '0';
            used += 1u;
        }
        {
            VerbaLinea buffer_line = mmgr_line_over(text + used, capacity - used);
            mmgr_line_put_max(&buffer_line, digits, 200u);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
}

/**
 * @brief The jumps of S, of R and of Z_RS where x crosses nu + 1, each at the digits.
 *
 * @param[in]  nu     The cell.
 * @param[in]  digits The places.
 * @param[out] jump   The jump of Z_RS [BORROWS].
 * @note From inside the cell, S runs to nu with p = 1. From the next cell, it runs to nu + 1 with p = 0. Z is
 *       continuous there. The jump of Z_RS is the jump of the terms that R leaves out.
 */
static void seam(embed_i64 nu, embed_i32 digits, OriorExactInteger *jump)
{
    DecimalPair one;
    DecimalPair zero;
    pair_small(1, 0, &one);
    one.places = 0;
    z_set(&one.numerator, 1);
    zero.places = 0;
    orior_exact_zero(&zero.numerator);
    OriorExactInteger s_in;
    OriorExactInteger r_in;
    OriorExactInteger s_out;
    OriorExactInteger r_out;
    rs_at(nu, &one, digits, &s_in, &r_in);
    rs_at(nu + 1, &zero, digits, &s_out, &r_out);
    z_sub(&s_out, &s_in, jump);
    z_add(jump, &r_out, jump);
    z_sub(jump, &r_in, jump);
}

/**
 * @brief The seam of Z_RS at x = nu + 1, and the jump of the terms that R leaves out, from the exact C_k(1).
 *
 * @param[in]  nu        The cell.
 * @param[out] jump      The seam [BORROWS].
 * @param[out] predicted The jump from the curves [BORROWS].
 * @note The jump is -2 (-1)^nu sum over even k from 6 to 16 of C_k(1) u^-(2k+1), with u = sqrt(nu + 1), at 20
 *       places.
 */
static void seam_against_c(embed_i64 nu, OriorExactInteger *jump, OriorExactInteger *predicted)
{
    const embed_i32 digits = 20;
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger square;
    z_mul(&scale, &scale, &square);
    z_mul_small(&square, nu + 1, &square);
    OriorExactInteger root;
    z_isqrt(&square, &root);
    orior_exact_zero(predicted);
    OriorExactInteger one;
    z_set(&one, 1);
    for (embed_i64 k = 6; k <= 16; k += 2)
    {
        OriorExactInteger inv = scale;
        for (embed_i64 at = 0; at < ((2 * k) + 1); at += 1)
        {
            z_mul(&inv, &scale, &inv);
            z_floor_div(&inv, &root, &inv);
        }
        embed_i32 places = digits;
        OriorExactInteger read;
        rs_c_verdict(k, &one, 0, &places, &read);
        OriorExactInteger value;
        z_mul_small(&read, -2 * (((nu % 2) == 0) ? 1 : -1), &value);
        z_mul(&value, &inv, &value);
        z_floor_div(&value, &scale, &value);
        z_add(predicted, &value, predicted);
    }
    seam(nu, digits, jump);
}

/* ---------------------------------------------------------------- the default report */

/**
 * @brief The Gram points, the signs of Z, the gaps against Euler-Maclaurin, the null, and every C_n.
 *
 * @param[in] height_text The height [BORROWS].
 * @param[in] bits        The bits of the placement.
 * @return                The exit code: 0 where every check lands.
 */
int main_report(const char *height_text, int bits)
{
    PlatformFile *const out = platform_file_output();
    DecimalPair height;
    pair_units(height_text, &height);
    platform_file_text_put(
        "  Z(t) by the Riemann-Siegel formula with t = 2pi u^4 represented as a real, by truthy and falsy verdicts\n",
        out);
    platform_file_text_put(
        "  this reads the sign of Z at the Gram points it reaches and claims nothing about the Riemann hypothesis\n\n",
        out);

    embed_i64 begun = now_ms();
    DecimalPair walk_start;
    DecimalPair walk_step;
    pair_small(12, 1, &walk_start);
    pair_small(1, 0, &walk_step);
    GramSearch walk;
    gram_search_begun(&walk, u_phase, &walk_start, &walk_step);
    DecimalPair top;
    u_of(&height, &top);
    GramBracket *found = EMBED_NULL;
    const embed_word found_count = gram_walk(&walk, &top, &found);
    if (found_count == 0u)
    {
        zeta_stop("no Gram point below the height");
    }
    const embed_i64 last_index = found[found_count - 1u].index;
    const embed_i64 consecutive = ((embed_i64)found_count == (last_index + 1)) && (found[0].index == 0);
    GramBracket *const placed = (GramBracket *)siegel_memory(platform_cell_taken(
        found_count * EMBED_SIZEOF(GramBracket), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = placed, .src = found, .bytes = found_count * EMBED_SIZEOF(GramBracket));
    for (int bit = 0; bit < bits; bit += 1)
    {
        gram_cut(&walk, placed, found_count);
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)found_count, 1u);
        mmgr_line_put(platform_file_line(out), " Gram points with 1.2 < u < ");
    }
    pair_print(&top, 4, out);
    platform_file_text_put(", t < ", out);
    pair_print(&height, height.places, out);
    {
        mmgr_line_put(platform_file_line(out), ", indices 0 to ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)last_index);
        mmgr_line_put(platform_file_line(out), ", each alone in its bracket: ");
        mmgr_line_put(platform_file_line(out), truth(consecutive));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    char label[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
        mmgr_line_put(&buffer_line, "u placed by ");
        mmgr_line_decimal_signed(&buffer_line, bits);
        mmgr_line_put(&buffer_line, " bits");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_put_columns(platform_file_line(out), "n", 5u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), label, 28u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "published t", 15u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put(platform_file_line(out), "2pi u^4 holds");
        mmgr_line_put(platform_file_line(out), "\n");
    }
    embed_i64 every = 1;
    for (embed_word at = 0u; (at < found_count) && (at < 16u); at += 1u)
    {
        const int held = holds(&placed[at].low, &placed[at].high, ZETA_GRAM_PUBLISHED[at]);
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
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)walk.asked, 1u);
        mmgr_line_put(platform_file_line(out), " theta values asked, the deepest at ");
        mmgr_line_decimal_signed(platform_file_line(out), (int)walk.deepest);
        mmgr_line_put(platform_file_line(out), " places, the widest at N = ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)walk.widest);
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    platform_file_flush(out);

    Riemann riemann;
    riemann_begun(&riemann, 1);
    // The indices run 0 to last_index, one bracket each, as the consecutive verdict checks.
    int *const signs = (int *)siegel_memory(platform_cell_cleared(
        (embed_word)last_index + 1u, EMBED_SIZEOF(int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    GramBracket *const settled =
        (GramBracket *)siegel_memory(platform_cell_cleared((embed_word)last_index + 1u, EMBED_SIZEOF(GramBracket),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_word cuts = riemann_settle(&riemann, placed, found_count, &walk, signs, settled);
    const embed_i64 spent = now_ms() - begun;
    platform_file_text_put("  the sign of (-1)^n Z(g_n) by Riemann-Siegel:\n", out);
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
            platform_file_char_put((signs[found[at].index] > 0) ? '+' : '-', out);
        }
        platform_file_text_put("\n", out);
    }
    platform_file_text_put("  Gram's law fails at n = ", out);
    embed_word bad_count = 0u;
    embed_i64 first_bad = -1;
    for (embed_word at = 0u; at < found_count; at += 1u)
    {
        if (signs[found[at].index] == -1)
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
        if (signs[found[at].index] == -1)
        {
            const GramBracket *const bracket = &settled[found[at].index];
            {
                mmgr_line_put(platform_file_line(out), "    g_");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)found[at].index);
                mmgr_line_put(platform_file_line(out), " in u [");
            }
            pair_print(&bracket->low, 10, out);
            platform_file_text_put(", ", out);
            pair_print(&bracket->high, 10, out);
            platform_file_text_put("]\n", out);
        }
    }
    embed_word short_count = 0u;
    {
        // The ends of the settled brackets and their indices last for this count alone: the temporary tier
        DecimalPair *const ends =
            (DecimalPair *)siegel_memory(platform_cell_taken((2u * found_count + 1u) * EMBED_SIZEOF(DecimalPair),
                                                             platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_word *const indices =
            (embed_word *)siegel_memory(platform_cell_taken((2u * found_count + 1u) * EMBED_SIZEOF(embed_word),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word at = 0u; at < found_count; at += 1u)
        {
            ends[2u * at] = settled[found[at].index].low;
            ends[(2u * at) + 1u] = settled[found[at].index].high;
        }
        riemann_points(&riemann, ends, 2u * found_count, indices);
        RiemannVerdict verdict;
        for (embed_word at = 0u; at < (2u * found_count); at += 1u)
        {
            riemann_verdict_read(&riemann, indices[at], &verdict);
            short_count += verdict.reach == 1;
        }
        platform_cell_released(indices, platform_place_g_program_owner);
        platform_cell_released(ends, platform_place_g_program_owner);
    }
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)riemann.asked, 1u);
        mmgr_line_put(platform_file_line(out), " values of Z asked, ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)cuts, 1u);
        mmgr_line_put(platform_file_line(out), " further cuts, the deepest at ");
        mmgr_line_decimal_signed(platform_file_line(out), (int)riemann.deepest);
        mmgr_line_put(platform_file_line(out), " places, the main sum at max ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)riemann.widest);
        mmgr_line_put(platform_file_line(out), " terms\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "  at ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)short_count, 1u);
        mmgr_line_put(platform_file_line(out), " of the ");
        mmgr_line_decimal(platform_file_line(out), (unsigned long long)(2u * found_count), 1u);
        mmgr_line_put(platform_file_line(out), " settled ends Z reads past the last term c_5 u^-11\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "  the walk, the placing and the signs in ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)spent);
        mmgr_line_put(platform_file_line(out), " ms\n");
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

    platform_file_text_put(
        "  Z by Riemann-Siegel less Re e^(i theta) zeta by Euler-Maclaurin, in units of the last place\n", out);
    {
        mmgr_line_put(platform_file_line(out), "  ");
        mmgr_line_put_columns(platform_file_line(out), "u", 6u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "t", 8u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put_columns(platform_file_line(out), "with R, at 2, 4 and 8 places", 30u);
        mmgr_line_put(platform_file_line(out), " ");
        mmgr_line_put(platform_file_line(out), "R left out, at 2, 4 and 8");
        mmgr_line_put(platform_file_line(out), "\n");
    }
    static const embed_i32 GAP_PLACES[3] = {2, 4, 8};
    int narrower = 1;
    for (unsigned at = 0u; at < 6u; at += 1u)
    {
        DecimalPair u;
        pair_small(POINTS[at], 1, &u);
        u.places = 1;
        z_set(&u.numerator, POINTS[at]);
        OriorExactInteger with_r[3];
        OriorExactInteger without[3];
        for (unsigned which = 0u; which < 3u; which += 1u)
        {
            OriorExactInteger em;
            euler_maclaurin(&u, GAP_PLACES[which], &em);
            gap_at(&u, GAP_PLACES[which], 1, &em, &with_r[which]);
            gap_at(&u, GAP_PLACES[which], 0, &em, &without[which]);
        }
        OriorExactInteger first_size;
        OriorExactInteger second_size;
        z_abs(&with_r[1], &first_size);
        z_abs(&without[1], &second_size);
        narrower = narrower && (z_cmp(&first_size, &second_size) < 0);
        char u_text[64];
        pair_text(&u, 1, u_text, EMBED_SIZEOF(u_text));
        DecimalPair t;
        time_of(&u, 2, &t);
        char t_text[64];
        pair_text(&t, 2, t_text, EMBED_SIZEOF(t_text));
        char with_text[256];
        char without_text[256];
        list_text(with_r, 3u, with_text, EMBED_SIZEOF(with_text));
        list_text(without, 3u, without_text, EMBED_SIZEOF(without_text));
        {
            mmgr_line_put(platform_file_line(out), "  ");
            mmgr_line_put_columns(platform_file_line(out), u_text, 6u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put_columns(platform_file_line(out), t_text, 8u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put_columns(platform_file_line(out), with_text, 30u);
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_put(platform_file_line(out), without_text);
            mmgr_line_put(platform_file_line(out), "\n");
        }
    }
    {
        mmgr_line_put(platform_file_line(out),
                      "  at 4 places the gap with R is narrower than without it at every u displayed: ");
        mmgr_line_put(platform_file_line(out), truth(narrower));
        mmgr_line_put(platform_file_line(out), "\n\n");
    }
    platform_file_flush(out);

    Riemann null;
    riemann_begun(&null, 0);
    int *const null_signs = (int *)siegel_memory(platform_cell_cleared(
        (embed_word)last_index + 1u, EMBED_SIZEOF(int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    GramBracket *const null_settled =
        (GramBracket *)siegel_memory(platform_cell_cleared((embed_word)last_index + 1u, EMBED_SIZEOF(GramBracket),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    (void)riemann_settle(&null, placed, found_count, &walk, null_signs, null_settled);
    platform_file_text_put("  drawn null, R left out: the sign of (-1)^n Z(g_n) differs at n = ", out);
    embed_word flipped = 0u;
    for (embed_word at = 0u; at < found_count; at += 1u)
    {
        const embed_i64 n = found[at].index;
        if (null_signs[n] != signs[n])
        {
            {
                mmgr_line_put(platform_file_line(out), (flipped > 0u) ? ", " : "");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)n);
            }
            flipped += 1u;
        }
    }
    platform_file_text_put((flipped == 0u) ? "none\n" : "\n", out);
    platform_file_flush(out);

    begun = now_ms();
    platform_file_text_put(
        "\n  every C_n by Gabcke's generator, each an exact sum of rationals times powers of pi and sqrt(2 -+ sqrt "
        "2) / 2\n",
        out);
    // The checks read the d rows through d_8 and lambda through lambda_4, which d_16 asks for. The curve holds them
    // for this check alone: the temporary tier
    ZetaCurve tables;
    rs_curve_begin(&tables, 24, 16, 1, PLATFORM_TIER_TEMPORARY);
    int mathworld = 1;
    for (embed_i64 n = 0; n < 6; n += 1)
    {
        const ZetaRow *const row = rs_d_row(&tables, n);
        int matched = (int)row->count == ZETA_MATHWORLD_COUNTS[n];
        for (embed_word k = 0u; k < row->count; k += 1u)
        {
            // k is at most 3n / 4, and fits a machine integer.
            const embed_i64 m = (3 * n) - (4 * (embed_i64)k);
            OriorExactInteger num;
            z_mul_small(&row->values[k], ((m % 2) == 0) ? 1 : -1, &num);
            OriorExactInteger den;
            z_two_to((2 * n) + m, &den);
            OriorExactInteger part;
            z_set(&part, 1);
            for (embed_i64 at = 2; at <= m; at += 1)
            {
                z_mul_small(&part, at, &part);
            }
            z_mul(&den, &part, &den);
            ZetaRational mine;
            rational_make(&num, &den, &mine);
            int seen = 0;
            for (int at = 0; at < ZETA_MATHWORLD_COUNTS[n]; at += 1)
            {
                const ZetaMathWorldTerm *const term = &ZETA_MATHWORLD_TERMS[n][at];
                if ((term->derivative == m) && (term->pi_half == (n - (embed_i64)k)))
                {
                    ZetaRational theirs;
                    rational_small(term->numerator, term->denominator, &theirs);
                    seen = rational_cmp(&mine, &theirs) == 0;
                }
            }
            matched = matched && seen;
        }
        mathworld = mathworld && matched;
    }
    const ZetaRow *const row_eight = rs_d_row(&tables, 8);
    int table_two = row_eight->count == 7u;
    for (embed_word k = 0u; table_two && (k < 7u); k += 1u)
    {
        OriorExactInteger printed;
        z_set(&printed, TABLE_II_ROW_8[k]);
        table_two = orior_exact_equal(&row_eight->values[k], &printed);
    }
    {
        mmgr_line_put(platform_file_line(out), "  C_0 to C_5 against MathWorld's c_0 to c_5, rational for rational: ");
        mmgr_line_put(platform_file_line(out), truth(mathworld));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    OriorExactInteger lambdas[5];
    for (embed_i64 l = 0; l < 5; l += 1)
    {
        rs_lambda(&tables, l, &lambdas[l]);
    }
    rs_curve_free(&tables);
    char lambda_text[512];
    list_text(lambdas, 5u, lambda_text, EMBED_SIZEOF(lambda_text));
    {
        mmgr_line_put(platform_file_line(out), "  d_k^(8) against Gabcke's Table II: ");
        mmgr_line_put(platform_file_line(out), truth(table_two));
        mmgr_line_put(platform_file_line(out), ", and lambda_0 to lambda_4 = ");
        mmgr_line_put(platform_file_line(out), lambda_text);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    OriorExactInteger apart[11];
    int table_four = 1;
    OriorExactInteger one;
    z_set(&one, 1);
    OriorExactInteger spread;
    z_set(&spread, TABLE_SPREAD);
    for (embed_i64 n = 0; n < 11; n += 1)
    {
        embed_i32 places = 50;
        OriorExactInteger read;
        rs_c_verdict(n, &one, 0, &places, &read);
        const char *const printed = TABLE_IV_AT_ONE[n];
        const int negative = printed[0] == '-';
        const char *const digits = printed + (negative ? 3 : 2);
        OriorExactInteger value;
        zeta_require(orior_exact_from_decimal(
                         digits,
                         EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = digits, .cap = PLATFORM_TEXT_TO_TERMINATOR), 0u,
                         &value),
                     "decimal");
        if (negative)
        {
            value.sign = -value.sign;
        }
        z_sub(&read, &value, &apart[n]);
        OriorExactInteger size;
        z_abs(&apart[n], &size);
        table_four = table_four && (z_cmp(&size, &spread) <= 0);
    }
    char apart_text[512];
    list_text(apart, 11u, apart_text, EMBED_SIZEOF(apart_text));
    {
        mmgr_line_put(platform_file_line(out),
                      "  C_0(1) to C_10(1) less Gabcke's Table IV, in units of the 50th place: ");
        mmgr_line_put(platform_file_line(out), apart_text);
        mmgr_line_put(platform_file_line(out), ", within ");
        mmgr_line_decimal_signed(platform_file_line(out), TABLE_SPREAD);
        mmgr_line_put(platform_file_line(out), ": ");
        mmgr_line_put(platform_file_line(out), truth(table_four));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "  the zeros of C_n on (0, 1), z = 1 - 2p, each halved to 2^-");
        mmgr_line_decimal_signed(platform_file_line(out), ZERO_BITS);
        mmgr_line_put(platform_file_line(out), ", and the p in a cell where C_n vanishes\n");
    }
    platform_file_flush(out);
    embed_i64 counts[TOP_C + 1];
    OriorExactInteger full;
    z_two_to(ZERO_BITS, &full);
    for (embed_i64 n = 0; n <= TOP_C; n += 1)
    {
        OriorExactInteger zeros[64];
        embed_i64 parts = 0;
        const embed_word count = curve_zeros(n, ZERO_BITS, zeros, &parts);
        // The count is at most 64.
        counts[n] = (embed_i64)count;
        {
            mmgr_line_put(platform_file_line(out), "    C_");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)n);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(platform_file_line(out), linea_piece, 3u);
            }
            mmgr_line_put(platform_file_line(out), " ");
            mmgr_line_decimal(platform_file_line(out), (unsigned long long)count, 1u);
            mmgr_line_put(platform_file_line(out), "  parts 2^");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)parts);
            mmgr_line_put(platform_file_line(out), "  ");
        }
        for (embed_word at = 0u; at < count; at += 1u)
        {
            char z_text_buffer[256];
            char p_low[256];
            char p_high[256];
            dyadic(&zeros[at], ZERO_BITS, 30, z_text_buffer, EMBED_SIZEOF(z_text_buffer));
            OriorExactInteger value;
            z_sub(&full, &zeros[at], &value);
            z_sub(&value, &one, &value);
            dyadic(&value, ZERO_BITS + 1, 12, p_low, EMBED_SIZEOF(p_low));
            z_add(&full, &zeros[at], &value);
            dyadic(&value, ZERO_BITS + 1, 12, p_high, EMBED_SIZEOF(p_high));
            {
                mmgr_line_put(platform_file_line(out), (at > 0u) ? "  " : "");
                mmgr_line_put(platform_file_line(out), "z ");
                mmgr_line_put(platform_file_line(out), z_text_buffer);
                mmgr_line_put(platform_file_line(out), " p ");
                mmgr_line_put(platform_file_line(out), p_low);
                mmgr_line_put(platform_file_line(out), ", ");
                mmgr_line_put(platform_file_line(out), p_high);
            }
        }
        platform_file_text_put("\n", out);
        platform_file_flush(out);
    }
    {
        mmgr_line_put(platform_file_line(out), "  sign changes on [63/64, 1] at 2^14 and 2^15 parts, C_0 to C_");
        mmgr_line_decimal_signed(platform_file_line(out), TOP_C);
        mmgr_line_put(platform_file_line(out), ": [");
    }
    for (embed_i64 n = 0; n <= TOP_C; n += 1)
    {
        embed_i64 edge[2];
        curve_edge(n, edge);
        {
            mmgr_line_put(platform_file_line(out), (n > 0) ? ", " : "");
            mmgr_line_put(platform_file_line(out), "[");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)edge[0]);
            mmgr_line_put(platform_file_line(out), ", ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)edge[1]);
            mmgr_line_put(platform_file_line(out), "]");
        }
    }
    platform_file_text_put("]\n", out);
    platform_file_text_put(
        "  the seam of Z_RS at x = nu + 1 against -2 (-1)^nu sum over even k from 6 to 16 of C_k(1) u^-(2k+1), at 20 "
        "places:\n",
        out);
    for (embed_i64 nu = 1; nu <= 8; nu += 1)
    {
        OriorExactInteger jump;
        OriorExactInteger predicted;
        seam_against_c(nu, &jump, &predicted);
        OriorExactInteger ratio = jump;
        zeta_require(orior_exact_scale_by_ten(&ratio, 8u), "scale");
        z_floor_div(&ratio, &predicted, &ratio);
        DecimalPair ratio_pair;
        pair_make(&ratio, 8, &ratio_pair);
        {
            mmgr_line_put(platform_file_line(out), "    x = ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(nu + 1));
            mmgr_line_put(platform_file_line(out), "  seam ");
        }
        z_print(&jump, out);
        platform_file_text_put("  from the C_k ", out);
        z_print(&predicted, out);
        platform_file_text_put("  ratio ", out);
        pair_print(&ratio_pair, 8, out);
        platform_file_text_put("\n", out);
        platform_file_flush(out);
    }
    const int gabcke = (counts[4] == 1) && (counts[8] == 1) && (counts[10] == 1);
    {
        mmgr_line_put(platform_file_line(out),
                      "  one simple zero each in C_4, C_8 and C_10 on 0 < z < 1, as Gabcke reports (p. 59): ");
        mmgr_line_put(platform_file_line(out), truth(gabcke));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out), "  every C_n in ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)(now_ms() - begun));
        mmgr_line_put(platform_file_line(out), " ms\n");
    }
    platform_file_flush(out);
    platform_cell_released(null_settled, platform_place_g_program_owner);
    platform_cell_released(null_signs, platform_place_g_program_owner);
    platform_cell_released(settled, platform_place_g_program_owner);
    platform_cell_released(signs, platform_place_g_program_owner);
    platform_cell_released(placed, platform_place_g_program_owner);
    riemann_ended(&null);
    riemann_ended(&riemann);
    gram_search_ended(&walk);
    platform_cell_released(found, platform_place_g_program_owner);
    return (consecutive && every && first && narrower && mathworld && table_two && table_four && gabcke) ? 0 : 1;
}

/* ---------------------------------------------------------------- shared by the modes */

/**
 * @brief The quotient of a product and a divisor, rounded toward minus infinity.
 *
 * @param[in]  left    First factor [BORROWS].
 * @param[in]  right   Second factor [BORROWS].
 * @param[in]  divisor The divisor [BORROWS].
 * @param[out] result  The quotient [BORROWS].
 */
void times_over(const OriorExactInteger *left, const OriorExactInteger *right, const OriorExactInteger *divisor,
                OriorExactInteger *result)
{
    OriorExactInteger product;
    z_mul(left, right, &product);
    z_floor_div(&product, divisor, result);
}

/**
 * @brief An integer over 2^bits, rounded toward minus infinity, as >> of Python.
 *
 * @param[in]  value  The integer [BORROWS].
 * @param[in]  bits   The shift.
 * @param[out] result The quotient [BORROWS].
 */
void floor_bits(const OriorExactInteger *value, embed_i64 bits, OriorExactInteger *result)
{
    OriorExactInteger power;
    z_two_to(bits, &power);
    z_floor_div(value, &power, result);
}

/**
 * @brief The sign (-1)^(nu-1).
 *
 * @param[in] nu The cell.
 * @return       1 or -1.
 */
int cell_sign_of(embed_i64 nu)
{
    return ((((nu - 1) % 2) + 2) % 2 == 0) ? 1 : -1;
}

/**
 * @brief v at the places, its sign written apart, as the floor of |v| / 10^places.
 *
 * @param[in]  value    The value [BORROWS].
 * @param[in]  places   The places.
 * @param[out] text     The buffer [BORROWS].
 * @param[in]  capacity Bytes of the buffer.
 */
void signed_text(const OriorExactInteger *value, embed_i32 places, char *text, embed_word capacity)
{
    DecimalPair pair;
    z_abs(value, &pair.numerator);
    pair.places = places;
    text[0] = '-';
    const embed_word skip = (value->sign < 0) ? 1u : 0u;
    pair_text(&pair, places, text + skip, capacity - skip);
}

/**
 * @brief What the trapezoid counts too much of |f| on one part where f goes from x to y and the sign changes.
 *
 * @param[in]  x      The value at the left end [BORROWS].
 * @param[in]  y      The value at the right end [BORROWS].
 * @param[out] result 2 |x y| / (|x| + |y|), or zero where the sign holds [BORROWS].
 * @note It counts twice over as the sides grow.
 */
void corner(const OriorExactInteger *x, const OriorExactInteger *y, OriorExactInteger *result)
{
    if ((x->sign > 0) == (y->sign > 0))
    {
        orior_exact_zero(result);
        return;
    }
    OriorExactInteger left;
    OriorExactInteger right;
    z_abs(x, &left);
    z_abs(y, &right);
    OriorExactInteger total;
    z_add(&left, &right, &total);
    if (total.sign == 0)
    {
        z_set(&total, 1);
    }
    z_mul(&left, &right, &left);
    z_mul_small(&left, 2, &left);
    z_floor_div(&left, &total, result);
}

/**
 * @brief One correction curve at a point: C_k(num / den) inv_root unit^k / (scale X^k), floored.
 *
 * @param[in]  k        The index of the curve.
 * @param[in]  num      The numerator of z [BORROWS].
 * @param[in]  den      The denominator of z [BORROWS].
 * @param[in]  digits   The places of the curve.
 * @param[in]  inv_root x^(-1/2) at the scale [BORROWS].
 * @param[in]  unit     The unit of x [BORROWS].
 * @param[in]  big_x    x times the unit [BORROWS].
 * @param[in]  scale    The scale [BORROWS].
 * @param[in]  sign     The sign that the term takes before the floor.
 * @param[out] result   The term [BORROWS].
 */
void curve_term(embed_i64 k, const OriorExactInteger *num, const OriorExactInteger *den, embed_i32 digits,
                const OriorExactInteger *inv_root, const OriorExactInteger *unit, const OriorExactInteger *big_x,
                const OriorExactInteger *scale, int sign, OriorExactInteger *result)
{
    OriorExactInteger value;
    rs_c_at(k, num, den, digits, &value);
    z_mul_small(&value, sign, &value);
    z_mul(&value, inv_root, &value);
    OriorExactInteger under = *scale;
    for (embed_i64 at = 0; at < k; at += 1)
    {
        z_mul(&value, unit, &value);
        z_mul(&under, big_x, &under);
    }
    z_floor_div(&value, &under, result);
}

/**
 * @brief x^(-1/2) at the scale, as isqrt(scale^2 unit / X).
 *
 * @param[in]  scale  The scale [BORROWS].
 * @param[in]  unit   The unit of x [BORROWS].
 * @param[in]  big_x  x times the unit [BORROWS].
 * @param[out] result The value [BORROWS].
 */
void inverse_root(const OriorExactInteger *scale, const OriorExactInteger *unit, const OriorExactInteger *big_x,
                  OriorExactInteger *result)
{
    OriorExactInteger square;
    z_mul(scale, scale, &square);
    z_mul(&square, unit, &square);
    z_floor_div(&square, big_x, &square);
    z_isqrt(&square, result);
}

/**
 * @brief The point x = nu + p as X and its unit.
 *
 * @param[in]  nu    The cell.
 * @param[in]  p     The delta [BORROWS].
 * @param[out] unit  10^q [BORROWS].
 * @param[out] big_x nu 10^q + P [BORROWS].
 */
void point_of(embed_i64 nu, const DecimalPair *p, OriorExactInteger *unit, OriorExactInteger *big_x)
{
    z_ten_to(p->places, unit);
    z_mul_small(unit, nu, big_x);
    z_add(big_x, &p->numerator, big_x);
}

/**
 * @brief The prime factors of n and their exponents, by trial division, in ascending order.
 *
 * @param[in]  n      The number.
 * @param[out] primes The primes [BORROWS]. At most 64.
 * @param[out] powers Their exponents [BORROWS].
 * @return            How many primes.
 */
embed_word factored(embed_i64 n, embed_i64 primes[64], embed_i64 powers[64])
{
    embed_word count = 0u;
    for (embed_i64 d = 2; (d * d) <= n; d += 1)
    {
        if ((n % d) != 0)
        {
            continue;
        }
        primes[count] = d;
        powers[count] = 0;
        while ((n % d) == 0)
        {
            powers[count] += 1;
            n /= d;
        }
        count += 1u;
    }
    if (n > 1)
    {
        primes[count] = n;
        powers[count] = 1;
        count += 1u;
    }
    return count;
}

/**
 * @brief Whether n is a prime.
 *
 * @param[in] n The number.
 * @return      1 where it is.
 */
int is_prime(embed_i64 n)
{
    embed_i64 primes[64];
    embed_i64 powers[64];
    return (n > 1) && (factored(n, primes, powers) == 1u) && (powers[0] == 1);
}

/**
 * @brief The product of two complex numbers kept as pairs at the scale.
 *
 * @param[in]  left   First factor [BORROWS].
 * @param[in]  right  Second factor [BORROWS].
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The product [BORROWS]. It may be either factor.
 */
void turned(const OriorExactInteger left[2], const OriorExactInteger right[2], const OriorExactInteger *scale,
            OriorExactInteger result[2])
{
    OriorExactInteger first;
    OriorExactInteger second;
    OriorExactInteger re;
    OriorExactInteger im;
    z_mul(&left[0], &right[0], &first);
    z_mul(&left[1], &right[1], &second);
    z_sub(&first, &second, &re);
    z_floor_div(&re, scale, &re);
    z_mul(&left[0], &right[1], &first);
    z_mul(&left[1], &right[0], &second);
    z_add(&first, &second, &im);
    z_floor_div(&im, scale, &im);
    result[0] = re;
    result[1] = im;
}

/**
 * @brief theta at x = nu + j / 2^depth, t = 2pi x^2, at the work.
 *
 * @param[in]  nu     The cell.
 * @param[in]  j      The numerator.
 * @param[in]  depth  The bits of the denominator.
 * @param[in]  work   The places.
 * @param[out] result theta [BORROWS].
 */
void theta_x(embed_i64 nu, const OriorExactInteger *j, embed_i64 depth, embed_i32 work, OriorExactInteger *result)
{
    DecimalPair p;
    OriorExactInteger five;
    z_set(&five, 1);
    for (embed_i64 at = 0; at < depth; at += 1)
    {
        z_mul_small(&five, 5, &five);
    }
    z_mul(j, &five, &p.numerator);
    // The depth of a bisection is small, and fits the places.
    p.places = (embed_i32)depth;
    DecimalPair t;
    rs_time_at(nu, &p, work, &t);
    (void)rs_theta_at(&t, work, result);
}

/**
 * @brief The dyadic point j / 2^depth as a normalized decimal pair, as zz.pair(j 5^depth, depth).
 *
 * @param[in]  j     The numerator.
 * @param[in]  depth The bits of the denominator.
 * @param[out] p     The pair [BORROWS].
 */
void dyadic_pair(embed_i64 j, embed_i32 depth, DecimalPair *p)
{
    OriorExactInteger value;
    z_set(&value, j);
    for (embed_i32 at = 0; at < depth; at += 1)
    {
        z_mul_small(&value, 5, &value);
    }
    pair_make(&value, depth, p);
}

/**
 * @brief What the second route of theta leaves out, whole units at the work.
 *
 * @param[in]  t      The point [BORROWS].
 * @param[in]  n_sum  The cut N of theta.
 * @param[in]  work   The places.
 * @param[out] result The bound [BORROWS].
 * @note The series of Stirling at w = 1/4 + it/2 + 2N with 2N terms stops short. With K = 2N, the shortfall is at
 *       most |B_(2K+2)| / ((2K+2)(2K+1) |w|^(2K+1)) sec^(2K+2)(arg w / 2). The bound arg w < pi/2 makes the power of
 *       the secant at most 2^(K+1), and |w| >= t / 2. Its roundings add 20K + 100.
 */
void theta_floor(const DecimalPair *t, embed_i64 n_sum, embed_i32 work, OriorExactInteger *result)
{
    const embed_i64 k = 2 * n_sum;
    ZetaRational bernoulli;
    zeta_bernoulli(k + 1, &bernoulli);
    OriorExactInteger top;
    z_abs(&bernoulli.top, &top);
    OriorExactInteger factor;
    z_set(&factor, 1);
    for (embed_i64 at = 2; at <= ((2 * k) + 2); at += 1)
    {
        z_mul_small(&factor, at, &factor);
    }
    z_mul(&top, &factor, &top);
    z_two_to(k + 1, &factor);
    z_mul(&top, &factor, &top);
    z_ten_to(t->places, &factor);
    z_mul_small(&factor, 2, &factor);
    OriorExactInteger power;
    z_set(&power, 1);
    OriorExactInteger bottom_power;
    z_set(&bottom_power, 1);
    for (embed_i64 at = 0; at < ((2 * k) + 1); at += 1)
    {
        z_mul(&power, &factor, &power);
        z_mul(&bottom_power, &t->numerator, &bottom_power);
    }
    z_mul(&top, &power, &top);
    zeta_require(orior_exact_scale_by_ten(&top, (embed_u32)work), "scale");
    OriorExactInteger bottom;
    z_mul_small(&bernoulli.under, ((2 * k) + 2) * ((2 * k) + 1), &bottom);
    z_mul(&bottom, &bottom_power, &bottom);
    z_neg(&top, &top);
    z_floor_div(&top, &bottom, result);
    z_neg(result, result);
    OriorExactInteger extra;
    z_set(&extra, (20 * k) + 100);
    z_add(result, &extra, result);
}

/**
 * @brief A rational raised to a whole number of units at the scale.
 *
 * @param[in]  value  The rational [BORROWS].
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The ceiling [BORROWS].
 */
void ceiling(const ZetaRational *value, const OriorExactInteger *scale, OriorExactInteger *result)
{
    OriorExactInteger top;
    z_mul(&value->top, scale, &top);
    z_neg(&top, &top);
    z_floor_div(&top, &value->under, result);
    z_neg(result, result);
}

/* ---------------------------------------------------------------- the omitted curves */

/**
 * @brief a over [nu, nu + 1] from the omitted curves alone, by the trapezoid on 2^m parts with each corner fixed.
 *
 * @param[in]  nu     The cell.
 * @param[in]  cut    The last curve that R keeps.
 * @param[in]  terms  How many curves past it.
 * @param[in]  m      The bits of the parts.
 * @param[in]  digits The places.
 * @param[out] result The side, times 2^(m+1), at 10^(digits + ZETA_GUARD) [BORROWS].
 * @note These are the terms that R through C_cut leaves out, C_k(1 - 2p) x^(-k - 1/2) for k = cut + 1 to
 *       cut + terms. The code reads only ratios between cells.
 */
static void omitted_side(embed_i64 nu, embed_i64 cut, embed_i64 terms, embed_i64 m, embed_i32 digits,
                         OriorExactInteger *result)
{
    const embed_i64 steps = (embed_i64)1 << m;
    OriorExactInteger scale;
    z_ten_to(digits + ZETA_GUARD, &scale);
    OriorExactInteger unit;
    z_set(&unit, steps);
    OriorExactInteger *const f = (OriorExactInteger *)siegel_memory(platform_cell_taken(
        ((embed_word)steps + 1u) * EMBED_SIZEOF(*f), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    orior_exact_zero(result);
    for (embed_i64 j = 0; j <= steps; j += 1)
    {
        OriorExactInteger big_x;
        z_set(&big_x, (nu * steps) + j);
        OriorExactInteger inv_root;
        inverse_root(&scale, &unit, &big_x, &inv_root);
        OriorExactInteger num;
        z_set(&num, steps - (2 * j));
        orior_exact_zero(&f[j]);
        for (embed_i64 k = cut + 1; k < (cut + 1 + terms); k += 1)
        {
            OriorExactInteger term;
            curve_term(k, &num, &unit, digits, &inv_root, &unit, &big_x, &scale, 1, &term);
            z_add(&f[j], &term, &f[j]);
        }
        OriorExactInteger size;
        z_abs(&f[j], &size);
        z_mul_small(&size, ((j == 0) || (j == steps)) ? 1 : 2, &size);
        z_add(result, &size, result);
    }
    for (embed_i64 j = 0; j < steps; j += 1)
    {
        OriorExactInteger fixed;
        corner(&f[j], &f[j + 1], &fixed);
        z_sub(result, &fixed, result);
    }
    platform_cell_released(f, platform_place_g_program_owner);
}

/** @brief The omitted curves over one cell as one power series in z = 1 - 2p, and its antiderivative. */
typedef struct
{
    embed_i64 nu;            /**< The cell. */
    OriorExactInteger scale; /**< The scale of the work. */
    ZetaRow series;          /**< The coefficients in z. */
    ZetaRow lifted;          /**< The coefficients of the antiderivative, over n + 1. */
} Omitted;

/**
 * @brief The series of the omitted curves over the cell, at count terms and the work.
 *
 * @param[out] omitted The series [BORROWS].
 * @param[in]  nu      The cell.
 * @param[in]  cut     The last curve that R keeps.
 * @param[in]  terms   How many curves past it.
 * @param[in]  count   How many coefficients.
 * @param[in]  work    The places.
 * @note x = nu + p = X - z / 2, with X = nu + 1/2. Then
 *       C_k(z) x^(-k - 1/2) = X^(-1/2) (2 / (2 nu + 1))^k C_k(z) (1 - z / (2X))^(-k - 1/2). Each factor but X^(-1/2) is
 *       a series with rational coefficients times the own coefficients of the curve.
 * @note The weight (1 - z / (2X))^(-k - 1/2) has at z^j the product over i < j of (2k + 1 + 2i), over
 *       j! 2^j (2 nu + 1)^j.
 */
static void omitted_begin(Omitted *omitted, embed_i64 nu, embed_i64 cut, embed_i64 terms, embed_i64 count,
                          embed_i32 work)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = omitted, .bytes = EMBED_SIZEOF(*omitted), .val = 0);
    omitted->nu = nu;
    z_ten_to(work, &omitted->scale);
    const OriorExactInteger *const scale = &omitted->scale;
    OriorExactInteger *const series = (OriorExactInteger *)siegel_memory(platform_cell_cleared(
        (embed_word)count, EMBED_SIZEOF(*series), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger *const weight = (OriorExactInteger *)siegel_memory(platform_cell_cleared(
        (embed_word)count, EMBED_SIZEOF(*weight), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    // The curve holds C_(cut + 1) through C_(cut + terms) to the count. It and each row of coefficients last for this
    // call alone: the temporary tier
    ZetaCurve curve;
    rs_curve_begin(&curve, work, cut + terms, count, PLATFORM_TIER_TEMPORARY);
    for (embed_i64 k = cut + 1; k < (cut + 1 + terms); k += 1)
    {
        ZetaRow gamma;
        rs_curve_gamma(&curve, k, count, &gamma, PLATFORM_TIER_TEMPORARY);
        const ZetaRow *const g = &gamma;
        OriorExactInteger num;
        OriorExactInteger den;
        z_set(&num, 1);
        z_set(&den, 1);
        for (embed_i64 j = 0; j < count; j += 1)
        {
            times_over(scale, &num, &den, &weight[j]);
            z_mul_small(&num, (2 * k) + 1 + (2 * j), &num);
            z_mul_small(&den, (j + 1) * 2 * ((2 * nu) + 1), &den);
        }
        OriorExactInteger power;
        z_two_to(k, &power);
        OriorExactInteger under;
        z_set(&under, 1);
        for (embed_i64 at = 0; at < k; at += 1)
        {
            z_mul_small(&under, (2 * nu) + 1, &under);
        }
        z_mul(&under, scale, &under);
        for (embed_i64 n = 0; n < count; n += 1)
        {
            OriorExactInteger total;
            orior_exact_zero(&total);
            for (embed_i64 i = 0; i <= n; i += 1)
            {
                OriorExactInteger product;
                z_mul(&g->values[i], &weight[n - i], &product);
                z_add(&total, &product, &total);
            }
            z_mul(&total, &power, &total);
            z_floor_div(&total, &under, &total);
            z_add(&series[n], &total, &series[n]);
        }
        row_free(&gamma);
    }
    rs_curve_free(&curve);
    // The two rows last past this call until omitted_free. No call below the caller holds that life: the persistent
    // tier. The count is small and fits an embed_word.
    row_taken(&omitted->series, (embed_word)count, PLATFORM_TIER_PERSISTENT);
    row_taken(&omitted->lifted, (embed_word)count, PLATFORM_TIER_PERSISTENT);
    for (embed_i64 n = 0; n < count; n += 1)
    {
        row_push(&omitted->series, &series[n]);
        OriorExactInteger lifted;
        OriorExactInteger under;
        z_set(&under, n + 1);
        z_floor_div(&series[n], &under, &lifted);
        row_push(&omitted->lifted, &lifted);
    }
    platform_cell_released(series, platform_place_g_program_owner);
    platform_cell_released(weight, platform_place_g_program_owner);
}

/**
 * @brief Frees the series of the omitted curves.
 *
 * @param[in,out] omitted The series [BORROWS].
 */
static void omitted_free(Omitted *omitted)
{
    row_free(&omitted->series);
    row_free(&omitted->lifted);
}

/**
 * @brief A row at a / 2^bits by the rule of Horner, each step floored.
 *
 * @param[in]  row    The coefficients [BORROWS].
 * @param[in]  a      The numerator [BORROWS].
 * @param[in]  bits   The bits of the denominator.
 * @param[out] result The value [BORROWS].
 */
static void horner(const ZetaRow *row, const OriorExactInteger *a, embed_i64 bits, OriorExactInteger *result)
{
    OriorExactInteger power;
    z_two_to(bits, &power);
    orior_exact_zero(result);
    for (embed_word at = row->count; at > 0u; at -= 1u)
    {
        z_mul(result, a, result);
        z_floor_div(result, &power, result);
        z_add(result, &row->values[at - 1u], result);
    }
}

/**
 * @brief Whether the series reads above zero at z = a / 2^bits.
 *
 * @param[in] omitted The series [BORROWS].
 * @param[in] a       The numerator [BORROWS].
 * @param[in] bits    The bits of the denominator.
 * @return            1 where it does.
 */
static int omitted_above(const Omitted *omitted, const OriorExactInteger *a, embed_i64 bits)
{
    OriorExactInteger value;
    horner(&omitted->series, a, bits, &value);
    return value.sign > 0;
}

/**
 * @brief The antiderivative of the series at z = a / 2^bits.
 *
 * @param[in]  omitted The series [BORROWS].
 * @param[in]  a       The numerator [BORROWS].
 * @param[in]  bits    The bits of the denominator.
 * @param[out] result  The value [BORROWS].
 */
static void omitted_antiderivative(const Omitted *omitted, const OriorExactInteger *a, embed_i64 bits,
                                   OriorExactInteger *result)
{
    OriorExactInteger value;
    horner(&omitted->lifted, a, bits, &value);
    z_mul(&value, a, &value);
    floor_bits(&value, bits, result);
}

/**
 * @brief The signs of the series at a / 2^depth for a from -2^depth to 2^depth.
 *
 * @param[in]  omitted The series [BORROWS].
 * @param[in]  depth   The bits.
 * @param[out] row     The signs [BORROWS]. 2^(depth+1) + 1 of them.
 */
static void omitted_row(const Omitted *omitted, embed_i64 depth, int *row)
{
    const embed_i64 reach = (embed_i64)1 << depth;
    for (embed_i64 a = -reach; a <= reach; a += 1)
    {
        OriorExactInteger value;
        z_set(&value, a);
        row[a + reach] = omitted_above(omitted, &value, depth);
    }
}

/**
 * @brief The sign changes of the series on [-1, 1], each halved to 2^-bits.
 *
 * @param[in]  omitted The series [BORROWS].
 * @param[in]  bits    The bits of each zero.
 * @param[out] found   The zeros, each a over 2^bits [BORROWS]. At most 64.
 * @return             How many.
 * @note The changes come at 2^(m+1) and 2^(m+2) parts. The count m grows from 6 until the two counts agree.
 */
static embed_word omitted_zeros(const Omitted *omitted, embed_i64 bits, OriorExactInteger *found)
{
    embed_i64 m = 6;
    int *row = (int *)siegel_memory(platform_cell_taken((((embed_word)2 << m) + 1u) * EMBED_SIZEOF(int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    int *finer = (int *)siegel_memory(platform_cell_taken((((embed_word)4 << m) + 1u) * EMBED_SIZEOF(int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    omitted_row(omitted, m, row);
    omitted_row(omitted, m + 1, finer);
    while (sign_changes(row, ((embed_word)2 << m) + 1u, EMBED_NULL) !=
           sign_changes(finer, ((embed_word)4 << m) + 1u, EMBED_NULL))
    {
        m += 1;
        platform_cell_released(row, platform_place_g_program_owner);
        row = finer;
        finer = (int *)siegel_memory(platform_cell_taken((((embed_word)4 << m) + 1u) * EMBED_SIZEOF(int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        omitted_row(omitted, m + 1, finer);
    }
    const embed_word length = ((embed_word)4 << m) + 1u;
    embed_i64 *const changes = (embed_i64 *)siegel_memory(
        platform_cell_taken(length * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_word count = sign_changes(finer, length, changes);
    if (count > 64u)
    {
        zeta_stop("more than 64 zeros of the omitted curves");
    }
    for (embed_word at = 0u; at < count; at += 1u)
    {
        OriorExactInteger low;
        z_set(&low, changes[at] - ((embed_i64)2 << m));
        embed_i64 depth = m + 1;
        const int left = finer[changes[at]];
        while (depth < bits)
        {
            z_mul_small(&low, 2, &low);
            depth += 1;
            OriorExactInteger probe;
            OriorExactInteger one;
            z_set(&one, 1);
            z_add(&low, &one, &probe);
            if (omitted_above(omitted, &probe, depth) == left)
            {
                low = probe;
            }
        }
        found[at] = low;
    }
    platform_cell_released(changes, platform_place_g_program_owner);
    platform_cell_released(row, platform_place_g_program_owner);
    platform_cell_released(finer, platform_place_g_program_owner);
    return count;
}

/**
 * @brief a = X^(-1/2) / 2 times the sum over the pieces between zeros of |G(right) - G(left)|, at the work scale.
 *
 * @param[in]  omitted The series [BORROWS].
 * @param[in]  bits    The bits of each zero.
 * @param[out] result  The side [BORROWS].
 * @return             How many zeros.
 */
static embed_word omitted_area(const Omitted *omitted, embed_i64 bits, OriorExactInteger *result)
{
    OriorExactInteger ends[66];
    z_two_to(bits, &ends[0]);
    z_neg(&ends[0], &ends[0]);
    const embed_word count = omitted_zeros(omitted, bits, &ends[1]);
    z_two_to(bits, &ends[count + 1u]);
    OriorExactInteger total;
    orior_exact_zero(&total);
    for (embed_word at = 0u; at <= count; at += 1u)
    {
        OriorExactInteger left;
        OriorExactInteger right;
        omitted_antiderivative(omitted, &ends[at], bits, &left);
        omitted_antiderivative(omitted, &ends[at + 1u], bits, &right);
        z_sub(&right, &left, &right);
        z_abs(&right, &right);
        z_add(&total, &right, &total);
    }
    OriorExactInteger square;
    z_mul(&omitted->scale, &omitted->scale, &square);
    z_mul_small(&square, 2, &square);
    OriorExactInteger under;
    z_set(&under, (2 * omitted->nu) + 1);
    z_floor_div(&square, &under, &square);
    OriorExactInteger root;
    z_isqrt(&square, &root);
    z_mul(&total, &root, &total);
    z_mul_small(&omitted->scale, 2, &under);
    z_floor_div(&total, &under, result);
    return count;
}

/**
 * @brief The main of the omitted mode: a over cells first to last, in closed form, and its exponent between cells.
 *
 * @param[in] first  The first cell.
 * @param[in] last   The last cell.
 * @param[in] cut    The last curve that R keeps.
 * @param[in] terms  How many curves past it.
 * @param[in] digits The places.
 * @param[in] m      The bits of the parts of the second route.
 * @return           The exit code.
 * @note The series runs at count and 2 count terms. They must agree with the guard dropped, and disagreement doubles
 *       count. The code halves the zeros to the bits where a misplaced end moves a by less than the last place. The
 *       second route is the trapezoid on 2^m parts, with corners fixed.
 */
int omitted_main(embed_i64 first, embed_i64 last, embed_i64 cut, embed_i64 terms, embed_i32 digits, embed_i64 m)
{
    PlatformFile *const out = platform_file_output();
    const embed_i64 bits = 4 * (digits + ZETA_GUARD);
    OriorExactInteger *const sides = (OriorExactInteger *)siegel_memory(
        platform_cell_cleared((embed_word)(last - first) + 2u, EMBED_SIZEOF(OriorExactInteger),
                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        const embed_i64 begun = now_ms();
        embed_i64 count = 32;
        OriorExactInteger reads[2];
        embed_word found = 0u;
        for (;;)
        {
            for (int which = 0; which < 2; which += 1)
            {
                const embed_i64 terms_n = count << which;
                // The counts are small, and the sum fits the places.
                const embed_i32 work = digits + ZETA_GUARD + (embed_i32)terms_n + (embed_i32)(3 * (cut + terms));
                Omitted omitted;
                omitted_begin(&omitted, nu, cut, terms, terms_n, work);
                OriorExactInteger area;
                found = omitted_area(&omitted, bits, &area);
                omitted_free(&omitted);
                OriorExactInteger drop;
                z_ten_to(work - digits - ZETA_GUARD, &drop);
                z_floor_div(&area, &drop, &reads[which]);
            }
            OriorExactInteger one;
            OriorExactInteger two;
            rs_toward_zero(&reads[0], &one);
            rs_toward_zero(&reads[1], &two);
            if (orior_exact_equal(&one, &two))
            {
                break;
            }
            count *= 2;
        }
        const OriorExactInteger *const a = &reads[1];
        OriorExactInteger grid;
        omitted_side(nu, cut, terms, m, digits, &grid);
        OriorExactInteger under;
        z_two_to(m + 1, &under);
        z_floor_div(&grid, &under, &grid);
        sides[nu - first] = *a;
        OriorExactInteger apart;
        z_sub(&grid, a, &apart);
        z_abs(&apart, &apart);
        ZetaRational ratio;
        rational_make(&apart, a, &ratio);
        OriorExactInteger read;
        rs_toward_zero(a, &read);
        char a_text[256];
        signed_text(&read, digits, a_text, EMBED_SIZEOF(a_text));
        {
            mmgr_line_put(platform_file_line(out), "  cut ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)cut);
            mmgr_line_put(platform_file_line(out), "  cell ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
            mmgr_line_put(platform_file_line(out), "  a ");
            mmgr_line_put(platform_file_line(out), a_text);
            mmgr_line_put(platform_file_line(out), "  zeros ");
            mmgr_line_decimal(platform_file_line(out), (unsigned long long)found, 1u);
            mmgr_line_put(platform_file_line(out), "  series terms ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(2 * count));
            mmgr_line_put(platform_file_line(out), "  the trapezoid on 2^");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)m);
            mmgr_line_put(platform_file_line(out), " parts within ");
            mmgr_line_exponent(platform_file_line(out), (double)(rational_to_double(&ratio)), 1u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_file_line(out), " of it  ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(now_ms() - begun));
            mmgr_line_put(platform_file_line(out), " ms\n");
        }
        platform_file_flush(out);
    }
    for (embed_i64 nu = first; nu < last; nu += 1)
    {
        ZetaRational ratio;
        rational_make(&sides[nu - first], &sides[nu + 1 - first], &ratio);
        const double exponent =
            arith_log(rational_to_double(&ratio)) / arith_log(((double)nu + 1.5) / ((double)nu + 0.5));
        {
            mmgr_line_put(platform_file_line(out), "  cut ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)cut);
            mmgr_line_put(platform_file_line(out), "  cells ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
            mmgr_line_put(platform_file_line(out), "-");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(nu + 1));
            mmgr_line_put(platform_file_line(out), "  exponent of a from the ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)terms);
            mmgr_line_put(platform_file_line(out), " omitted curves ");
            mmgr_line_fixed(platform_file_line(out), (double)(exponent), 3u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_file_line(out), "\n");
        }
    }
    platform_cell_released(sides, platform_place_g_program_owner);
    return 0;
}

/* ---------------------------------------------------------------- the curve as a set */

/** @brief A member of the set read at the places: its floor and the budget that the floor carries. */
typedef struct
{
    OriorExactInteger value;  /**< The floor at 10^-places. */
    OriorExactInteger budget; /**< The budget in units of 10^-places. */
} Reading;

/**
 * @brief The frame of the set at x = nu + p: t, theta, its cosine and sine, and the floor of theta.
 *
 * @param[in]  nu    The cell.
 * @param[in]  p     The delta [BORROWS].
 * @param[in]  work  The places.
 * @param[out] t     The point [BORROWS].
 * @param[out] theta theta [BORROWS].
 * @param[out] turn  The cosine and the sine of theta [BORROWS].
 * @param[out] drift The floor of theta [BORROWS].
 */
static void frame_at(embed_i64 nu, const DecimalPair *p, embed_i32 work, DecimalPair *t, OriorExactInteger *theta,
                     OriorExactInteger turn[2], OriorExactInteger *drift)
{
    rs_time_at(nu, p, work, t);
    const embed_i64 n_sum = rs_theta_at(t, work, theta);
    zeta_cos_sin(theta, work, &turn[0], &turn[1]);
    theta_floor(t, n_sum, work, drift);
}

/**
 * @brief The members of the set at x = nu + p, summed, with their budget, and the bound of Gabcke on the rest.
 *
 * @param[in]  nu     The cell.
 * @param[in]  p      The delta [BORROWS].
 * @param[in]  cut    The last curve.
 * @param[in]  places The places.
 * @param[out] summed The sum of the members [BORROWS].
 * @param[out] budget The sum of their budgets [BORROWS].
 * @param[out] rest   The bound on the rest [BORROWS].
 * @return            1 where the bound of Gabcke holds the rest, 0 where the rest is open.
 * @note The members are the waves, the correction curves, and the rest r_K, what the cut leaves out. Each wave is
 *       w_n = 2 n^(-1/2) cos(theta - t ln n). Each correction curve is c_k = (-1)^(nu-1) C_k(z) x^(-k-1/2).
 * @note Each member holds its real and its operator: its floor at the places asked, with the budget that the floor
 *       carries. The bound of Gabcke holds the rest, |r_1| <= 0.053 t^(-5/4) for t >= 200.
 */
static int members_at(embed_i64 nu, const DecimalPair *p, embed_i64 cut, embed_i32 places, OriorExactInteger *summed,
                      OriorExactInteger *budget, OriorExactInteger *rest)
{
    const embed_i32 work = places + ZETA_GUARD;
    OriorExactInteger scale;
    z_ten_to(work, &scale);
    OriorExactInteger guard;
    z_ten_to(ZETA_GUARD, &guard);
    DecimalPair t;
    OriorExactInteger theta;
    OriorExactInteger turn[2];
    OriorExactInteger drift;
    frame_at(nu, p, work, &t, &theta, turn, &drift);
    orior_exact_zero(summed);
    orior_exact_zero(budget);
    ZetaPoint point;
    pair_small(5, 1, &point.sigma);
    point.t = t;
    OriorExactInteger whole;
    z_floor_div(&t.numerator, &scale, &whole);
    OriorExactInteger one;
    z_set(&one, 1);
    z_add(&whole, &one, &whole);
    OriorExactInteger wave_budget;
    z_mul_small(&whole, 20, &wave_budget);
    OriorExactInteger extra;
    z_set(&extra, 1000);
    z_add(&wave_budget, &extra, &wave_budget);
    z_mul_small(&wave_budget, 2, &wave_budget);
    OriorExactInteger twice_drift;
    z_mul_small(&drift, 2, &twice_drift);
    z_add(&wave_budget, &twice_drift, &wave_budget);
    z_floor_div(&wave_budget, &guard, &wave_budget);
    z_set(&extra, 2);
    z_add(&wave_budget, &extra, &wave_budget);
    // The powers read pi, ln 2 and ln n at the work places from one walk, which ends with the loop
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, work);
    for (embed_i64 n = 1; n <= nu; n += 1)
    {
        OriorExactInteger wave[4];
        zeta_power_walked(&walk, n, &point, wave);
        OriorExactInteger first;
        OriorExactInteger second;
        z_mul(&turn[0], &wave[0], &first);
        z_mul(&turn[1], &wave[1], &second);
        z_sub(&first, &second, &first);
        z_floor_div(&first, &scale, &first);
        z_mul_small(&first, 2, &first);
        z_floor_div(&first, &guard, &first);
        z_add(summed, &first, summed);
        z_add(budget, &wave_budget, budget);
    }
    zeta_power_walk_ended(&walk);
    OriorExactInteger unit;
    OriorExactInteger big_x;
    point_of(nu, p, &unit, &big_x);
    OriorExactInteger inv_root;
    inverse_root(&scale, &unit, &big_x, &inv_root);
    OriorExactInteger num;
    z_mul_small(&p->numerator, 2, &num);
    z_sub(&unit, &num, &num);
    for (embed_i64 k = 0; k <= cut; k += 1)
    {
        OriorExactInteger value;
        rs_c_at(k, &num, &unit, places, &value);
        z_mul_small(&value, cell_sign_of(nu), &value);
        z_mul(&value, &inv_root, &value);
        OriorExactInteger under = scale;
        for (embed_i64 at = 0; at < k; at += 1)
        {
            z_mul(&value, &unit, &value);
            z_mul(&under, &big_x, &under);
        }
        z_floor_div(&value, &under, &value);
        z_floor_div(&value, &guard, &value);
        z_add(summed, &value, summed);
        z_set(&extra, 6);
        z_add(budget, &extra, budget);
    }
    // The rest: t_low = 2 X^2 314159 / (100000 unit^2).
    OriorExactInteger t_low;
    z_mul(&big_x, &big_x, &t_low);
    z_mul_small(&t_low, 2 * 314159, &t_low);
    OriorExactInteger under;
    z_mul(&unit, &unit, &under);
    z_mul_small(&under, 100000, &under);
    z_floor_div(&t_low, &under, &t_low);
    const embed_i64 low = z_small(&t_low);
    const int bounded = (cut == 1) && (low >= 200);
    if (!bounded)
    {
        orior_exact_zero(rest);
        return 0;
    }
    OriorExactInteger fourth;
    OriorExactInteger root_low;
    z_isqrt(&t_low, &root_low);
    z_isqrt(&root_low, &fourth);
    const embed_i64 quarter = (z_small(&fourth) > 1) ? z_small(&fourth) : 1;
    ZetaRational bound;
    OriorExactInteger top;
    OriorExactInteger bottom;
    z_set(&top, 53);
    z_set(&bottom, 1000);
    z_mul_small(&bottom, (low > 1) ? low : 1, &bottom);
    z_mul_small(&bottom, quarter, &bottom);
    rational_make(&top, &bottom, &bound);
    OriorExactInteger place_scale;
    z_ten_to(places, &place_scale);
    ceiling(&bound, &place_scale, rest);
    return 1;
}

/**
 * @brief Z = Phi(theta, {t ln p}, z, x) from the generators alone, at the places, with its budget.
 *
 * @param[in]  nu     The cell.
 * @param[in]  p      The delta [BORROWS].
 * @param[in]  cut    The last curve.
 * @param[in]  places The places.
 * @param[out] value  Phi [BORROWS].
 * @param[out] budget Its budget [BORROWS].
 * @note Once the relations of the set cancel, theta remains. The unit wave e^(-i t ln p) of each prime also
 *       remains, with its budget. It is also the Taylor coefficients of F through what C_cut asks, with z and x^(-1/2).
 * @note Each wave is the product of the unit waves of its primes times n^(-1/2), turned by theta and doubled for
 *       2 Re. Each c_k comes from the Taylor coefficients of F through the d rows of Gabcke.
 * @note The budget sums magnitudes: the floors of each prime wave, once for each prime factor counted with its
 *       power. Then 2 units for each product, times n^(-1/2) <= 1. It adds the rotation of the frame, and the series
 *       of F read at count and 2 count terms.
 */
static void functional(embed_i64 nu, const DecimalPair *p, embed_i64 cut, embed_i32 places, OriorExactInteger *value,
                       OriorExactInteger *budget)
{
    const embed_i32 work = places + ZETA_GUARD;
    OriorExactInteger scale;
    z_ten_to(work, &scale);
    OriorExactInteger guard;
    z_ten_to(ZETA_GUARD, &guard);
    DecimalPair t;
    rs_time_at(nu, p, work, &t);
    OriorExactInteger theta;
    const embed_i64 n_sum = rs_theta_at(&t, work, &theta);
    OriorExactInteger drift;
    theta_floor(&t, n_sum, work, &drift);
    // The unit wave of each prime, indexed by the prime.
    OriorExactInteger(*const waves)[2] = (OriorExactInteger(*)[2])siegel_memory(
        platform_cell_cleared((embed_word)nu + 1u, EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner,
                              PLATFORM_TIER_TEMPORARY));
    for (embed_i64 prime = 2; prime <= nu; prime += 1)
    {
        if (!is_prime(prime))
        {
            continue;
        }
        OriorExactInteger log;
        zeta_ln(prime, work, &log);
        OriorExactInteger angle;
        z_mul(&t.numerator, &log, &angle);
        z_floor_div(&angle, &scale, &angle);
        zeta_cos_sin(&angle, work, &waves[prime][0], &waves[prime][1]);
        z_neg(&waves[prime][1], &waves[prime][1]);
    }
    OriorExactInteger whole;
    z_floor_div(&t.numerator, &scale, &whole);
    OriorExactInteger one;
    z_set(&one, 1);
    z_add(&whole, &one, &whole);
    OriorExactInteger wave_budget;
    z_mul_small(&whole, 20, &wave_budget);
    OriorExactInteger extra;
    z_set(&extra, 1000);
    z_add(&wave_budget, &extra, &wave_budget);
    OriorExactInteger turn[2];
    zeta_cos_sin(&theta, work, &turn[0], &turn[1]);
    OriorExactInteger total;
    OriorExactInteger error;
    orior_exact_zero(&total);
    orior_exact_zero(&error);
    for (embed_i64 n = 1; n <= nu; n += 1)
    {
        OriorExactInteger unit_wave[2];
        unit_wave[0] = scale;
        orior_exact_zero(&unit_wave[1]);
        embed_i64 primes[64];
        embed_i64 powers[64];
        const embed_word count = factored(n, primes, powers);
        embed_i64 factors = 0;
        for (embed_word at = 0u; at < count; at += 1u)
        {
            for (embed_i64 repeat = 0; repeat < powers[at]; repeat += 1)
            {
                turned(unit_wave, waves[primes[at]], &scale, unit_wave);
            }
            factors += powers[at];
        }
        OriorExactInteger square;
        z_mul(&scale, &scale, &square);
        OriorExactInteger under;
        z_set(&under, n);
        z_floor_div(&square, &under, &square);
        OriorExactInteger size;
        z_isqrt(&square, &size);
        OriorExactInteger re;
        OriorExactInteger im;
        times_over(&unit_wave[0], &size, &scale, &re);
        times_over(&unit_wave[1], &size, &scale, &im);
        OriorExactInteger first;
        OriorExactInteger second;
        z_mul(&turn[0], &re, &first);
        z_mul(&turn[1], &im, &second);
        z_sub(&first, &second, &first);
        z_floor_div(&first, &scale, &first);
        z_mul_small(&first, 2, &first);
        z_add(&total, &first, &total);
        OriorExactInteger part;
        z_set(&extra, 2);
        z_add(&wave_budget, &extra, &part);
        z_mul_small(&part, factors, &part);
        z_add(&part, &drift, &part);
        z_set(&extra, 4);
        z_add(&part, &extra, &part);
        z_mul_small(&part, 2, &part);
        z_add(&error, &part, &error);
    }
    platform_cell_released(waves, platform_place_g_program_owner);
    OriorExactInteger unit;
    OriorExactInteger big_x;
    point_of(nu, p, &unit, &big_x);
    OriorExactInteger inv_root;
    inverse_root(&scale, &unit, &big_x, &inv_root);
    OriorExactInteger num;
    z_mul_small(&p->numerator, 2, &num);
    z_sub(&unit, &num, &num);
    for (embed_i64 k = 0; k <= cut; k += 1)
    {
        OriorExactInteger term;
        curve_term(k, &num, &unit, places, &inv_root, &unit, &big_x, &scale, cell_sign_of(nu), &term);
        z_add(&total, &term, &total);
        z_mul_small(&guard, 6, &extra);
        z_add(&error, &extra, &error);
    }
    z_floor_div(&total, &guard, value);
    z_floor_div(&error, &guard, budget);
    z_set(&extra, 2 * (nu + cut + 2));
    z_add(budget, &extra, budget);
}

/**
 * @brief The main of the set mode: the set over cells first to last, at points in each cell.
 *
 * @param[in] first  The first cell.
 * @param[in] last   The last cell.
 * @param[in] cut    The last curve.
 * @param[in] places The places.
 * @param[in] points The points of each cell, p = (2j + 1) / 2^d with 2^d at least twice the points.
 * @return           The exit code: 0 where every route meets within its budget.
 * @note Three routes to Z must meet within their budgets: the members summed, the functional from the
 *       generators, and rs_cut_at.
 */
int set_main(embed_i64 first, embed_i64 last, embed_i64 cut, embed_i32 places, embed_i64 points)
{
    PlatformFile *const out = platform_file_output();
    int every = 1;
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        const embed_i64 begun = now_ms();
        embed_i64 prime_count = 0;
        for (embed_i64 n = 2; n <= nu; n += 1)
        {
            prime_count += is_prime(n);
        }
        embed_i32 depth = 0;
        while ((((embed_i64)1) << depth) <= ((2 * points) - 1))
        {
            depth += 1;
        }
        OriorExactInteger gaps[3];
        OriorExactInteger allowed[3];
        OriorExactInteger first_rest;
        int first_bounded = 0;
        for (embed_i64 j = 0; j < points; j += 1)
        {
            DecimalPair p;
            dyadic_pair((2 * j) + 1, depth, &p);
            OriorExactInteger summed;
            OriorExactInteger budget;
            OriorExactInteger rest;
            const int bounded = members_at(nu, &p, cut, places, &summed, &budget, &rest);
            OriorExactInteger phi;
            OriorExactInteger phi_budget;
            functional(nu, &p, cut, places, &phi, &phi_budget);
            OriorExactInteger s;
            OriorExactInteger r;
            rs_cut_at(nu, &p, places, cut, &s, &r);
            OriorExactInteger z_value;
            z_add(&s, &r, &z_value);
            OriorExactInteger these[3];
            OriorExactInteger bars[3];
            z_sub(&summed, &phi, &these[0]);
            z_sub(&summed, &z_value, &these[1]);
            z_sub(&phi, &z_value, &these[2]);
            OriorExactInteger two;
            z_set(&two, 2);
            z_add(&budget, &phi_budget, &bars[0]);
            z_add(&budget, &two, &bars[1]);
            z_add(&phi_budget, &two, &bars[2]);
            for (int at = 0; at < 3; at += 1)
            {
                z_abs(&these[at], &these[at]);
                every = every && (z_cmp(&these[at], &bars[at]) <= 0);
                if ((j == 0) || (z_cmp(&these[at], &gaps[at]) > 0))
                {
                    gaps[at] = these[at];
                }
                if ((j == 0) || (z_cmp(&bars[at], &allowed[at]) < 0))
                {
                    allowed[at] = bars[at];
                }
            }
            if (j == 0)
            {
                first_rest = rest;
                first_bounded = bounded;
            }
        }
        char rest_text[256];
        if (first_bounded)
        {
            char bound_text[200];
            signed_text(&first_rest, places, bound_text, EMBED_SIZEOF(bound_text));
            {
                VerbaLinea buffer_line = mmgr_line_over(rest_text, EMBED_SIZEOF(rest_text));
                mmgr_line_put(&buffer_line, "Gabcke's bound ");
                mmgr_line_put(&buffer_line, bound_text);
                (void)mmgr_line_finish(&buffer_line);
            }
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(rest_text, EMBED_SIZEOF(rest_text));
            mmgr_line_put(&buffer_line, "open");
            (void)mmgr_line_finish(&buffer_line);
        }
        char numbers[6][128];
        for (int at = 0; at < 3; at += 1)
        {
            z_text(&gaps[at], numbers[2 * at], EMBED_SIZEOF(numbers[0]));
            z_text(&allowed[at], numbers[(2 * at) + 1], EMBED_SIZEOF(numbers[0]));
        }
        {
            mmgr_line_put(platform_file_line(out), "  cell ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
            mmgr_line_put(platform_file_line(out), "  members ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(nu + cut + 2));
            mmgr_line_put(platform_file_line(out), " (");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
            mmgr_line_put(platform_file_line(out), " waves, ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(cut + 1));
            mmgr_line_put(platform_file_line(out), " correction curves, the rest)  what remains ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(prime_count + 5));
            mmgr_line_put(platform_file_line(out), " (theta, ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)prime_count);
            mmgr_line_put(platform_file_line(out), " primes, F, z, x, the rest)  members against Phi ");
            mmgr_line_put(platform_file_line(out), numbers[0]);
            mmgr_line_put(platform_file_line(out), " of ");
            mmgr_line_put(platform_file_line(out), numbers[1]);
            mmgr_line_put(platform_file_line(out), " allowed, against rs_cut_at ");
            mmgr_line_put(platform_file_line(out), numbers[2]);
            mmgr_line_put(platform_file_line(out), " of ");
            mmgr_line_put(platform_file_line(out), numbers[3]);
            mmgr_line_put(platform_file_line(out), ", Phi against rs_cut_at ");
            mmgr_line_put(platform_file_line(out), numbers[4]);
            mmgr_line_put(platform_file_line(out), " of ");
            mmgr_line_put(platform_file_line(out), numbers[5]);
            mmgr_line_put(platform_file_line(out), ", units of 10^-");
            mmgr_line_decimal_signed(platform_file_line(out), (int)places);
            mmgr_line_put(platform_file_line(out), "  the rest, every member not yet defined, represented as ");
            mmgr_line_put(platform_file_line(out), rest_text);
            mmgr_line_put(platform_file_line(out), "  ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(now_ms() - begun));
            mmgr_line_put(platform_file_line(out), " ms\n");
        }
        platform_file_flush(out);
    }
    return every ? 0 : 1;
}
