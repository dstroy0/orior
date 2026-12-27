// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file exact_zeta_miss_map_modes.c
 * @brief The modes carrier, ripple, pulse, source, primes and twist of the miss map, and its entry.
 *
 * @note exact_zeta_miss_map.c holds the parts that every mode reads, the map and the folds.
 */
#include "exact_zeta_miss_map_internal.h"

/* ---------------------------------------------------------------- the coarse lattices */

/**
 * @brief Coarse fine places whose gaps cycle through a pattern, the partial quotients of the carrier, scaled to a mean
 *        step.
 *
 * @param[in]  count_fine    The fine points.
 * @param[in]  step          The mean step.
 * @param[in]  pattern       The pattern [BORROWS].
 * @param[in]  pattern_count Its length.
 * @param[out] out           The places [BORROWS].
 * @note A uniform lattice is the pattern (1,), and {1,1,2} is a kick of period 3.
 */
static void comb_indices(embed_word count_fine, embed_i64 step, const embed_i64 *pattern, embed_word pattern_count,
                         Places *out)
{
    // The places rise strictly below the fine count, and so that count bounds them. They last past this call until the
    // caller gives them back. No call below the caller holds that life: the persistent tier
    places_taken(out, count_fine, PLATFORM_TIER_PERSISTENT);
    embed_i64 total = 0;
    for (embed_word at = 0u; at < pattern_count; at += 1u)
    {
        total += pattern[at];
    }
    // An empty pattern, or one whose steps do not add to a positive count, lays down no places.
    if (total <= 0)
    {
        return;
    }
    // The step and the pattern are small counts.
    const double scale = (double)(step * (embed_i64)pattern_count) / (double)total;
    const embed_word stride = (embed_word)((step > 1) ? step : 1);
    const embed_word characters = (((count_fine / stride) + pattern_count) * 2u) + 8u;
    places_push(out, 0u);
    double acc = 0.0;
    for (embed_word at = 0u; at < characters; at += 1u)
    {
        acc += (double)pattern[at % pattern_count] * scale;
        const embed_i64 lane = py_round(acc);
        // The lane is not negative.
        if ((embed_word)lane >= count_fine)
        {
            break;
        }
        if ((embed_word)lane > out->values[out->count - 1u])
        {
            places_push(out, (embed_word)lane);
        }
    }
}

/**
 * @brief Coarse fine places of the metallic quasicrystal {n,n,n,...}: the Sturmian word of slope 1 / beta.
 *
 * @param[in]  count_fine The fine points.
 * @param[in]  step       The mean step.
 * @param[in]  metal      n: 1 for golden, 2 for silver.
 * @param[out] out        The places [BORROWS].
 * @note Beta is the metallic mean (n + sqrt(n^2 + 4)) / 2. The word has two gaps in ratio beta, scaled to the mean
 *       step.
 */
static void metallic_indices(embed_word count_fine, embed_i64 step, embed_i64 metal, Places *out)
{
    // The metal is a small count.
    const double beta = ((double)metal + arith_root((double)((metal * metal) + 4))) / 2.0;
    const double omega = 1.0 / beta;
    const double short_gap = (double)step / ((1.0 - omega) + (beta * omega));
    const double long_gap = beta * short_gap;
    // The count is a small positive number.
    const embed_word count = (embed_word)((double)count_fine / short_gap) + 8u;
    // The places rise strictly below the fine count, and so that count bounds them. They last past this call until the
    // caller gives them back. No call below the caller holds that life: the persistent tier
    places_taken(out, count_fine, PLATFORM_TIER_PERSISTENT);
    places_push(out, 0u);
    double acc = 0.0;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const double bit = arith_floor((double)(at + 1u) * omega) - arith_floor((double)at * omega);
        acc += (bit != 0.0) ? long_gap : short_gap;
        const embed_i64 lane = py_round(acc);
        // The lane is not negative.
        if ((embed_word)lane >= count_fine)
        {
            break;
        }
        if ((embed_word)lane > out->values[out->count - 1u])
        {
            places_push(out, (embed_word)lane);
        }
    }
}

/**
 * @brief Coarse fine places at the antinodes of Z, where Im(w) changes sign.
 *
 * @param[in]  fine  The fine points [BORROWS].
 * @param[in]  count How many.
 * @param[out] out   The places [BORROWS].
 * @note A zero is where Re(w) crosses zero. The two axes alternate as w winds, and two antinodes trap each zero. A pair
 *       hides only where w crosses the imaginary axis twice with no crossing of the real axis between.
 */
static void antinode_indices(const MapPoint *fine, embed_word count, Places *out)
{
    // The places rise strictly below the count, and so the count bounds them. They last past this call until the
    // caller gives them back. No call below the caller holds that life: the persistent tier
    places_taken(out, count, PLATFORM_TIER_PERSISTENT);
    places_push(out, 0u);
    for (embed_word lane = 1u; lane < count; lane += 1u)
    {
        if ((fine[lane - 1u].w.im <= 0.0) != (fine[lane].w.im <= 0.0))
        {
            const embed_word near_lane =
                (arith_abs(fine[lane].w.im) <= arith_abs(fine[lane - 1u].w.im)) ? lane : (lane - 1u);
            if (near_lane > out->values[out->count - 1u])
            {
                places_push(out, near_lane);
            }
        }
    }
    if (out->values[out->count - 1u] != (count - 1u))
    {
        places_push(out, count - 1u);
    }
}

/**
 * @brief Coarse fine places at the extrema of Z, where its step changes sign.
 *
 * @param[in]  fine  The fine points [BORROWS].
 * @param[in]  count How many.
 * @param[out] out   The places [BORROWS].
 * @note By Rolle, Z is monotone between consecutive extrema, and holds one zero at most there.
 */
static void extremum_indices(const MapPoint *fine, embed_word count, Places *out)
{
    // The places rise strictly below the count, and so the count bounds them. They last past this call until the
    // caller gives them back. No call below the caller holds that life: the persistent tier
    places_taken(out, count, PLATFORM_TIER_PERSISTENT);
    places_push(out, 0u);
    for (embed_word lane = 1u; (lane + 1u) < count; lane += 1u)
    {
        if (((fine[lane].z - fine[lane - 1u].z) > 0.0) != ((fine[lane + 1u].z - fine[lane].z) > 0.0))
        {
            places_push(out, lane);
        }
    }
    places_push(out, count - 1u);
}

/**
 * @brief The extrema on the wrong side of zero: a positive minimum or a negative maximum of Z.
 *
 * @param[in] places The extrema [BORROWS].
 * @param[in] fine   The fine points [BORROWS].
 * @return           How many.
 */
static embed_i64 wiggles_of(const Places *places, const MapPoint *fine)
{
    embed_i64 count = 0;
    for (embed_word at = 1u; (at + 1u) < places->count; at += 1u)
    {
        const embed_word lane = places->values[at];
        const int low = fine[lane].z < fine[lane - 1u].z;
        if ((low && (fine[lane].z > 0.0)) || (!low && (fine[lane].z < 0.0)))
        {
            count += 1;
        }
    }
    return count;
}

/** @brief A uniform coarse lattice of about a count of places across the fine lattice. */
static void uniform_indices(embed_word count_fine, embed_word points, Places *out)
{
    const embed_word divisor = (points > 1u) ? points : 1u;
    const embed_word quotient = count_fine / divisor;
    const embed_word step = (quotient > 1u) ? quotient : 1u;
    // The places rise strictly below the fine count, and so that count bounds them. They last past this call until the
    // caller gives them back. No call below the caller holds that life: the persistent tier
    places_taken(out, count_fine, PLATFORM_TIER_PERSISTENT);
    for (embed_word lane = 0u; lane < count_fine; lane += step)
    {
        places_push(out, lane);
    }
}

/** @brief A rate as the exact decimal that its repr gives: numerator and denominator. */
typedef struct
{
    OriorExactInteger num; /**< The numerator. */
    OriorExactInteger den; /**< The denominator, a power of ten. */
} ExactRate;

/**
 * @brief The rate as the exact decimal that its repr gives, as Fraction(str(rate)) of Python reads it.
 *
 * @param[in]  rate  The rate.
 * @param[out] exact The fraction [BORROWS]. Its terms can share a power of ten, and the uses here do not depend on it.
 */
static void exact_rate(double rate, ExactRate *exact)
{
    char text[64];
    py_repr(rate, 1, text, EMBED_SIZEOF(text));
    char digits[64];
    embed_word length = 0u;
    embed_i32 places = 0;
    embed_i32 after = 0;
    embed_i32 power = 0;
    for (const char *at = text; *at != '\0'; at += 1)
    {
        // Explicit cast reads the byte as its code point
        if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)*at))
        {
            digits[length] = *at;
            length += 1u;
            places += after;
        }
        else if (*at == '.')
        {
            after = 1;
        }
        else if ((*at == 'e') || (*at == 'E'))
        {
            power = (embed_i32)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = at + 1, .end = EMBED_NULL);
            break;
        }
    }
    digits[length] = '\0';
    z_set(&exact->num, 0);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        z_mul_small(&exact->num, 10, &exact->num);
        OriorExactInteger digit;
        z_set(&digit, digits[at] - '0');
        z_add(&exact->num, &digit, &exact->num);
    }
    const embed_i32 shift = places - power;
    if (shift >= 0)
    {
        z_ten_to(shift, &exact->den);
    }
    else
    {
        OriorExactInteger scale;
        z_ten_to(-shift, &scale);
        z_mul(&exact->num, &scale, &exact->num);
        z_set(&exact->den, 1);
    }
}

/**
 * @brief The lattice even in theta / pi at rate points a unit, by integer comparison alone.
 *
 * @param[in]  fine  The fine points, with the listing word 3 [BORROWS].
 * @param[in]  count How many.
 * @param[in]  rate  The rate.
 * @param[out] out   The places [BORROWS].
 * @note For each k in turn, it takes the first fine point whose theta / pi less its bound reaches a mark. The mark is
 *       that of the first point of the cell plus k / rate.
 */
static void theta_indices(const MapPoint *fine, embed_word count, double rate, Places *out)
{
    static ExactRate exact;
    exact_rate(rate, &exact);
    static OriorExactInteger origin;
    static OriorExactInteger low;
    static OriorExactInteger lifted;
    static OriorExactInteger unit_den;
    static OriorExactInteger mark;
    static OriorExactInteger mark_index;
    static OriorExactInteger next;
    static OriorExactInteger one;
    z_two_to(TURING_SCALE_BITS, &unit_den);
    z_mul(&unit_den, &exact.den, &unit_den);
    turing_parse_hex(fine[0].low_text, &origin);
    z_set(&mark_index, 0);
    z_set(&one, 1);
    // The places rise strictly below the count, and so the count bounds them. They last past this call until the
    // caller gives them back. No call below the caller holds that life: the persistent tier
    places_taken(out, count, PLATFORM_TIER_PERSISTENT);
    for (embed_word lane = 0u; lane < count; lane += 1u)
    {
        turing_parse_hex(fine[lane].low_text, &low);
        z_sub(&low, &origin, &low);
        z_mul(&low, &exact.num, &lifted);
        z_mul(&mark_index, &unit_den, &mark);
        if (z_cmp(&lifted, &mark) >= 0)
        {
            places_push(out, lane);
            z_floor_div(&lifted, &unit_den, &next);
            z_add(&next, &one, &mark_index);
        }
    }
}

/** @brief The names of the coarse lattices of the carrier mode, in the order of the report. */
#define CARRIER_COUNT 8
static const char *const CARRIER_NAMES[CARRIER_COUNT] = {
    "uniform @ rate", "theta / pi even @ rate", "antinode Im w=0",   "uniform @ antinode n",
    "turning Z'=0",   "uniform @ turning n",    "comb 1,1,2 @ rate", "golden @ rate"};

/** @brief The place of the extrema among the lattices of the carrier mode. */
#define CARRIER_TURNING 4

/**
 * @brief The coarse lattices to score, in the order of CARRIER_NAMES.
 *
 * @param[in]  fine    The fine points [BORROWS].
 * @param[in]  count   How many.
 * @param[in]  step    The step at the rate.
 * @param[in]  rate    The rate.
 * @param[out] schemes The lattices [BORROWS].
 * @note Each trap comes with a uniform lattice of its own point count, for a comparison at the same density. The
 *       {1,1,2} and golden combs at the rate come for reference.
 */
static void carrier_lattices(const MapPoint *fine, embed_word count, embed_i64 step, double rate,
                             Places schemes[CARRIER_COUNT])
{
    static const embed_i64 UNIFORM[1] = {1};
    static const embed_i64 KICK[3] = {1, 1, 2};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = schemes, .bytes = CARRIER_COUNT * EMBED_SIZEOF(Places), .val = 0);
    comb_indices(count, step, UNIFORM, 1u, &schemes[0]);
    theta_indices(fine, count, rate, &schemes[1]);
    antinode_indices(fine, count, &schemes[2]);
    uniform_indices(count, schemes[2].count, &schemes[3]);
    extremum_indices(fine, count, &schemes[CARRIER_TURNING]);
    uniform_indices(count, schemes[CARRIER_TURNING].count, &schemes[5]);
    comb_indices(count, step, KICK, 3u, &schemes[6]);
    metallic_indices(count, step, 1, &schemes[7]);
}

/** @brief The pickle of a run: the width across the track, the RMS along it, and the share within a step. */
typedef struct
{
    double cross;     /**< The RMS across the track. */
    double along;     /**< The RMS along the track. */
    double under;     /**< The share within a step of the center, in percent. */
    embed_word count; /**< The misses. */
} Pickle;

/** @brief The pickle of a list of misses placed on a lattice. */
static Pickle pickle_of(const Placements *misses)
{
    Pickle pickle = {0.0, 0.0, 0.0, 0u};
    if (misses->count == 0u)
    {
        return pickle;
    }
    const double count = (double)misses->count;
    Sum cross = {0.0, 0.0};
    Sum along = {0.0, 0.0};
    embed_word under = 0u;
    for (embed_word at = 0u; at < misses->count; at += 1u)
    {
        sum_add(&cross, arith_pow(misses->values[at].cross, 2.0));
        sum_add(&along, arith_pow(misses->values[at].along, 2.0));
        under += (misses->values[at].d_steps <= 1.0) ? 1u : 0u;
    }
    pickle.cross = arith_root(sum_value(&cross) / count);
    pickle.along = arith_root(sum_value(&along) / count);
    pickle.under = (100.0 * (double)under) / count;
    pickle.count = misses->count;
    return pickle;
}

/**
 * @brief Each coarse lattice over cells base to base + count - 1, on one fine lattice each.
 *
 * @param[in] binary The device program [BORROWS].
 * @param[in] base   The first cell.
 * @param[in] count  The cells.
 * @param[in] rate   The points a zero.
 * @param[in] given  The folder, or EMBED_NULL [BORROWS].
 * @return           0 where every host check passes, else 1.
 * @note For each coarse lattice, the run places the misses it hides. It reports the misses a thousand zeros, the
 *       width of the pickle and the share under us. The antinode lattice traps a zero between each pair of peaks. The
 *       uniform lattice of the same count is the fair baseline for it.
 */
static int main_carrier(const char *binary, embed_i64 base, embed_i64 count, double rate, const char *given)
{
    char folder[PATH_BYTES];
    folder_of(folder, given, "carrier");
    TuringConstants constants;
    turing_constants(&constants);
    PlatformArray gathered[CARRIER_COUNT];
    for (int scheme = 0; scheme < CARRIER_COUNT; scheme += 1)
    {
        gathered_begun(&gathered[scheme], EMBED_SIZEOF(Placed));
    }
    embed_i64 points[CARRIER_COUNT] = {0};
    embed_i64 floor_count[CARRIER_COUNT] = {0};
    embed_i64 zeros_total = 0;
    embed_i64 failed = 0;
    embed_i64 wiggles = 0;
    for (embed_i64 at = base; at < (base + count); at += 1)
    {
        const double rise = turing_rises(at);
        const embed_i64 fine_p = fine_bits(rate, rise);
        const embed_i64 step = coarse_step(fine_p, rate, rise);
        Listing fine;
        failed += run_listed(binary, &constants, at, fine_p, 3, &fine);
        // The count of zeros fits a machine integer.
        const embed_i64 zeros = (embed_i64)zero_count(fine.points, fine.count);
        zeros_total += zeros;
        Places schemes[CARRIER_COUNT];
        carrier_lattices(fine.points, fine.count, step, rate, schemes);
        for (int scheme = 0; scheme < CARRIER_COUNT; scheme += 1)
        {
            Misses found;
            misses_on(&schemes[scheme], fine.points, fine.count, &found);
            for (embed_word miss = 0u; miss < found.count; miss += 1u)
            {
                Placed placed;
                place_on(at, &schemes[scheme], fine.points, &found.values[miss], &placed);
                gathered_put(&gathered[scheme], &placed);
            }
            platform_cell_released(found.values, platform_place_g_program_owner);
            // The count of places fits a machine integer.
            const embed_i64 size = (embed_i64)schemes[scheme].count;
            points[scheme] += size;
            const embed_i64 past = zeros - (size - 1);
            floor_count[scheme] += (past > 0) ? past : 0;
            if (scheme == CARRIER_TURNING)
            {
                wiggles += wiggles_of(&schemes[scheme], fine.points);
            }
            platform_cell_released(schemes[scheme].values, platform_place_g_program_owner);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal_signed(output_line, (long long)at);
            mmgr_line_put(output_line, " done, ");
            mmgr_line_decimal(output_line, (unsigned long long)fine.count, 1u);
            mmgr_line_put(output_line, " fine points, step ");
            mmgr_line_decimal_signed(output_line, (long long)step);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(fine.points, platform_place_g_program_owner);
    }
    // The gathers are whole, and each gives its count. Each tally lasts for this call alone: the temporary tier
    Placements tally[CARRIER_COUNT];
    for (int scheme = 0; scheme < CARRIER_COUNT; scheme += 1)
    {
        placements_gathered(&gathered[scheme], &tally[scheme], PLATFORM_TIER_TEMPORARY);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "scheme", 22u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "points", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "a zero", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "miss/1k zero", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "floor/1k", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "width", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "under%", 9u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const double zeros = (double)((zeros_total > 1) ? zeros_total : 1);
    for (int scheme = 0; scheme < CARRIER_COUNT; scheme += 1)
    {
        const Pickle pickle = pickle_of(&tally[scheme]);
        const double permille = ((1000.0 * 2.0) * (double)pickle.count) / zeros;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, CARRIER_NAMES[scheme], 22u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)points[scheme]);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)points[scheme] / zeros, 4u, 9u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, permille, 3u, 12u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (1000.0 * (double)floor_count[scheme]) / zeros, 3u, 12u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, pickle.cross, 4u, 9u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, pickle.under, 2u, 8u, EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        placements_free(&tally[scheme]);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  zeros ");
        mmgr_line_decimal_signed(output_line, (long long)zeros_total);
        mmgr_line_put(output_line, "; turning points on the wrong side of zero ");
        mmgr_line_decimal_signed(output_line, (long long)wiggles);
        mmgr_line_put(output_line, " (");
        mmgr_line_fixed(output_line, (1000.0 * (double)wiggles) / zeros, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " a thousand zeros); ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (failed == 0) ? 0 : 1;
}

/* ---------------------------------------------------------------- the ripple */

/** @brief The beats ln(n / m) that the ripple and the source modes lock the times on, and the nulls between them. */
#define RIPPLE_PAIR_COUNT 8
static const embed_i64 RIPPLE_PAIRS[RIPPLE_PAIR_COUNT][2] = {{1, 2}, {1, 3}, {2, 3}, {1, 4},
                                                             {3, 4}, {1, 5}, {2, 5}, {1, 6}};
#define RIPPLE_NULL_COUNT 5
static const double RIPPLE_NULLS[RIPPLE_NULL_COUNT] = {0.5, 0.9, 1.3, 1.9, 2.3};

/** @brief The drag and the swell of F at a fine point. */
typedef struct
{
    double drag;  /**< phi' / theta'. */
    double swell; /**< (ln |F|)' / theta'. */
} Ripple;

/**
 * @brief The drag and swell of F at a fine point, each over theta' = ln x.
 *
 * @param[in] fine    The fine points [BORROWS].
 * @param[in] count   How many.
 * @param[in] squares x^2 at each point [BORROWS].
 * @param[in] lane    The point.
 * @return            The drag and the swell.
 * @note The drag is 1 where F does not turn, and below 0 where the clock runs back. The swell is the plane on the
 *       rise. The code reads phi, the arg of w, across the point before to the point after.
 */
static Ripple ripple_at(const MapPoint *fine, embed_word count, const double *squares, embed_word lane)
{
    const embed_word low = (lane > 0u) ? (lane - 1u) : 0u;
    const embed_word high = ((lane + 1u) < (count - 1u)) ? (lane + 1u) : (count - 1u);
    const Complex before = fine[low].w;
    const Complex after = fine[high].w;
    const double dt = TWO_PI * (squares[high] - squares[low]);
    const double clock = 0.5 * arith_log(squares[lane]);
    if ((c_abs(before) == 0.0) || (c_abs(after) == 0.0) || (dt == 0.0))
    {
        const Ripple still = {1.0, 0.0};
        return still;
    }
    const Complex turn = c_div(after, before);
    const Ripple ripple = {(c_angle(turn) / dt) / clock,
                           ((arith_log(c_abs(after)) - arith_log(c_abs(before))) / dt) / clock};
    return ripple;
}

/** @brief The lock of a set of times on a frequency, by Rayleigh. */
typedef struct
{
    double length;    /**< The mean resultant length. */
    double direction; /**< Its direction in degrees. */
    double z;         /**< n R^2. */
} Lock;

/**
 * @brief The mean resultant length of the phases omega t over the times, its direction, and z = n R^2 of Rayleigh.
 *
 * @param[in] times The times [BORROWS].
 * @param[in] omega The frequency.
 * @return          The lock.
 * @note Among uniform phases, the chance of so tight a lock is near exp(-z).
 */
static Lock rayleigh(const Doubles *times, double omega)
{
    Lock lock = {0.0, 0.0, 0.0};
    if (times->count == 0u)
    {
        return lock;
    }
    Sum cosine = {0.0, 0.0};
    Sum sine = {0.0, 0.0};
    for (embed_word at = 0u; at < times->count; at += 1u)
    {
        sum_add(&cosine, arith_cos(omega * times->values[at]));
    }
    for (embed_word at = 0u; at < times->count; at += 1u)
    {
        sum_add(&sine, arith_sin(omega * times->values[at]));
    }
    const double count = (double)times->count;
    const double c_mean = sum_value(&cosine) / count;
    const double s_mean = sum_value(&sine) / count;
    lock.length = py_hypot(c_mean, s_mean);
    lock.direction = py_mod(degrees(arith_atan2(s_mean, c_mean)), 360.0);
    lock.z = (count * lock.length) * lock.length;
    return lock;
}

/** @brief The lock of the times on each beat and each null, one row each. */
static void lock_rows(const Doubles *times)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "beat", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "omega", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "R", 9u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "direction", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "z", 9u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (int pair = 0; pair < RIPPLE_PAIR_COUNT; pair += 1)
    {
        const double omega = arith_log((double)RIPPLE_PAIRS[pair][1] / (double)RIPPLE_PAIRS[pair][0]);
        const Lock lock = rayleigh(times, omega);
        char label[32];
        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&buffer_line, "ln(");
            mmgr_line_decimal_signed(&buffer_line, (long long)RIPPLE_PAIRS[pair][1]);
            mmgr_line_put(&buffer_line, "/");
            mmgr_line_decimal_signed(&buffer_line, (long long)RIPPLE_PAIRS[pair][0]);
            mmgr_line_put(&buffer_line, ")");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, label, 14u);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, omega, 5u, 10u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, lock.length, 4u, 9u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, lock.direction, 1u, 10u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, lock.z, 2u, 9u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    for (int null = 0; null < RIPPLE_NULL_COUNT; null += 1)
    {
        const Lock lock = rayleigh(times, RIPPLE_NULLS[null]);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, "null", 14u);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, RIPPLE_NULLS[null], 5u, 10u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, lock.length, 4u, 9u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, lock.direction, 1u, 10u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, lock.z, 2u, 9u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

/**
 * @brief The 10th, 50th and 90th places of the sorted values, each in a format, joined by spaces.
 *
 * @param[in]  values   The values [BORROWS].
 * @param[in]  decimals The digits after the point of each.
 * @param[in]  columns  The columns that each fills, with spaces before it.
 * @param[out] text     The text [BORROWS].
 * @param[in]  capacity Bytes of the text.
 */
static void deciles_text(const Doubles *values, unsigned int decimals, unsigned int columns, char *text,
                         embed_word capacity)
{
    double *const ordered = sorted_copy(values->values, values->count);
    static const double FRACTIONS[3] = {0.1, 0.5, 0.9};
    embed_word used = 0u;
    text[0] = '\0';
    for (int at = 0; at < 3; at += 1)
    {
        char part[64];
        VerbaLinea part_line = mmgr_line_over(part, EMBED_SIZEOF(part));
        mmgr_line_fixed(&part_line, ordered[quantile_at(FRACTIONS[at], values->count)], decimals, columns, EMBED_FALSE);
        (void)mmgr_line_finish(&part_line);
        // The text holds a few dozen characters.
        VerbaLinea formed_line_1 = mmgr_line_over(text + used, capacity - used);
        mmgr_line_put(&formed_line_1, (at > 0) ? " " : "");
        mmgr_line_put(&formed_line_1, part);
        (void)mmgr_line_finish(&formed_line_1);
        used += (embed_word)(int)formed_line_1.at;
    }
    platform_cell_released(ordered, platform_place_g_program_owner);
}

/**
 * @brief The misses of the uniform lattice at the rate, locked on the beats of |F|^2.
 *
 * @param[in] binary The device program [BORROWS].
 * @param[in] base   The first cell.
 * @param[in] count  The cells.
 * @param[in] rate   The points a zero.
 * @return           0 where every host check passes, else 1.
 * @note The code locks the times of the misses at the frequencies ln(n / m), and at null frequencies between them. It
 *       reads the drag and swell of F at the dips of the misses against those of every fine point.
 */
static int main_ripple(const char *binary, embed_i64 base, embed_i64 count, double rate)
{
    TuringConstants constants;
    turing_constants(&constants);
    PlatformArray times_gathered;
    PlatformArray dip_drags_gathered;
    PlatformArray dip_swells_gathered;
    PlatformArray every_drags_gathered;
    PlatformArray every_swells_gathered;
    gathered_begun(&times_gathered, EMBED_SIZEOF(double));
    gathered_begun(&dip_drags_gathered, EMBED_SIZEOF(double));
    gathered_begun(&dip_swells_gathered, EMBED_SIZEOF(double));
    gathered_begun(&every_drags_gathered, EMBED_SIZEOF(double));
    gathered_begun(&every_swells_gathered, EMBED_SIZEOF(double));
    embed_i64 failed = 0;
    static const embed_i64 UNIFORM[1] = {1};
    for (embed_i64 at = base; at < (base + count); at += 1)
    {
        const double rise = turing_rises(at);
        const embed_i64 fine_p = fine_bits(rate, rise);
        const embed_i64 step = coarse_step(fine_p, rate, rise);
        Listing fine;
        failed += run_listed(binary, &constants, at, fine_p, 1, &fine);
        double *const squares = squares_of(at, fine.count);
        for (embed_word lane = 1u; (lane + 1u) < fine.count; lane += 7u)
        {
            const Ripple ripple = ripple_at(fine.points, fine.count, squares, lane);
            const double swell = arith_abs(ripple.swell);
            gathered_put(&every_drags_gathered, &ripple.drag);
            gathered_put(&every_swells_gathered, &swell);
        }
        Places idx = {EMBED_NULL, 0u, 0u};
        comb_indices(fine.count, step, UNIFORM, 1u, &idx);
        Misses found;
        misses_on(&idx, fine.points, fine.count, &found);
        for (embed_word miss = 0u; miss < found.count; miss += 1u)
        {
            const embed_word dip = dip_of(fine.points, &found.values[miss]);
            const Ripple ripple = ripple_at(fine.points, fine.count, squares, dip);
            const double time = TWO_PI * squares[dip];
            const double swell = arith_abs(ripple.swell);
            gathered_put(&times_gathered, &time);
            gathered_put(&dip_drags_gathered, &ripple.drag);
            gathered_put(&dip_swells_gathered, &swell);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal_signed(output_line, (long long)at);
            mmgr_line_put(output_line, " done, ");
            mmgr_line_decimal(output_line, times_gathered.count, 1u);
            mmgr_line_put(output_line, " misses so far");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(found.values, platform_place_g_program_owner);
        platform_cell_released(idx.values, platform_place_g_program_owner);
        platform_cell_released(squares, platform_place_g_program_owner);
        platform_cell_released(fine.points, platform_place_g_program_owner);
    }
    // The gathers are whole, and each gives its count. Each list lasts for this call alone: the temporary tier
    Doubles times;
    Doubles dip_drags;
    Doubles dip_swells;
    Doubles every_drags;
    Doubles every_swells;
    doubles_gathered(&times_gathered, &times, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&dip_drags_gathered, &dip_drags, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&dip_swells_gathered, &dip_swells, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&every_drags_gathered, &every_drags, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&every_swells_gathered, &every_swells, PLATFORM_TIER_TEMPORARY);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  misses ");
        mmgr_line_decimal(output_line, (unsigned long long)times.count, 1u);
        mmgr_line_put(output_line, "; the lock of their times on each beat of |F|^2");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    lock_rows(&times);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "reading", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "every point 10/50/90", 28u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "the misses' dips 10/50/90", 28u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    char every_text[128];
    char dip_text[128];
    deciles_text(&every_drags, 3u, 9u, every_text, EMBED_SIZEOF(every_text));
    deciles_text(&dip_drags, 3u, 9u, dip_text, EMBED_SIZEOF(dip_text));
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "drag phi' / theta'", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, every_text, 28u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, dip_text, 28u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    deciles_text(&every_swells, 3u, 9u, every_text, EMBED_SIZEOF(every_text));
    deciles_text(&dip_swells, 3u, 9u, dip_text, EMBED_SIZEOF(dip_text));
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "|swell| (ln |F|)' / theta'", 34u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, every_text, 28u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, dip_text, 28u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    embed_word back_every = 0u;
    for (embed_word at = 0u; at < every_drags.count; at += 1u)
    {
        back_every += (every_drags.values[at] < 0.0) ? 1u : 0u;
    }
    embed_word back_dips = 0u;
    for (embed_word at = 0u; at < dip_drags.count; at += 1u)
    {
        back_dips += (dip_drags.values[at] < 0.0) ? 1u : 0u;
    }
    const double every_count = (double)((every_drags.count > 0u) ? every_drags.count : 1u);
    const double dip_count = (double)((dip_drags.count > 0u) ? dip_drags.count : 1u);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  clock running back, phi' < 0: every point ");
        mmgr_line_fixed(output_line, (100.0 * (double)back_every) / every_count, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, ", the misses' dips ");
        mmgr_line_fixed(output_line, (100.0 * (double)back_dips) / dip_count, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(times.values, platform_place_g_program_owner);
    platform_cell_released(dip_drags.values, platform_place_g_program_owner);
    platform_cell_released(dip_swells.values, platform_place_g_program_owner);
    platform_cell_released(every_drags.values, platform_place_g_program_owner);
    platform_cell_released(every_swells.values, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}

/* ---------------------------------------------------------------- the pulses */

/** @brief A twist pulse that F casts off where it passes near a zero of its own. */
typedef struct
{
    double delta;       /**< |F| / |F'|. */
    double clock_delta; /**< delta theta'. */
    double peak;        /**< The peak twist times delta. */
    double sign;        /**< The side of the twist. */
    double loop_low;    /**< The diameter of the loop over 1 / delta, its 10th percentile. */
    double loop_high;   /**< The same, its 90th percentile. */
    double egg;         /**< The lead of the swell over its trail. */
    double turn;        /**< The turn over the window over 2 atan(reach). */
    embed_word low;     /**< The first fine place of the window. */
    embed_word high;    /**< The last. */
} Pulse;

/** @brief A list of pulses, taken once at a count known before it fills. */
typedef struct
{
    Pulse *values;       /**< The pulses [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the array holds. */
} Pulses;

/**
 * @brief F' at a fine point, from the step of w across it less the turn of the clock.
 *
 * @param[in] fine  The fine points [BORROWS].
 * @param[in] lane  The point.
 * @param[in] dt    The fine step in t.
 * @param[in] clock theta' there.
 * @return          exp(i theta) F' at the point.
 */
static Complex derivative_at(const MapPoint *fine, embed_word lane, double dt, double clock)
{
    const Complex step = c_over(c_sub(fine[lane + 1u].w, fine[lane - 1u].w), 2.0 * dt);
    return c_sub(step, c_mul(cx(0.0, clock), fine[lane].w));
}

/** @brief Whether a fine point is a local minimum of |F|, as the Python tests it. */
static int minimum_at(const MapPoint *fine, embed_word lane)
{
    const double here = c_abs(fine[lane].w);
    return (here < c_abs(fine[lane - 1u].w)) && (here <= c_abs(fine[lane + 1u].w));
}

/**
 * @brief The twist pulses that F casts off where it passes near a zero of its own, t* = gamma + i delta.
 *
 * @param[in]  fine    The fine points [BORROWS].
 * @param[in]  count   How many.
 * @param[in]  squares x^2 at each point [BORROWS].
 * @param[out] out     The pulses [BORROWS].
 * @note There d/dt ln F = 1 / (t - t*), one pole, with u = t - gamma. The swell is u / (u^2 + delta^2), and the twist
 *       is delta / (u^2 + delta^2). The twist is a Lorentzian of height 1 / delta and turn pi.
 * @note The code takes each local minimum of |F| where delta = |F| / |F'| is 4 fine steps or more. Delta must also be
 *       under the own 1 / theta' of the clock. For the pulses past the clock, it reads 4 deltas each side.
 */
static void pulses_of(const MapPoint *fine, embed_word count, const double *squares, Pulses *out)
{
    const double reach = 4.0;
    const double least = 4.0;
    const double dt = TWO_PI * (squares[1] - squares[0]);
    Doubles swells = {EMBED_NULL, 0u, 0u};
    Doubles twists = {EMBED_NULL, 0u, 0u};
    Doubles loop = {EMBED_NULL, 0u, 0u};
    // A window lies inside the lattice, and so the count bounds each list of a window. Each list lasts for this call
    // alone: the temporary tier
    doubles_taken(&swells, count, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&twists, count, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&loop, count, PLATFORM_TIER_TEMPORARY);
    // Each pulse sits at a minimum of its own lane, and so the count bounds the pulses. They last past this call until
    // the caller gives them back. No call below the caller holds that life: the persistent tier
    out->values = (Pulse *)map_memory(platform_cell_taken((count + 1u) * EMBED_SIZEOF(Pulse),
                                                          platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    out->count = 0u;
    out->capacity = count;
    for (embed_word lane = 2u; (lane + 2u) < count; lane += 1u)
    {
        if (!minimum_at(fine, lane))
        {
            continue;
        }
        const double clock = 0.5 * arith_log(squares[lane]);
        const double f_prime = c_abs(derivative_at(fine, lane, dt, clock));
        if (f_prime == 0.0)
        {
            continue;
        }
        const double delta = c_abs(fine[lane].w) / f_prime;
        // The window is a small positive count of fine steps.
        const embed_i64 span = (embed_i64)arith_ceil((reach * delta) / dt);
        // The lanes are below 2^63.
        const embed_i64 here = (embed_i64)lane;
        // The window reads at least one step on each side of the minimum, and its middle is the minimum.
        if ((span < 1) || (delta < (least * dt)) || ((delta * clock) >= 1.0) || ((here - span) < 1) ||
            ((here + span) > ((embed_i64)count - 2)))
        {
            continue;
        }
        swells.count = 0u;
        twists.count = 0u;
        for (embed_i64 at = here - span; at <= (here + span); at += 1)
        {
            const Complex turn = c_div(fine[at + 1].w, fine[at - 1].w);
            doubles_push(&twists, (c_angle(turn) / (2.0 * dt)) - (0.5 * arith_log(squares[at])));
            doubles_push(&swells, (arith_log(c_abs(fine[at + 1].w)) - arith_log(c_abs(fine[at - 1].w))) / (2.0 * dt));
        }
        // The window is a small positive count of fine steps.
        const embed_word middle = (embed_word)span;
        const double sign = (twists.values[middle] > 0.0) ? 1.0 : -1.0;
        double peak = sign * twists.values[0];
        for (embed_word at = 1u; at < twists.count; at += 1u)
        {
            peak = ((sign * twists.values[at]) > peak) ? (sign * twists.values[at]) : peak;
        }
        loop.count = 0u;
        for (embed_word at = 0u; at < twists.count; at += 1u)
        {
            const double swell_value = swells.values[at];
            const double twist_value = twists.values[at];
            if ((sign * twist_value) > (0.25 * peak))
            {
                doubles_push(&loop,
                             (((swell_value * swell_value) + (twist_value * twist_value)) / (sign * twist_value)) *
                                 delta);
            }
        }
        doubles_sort(&loop);
        double lead = swells.values[0];
        for (embed_word at = 1u; at <= middle; at += 1u)
        {
            lead = (swells.values[at] < lead) ? swells.values[at] : lead;
        }
        lead = -lead;
        double trail = swells.values[middle];
        for (embed_word at = middle + 1u; at < swells.count; at += 1u)
        {
            trail = (swells.values[at] > trail) ? swells.values[at] : trail;
        }
        Sum total = {0.0, 0.0};
        for (embed_word at = 0u; at < twists.count; at += 1u)
        {
            sum_add(&total, twists.values[at]);
        }
        if (out->count >= out->capacity)
        {
            zeta_stop("the pulses passed the count of the lattice");
        }
        Pulse *const pulse = &out->values[out->count];
        pulse->delta = delta;
        pulse->clock_delta = delta * clock;
        pulse->peak = peak * delta;
        pulse->sign = sign;
        pulse->loop_low = (loop.count > 0u) ? loop.values[loop.count / 10u] : 0.0;
        pulse->loop_high = (loop.count > 0u) ? loop.values[(9u * loop.count) / 10u] : 0.0;
        pulse->egg = (trail > 0.0) ? (lead / trail) : 0.0;
        pulse->turn = ((sign * sum_value(&total)) * dt) / (2.0 * arith_atan(reach));
        // The window lies inside the lattice, and its ends are not negative.
        pulse->low = (embed_word)(here - span);
        pulse->high = (embed_word)(here + span);
        out->count += 1u;
    }
    platform_cell_released(swells.values, platform_place_g_program_owner);
    platform_cell_released(twists.values, platform_place_g_program_owner);
    platform_cell_released(loop.values, platform_place_g_program_owner);
}

/**
 * @brief The twist pulses past the clock, read against the single pole, and the misses inside them.
 *
 * @param[in] binary The device program [BORROWS].
 * @param[in] base   The first cell.
 * @param[in] count  The cells.
 * @param[in] rate   The points a zero.
 * @return           0 where every host check passes, else 1.
 * @note Theta is monotone. Two zeros inside one coarse step want phi = theta + arg F to run back across a level, with
 *       phi' < 0. Else they want it to sweep pi inside the step, with phi' at least the rate times theta'. R moves the
 *       level by R / (2 |F|), the way left.
 */
static int main_pulse(const char *binary, embed_i64 base, embed_i64 count, double rate)
{
    TuringConstants constants;
    turing_constants(&constants);
    PlatformArray pulses_gathered;
    gathered_begun(&pulses_gathered, EMBED_SIZEOF(Pulse));
    embed_i64 misses = 0;
    embed_i64 inside = 0;
    embed_i64 covered = 0;
    embed_i64 total = 0;
    embed_i64 failed = 0;
    embed_i64 back = 0;
    embed_i64 spin = 0;
    embed_i64 neither = 0;
    double neither_max = 0.0;
    static const embed_i64 UNIFORM[1] = {1};
    for (embed_i64 at = base; at < (base + count); at += 1)
    {
        const double rise = turing_rises(at);
        const embed_i64 fine_p = fine_bits(rate, rise);
        const embed_i64 step = coarse_step(fine_p, rate, rise);
        Listing fine;
        failed += run_listed(binary, &constants, at, fine_p, 1, &fine);
        double *const squares = squares_of(at, fine.count);
        Pulses pulses;
        pulses_of(fine.points, fine.count, squares, &pulses);
        unsigned char *const marks = (unsigned char *)map_memory(
            platform_cell_cleared(fine.count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word pulse = 0u; pulse < pulses.count; pulse += 1u)
        {
            for (embed_word lane = pulses.values[pulse].low; lane <= pulses.values[pulse].high; lane += 1u)
            {
                marks[lane] = 1u;
            }
            gathered_put(&pulses_gathered, &pulses.values[pulse]);
        }
        platform_cell_released(pulses.values, platform_place_g_program_owner);
        for (embed_word lane = 0u; lane < fine.count; lane += 1u)
        {
            covered += marks[lane];
        }
        // The count of fine points fits a machine integer.
        total += (embed_i64)fine.count;
        Places idx = {EMBED_NULL, 0u, 0u};
        comb_indices(fine.count, step, UNIFORM, 1u, &idx);
        Misses found;
        misses_on(&idx, fine.points, fine.count, &found);
        for (embed_word miss = 0u; miss < found.count; miss += 1u)
        {
            const Miss *const pair = &found.values[miss];
            const embed_word dip = dip_of(fine.points, pair);
            misses += 1;
            inside += marks[dip];
            double low_drag = 0.0;
            double high_drag = 0.0;
            for (embed_word lane = pair->first.before; lane <= pair->second.after; lane += 1u)
            {
                const double drag = ripple_at(fine.points, fine.count, squares, lane).drag;
                low_drag = ((lane == pair->first.before) || (drag < low_drag)) ? drag : low_drag;
                high_drag = ((lane == pair->first.before) || (drag > high_drag)) ? drag : high_drag;
            }
            if (low_drag < 0.0)
            {
                back += 1;
            }
            else if (high_drag >= rate)
            {
                spin += 1;
            }
            else
            {
                neither += 1;
                neither_max = (high_drag > neither_max) ? high_drag : neither_max;
            }
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal_signed(output_line, (long long)at);
            mmgr_line_put(output_line, " done, ");
            mmgr_line_decimal(output_line, pulses_gathered.count, 1u);
            mmgr_line_put(output_line, " pulses so far");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(found.values, platform_place_g_program_owner);
        platform_cell_released(idx.values, platform_place_g_program_owner);
        platform_cell_released(marks, platform_place_g_program_owner);
        platform_cell_released(squares, platform_place_g_program_owner);
        platform_cell_released(fine.points, platform_place_g_program_owner);
    }
    // The gather is whole, and it gives its count. The pulses last for this call alone: the temporary tier
    Pulses pulses;
    // The count of a gather fits the memory of the machine, because the gather holds it.
    pulses.count = (embed_word)pulses_gathered.count;
    pulses.capacity = pulses.count;
    pulses.values = (Pulse *)map_memory(platform_cell_taken((pulses.count + 1u) * EMBED_SIZEOF(Pulse),
                                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word pulse = 0u; pulse < pulses.count; pulse += 1u)
    {
        if (platform_array_read(&pulses_gathered, pulse, &pulses.values[pulse]) == 0)
        {
            zeta_stop("the gather of pulses did not read");
        }
    }
    platform_array_ended(&pulses_gathered);
    embed_i64 against = 0;
    for (embed_word pulse = 0u; pulse < pulses.count; pulse += 1u)
    {
        against += (pulses.values[pulse].sign < 0.0) ? 1 : 0;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  pulses past the clock, delta theta' under 1: ");
        mmgr_line_decimal(output_line, (unsigned long long)pulses.count, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal_signed(output_line, (long long)against);
        mmgr_line_put(output_line, " turning against theta and ");
        mmgr_line_decimal_signed(output_line, (long long)pulses.count - (long long)against);
        mmgr_line_put(output_line, " with it");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "against the single pole", 40u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "10/50/90", 26u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    static const char *const LABELS[6] = {
        "delta theta', under 1 past the clock",   "peak twist times delta, pole 1",
        "loop diameter low over 1/delta, pole 1", "loop diameter high over 1/delta, pole 1",
        "swell lead over trail, pole 1",          "turn over 2 atan(4), pole 1"};
    for (int label = 0; label < 6; label += 1)
    {
        Doubles values = {EMBED_NULL, 0u, 0u};
        // The list takes one value a pulse. It lasts for this pass alone: the temporary tier
        doubles_taken(&values, pulses.count, PLATFORM_TIER_TEMPORARY);
        for (embed_word pulse = 0u; pulse < pulses.count; pulse += 1u)
        {
            const Pulse *const one = &pulses.values[pulse];
            const double fields[6] = {one->clock_delta, one->peak, one->loop_low, one->loop_high, one->egg, one->turn};
            doubles_push(&values, fields[label]);
        }
        char text[128];
        if (values.count > 0u)
        {
            deciles_text(&values, 3u, 8u, text, EMBED_SIZEOF(text));
        }
        else
        {
            VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
            mmgr_line_put(&buffer_line, "-");
            (void)mmgr_line_finish(&buffer_line);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, LABELS[label], 40u);
            mmgr_line_put(output_line, " ");
            mmgr_line_put_right(output_line, text, 26u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(values.values, platform_place_g_program_owner);
    }
    const double miss_count = (double)((misses > 1) ? misses : 1);
    const double point_count = (double)((total > 1) ? total : 1);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  misses ");
        mmgr_line_decimal_signed(output_line, (long long)misses);
        mmgr_line_put(output_line, ", inside a pulse ");
        mmgr_line_decimal_signed(output_line, (long long)inside);
        mmgr_line_put(output_line, " (");
        mmgr_line_fixed(output_line, (100.0 * (double)inside) / miss_count, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, "); the pulses cover ");
        mmgr_line_fixed(output_line, (100.0 * (double)covered) / point_count, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, " of the fine points");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  each miss across its two zeros: the clock runs back ");
        mmgr_line_decimal_signed(output_line, (long long)back);
        mmgr_line_put(output_line, ", spins past ");
        mmgr_line_fixed(output_line, rate, 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " theta' ");
        mmgr_line_decimal_signed(output_line, (long long)spin);
        mmgr_line_put(output_line, ", neither ");
        mmgr_line_decimal_signed(output_line, (long long)neither);
        mmgr_line_put(output_line, " (the max drag among them ");
        mmgr_line_fixed(output_line, neither_max, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " theta')");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(pulses.values, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}

/* ---------------------------------------------------------------- the sources */

/** @brief The bands of delta theta' and the harmonic cuts of the source mode. */
#define SOURCE_BAND_COUNT 5
static const double SOURCE_BANDS[SOURCE_BAND_COUNT] = {0.25, 0.5, 1.0, 2.0, 4.0};
#define SOURCE_HARMONIC_COUNT 7
static const embed_i64 SOURCE_HARMONICS[SOURCE_HARMONIC_COUNT] = {2, 3, 4, 6, 10, 20, 40};

/**
 * @brief |F_k(t)|, F cut to its first k harmonics, the sum over n to k of n^(-1/2) exp(-i t ln n).
 *
 * @param[in] time      t.
 * @param[in] harmonics k.
 * @return              The size.
 */
static double harmonic_size(double time, embed_i64 harmonics)
{
    Sum re = {0.0, 0.0};
    Sum im = {0.0, 0.0};
    for (embed_i64 term = 1; term <= harmonics; term += 1)
    {
        sum_add(&re, arith_cos(time * arith_log((double)term)) / arith_root((double)term));
    }
    for (embed_i64 term = 1; term <= harmonics; term += 1)
    {
        sum_add(&im, arith_sin(time * arith_log((double)term)) / arith_root((double)term));
    }
    return py_hypot(sum_value(&re), sum_value(&im));
}

/** @brief Lambda(n): ln p where n is a power of the prime p, else 0. */
static double mangoldt(embed_i64 value)
{
    for (embed_i64 prime = 2; prime <= value; prime += 1)
    {
        if ((value % prime) == 0)
        {
            embed_i64 rest = value;
            while ((rest % prime) == 0)
            {
                rest /= prime;
            }
            return (rest == 1) ? arith_log((double)prime) : 0.0;
        }
    }
    return 0.0;
}

/**
 * @brief The density of the sources, read from F'/F cut at k.
 *
 * @param[in] time      t.
 * @param[in] harmonics k.
 * @return              The density.
 * @note The density is -(sum over n to k of Lambda(n) n^(-1/2) cos(t ln n)).
 * @note These are the lines that log F shares with log zeta for every n to N.
 */
static double source_density(double time, embed_i64 harmonics)
{
    Sum total = {0.0, 0.0};
    for (embed_i64 term = 2; term <= harmonics; term += 1)
    {
        sum_add(&total, (mangoldt(term) * arith_cos(time * arith_log((double)term))) / arith_root((double)term));
    }
    return -sum_value(&total);
}

/** @brief A source of a pulse: its t, its delta, and delta theta'. */
typedef struct
{
    double time;        /**< Gamma. */
    double delta;       /**< delta, with its side. */
    double clock_delta; /**< |delta| theta'. */
} Source;

/** @brief Whether a time falls in the fifth of a measure at a cut. */
static int in_fifth(double time, embed_i64 harmonics, double cut, int lowest)
{
    return lowest ? (harmonic_size(time, harmonics) <= cut) : (source_density(time, harmonics) >= cut);
}

/**
 * @brief The share of the dips and of the sources past the clock in a fifth of a measure, one row a cut.
 *
 * @param[in] sample The times of the sample [BORROWS].
 * @param[in] dips   The times of the dips [BORROWS].
 * @param[in] near   The times of the sources past the clock [BORROWS].
 * @param[in] lowest 1 for the lowest fifth of |F_k|, 0 for the highest fifth of the density.
 */
static void fifth_rows(const Doubles *sample, const Doubles *dips, const Doubles *near, int lowest)
{
    for (int harmonic = 0; harmonic < SOURCE_HARMONIC_COUNT; harmonic += 1)
    {
        const embed_i64 harmonics = SOURCE_HARMONICS[harmonic];
        Doubles measured = {EMBED_NULL, 0u, 0u};
        // The list takes one value a time of the sample. It lasts for this pass alone: the temporary tier
        doubles_taken(&measured, sample->count, PLATFORM_TIER_TEMPORARY);
        for (embed_word at = 0u; at < sample->count; at += 1u)
        {
            doubles_push(&measured, lowest ? harmonic_size(sample->values[at], harmonics)
                                           : source_density(sample->values[at], harmonics));
        }
        const embed_word place_at = lowest ? (sample->count / 5u) : ((4u * sample->count) / 5u);
        const double cut = sorted_at(measured.values, measured.count, place_at);
        platform_cell_released(measured.values, platform_place_g_program_owner);
        embed_i64 hit_dips = 0;
        for (embed_word at = 0u; at < dips->count; at += 1u)
        {
            hit_dips += in_fifth(dips->values[at], harmonics, cut, lowest) ? 1 : 0;
        }
        embed_i64 hit_near = 0;
        for (embed_word at = 0u; at < near->count; at += 1u)
        {
            hit_near += in_fifth(near->values[at], harmonics, cut, lowest) ? 1 : 0;
        }
        const double dip_count = (double)((dips->count > 0u) ? dips->count : 1u);
        const double near_count = (double)((near->count > 0u) ? near->count : 1u);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)harmonics);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 10u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, cut, 4u, 16u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)hit_dips);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 14u);
            }
            mmgr_line_put(output_line, " (");
            mmgr_line_fixed(output_line, (100.0 * (double)hit_dips) / dip_count, 1u, 5u, EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_put(output_line, ") ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)hit_near);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 16u);
            }
            mmgr_line_put(output_line, " (");
            mmgr_line_fixed(output_line, (100.0 * (double)hit_near) / near_count, 1u, 5u, EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_put(output_line, ")");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

/**
 * @brief Each local minimum of |F| as a source, a zero of F at t* = gamma + i delta.
 *
 * @param[in] binary The device program [BORROWS].
 * @param[in] base   The first cell.
 * @param[in] count  The cells.
 * @param[in] rate   The points a zero.
 * @return           0 where every host check passes, else 1.
 * @note Gamma is where |F| is least, and |delta| = |F| / |F'|, with its side the sign of the twist there. The code
 *       reads the sources a zero of Z by delta theta', and their gammas, locked on the beats ln(n / m).
 * @note It also cuts F to its first k harmonics. It reads the dents of that cut against the dips of the misses and the
 *       sources past the clock. That is the share of each in the lowest fifth of |F_k|, a fifth where the harmonics
 * place no source.
 */
static int main_source(const char *binary, embed_i64 base, embed_i64 count, double rate)
{
    TuringConstants constants;
    turing_constants(&constants);
    PlatformArray sources_gathered;
    PlatformArray dips_gathered;
    PlatformArray sample_gathered;
    gathered_begun(&sources_gathered, EMBED_SIZEOF(Source));
    gathered_begun(&dips_gathered, EMBED_SIZEOF(double));
    gathered_begun(&sample_gathered, EMBED_SIZEOF(double));
    embed_i64 zeros_total = 0;
    embed_i64 failed = 0;
    static const embed_i64 UNIFORM[1] = {1};
    for (embed_i64 at = base; at < (base + count); at += 1)
    {
        const double rise = turing_rises(at);
        const embed_i64 fine_p = fine_bits(rate, rise);
        const embed_i64 step = coarse_step(fine_p, rate, rise);
        Listing fine;
        failed += run_listed(binary, &constants, at, fine_p, 1, &fine);
        // The count of zeros fits a machine integer.
        zeros_total += (embed_i64)zero_count(fine.points, fine.count);
        double *const squares = squares_of(at, fine.count);
        const double dt = TWO_PI * (squares[1] - squares[0]);
        for (embed_word lane = 1u; (lane + 1u) < fine.count; lane += 1u)
        {
            const Complex w = fine.points[lane].w;
            if (!minimum_at(fine.points, lane))
            {
                continue;
            }
            const double clock = 0.5 * arith_log(squares[lane]);
            const Complex f_rel =
                (c_abs(w) != 0.0) ? c_div(derivative_at(fine.points, lane, dt, clock), w) : cx(0.0, 0.0);
            if (c_zero(f_rel))
            {
                continue;
            }
            const double delta = arith_copysign(1.0 / c_abs(f_rel), f_rel.im);
            Source source;
            source.time = TWO_PI * squares[lane];
            source.delta = delta;
            source.clock_delta = arith_abs(delta) * clock;
            gathered_put(&sources_gathered, &source);
        }
        for (embed_word lane = 0u; lane < fine.count; lane += 64u)
        {
            const double time = TWO_PI * squares[lane];
            gathered_put(&sample_gathered, &time);
        }
        Places idx = {EMBED_NULL, 0u, 0u};
        comb_indices(fine.count, step, UNIFORM, 1u, &idx);
        Misses found;
        misses_on(&idx, fine.points, fine.count, &found);
        for (embed_word miss = 0u; miss < found.count; miss += 1u)
        {
            const double time = TWO_PI * squares[dip_of(fine.points, &found.values[miss])];
            gathered_put(&dips_gathered, &time);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal_signed(output_line, (long long)at);
            mmgr_line_put(output_line, " done, ");
            mmgr_line_decimal(output_line, sources_gathered.count, 1u);
            mmgr_line_put(output_line, " sources so far");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(found.values, platform_place_g_program_owner);
        platform_cell_released(idx.values, platform_place_g_program_owner);
        platform_cell_released(squares, platform_place_g_program_owner);
        platform_cell_released(fine.points, platform_place_g_program_owner);
    }
    // The gathers are whole, and each gives its count. Each list lasts for this call alone: the temporary tier
    Doubles dips;
    Doubles sample;
    doubles_gathered(&dips_gathered, &dips, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&sample_gathered, &sample, PLATFORM_TIER_TEMPORARY);
    // The count of a gather fits the memory of the machine, because the gather holds it.
    const embed_word source_count = (embed_word)sources_gathered.count;
    Source *const sources = (Source *)map_memory(platform_cell_taken(
        (source_count + 1u) * EMBED_SIZEOF(Source), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < source_count; at += 1u)
    {
        if (platform_array_read(&sources_gathered, at, &sources[at]) == 0)
        {
            zeta_stop("the gather of sources did not read");
        }
    }
    platform_array_ended(&sources_gathered);
    const double zeros = (double)((zeros_total > 1) ? zeros_total : 1);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  zeros of Z ");
        mmgr_line_decimal_signed(output_line, (long long)zeros_total);
        mmgr_line_put(output_line, ", sources ");
        mmgr_line_decimal(output_line, (unsigned long long)source_count, 1u);
        mmgr_line_put(output_line, ", ");
        mmgr_line_fixed(output_line, (double)source_count / zeros, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " a zero; Langer's count for a sum to ln N, one source each two zeros");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "delta theta' under", 26u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "sources", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "a zero", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "back share", 10u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (int band = 0; band < SOURCE_BAND_COUNT; band += 1)
    {
        embed_word inside = 0u;
        embed_word back = 0u;
        for (embed_word at = 0u; at < source_count; at += 1u)
        {
            if (sources[at].clock_delta < SOURCE_BANDS[band])
            {
                inside += 1u;
                back += (sources[at].delta < 0.0) ? 1u : 0u;
            }
        }
        char label[32];
        py_repr(SOURCE_BANDS[band], 1, label, EMBED_SIZEOF(label));
        const double inside_count = (double)((inside > 0u) ? inside : 1u);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, label, 26u);
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_columns(output_line, (unsigned long long)inside, 10u);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (double)inside / zeros, 4u, 10u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (100.0 * (double)back) / inside_count, 1u, 9u, EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    Doubles near = {EMBED_NULL, 0u, 0u};
    // The list takes some of the sources. It lasts for this call alone: the temporary tier
    doubles_taken(&near, source_count, PLATFORM_TIER_TEMPORARY);
    for (embed_word at = 0u; at < source_count; at += 1u)
    {
        if (sources[at].clock_delta < 1.0)
        {
            doubles_push(&near, sources[at].time);
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the lock of the sources past the clock, ");
        mmgr_line_decimal(output_line, (unsigned long long)near.count, 1u);
        mmgr_line_put(output_line, ", on each beat of |F|^2");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    lock_rows(&near);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "harmonics", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "lowest fifth at", 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "misses in it", 22u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "sources past the clock", 24u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    fifth_rows(&sample, &dips, &near, 1);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "lines to", 10u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "highest fifth at", 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "misses in it", 22u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "sources past the clock", 24u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    fifth_rows(&sample, &dips, &near, 0);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(sources, platform_place_g_program_owner);
    platform_cell_released(dips.values, platform_place_g_program_owner);
    platform_cell_released(sample.values, platform_place_g_program_owner);
    platform_cell_released(near.values, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}

/* ---------------------------------------------------------------- the primes */

/**
 * @brief Lambda(n) for every n to the top, by a sieve: ln p at each power of each prime p, else 0.
 *
 * @param[in] top The top.
 * @return        The values, top + 1 of them [OWNS].
 */
static double *sieve_mangoldt(embed_i64 top)
{
    // The top is a small count, and a negative top holds no values.
    const embed_word size = (embed_word)((top > 0) ? top : 0) + 1u;
    // The weights last past this call until the caller gives them back. No call below the caller holds that life: the
    // persistent tier
    double *const out = (double *)map_memory(platform_cell_cleared(
        size + 1u, EMBED_SIZEOF(double), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    unsigned char *const composite = (unsigned char *)map_memory(
        platform_cell_cleared(size + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word prime = 2u; prime < size; prime += 1u)
    {
        if (composite[prime] != 0u)
        {
            continue;
        }
        for (embed_word multiple = prime * prime; multiple < size; multiple += prime)
        {
            composite[multiple] = 1u;
        }
        for (embed_word power = prime; power < size; power *= prime)
        {
            out[power] = arith_log((double)prime);
        }
    }
    platform_cell_released(composite, platform_place_g_program_owner);
    return out;
}

/** @brief The product of two residues modulo m below 2^63, with no overflow. */
static embed_u64 mul_mod(embed_u64 left, embed_u64 right, embed_u64 modulus)
{
    if (modulus <= 0xFFFFFFFFu)
    {
        return (left * right) % modulus;
    }
    embed_u64 result = 0u;
    embed_u64 base = left % modulus;
    embed_u64 rest = right;
    while (rest > 0u)
    {
        if ((rest & 1u) != 0u)
        {
            result = (result + base) % modulus;
        }
        base = (base + base) % modulus;
        rest >>= 1u;
    }
    return result;
}

/** @brief A power of a residue modulo m, as pow(a, e, m) of Python takes it. */
static embed_u64 pow_mod(embed_u64 base, embed_u64 exponent, embed_u64 modulus)
{
    embed_u64 result = 1u % modulus;
    embed_u64 square = base % modulus;
    embed_u64 rest = exponent;
    while (rest > 0u)
    {
        if ((rest & 1u) != 0u)
        {
            result = mul_mod(result, square, modulus);
        }
        square = mul_mod(square, square, modulus);
        rest >>= 1u;
    }
    return result;
}

/** @brief The verdicts of Proth. */
typedef enum
{
    PROTH_UNREACHED,
    PROTH_PRIME,
    PROTH_COMPOSITE,
    PROTH_INCONCLUSIVE
} ProthVerdict;

/**
 * @brief The certificate of Proth for n where his theorem reaches it, as proth_form and proth_prime of twiddle_proof.
 *
 * @param[in] value n.
 * @return          The verdict.
 * @note n = k 2^m + 1 with k odd and k below 2^m. A witness a with a^((n-1)/2) = -1 proves n prime, by Proth. An a with
 *       a^((n-1)/2) neither 1 nor -1 proves it composite, by Fermat. The code tries the witnesses 2 to 999.
 */
static ProthVerdict proth_verdict(embed_u64 value)
{
    if ((value < 3u) || ((value % 2u) == 0u))
    {
        return PROTH_UNREACHED;
    }
    embed_u64 odd = value - 1u;
    unsigned power = 0u;
    while ((odd % 2u) == 0u)
    {
        odd /= 2u;
        power += 1u;
    }
    if ((power < 64u) && (odd >= (1ULL << power)))
    {
        return PROTH_UNREACHED;
    }
    const embed_u64 half = (value - 1u) / 2u;
    for (embed_u64 candidate = 2u; candidate < 1000u; candidate += 1u)
    {
        const embed_u64 lifted = pow_mod(candidate, half, value);
        if (lifted == (value - 1u))
        {
            return PROTH_PRIME;
        }
        if (lifted != 1u)
        {
            return PROTH_COMPOSITE;
        }
    }
    return PROTH_INCONCLUSIVE;
}

/** @brief The whole square root of n, as math.isqrt of Python takes it. */
static embed_u64 whole_root(embed_u64 value)
{
    // The value is far below 2^52. The root of the double is near, and the loops correct it.
    embed_u64 root = (embed_u64)arith_root((double)value);
    while ((root * root) > value)
    {
        root -= 1u;
    }
    while (((root + 1u) * (root + 1u)) <= value)
    {
        root += 1u;
    }
    return root;
}

/**
 * @brief Puts each zero of Z on the fine lattice into a gather. Its t comes from the chord between the two certified
 *        points on each side of it.
 */
static void zeros_located(const MapPoint *fine, embed_word count, const double *squares, PlatformArray *out)
{
    Zeros zeros = {EMBED_NULL, 0u};
    zeros_of(fine, count, &zeros, EMBED_NULL);
    for (embed_word at = 0u; at < zeros.count; at += 1u)
    {
        const double za = fine[zeros.values[at].before].z;
        const double zb = fine[zeros.values[at].after].z;
        const double ta = TWO_PI * squares[zeros.values[at].before];
        const double tb = TWO_PI * squares[zeros.values[at].after];
        const double located = (za != zb) ? (ta + (((tb - ta) * za) / (za - zb))) : ((ta + tb) / 2.0);
        gathered_put(out, &located);
    }
    platform_cell_released(zeros.values, platform_place_g_program_owner);
}

/**
 * @brief The sources locked on ln n for every n to N, and the primes past N read from the certified zeros.
 *
 * @param[in] binary The device program [BORROWS].
 * @param[in] base   The first cell.
 * @param[in] count  The cells.
 * @param[in] rate   The points a zero.
 * @return           0 where every host check passes, else 1.
 * @note log F has the Dirichlet coefficients of zeta to N. The lock is Lambda(n) n^(-1/2), which is 0 at every n that
 *       is not a prime power. This reads back what F comes from, and checks that the code places the sources right.
 * @note By Landau, the zeros of Z in [T1, T2] sum to -((T2 - T1) / 2 pi) Lambda(x) / sqrt(x) for every x > 1. With a
 *       Hann taper w, D(x) = -(4 pi / (T2 - T1)) sqrt(x) sum of w cos(gamma ln x) reads Lambda(x). Each integer
 *       stands apart while x is under (T2 - T1) / 4 pi.
 * @note The code calls each x that reads past ln 2 / 2 a prime power. The sieve grades the calls, and the witness of
 *       Proth proves every one that his theorem reaches. The code reads the sum of D to x against psi(x).
 */
static int main_primes(const char *binary, embed_i64 base, embed_i64 count, double rate)
{
    TuringConstants constants;
    turing_constants(&constants);
    PlatformArray sources_gathered;
    PlatformArray gammas_gathered;
    gathered_begun(&sources_gathered, EMBED_SIZEOF(double));
    gathered_begun(&gammas_gathered, EMBED_SIZEOF(double));
    embed_i64 failed = 0;
    embed_i64 top_n = 0;
    for (embed_i64 at = base; at < (base + count); at += 1)
    {
        const double rise = turing_rises(at);
        const embed_i64 fine_p = fine_bits(rate, rise);
        Listing fine;
        failed += run_listed(binary, &constants, at, fine_p, 1, &fine);
        double *const squares = squares_of(at, fine.count);
        const double dt = TWO_PI * (squares[1] - squares[0]);
        for (embed_word lane = 1u; (lane + 1u) < fine.count; lane += 1u)
        {
            const Complex w = fine.points[lane].w;
            if (!minimum_at(fine.points, lane) || (c_abs(w) == 0.0))
            {
                continue;
            }
            const double clock = 0.5 * arith_log(squares[lane]);
            const Complex f_rel = c_div(derivative_at(fine.points, lane, dt, clock), w);
            if (!c_zero(f_rel) && ((clock / c_abs(f_rel)) < 1.0))
            {
                const double time = TWO_PI * squares[lane];
                gathered_put(&sources_gathered, &time);
            }
        }
        zeros_located(fine.points, fine.count, squares, &gammas_gathered);
        top_n = (at > top_n) ? at : top_n;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cell ");
            mmgr_line_decimal_signed(output_line, (long long)at);
            mmgr_line_put(output_line, " done, ");
            mmgr_line_decimal(output_line, sources_gathered.count, 1u);
            mmgr_line_put(output_line, " sources and ");
            mmgr_line_decimal(output_line, gammas_gathered.count, 1u);
            mmgr_line_put(output_line, " zeros so far");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(squares, platform_place_g_program_owner);
        platform_cell_released(fine.points, platform_place_g_program_owner);
    }
    // The gathers are whole, and each gives its count. Each list lasts for this call alone: the temporary tier
    Doubles sources;
    Doubles gammas;
    doubles_gathered(&sources_gathered, &sources, PLATFORM_TIER_TEMPORARY);
    doubles_gathered(&gammas_gathered, &gammas, PLATFORM_TIER_TEMPORARY);
    double *const lam_n = sieve_mangoldt(top_n);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the wave origins: ");
        mmgr_line_decimal(output_line, (unsigned long long)sources.count, 1u);
        mmgr_line_put(output_line, " sources, locked on ln n for n from 2 to N = ");
        mmgr_line_decimal_signed(output_line, (long long)top_n);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    Doubles power_z = {EMBED_NULL, 0u, 0u};
    Doubles other_z = {EMBED_NULL, 0u, 0u};
    Doubles ratio = {EMBED_NULL, 0u, 0u};
    Doubles power_directions = {EMBED_NULL, 0u, 0u};
    // Each list takes one value a term at most, and the terms run from 2 to N. Each lasts for this call alone: the
    // temporary tier. N is a small count of cells
    const embed_word terms = (top_n > 1) ? (embed_word)(top_n - 1) : 0u;
    doubles_taken(&power_z, terms, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&other_z, terms, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&ratio, terms, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&power_directions, terms, PLATFORM_TIER_TEMPORARY);
    for (embed_i64 term = 2; term <= top_n; term += 1)
    {
        const Lock lock = rayleigh(&sources, arith_log((double)term));
        if (lam_n[term] > 0.0)
        {
            doubles_push(&power_z, lock.z);
            doubles_push(&power_directions, lock.direction);
            doubles_push(&ratio, lock.length / (lam_n[term] / arith_root((double)term)));
        }
        else
        {
            doubles_push(&other_z, lock.z);
        }
    }
    // The code compares each side by its highest and its middle. Below N = 6 every n is a prime power, and no other n
    // has a lock
    if ((power_z.count == 0u) || (other_z.count == 0u))
    {
        zeta_stop("the cells reach too few n to lock both the prime powers and the other n");
    }
    double cut = other_z.values[0];
    for (embed_word at = 1u; at < other_z.count; at += 1u)
    {
        cut = (other_z.values[at] > cut) ? other_z.values[at] : cut;
    }
    double least = power_z.values[0];
    embed_i64 locked = 0;
    embed_i64 opposed = 0;
    for (embed_word at = 0u; at < power_z.count; at += 1u)
    {
        least = (power_z.values[at] < least) ? power_z.values[at] : least;
        locked += (power_z.values[at] > cut) ? 1 : 0;
        opposed += (arith_abs(power_directions.values[at] - 180.0) <= 30.0) ? 1 : 0;
    }
    const embed_word power_count = power_z.count;
    const embed_word other_count = other_z.count;
    const double power_middle = sorted_place(&power_z, power_count / 2u);
    const double other_middle = sorted_place(&other_z, other_count / 2u);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  prime powers ");
        mmgr_line_decimal(output_line, (unsigned long long)power_count, 1u);
        mmgr_line_put(output_line, ": z least ");
        mmgr_line_fixed(output_line, least, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", median ");
        mmgr_line_fixed(output_line, power_middle, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, "; others ");
        mmgr_line_decimal(output_line, (unsigned long long)other_count, 1u);
        mmgr_line_put(output_line, ": z max ");
        mmgr_line_fixed(output_line, cut, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", median ");
        mmgr_line_fixed(output_line, other_middle, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  prime powers locked past every other n: ");
        mmgr_line_decimal_signed(output_line, (long long)locked);
        mmgr_line_put(output_line, " of ");
        mmgr_line_decimal(output_line, (unsigned long long)power_count, 1u);
        mmgr_line_put(output_line, "; at 180 +- 30 degrees: ");
        mmgr_line_decimal_signed(output_line, (long long)opposed);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    doubles_sort(&ratio);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  R over Lambda(n) n^(-1/2) across the prime powers, 10/50/90: ");
        mmgr_line_fixed(output_line, ratio.values[ratio.count / 10u], 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, ratio.values[ratio.count / 2u], 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, ratio.values[(9u * ratio.count) / 10u], 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the zeros located give the zeros' range, and cells with none give no range
    if (gammas.count == 0u)
    {
        zeta_stop("the cells hold no zero to range");
    }
    double t_low = gammas.values[0];
    double t_high = gammas.values[0];
    for (embed_word at = 1u; at < gammas.count; at += 1u)
    {
        t_low = (gammas.values[at] < t_low) ? gammas.values[at] : t_low;
        t_high = (gammas.values[at] > t_high) ? gammas.values[at] : t_high;
    }
    const double span = t_high - t_low;
    // The reach is a small positive count.
    const embed_i64 reach = (embed_i64)(span / (4.0 * PI_DOUBLE));
    double *const lam = sieve_mangoldt(reach);
    double *const weights = (double *)map_memory(platform_cell_taken(
        (gammas.count + 1u) * EMBED_SIZEOF(double), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < gammas.count; at += 1u)
    {
        weights[at] = arith_pow(arith_sin((PI_DOUBLE * (gammas.values[at] - t_low)) / span), 2.0);
    }
    const double scale = (4.0 * PI_DOUBLE) / span;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the primes past N: ");
        mmgr_line_decimal(output_line, (unsigned long long)gammas.count, 1u);
        mmgr_line_put(output_line, " zeros in [");
        mmgr_line_fixed(output_line, t_low, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", ");
        mmgr_line_fixed(output_line, t_high, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, "], each integer apart to ");
        mmgr_line_decimal_signed(output_line, (long long)reach);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // The reach is a small positive count.
    double *const reading =
        (double *)map_memory(platform_cell_cleared((embed_word)((reach > 0) ? reach : 0) + 2u, EMBED_SIZEOF(double),
                                                   platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_i64 integer = 2; integer <= reach; integer += 1)
    {
        const double lx = arith_log((double)integer);
        double total = 0.0;
        for (embed_word at = 0u; at < gammas.count; at += 1u)
        {
            total += weights[at] * arith_cos(gammas.values[at] * lx);
        }
        reading[integer] = ((-scale) * arith_root((double)integer)) * total;
        if ((integer % 500) == 0)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    read to ");
            mmgr_line_decimal_signed(output_line, (long long)integer);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    const double threshold = arith_log(2.0) / 2.0;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "x", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "truth", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "called", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "right", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "false", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "missed", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "D / Lambda", 12u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const embed_i64 bands[4][2] = {
        {2, top_n}, {top_n + 1, (reach < 1000) ? reach : 1000}, {1001, (reach < 2000) ? reach : 2000}, {2001, reach}};
    for (int band = 0; band < 4; band += 1)
    {
        const embed_i64 low = bands[band][0];
        const embed_i64 high = bands[band][1];
        if (low > high)
        {
            continue;
        }
        embed_i64 truth = 0;
        embed_i64 called = 0;
        embed_i64 right = 0;
        Doubles ratios = {EMBED_NULL, 0u, 0u};
        // The list takes one value an integer of the band at most. It lasts for this pass alone: the temporary tier.
        // The band is a small count of integers, and low is not above high
        doubles_taken(&ratios, (embed_word)(high - low) + 1u, PLATFORM_TIER_TEMPORARY);
        for (embed_i64 integer = low; integer <= high; integer += 1)
        {
            const int is_power = lam[integer] > 0.0;
            const int is_called = reading[integer] > threshold;
            truth += is_power ? 1 : 0;
            called += is_called ? 1 : 0;
            right += (is_called && is_power) ? 1 : 0;
            if (is_power)
            {
                doubles_push(&ratios, reading[integer] / lam[integer]);
            }
        }
        char label[48];
        {
            VerbaLinea buffer_line = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_decimal_signed(&buffer_line, (long long)low);
            mmgr_line_put(&buffer_line, " to ");
            mmgr_line_decimal_signed(&buffer_line, (long long)high);
            (void)mmgr_line_finish(&buffer_line);
        }
        const double middle = (ratios.count > 0u) ? sorted_place(&ratios, ratios.count / 2u) : 0.0;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put_columns(output_line, label, 14u);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)truth);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)called);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)right);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)(called - right));
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)(truth - right));
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, middle, 3u, 12u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(ratios.values, platform_place_g_program_owner);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  every wrong call: ");
        platform_line_out_ended();
    }
    int first_wrong = 1;
    for (embed_i64 integer = 2; integer <= reach; integer += 1)
    {
        if ((reading[integer] > threshold) != (lam[integer] > 0.0))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, first_wrong ? "" : ", ");
                mmgr_line_decimal_signed(output_line, (long long)integer);
                mmgr_line_put(output_line, " (D ");
                mmgr_line_fixed(output_line, reading[integer], 3u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, ", Lambda ");
                mmgr_line_fixed(output_line, lam[integer], 3u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, ")");
                platform_line_out_ended();
            }
            first_wrong = 0;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    Doubles all_ratio = {EMBED_NULL, 0u, 0u};
    Doubles rest = {EMBED_NULL, 0u, 0u};
    // Each list takes one value an integer at most, and the integers run from 2 to the reach. Each lasts for this call
    // alone: the temporary tier. The reach is a small count
    const embed_word integers = (reach > 1) ? (embed_word)(reach - 1) : 0u;
    doubles_taken(&all_ratio, integers, PLATFORM_TIER_TEMPORARY);
    doubles_taken(&rest, integers, PLATFORM_TIER_TEMPORARY);
    for (embed_i64 integer = 2; integer <= reach; integer += 1)
    {
        if (lam[integer] > 0.0)
        {
            doubles_push(&all_ratio, reading[integer] / lam[integer]);
        }
        else
        {
            doubles_push(&rest, arith_abs(reading[integer]));
        }
    }
    doubles_sort(&all_ratio);
    doubles_sort(&rest);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  D / Lambda at the prime powers, 1/10/50/90/99: ");
        platform_line_out_ended();
    }
    static const double RATIO_PLACES[5] = {0.01, 0.1, 0.5, 0.9, 0.99};
    for (int at = 0; at < 5; at += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (at > 0) ? " " : "");
        mmgr_line_fixed(output_line, all_ratio.values[quantile_at(RATIO_PLACES[at], all_ratio.count)], 3u, 0u,
                        EMBED_FALSE);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "; |D| elsewhere, 50/90/99/max: ");
        platform_line_out_ended();
    }
    static const double REST_PLACES[4] = {0.5, 0.9, 0.99, 1.0};
    for (int at = 0; at < 4; at += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (at > 0) ? " " : "");
        mmgr_line_fixed(output_line, rest.values[quantile_at(REST_PLACES[at], rest.count)], 3u, 0u, EMBED_FALSE);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    embed_i64 proved_prime = 0;
    embed_i64 proved_composite = 0;
    embed_i64 proved_other = 0;
    embed_i64 disagree = 0;
    for (embed_i64 integer = top_n + 1; integer <= reach; integer += 1)
    {
        if (reading[integer] <= threshold)
        {
            continue;
        }
        // The calls are positive and far below 2^63.
        const ProthVerdict verdict = proth_verdict((embed_u64)integer);
        if (verdict == PROTH_UNREACHED)
        {
            continue;
        }
        proved_prime += (verdict == PROTH_PRIME) ? 1 : 0;
        proved_composite += (verdict == PROTH_COMPOSITE) ? 1 : 0;
        proved_other += (verdict == PROTH_INCONCLUSIVE) ? 1 : 0;
        int is_prime = lam[integer] > 0.0;
        // The divisors stay below the root of the call, a small count.
        const embed_i64 root = (embed_i64)whole_root((embed_u64)integer);
        for (embed_i64 divisor = 2; is_prime && (divisor <= root); divisor += 1)
        {
            is_prime = (integer % divisor) != 0;
        }
        if ((verdict == PROTH_PRIME) != is_prime)
        {
            disagree += 1;
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  calls past N that Proth reaches: ");
        mmgr_line_decimal_signed(output_line, (long long)proved_prime);
        mmgr_line_put(output_line, " proved prime, ");
        mmgr_line_decimal_signed(output_line, (long long)proved_composite);
        mmgr_line_put(output_line, " proved composite, ");
        mmgr_line_decimal_signed(output_line, (long long)proved_other);
        mmgr_line_put(output_line, " otherwise; ");
        mmgr_line_decimal_signed(output_line, (long long)disagree);
        mmgr_line_put(output_line, " against the sieve");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "x", 8u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "psi(x)", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "sum of D", 12u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "x", 12u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    static const embed_i64 PSI_AT[8] = {100, 300, 500, 1000, 1500, 2000, 2500, 3000};
    for (int at = 0; at < 8; at += 1)
    {
        const embed_i64 integer = PSI_AT[at];
        if (integer > reach)
        {
            continue;
        }
        Sum psi = {0.0, 0.0};
        Sum read = {0.0, 0.0};
        for (embed_i64 term = 2; term <= integer; term += 1)
        {
            sum_add(&psi, lam[term]);
        }
        for (embed_i64 term = 2; term <= integer; term += 1)
        {
            sum_add(&read, reading[term]);
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)integer);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_columns(output_line, linea_piece, 8u);
            }
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, sum_value(&psi), 2u, 12u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, sum_value(&read), 2u, 12u, EMBED_FALSE);
            mmgr_line_put(output_line, " ");
            {
                char linea_piece[24u];
                VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
                const embed_i64 linea_value = (embed_i64)((long long)integer);
                mmgr_line_decimal_signed(&linea_piece_line, linea_value);
                (void)mmgr_line_finish(&linea_piece_line);
                mmgr_line_put_right(output_line, linea_piece, 12u);
            }
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(lam_n, platform_place_g_program_owner);
    platform_cell_released(lam, platform_place_g_program_owner);
    platform_cell_released(weights, platform_place_g_program_owner);
    platform_cell_released(reading, platform_place_g_program_owner);
    platform_cell_released(sources.values, platform_place_g_program_owner);
    platform_cell_released(gammas.values, platform_place_g_program_owner);
    platform_cell_released(power_z.values, platform_place_g_program_owner);
    platform_cell_released(other_z.values, platform_place_g_program_owner);
    platform_cell_released(power_directions.values, platform_place_g_program_owner);
    platform_cell_released(ratio.values, platform_place_g_program_owner);
    platform_cell_released(all_ratio.values, platform_place_g_program_owner);
    platform_cell_released(rest.values, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}

/* ---------------------------------------------------------------- the twist */

/** @brief The reaches of the flags on the sources, and the names of the rules. */
#define TWIST_REACH_COUNT 3
static const double TWIST_REACH[TWIST_REACH_COUNT] = {0.5, 1.0, 2.0};
#define TWIST_RULE_COUNT 8
static const char *const TWIST_RULES[TWIST_RULE_COUNT] = {"reach 0.5",       "reach 1",          "reach 2",
                                                          "Hermite",         "the pole's model", "the pole's own",
                                                          "pole or Hermite", "every rule"};

/** @brief The places of the rules of Hermite and of the model among the rules. */
#define TWIST_HERMITE 3
#define TWIST_MODEL 4

/**
 * @brief Whether the relational model from one end crosses zero inside the step while the ends agree in sign.
 *
 * @param[in] w     w at the end.
 * @param[in] ratio F'/F at the end.
 * @param[in] z_end Z at the end.
 * @param[in] clock theta' at the end.
 * @param[in] t_end t at the end.
 * @param[in] t_a   t at the start of the step.
 * @param[in] t_b   t at the end of the step.
 * @return          1 where the model crosses zero.
 * @note The model takes F linear through its source: F(t) = F_e (1 + (F'/F)_e (t - t_e)). The carrier turns at
 *       theta', and R stays fixed. Spin, twist, swell and the level R / (2 |F|) each enter against the others.
 */
static int model_turns(Complex w, Complex ratio, double z_end, double clock, double t_end, double t_a, double t_b)
{
    const int samples = 32;
    const double rest = z_end - (2.0 * w.re);
    const int sign = z_end > 0.0;
    for (int sample = 1; sample < samples; sample += 1)
    {
        const double elapsed = (t_a + (((t_b - t_a) * sample) / samples)) - t_end;
        const Complex grown = c_plus_real(1.0, c_scale(ratio, elapsed));
        const Complex value = c_mul(c_mul(w, grown), cx(arith_cos(clock * elapsed), arith_sin(clock * elapsed)));
        if ((((2.0 * value.re) + rest) > 0.0) != sign)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Whether the cubic through Z and Z' at the two ends of a step changes sign inside it.
 *
 * @param[in] z_start      Z at the start.
 * @param[in] z_finish     Z at the end.
 * @param[in] slope_start  Z' at the start.
 * @param[in] slope_finish Z' at the end.
 * @param[in] width        The step in t.
 * @return                 1 where the cubic changes sign while its ends hold one sign.
 */
static int hermite_turns(double z_start, double z_finish, double slope_start, double slope_finish, double width)
{
    const int samples = 32;
    if ((z_start > 0.0) != (z_finish > 0.0))
    {
        return 0;
    }
    const double lean_start = slope_start * width;
    const double lean_finish = slope_finish * width;
    for (int sample = 1; sample < samples; sample += 1)
    {
        const double share = (double)sample / samples;
        const double square = arith_pow(share, 2.0);
        const double cube = arith_pow(share, 3.0);
        const double value =
            (((((2.0 * cube) - (3.0 * square)) + 1.0) * z_start) + (((cube - (2.0 * square)) + share) * lean_start)) +
            (((-2.0 * cube) + (3.0 * square)) * z_finish) + ((cube - square) * lean_finish);
        if ((value > 0.0) != (z_start > 0.0))
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief The stretch of t where a single pole at gamma + i delta passes the clock.
 *
 * @param[in]  source The pole.
 * @param[in]  clock  theta'.
 * @param[in]  rate   The rate.
 * @param[out] low    The start of the stretch [BORROWS].
 * @param[out] high   Its end [BORROWS].
 * @return            1 where the stretch exists.
 * @note Its twist is delta / (u^2 + delta^2), u = t - gamma. It falls below -theta' where delta < 0 and
 *       u^2 < |delta| / theta' - delta^2, the clock back. It passes (rate - 1) theta' where delta > 0 and
 *       u^2 < delta / ((rate - 1) theta') - delta^2, the clock a step of pi.
 */
static int pole_passes(Complex source, double clock, double rate, double *low, double *high)
{
    const double delta = source.im;
    double room = -1.0;
    if (delta < 0.0)
    {
        room = (-delta / clock) - (delta * delta);
    }
    else if (rate > 1.0)
    {
        room = (delta / ((rate - 1.0) * clock)) - (delta * delta);
    }
    if (room <= 0.0)
    {
        return 0;
    }
    const double half = arith_root(room);
    *low = source.re - half;
    *high = source.re + half;
    return 1;
}

/** @brief The cross product of the second less the first and the third less the first. */
static double side_of(Complex first, Complex second, Complex third)
{
    return ((second.re - first.re) * (third.im - first.im)) - ((second.im - first.im) * (third.re - first.re));
}

/**
 * @brief The times a polyline crosses itself: each pair of its segments, not neighbors, that intersect.
 *
 * @param[in] path  The points [BORROWS].
 * @param[in] count How many.
 * @return          The count.
 */
static embed_i64 crossings_of(const Complex *path, embed_word count)
{
    embed_i64 crossings = 0;
    for (embed_word first = 0u; (first + 1u) < count; first += 1u)
    {
        for (embed_word second = first + 2u; (second + 1u) < count; second += 1u)
        {
            const Complex start = path[first];
            const Complex finish = path[first + 1u];
            const Complex other_start = path[second];
            const Complex other_finish = path[second + 1u];
            if (((side_of(start, finish, other_start) > 0.0) != (side_of(start, finish, other_finish) > 0.0)) &&
                ((side_of(other_start, other_finish, start) > 0.0) !=
                 (side_of(other_start, other_finish, finish) > 0.0)))
            {
                crossings += 1;
            }
        }
    }
    return crossings;
}

/** @brief theta(t) = (t / 2) ln(t / 2 pi) - t / 2 - pi / 8 + 1 / (48 t), in floating point. */
static double theta_at(double time)
{
    return ((((0.5 * time) * arith_log(time / TWO_PI)) - (0.5 * time)) - (PI_DOUBLE / 8.0)) + (1.0 / (48.0 * time));
}

/** @brief The figure of a window: the crossings in w, in F and in the portrait, and the runs of the signs of L. */
typedef struct
{
    embed_i64 in_w;        /**< The crossings of the track of w. */
    embed_i64 in_f;        /**< The crossings of the track of F. */
    char *signs;           /**< The signs of L, one a run [OWNS]. */
    embed_i64 in_portrait; /**< The crossings of (Z, Z' / theta'). */
} Shape;

/** @brief A list of shapes, taken once at the count of a whole gather. */
typedef struct
{
    Shape *values;       /**< The shapes [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the array holds. */
} Shapes;

/** @brief Z' = 2 Re(w (i theta' + F'/F)) at a point, the slope of the remainder left out. */
static double slope_at(const MapPoint *point, double clock)
{
    return 2.0 * c_mul(point->w, cx(point->ratio.re, point->ratio.im + clock)).re;
}

/**
 * @brief The figure over a window of fine points.
 *
 * @param[in]  fine    The fine points, with F'/F [BORROWS].
 * @param[in]  squares x^2 at each point [BORROWS].
 * @param[in]  low     The first point.
 * @param[in]  high    The last point.
 * @param[out] shapes  The gather that takes the figure [BORROWS].
 * @note It reads the crossings of the track of w, the plane of the walker. It reads those of the track of F, the frame
 *       that turns with the carrier. It reads the signs that the angular momentum L = Im(conj(w) w') runs through, one
 * a run. It reads the crossings of the phase portrait (Z, Z' / theta').
 */
static void figure_of(const MapPoint *fine, const double *squares, embed_word low, embed_word high,
                      PlatformArray *shapes)
{
    const embed_word count = (high - low) + 1u;
    Complex *const portrait = (Complex *)map_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(Complex), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    Complex *const track = (Complex *)map_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(Complex), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    Complex *const frame = (Complex *)map_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(Complex), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word lane = low; lane <= high; lane += 1u)
    {
        const double clock = 0.5 * arith_log(squares[lane]);
        portrait[lane - low] = cx(fine[lane].z, slope_at(&fine[lane], clock) / clock);
        track[lane - low] = fine[lane].w;
        const double phase = -theta_at(TWO_PI * squares[lane]);
        frame[lane - low] = c_mul(fine[lane].w, cx(arith_cos(phase), arith_sin(phase)));
    }
    // The signs last past this call until shapes_free gives them back. No call below the caller holds that life: the
    // persistent tier
    char *const signs =
        (char *)map_memory(platform_cell_taken(count + 2u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    embed_word sign_count = 0u;
    for (embed_word at = 0u; (at + 1u) < count; at += 1u)
    {
        const Complex conjugate = cx(track[at].re, -track[at].im);
        const double moment = c_mul(conjugate, c_sub(track[at + 1u], track[at])).im;
        const char sign = (moment > 0.0) ? '+' : '-';
        if ((moment != 0.0) && ((sign_count == 0u) || (signs[sign_count - 1u] != sign)))
        {
            signs[sign_count] = sign;
            sign_count += 1u;
        }
    }
    signs[sign_count] = '\0';
    Shape shape;
    shape.in_w = crossings_of(track, count);
    shape.in_f = crossings_of(frame, count);
    shape.signs = signs;
    shape.in_portrait = crossings_of(portrait, count);
    gathered_put(shapes, &shape);
    platform_cell_released(portrait, platform_place_g_program_owner);
    platform_cell_released(track, platform_place_g_program_owner);
    platform_cell_released(frame, platform_place_g_program_owner);
}

/** @brief Frees the signs and the array of a list of shapes. */
static void shapes_free(Shapes *shapes)
{
    for (embed_word at = 0u; at < shapes->count; at += 1u)
    {
        platform_cell_released(shapes->values[at].signs, platform_place_g_program_owner);
    }
    platform_cell_released(shapes->values, platform_place_g_program_owner);
}

/** @brief The slip at the dip of a miss, and what goes with it. */
typedef struct
{
    double depth;    /**< |Z| / (2 |F|). */
    double cosine;   /**< cos(phi). */
    double drag;     /**< The drag. */
    embed_i64 apart; /**< The zeros apart in fine steps. */
    double time;     /**< t at the dip. */
    double level;    /**< |R| / (2 |F|). */
} Slip;

/** @brief The order of two doubles, -1, 0 or 1. */
static int compare_doubles(double first, double second)
{
    return (first < second) ? -1 : ((first > second) ? 1 : 0);
}

/** @brief The order of two slips, field by field, as Python orders tuples. */
static int slip_order(const void *left, const void *right)
{
    const Slip *const first = (const Slip *)left;
    const Slip *const second = (const Slip *)right;
    int order = compare_doubles(first->depth, second->depth);
    order = (order != 0) ? order : compare_doubles(first->cosine, second->cosine);
    order = (order != 0) ? order : compare_doubles(first->drag, second->drag);
    if ((order == 0) && (first->apart != second->apart))
    {
        order = (first->apart < second->apart) ? -1 : 1;
    }
    order = (order != 0) ? order : compare_doubles(first->time, second->time);
    return (order != 0) ? order : compare_doubles(first->level, second->level);
}

/** @brief A list of complex numbers, taken once at the count of a whole gather. */
typedef struct
{
    Complex *values;     /**< The numbers [OWNS]. */
    embed_word count;    /**< How many. */
    embed_word capacity; /**< How many the array holds. */
} Complexes;

/** @brief The coupling zeta = 1 + (F'/F) / (i theta') at a fine point. */
static Complex coupling_at(const MapPoint *fine, const double *squares, embed_word lane)
{
    return c_plus_real(1.0, c_div(fine[lane].ratio, cx(0.0, 0.5 * arith_log(squares[lane]))));
}

/** @brief The distance of a coupling from 1, as abs(zeta - 1) of Python takes it. */
static double off_one(Complex value)
{
    return c_abs(cx(value.re - 1.0, value.im));
}

/** @brief The coupling farthest from 1 over a stretch of fine points, the first of equals. */
static Complex coupling_farthest(const MapPoint *fine, const double *squares, embed_word low, embed_word high)
{
    Complex best = coupling_at(fine, squares, low);
    double distance = off_one(best);
    for (embed_word lane = low + 1u; lane <= high; lane += 1u)
    {
        const Complex value = coupling_at(fine, squares, lane);
        const double here = off_one(value);
        if (here > distance)
        {
            best = value;
            distance = here;
        }
    }
    return best;
}

/** @brief A source placed by the step of Newton from a fine point, t - F/F'. */
static Complex newton_source(const MapPoint *fine, const double *squares, embed_word lane)
{
    return c_real_less(TWO_PI * squares[lane], c_div(cx(1.0, 0.0), fine[lane].ratio));
}

/**
 * @brief The rows of the figures of a set of windows: the crossings, and the four usual runs of the signs of L.
 *
 * @param[in] label The label [BORROWS].
 * @param[in] rows  The figures [BORROWS].
 */
static void shape_rows(const char *label, const Shapes *rows)
{
    const double count = (double)((rows->count > 0u) ? rows->count : 1u);
    embed_word in_w = 0u;
    embed_word in_f = 0u;
    embed_word in_portrait = 0u;
    const char **const keys = (const char **)map_memory(platform_cell_taken(
        (rows->count + 1u) * EMBED_SIZEOF(char *), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_i64 *const tallies = (embed_i64 *)map_memory(platform_cell_taken(
        (rows->count + 1u) * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word key_count = 0u;
    for (embed_word at = 0u; at < rows->count; at += 1u)
    {
        const Shape *const shape = &rows->values[at];
        in_w += (shape->in_w > 0) ? 1u : 0u;
        in_f += (shape->in_f > 0) ? 1u : 0u;
        in_portrait += (shape->in_portrait > 0) ? 1u : 0u;
        embed_word key = 0u;
        while ((key < key_count) &&
               (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = keys[key], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = shape->signs, .ci = EMBED_FALSE)))
        {
            key += 1u;
        }
        if (key == key_count)
        {
            keys[key_count] = shape->signs;
            tallies[key_count] = 0;
            key_count += 1u;
        }
        tallies[key] += 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the figure, ");
        mmgr_line_put(output_line, label);
        mmgr_line_put(output_line, " (");
        mmgr_line_decimal(output_line, (unsigned long long)rows->count, 1u);
        mmgr_line_put(output_line, "): the track crosses itself, in w ");
        mmgr_line_fixed(output_line, (100.0 * (double)in_w) / count, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, ", in F ");
        mmgr_line_fixed(output_line, (100.0 * (double)in_f) / count, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, ", in (Z, Z' / theta') ");
        mmgr_line_fixed(output_line, (100.0 * (double)in_portrait) / count, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, "; L's signs, the usual: ");
        platform_line_out_ended();
    }
    // The usual: the four largest tallies, ties in the order of first sight, as the stable sort of Python leaves them.
    unsigned char *const shown = (unsigned char *)map_memory(
        platform_cell_cleared(key_count + 1u, 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word rank = 0u; (rank < 4u) && (rank < key_count); rank += 1u)
    {
        embed_word best = key_count;
        for (embed_word key = 0u; key < key_count; key += 1u)
        {
            if ((shown[key] == 0u) && ((best == key_count) || (tallies[key] > tallies[best])))
            {
                best = key;
            }
        }
        shown[best] = 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, (rank > 0u) ? ", " : "");
            mmgr_line_put(output_line, keys[best]);
            mmgr_line_put(output_line, " ");
            mmgr_line_fixed(output_line, (100.0 * (double)tallies[best]) / count, 1u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(shown, platform_place_g_program_owner);
    platform_cell_released(keys, platform_place_g_program_owner);
    platform_cell_released(tallies, platform_place_g_program_owner);
}

/** @brief A pass of the half twist: |delta| theta', and the turn over 2 atan(3) sign(delta). */
typedef struct
{
    double depth; /**< |delta| theta'. */
    double turn;  /**< The turn over 2 atan(3) sign(delta). */
} Half;

/** @brief The least and the most of a run of values, the first of each. */
typedef struct
{
    double least; /**< The least. */
    double most;  /**< The most. */
} Range;

/** @brief Widens a range by a value, or starts it where the value is the first. */
static void range_take(Range *range, double value, int first)
{
    range->least = (first || (value < range->least)) ? value : range->least;
    range->most = (first || (value > range->most)) ? value : range->most;
}

/**
 * @brief A miss that the flag of Hermite leaves, read across its two zeros.
 *
 * @param[in] fine    The fine points, with F'/F [BORROWS].
 * @param[in] count   How many.
 * @param[in] squares x^2 at each point [BORROWS].
 * @param[in] idx     The coarse lattice [BORROWS].
 * @param[in] miss    The miss [BORROWS].
 * @note It gives R = Z - 2 Re w, and the level R / (2 |F|) that the cosine of the phase must reach. It also gives the
 *       drag and the swell over theta', the length of the step in zeros, and the coupling.
 */
static void hermite_left(const MapPoint *fine, embed_word count, const double *squares, const Places *idx,
                         const Miss *miss)
{
    const embed_word low = miss->first.before;
    const embed_word high = miss->second.after;
    Complex least = coupling_at(fine, squares, low);
    for (embed_word lane = low + 1u; lane <= high; lane += 1u)
    {
        const Complex value = coupling_at(fine, squares, lane);
        if (value.re < least.re)
        {
            least = value;
        }
    }
    const Complex farthest = coupling_farthest(fine, squares, low, high);
    char least_text[160];
    char farthest_text[160];
    complex_repr(least, least_text, EMBED_SIZEOF(least_text));
    complex_repr(farthest, farthest_text, EMBED_SIZEOF(farthest_text));
    // The places are below 2^53.
    const embed_i64 width = (embed_i64)idx->values[miss->finish] - (embed_i64)idx->values[miss->start];
    const embed_i64 apart = (embed_i64)miss->second.before - (embed_i64)miss->first.after;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    Hermite leaves: steps ");
        mmgr_line_decimal_signed(output_line, (long long)(miss->finish - miss->start));
        mmgr_line_put(output_line, ", zeros apart ");
        mmgr_line_fixed(output_line, (double)apart / (double)((width > 1) ? width : 1), 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " of a step, zeta from ");
        mmgr_line_put(output_line, least_text);
        mmgr_line_put(output_line, " to ");
        mmgr_line_put(output_line, farthest_text);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    Range sizes = {0.0, 0.0};
    Range levels = {0.0, 0.0};
    Range cosines = {0.0, 0.0};
    Range drags = {0.0, 0.0};
    Range swells = {0.0, 0.0};
    for (embed_word lane = low; lane <= high; lane += 1u)
    {
        const double size = c_abs(fine[lane].w);
        const Ripple ripple = ripple_at(fine, count, squares, lane);
        const int first = lane == low;
        range_take(&sizes, size, first);
        range_take(&levels, (fine[lane].z - (2.0 * fine[lane].w.re)) / (2.0 * size), first);
        range_take(&cosines, fine[lane].w.re / size, first);
        range_take(&drags, ripple.drag, first);
        range_take(&swells, ripple.swell, first);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "    left: t ");
        mmgr_line_fixed(output_line, TWO_PI * squares[low], 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " to ");
        mmgr_line_fixed(output_line, TWO_PI * squares[high], 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", |F| ");
        mmgr_line_fixed(output_line, sizes.least, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " to ");
        mmgr_line_fixed(output_line, sizes.most, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", R / (2 |F|) ");
        mmgr_line_fixed(output_line, levels.least, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " to ");
        mmgr_line_fixed(output_line, levels.most, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", cos phi ");
        mmgr_line_fixed(output_line, cosines.least, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " to ");
        mmgr_line_fixed(output_line, cosines.most, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", drag ");
        mmgr_line_fixed(output_line, drags.least, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " to ");
        mmgr_line_fixed(output_line, drags.most, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, ", swell ");
        mmgr_line_fixed(output_line, swells.least, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " to ");
        mmgr_line_fixed(output_line, swells.most, 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

/**
 * @brief The share of the coupling values past each mark, one row.
 *
 * @param[in] label  The label [BORROWS].
 * @param[in] values The couplings [BORROWS].
 * @param[in] rate   The rate.
 */
static void coupling_row(const char *label, const Complexes *values, double rate)
{
    Doubles far = {EMBED_NULL, 0u, 0u};
    // The list takes one value a coupling. It lasts for this call alone: the temporary tier
    doubles_taken(&far, values->count, PLATFORM_TIER_TEMPORARY);
    embed_word negative = 0u;
    embed_word large = 0u;
    embed_word turned = 0u;
    for (embed_word at = 0u; at < values->count; at += 1u)
    {
        const Complex value = values->values[at];
        doubles_push(&far, off_one(value));
        negative += (value.re < 0.0) ? 1u : 0u;
        large += (c_abs(value) > rate) ? 1u : 0u;
        turned += (arith_abs(degrees(arith_atan2(value.im, value.re))) > 60.0) ? 1u : 0u;
    }
    char text[128];
    deciles_text(&far, 3u, 0u, text, EMBED_SIZEOF(text));
    const double count = (double)((values->count > 0u) ? values->count : 1u);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the coupling zeta, ");
        mmgr_line_put(output_line, label);
        mmgr_line_put(output_line, ": |zeta - 1| 10/50/90 ");
        mmgr_line_put(output_line, text);
        mmgr_line_put(output_line, "; Re zeta < 0 ");
        mmgr_line_fixed(output_line, (100.0 * (double)negative) / count, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, ", |zeta| past ");
        mmgr_line_fixed(output_line, rate, 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, (100.0 * (double)large) / count, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, ", |arg zeta| past 60 degrees ");
        mmgr_line_fixed(output_line, (100.0 * (double)turned) / count, 1u, 0u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(far.values, platform_place_g_program_owner);
}

/** @brief Whether a rule marks any coarse step of a miss. */
static int miss_marked(const Miss *miss, const unsigned char (*marked)[TWIST_RULE_COUNT], int rule)
{
    for (embed_word coarse = miss->start; coarse < miss->finish; coarse += 1u)
    {
        if (marked[coarse][rule] != 0u)
        {
            return 1;
        }
    }
    return 0;
}

/** @brief The work lists of the twist mode, over every cell. */
typedef struct
{
    Doubles diffs;                        /**< |F'/F of the device less the differences| / theta'. */
    Doubles courses;                      /**< The course off the tangent at every 97th point. */
    Doubles miss_courses;                 /**< The course at the dips. */
    Complexes coupling;                   /**< The coupling at every 97th point. */
    Complexes miss_coupling;              /**< The coupling farthest from 1 across each miss. */
    Shapes figures;                       /**< The figures of the misses. */
    Shapes lots;                          /**< The figures of the windows by lot. */
    Half *halves;                         /**< The passes of the half twist [OWNS]. */
    embed_word half_count;                /**< How many. */
    embed_word half_capacity;             /**< How many the array holds. */
    Slip *slips;                          /**< The slips [OWNS]. */
    embed_word slip_count;                /**< How many. */
    embed_word slip_capacity;             /**< How many the array holds. */
    PlatformArray diffs_gathered;         /**< The gather of the diffs across the cells. */
    PlatformArray courses_gathered;       /**< The gather of the courses across the cells. */
    PlatformArray miss_courses_gathered;  /**< The gather of the courses at the dips across the cells. */
    PlatformArray coupling_gathered;      /**< The gather of the coupling across the cells. */
    PlatformArray miss_coupling_gathered; /**< The gather of the coupling of the misses across the cells. */
    PlatformArray figures_gathered;       /**< The gather of the figures across the cells. */
    PlatformArray lots_gathered;          /**< The gather of the figures by lot across the cells. */
    PlatformArray halves_gathered;        /**< The gather of the halves across the cells. */
    PlatformArray slips_gathered;         /**< The gather of the slips across the cells. */
    embed_i64 caught[TWIST_RULE_COUNT];   /**< The misses each rule catches. */
    embed_i64 flagged[TWIST_RULE_COUNT];  /**< The steps each rule flags. */
    embed_i64 misses;                     /**< The misses. */
    embed_i64 steps;                      /**< The coarse steps. */
} TwistTally;

/** @brief Begins the gathers of a tally, one for each of its lists, before the first cell. */
static void twist_tally_begun(TwistTally *tally)
{
    gathered_begun(&tally->diffs_gathered, EMBED_SIZEOF(double));
    gathered_begun(&tally->courses_gathered, EMBED_SIZEOF(double));
    gathered_begun(&tally->miss_courses_gathered, EMBED_SIZEOF(double));
    gathered_begun(&tally->coupling_gathered, EMBED_SIZEOF(Complex));
    gathered_begun(&tally->miss_coupling_gathered, EMBED_SIZEOF(Complex));
    gathered_begun(&tally->figures_gathered, EMBED_SIZEOF(Shape));
    gathered_begun(&tally->lots_gathered, EMBED_SIZEOF(Shape));
    gathered_begun(&tally->halves_gathered, EMBED_SIZEOF(Half));
    gathered_begun(&tally->slips_gathered, EMBED_SIZEOF(Slip));
}

/**
 * @brief Takes each list of a tally once at the count of its whole gather, after the last cell. Each list lasts until
 *        main_twist gives it back, and main_twist holds no call below it for that life: the persistent tier.
 */
static void twist_tally_whole(TwistTally *tally)
{
    doubles_gathered(&tally->diffs_gathered, &tally->diffs, PLATFORM_TIER_PERSISTENT);
    doubles_gathered(&tally->courses_gathered, &tally->courses, PLATFORM_TIER_PERSISTENT);
    doubles_gathered(&tally->miss_courses_gathered, &tally->miss_courses, PLATFORM_TIER_PERSISTENT);
    tally->coupling.values =
        (Complex *)gathered_taken(&tally->coupling_gathered, &tally->coupling.count, PLATFORM_TIER_PERSISTENT);
    tally->coupling.capacity = tally->coupling.count;
    tally->miss_coupling.values = (Complex *)gathered_taken(&tally->miss_coupling_gathered, &tally->miss_coupling.count,
                                                            PLATFORM_TIER_PERSISTENT);
    tally->miss_coupling.capacity = tally->miss_coupling.count;
    tally->figures.values =
        (Shape *)gathered_taken(&tally->figures_gathered, &tally->figures.count, PLATFORM_TIER_PERSISTENT);
    tally->figures.capacity = tally->figures.count;
    tally->lots.values = (Shape *)gathered_taken(&tally->lots_gathered, &tally->lots.count, PLATFORM_TIER_PERSISTENT);
    tally->lots.capacity = tally->lots.count;
    tally->halves = (Half *)gathered_taken(&tally->halves_gathered, &tally->half_count, PLATFORM_TIER_PERSISTENT);
    tally->half_capacity = tally->half_count;
    tally->slips = (Slip *)gathered_taken(&tally->slips_gathered, &tally->slip_count, PLATFORM_TIER_PERSISTENT);
    tally->slip_capacity = tally->slip_count;
}

/**
 * @brief The check of the device against the fine differences, at every 97th point of a cell.
 *
 * @param[in]     fine    The fine points, with F'/F [BORROWS].
 * @param[in]     count   How many.
 * @param[in]     squares x^2 at each point [BORROWS].
 * @param[in]     dt      The fine step in t.
 * @param[in,out] tally   The work lists [BORROWS].
 */
static void twist_check(const MapPoint *fine, embed_word count, const double *squares, double dt, TwistTally *tally)
{
    for (embed_word lane = 1u; (lane + 1u) < count; lane += 97u)
    {
        const Ripple ripple = ripple_at(fine, count, squares, lane);
        const double course = arith_abs(degrees(arith_atan2(ripple.swell, ripple.drag)));
        const Complex coupling = coupling_at(fine, squares, lane);
        gathered_put(&tally->courses_gathered, &course);
        gathered_put(&tally->coupling_gathered, &coupling);
        const Complex before = fine[lane - 1u].w;
        const Complex after = fine[lane + 1u].w;
        if ((c_abs(before) == 0.0) || (c_abs(after) == 0.0))
        {
            continue;
        }
        const Complex ratio = c_div(after, before);
        const double clock = 0.5 * arith_log(squares[lane]);
        const Complex seen =
            c_sub(c_over(cx(arith_log(c_abs(after) / c_abs(before)), c_angle(ratio)), 2.0 * dt), cx(0.0, clock));
        const double diff = c_abs(c_sub(fine[lane].ratio, seen)) / clock;
        gathered_put(&tally->diffs_gathered, &diff);
    }
}

/**
 * @brief The half twist of a cell: at each minimum of |F|, the step of Newton places the source.
 *
 * @param[in]     fine    The fine points, with F'/F [BORROWS].
 * @param[in]     count   How many.
 * @param[in]     squares x^2 at each point [BORROWS].
 * @param[in]     dt      The fine step in t.
 * @param[in,out] tally   The work lists [BORROWS].
 * @note The code reads the twist of the device, summed over u in [-3 |delta|, 3 |delta|], against the
 *       2 atan(3) sign(delta) of the single pass.
 */
static void twist_halves(const MapPoint *fine, embed_word count, const double *squares, double dt, TwistTally *tally)
{
    for (embed_word lane = 1u; (lane + 1u) < count; lane += 1u)
    {
        if (!minimum_at(fine, lane) || c_zero(fine[lane].ratio))
        {
            continue;
        }
        const Complex source = newton_source(fine, squares, lane);
        const double delta = source.im;
        const double clock = 0.5 * arith_log(squares[lane]);
        // The reach and the center are small counts of fine steps.
        const embed_i64 reach = (embed_i64)arith_ceil((3.0 * arith_abs(delta)) / dt);
        const embed_i64 centre = (embed_i64)lane + py_round((source.re - (TWO_PI * squares[lane])) / dt);
        if (((arith_abs(delta) * clock) >= 1.0) || (reach < 4) || ((centre - reach) < 0) ||
            ((centre + reach) >= (embed_i64)count))
        {
            continue;
        }
        Sum turn = {0.0, 0.0};
        for (embed_i64 near_lane = centre - reach; near_lane <= (centre + reach); near_lane += 1)
        {
            sum_add(&turn, fine[near_lane].ratio.im);
        }
        Half half;
        half.depth = arith_abs(delta) * clock;
        half.turn = (sum_value(&turn) * dt) / ((2.0 * arith_atan(3.0)) * arith_copysign(1.0, delta));
        gathered_put(&tally->halves_gathered, &half);
    }
}

/**
 * @brief The slip, the course and the coupling at each miss of a cell.
 *
 * @param[in]     fine    The fine points, with F'/F [BORROWS].
 * @param[in]     count   How many.
 * @param[in]     squares x^2 at each point [BORROWS].
 * @param[in]     found   The misses [BORROWS].
 * @param[in,out] tally   The work lists [BORROWS].
 * @note The slip is how far past the level the ball goes, |Z| / (2 |F|) at the dip. With it go cos(phi) and the drag
 *       there, and the zeros apart in fine steps.
 * @note The coupling zeta = 1 + (F'/F) / (i theta') comes from the device, and least |zeta - 1| is the best grip.
 *       Across the two zeros of the miss, the run takes its value farthest from 1.
 */
static void twist_slips(const MapPoint *fine, embed_word count, const double *squares, const Misses *found,
                        TwistTally *tally)
{
    for (embed_word miss = 0u; miss < found->count; miss += 1u)
    {
        const Miss *const pair = &found->values[miss];
        const embed_word dip = dip_of(fine, pair);
        const Ripple ripple = ripple_at(fine, count, squares, dip);
        const double course = arith_abs(degrees(arith_atan2(ripple.swell, ripple.drag)));
        gathered_put(&tally->miss_courses_gathered, &course);
        const double size = c_abs(fine[dip].w);
        Slip slip;
        slip.depth = arith_abs(fine[dip].z) / (2.0 * size);
        slip.cosine = fine[dip].w.re / size;
        slip.drag = ripple.drag;
        // The lanes are below 2^63.
        slip.apart = (embed_i64)pair->second.before - (embed_i64)pair->first.after;
        slip.time = TWO_PI * squares[dip];
        slip.level = arith_abs(fine[dip].z - (2.0 * fine[dip].w.re)) / (2.0 * size);
        gathered_put(&tally->slips_gathered, &slip);
        const Complex coupling = coupling_farthest(fine, squares, pair->first.before, pair->second.after);
        gathered_put(&tally->miss_coupling_gathered, &coupling);
    }
}

/**
 * @brief The flags of each rule on each coarse step of a cell.
 *
 * @param[in]     fine    The fine points, with F'/F [BORROWS].
 * @param[in]     squares x^2 at each point [BORROWS].
 * @param[in]     idx     The coarse lattice [BORROWS].
 * @param[in]     rate    The rate.
 * @param[out]    marked  The marks of each step [BORROWS].
 * @param[in,out] tally   The work lists [BORROWS].
 */
static void twist_flags(const MapPoint *fine, const double *squares, const Places *idx, double rate,
                        unsigned char (*marked)[TWIST_RULE_COUNT], TwistTally *tally)
{
    const embed_word step_count = (idx->count > 0u) ? (idx->count - 1u) : 0u;
    for (embed_word coarse = 0u; coarse < step_count; coarse += 1u)
    {
        tally->steps += 1;
        const embed_word ends[2] = {idx->values[coarse], idx->values[coarse + 1u]};
        const double t_a = TWO_PI * squares[ends[0]];
        const double t_b = TWO_PI * squares[ends[1]];
        const double clock = 0.5 * arith_log(squares[ends[0]]);
        Complex places[2];
        embed_word place_count = 0u;
        for (int end = 0; end < 2; end += 1)
        {
            if (!c_zero(fine[ends[end]].ratio))
            {
                places[place_count] = newton_source(fine, squares, ends[end]);
                place_count += 1u;
            }
        }
        int hits[TWIST_RULE_COUNT] = {0};
        for (int reach = 0; reach < TWIST_REACH_COUNT; reach += 1)
        {
            for (embed_word source = 0u; source < place_count; source += 1u)
            {
                const Complex one = places[source];
                if ((t_a <= one.re) && (one.re <= t_b) && ((arith_abs(one.im) * clock) < TWIST_REACH[reach]))
                {
                    hits[reach] = 1;
                }
            }
        }
        const double slopes[2] = {slope_at(&fine[ends[0]], 0.5 * arith_log(squares[ends[0]])),
                                  slope_at(&fine[ends[1]], 0.5 * arith_log(squares[ends[1]]))};
        const int hermite = hermite_turns(fine[ends[0]].z, fine[ends[1]].z, slopes[0], slopes[1], t_b - t_a);
        hits[TWIST_HERMITE] = hermite;
        const int same = (fine[ends[0]].z > 0.0) == (fine[ends[1]].z > 0.0);
        int model = 0;
        for (int end = 0; same && !model && (end < 2); end += 1)
        {
            const MapPoint *const point = &fine[ends[end]];
            model = model_turns(point->w, point->ratio, point->z, 0.5 * arith_log(squares[ends[end]]),
                                TWO_PI * squares[ends[end]], t_a, t_b);
        }
        hits[TWIST_MODEL] = same && model;
        int pole = 0;
        for (embed_word source = 0u; source < place_count; source += 1u)
        {
            double low = 0.0;
            double high = 0.0;
            if (pole_passes(places[source], clock, rate, &low, &high) && (low <= t_b) && (high >= t_a))
            {
                pole = 1;
            }
        }
        hits[5] = pole;
        hits[6] = pole || hermite;
        hits[7] = pole || hermite || hits[TWIST_MODEL];
        for (int rule = 0; rule < TWIST_RULE_COUNT; rule += 1)
        {
            if (hits[rule])
            {
                tally->flagged[rule] += 1;
                marked[coarse][rule] = 1u;
            }
        }
    }
}

/**
 * @brief One cell of the twist mode, into the work lists.
 *
 * @param[in]     binary    The device program [BORROWS].
 * @param[in]     constants The constants [BORROWS].
 * @param[in]     nu        The cell.
 * @param[in]     rate      The rate.
 * @param[in,out] lot       The draws of the windows [BORROWS].
 * @param[in,out] tally     The work lists [BORROWS].
 * @return                  The failed host checks.
 */
static embed_i64 twist_cell(const char *binary, const TuringConstants *constants, embed_i64 nu, double rate,
                            ZetaTwister *lot, TwistTally *tally)
{
    static const embed_i64 UNIFORM[1] = {1};
    const double rise = turing_rises(nu);
    const embed_i64 fine_p = fine_bits(rate, rise);
    const embed_i64 step = coarse_step(fine_p, rate, rise);
    Listing listed;
    const embed_i64 failed = run_listed(binary, constants, nu, fine_p, 2, &listed);
    const MapPoint *const fine = listed.points;
    const embed_word count = listed.count;
    double *const squares = squares_of(nu, count);
    const double dt = TWO_PI * (squares[1] - squares[0]);
    twist_check(fine, count, squares, dt, tally);
    twist_halves(fine, count, squares, dt, tally);
    Places idx = {EMBED_NULL, 0u, 0u};
    comb_indices(count, step, UNIFORM, 1u, &idx);
    Misses found;
    misses_on(&idx, fine, count, &found);
    twist_slips(fine, count, squares, &found, tally);
    // The count of misses fits a machine integer.
    tally->misses += (embed_i64)found.count;
    // The figure: the track of each miss over its steps and one step each side, against windows as long, by lot.
    for (embed_word miss = 0u; miss < found.count; miss += 1u)
    {
        const Miss *const pair = &found.values[miss];
        const embed_word low = idx.values[(pair->start > 0u) ? (pair->start - 1u) : 0u];
        const embed_word last = idx.count - 1u;
        const embed_word high = idx.values[((pair->finish + 1u) < last) ? (pair->finish + 1u) : last];
        figure_of(fine, squares, low, high, &tally->figures_gathered);
    }
    // The span is a small positive count of fine steps. A window starts below count - span - 1, and a lot too short for
    // one window takes none.
    const embed_word span = (embed_word)(3 * step);
    for (int window = 0; (count > (span + 1u)) && (window < 60); window += 1)
    {
        // The width of the lot is far below 2^32.
        const embed_word low = (embed_word)twister_below(lot, (embed_u32)(count - span - 1u));
        figure_of(fine, squares, low, low + span, &tally->lots_gathered);
    }
    unsigned char (*const marked)[TWIST_RULE_COUNT] =
        (unsigned char (*)[TWIST_RULE_COUNT])map_memory(platform_cell_cleared(
            idx.count + 1u, TWIST_RULE_COUNT, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    twist_flags(fine, squares, &idx, rate, marked, tally);
    for (int rule = 0; rule < TWIST_RULE_COUNT; rule += 1)
    {
        for (embed_word miss = 0u; miss < found.count; miss += 1u)
        {
            tally->caught[rule] +=
                miss_marked(&found.values[miss], (const unsigned char (*)[TWIST_RULE_COUNT])marked, rule);
        }
    }
    for (embed_word miss = 0u; miss < found.count; miss += 1u)
    {
        if (!miss_marked(&found.values[miss], (const unsigned char (*)[TWIST_RULE_COUNT])marked, TWIST_HERMITE))
        {
            hermite_left(fine, count, squares, &idx, &found.values[miss]);
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  cell ");
        mmgr_line_decimal_signed(output_line, (long long)nu);
        mmgr_line_put(output_line, " done, shift ");
        mmgr_line_decimal_signed(output_line, (long long)listed.shift);
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal_signed(output_line, (long long)tally->misses);
        mmgr_line_put(output_line, " misses so far");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(marked, platform_place_g_program_owner);
    platform_cell_released(found.values, platform_place_g_program_owner);
    platform_cell_released(idx.values, platform_place_g_program_owner);
    platform_cell_released(squares, platform_place_g_program_owner);
    platform_cell_released(listed.points, platform_place_g_program_owner);
    return failed;
}

/**
 * @brief The slips by depth: the deciles, the shallowest, and the shallowest and deepest quarters.
 *
 * @param[in,out] tally The work lists [BORROWS]. The function sorts the slips.
 */
static void slip_rows(TwistTally *tally)
{
    Slip *const slips = tally->slips;
    const embed_word slip_count = tally->slip_count;
    if (slip_count > 1u)
    {
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch = platform_cell_taken((unsigned long long)(slip_count) * (EMBED_SIZEOF(Slip)),
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = slips, .bytes = EMBED_SIZEOF(Slip), .scratch = sort_scratch,
                             .count = slip_count, .order = slip_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the slip at each miss's dip, |Z| / (2 |F|), 10/50/90: ");
        platform_line_out_ended();
    }
    static const double SLIP_PLACES[3] = {0.1, 0.5, 0.9};
    for (int at = 0; at < 3; at += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (at > 0) ? " " : "");
        mmgr_line_fixed(output_line, slips[quantile_at(SLIP_PLACES[at], slip_count)].depth, 4u, 0u, EMBED_FALSE);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (embed_word at = 0u; (at < 8u) && (at < slip_count); at += 1u)
    {
        const Slip *const slip = &slips[at];
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "    shallowest: t ");
            mmgr_line_fixed(output_line, slip->time, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", slip ");
            mmgr_line_fixed(output_line, slip->depth, 5u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", level ");
            mmgr_line_fixed(output_line, slip->level, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", cos(phi) ");
            mmgr_line_fixed(output_line, slip->cosine, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", drag ");
            mmgr_line_fixed(output_line, slip->drag, 3u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", the zeros ");
            mmgr_line_decimal_signed(output_line, (long long)slip->apart);
            mmgr_line_put(output_line, " fine steps apart");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    // A quarter of no slips takes every slip as the deep quarter, as slips[-0:] of Python does.
    const embed_word quarter = slip_count / 4u;
    static const char *const QUARTER_LABELS[2] = {"shallowest quarter", "deepest quarter"};
    for (int which = 0; which < 2; which += 1)
    {
        const Slip *const rows = (which == 0) ? slips : (slips + ((quarter > 0u) ? (slip_count - quarter) : 0u));
        const embed_word row_count = (which == 0) ? quarter : ((quarter > 0u) ? quarter : slip_count);
        if (row_count == 0u)
        {
            zeta_stop("the twist has too few slips for its quarters");
        }
        Doubles cosine = {EMBED_NULL, 0u, 0u};
        Doubles drag = {EMBED_NULL, 0u, 0u};
        Doubles apart = {EMBED_NULL, 0u, 0u};
        Doubles level = {EMBED_NULL, 0u, 0u};
        Doubles over = {EMBED_NULL, 0u, 0u};
        // Each list takes one value a row. Each lasts for this pass alone: the temporary tier
        doubles_taken(&cosine, row_count, PLATFORM_TIER_TEMPORARY);
        doubles_taken(&drag, row_count, PLATFORM_TIER_TEMPORARY);
        doubles_taken(&apart, row_count, PLATFORM_TIER_TEMPORARY);
        doubles_taken(&level, row_count, PLATFORM_TIER_TEMPORARY);
        doubles_taken(&over, row_count, PLATFORM_TIER_TEMPORARY);
        for (embed_word at = 0u; at < row_count; at += 1u)
        {
            doubles_push(&cosine, arith_abs(rows[at].cosine));
            doubles_push(&drag, arith_abs(rows[at].drag));
            // The zeros apart are a small count, exact as a double.
            doubles_push(&apart, (double)rows[at].apart);
            doubles_push(&level, rows[at].level);
            doubles_push(&over, (rows[at].level != 0.0) ? (rows[at].depth / rows[at].level) : 0.0);
        }
        const embed_word middle = row_count / 2u;
        const double cosine_middle = sorted_place(&cosine, middle);
        const double drag_middle = sorted_place(&drag, middle);
        // The zeros apart are a small whole count.
        const long long apart_middle = (long long)sorted_place(&apart, middle);
        const double level_middle = sorted_place(&level, middle);
        const double over_middle = sorted_place(&over, middle);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, QUARTER_LABELS[which]);
            mmgr_line_put(output_line, ": |cos(phi)| median ");
            mmgr_line_fixed(output_line, cosine_middle, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", |drag| median ");
            mmgr_line_fixed(output_line, drag_middle, 3u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", the zeros apart median ");
            mmgr_line_decimal_signed(output_line, apart_middle);
            mmgr_line_put(output_line, " fine steps, the level |R| / (2 |F|) median ");
            mmgr_line_fixed(output_line, level_middle, 4u, 0u, EMBED_FALSE);
            mmgr_line_put(output_line, ", the slip over the level median ");
            mmgr_line_fixed(output_line, over_middle, 4u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(cosine.values, platform_place_g_program_owner);
        platform_cell_released(drag.values, platform_place_g_program_owner);
        platform_cell_released(apart.values, platform_place_g_program_owner);
        platform_cell_released(level.values, platform_place_g_program_owner);
        platform_cell_released(over.values, platform_place_g_program_owner);
    }
}

/** @brief The passes of the half twist by band of |delta| theta'. */
static void half_rows(const TwistTally *tally)
{
    static const double HALF_BANDS[3][2] = {{0.0, 0.25}, {0.25, 0.5}, {0.5, 1.0}};
    for (int band = 0; band < 3; band += 1)
    {
        Doubles rows = {EMBED_NULL, 0u, 0u};
        // The list takes some of the halves. It lasts for this pass alone: the temporary tier
        doubles_taken(&rows, tally->half_count, PLATFORM_TIER_TEMPORARY);
        for (embed_word at = 0u; at < tally->half_count; at += 1u)
        {
            const double depth = tally->halves[at].depth;
            if ((HALF_BANDS[band][0] <= depth) && (depth < HALF_BANDS[band][1]))
            {
                doubles_push(&rows, tally->halves[at].turn);
            }
        }
        if (rows.count > 0u)
        {
            char text[128];
            deciles_text(&rows, 3u, 0u, text, EMBED_SIZEOF(text));
            embed_word positive = 0u;
            for (embed_word at = 0u; at < rows.count; at += 1u)
            {
                positive += (rows.values[at] > 0.0) ? 1u : 0u;
            }
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "  the half twist, |delta| theta' in [");
                mmgr_line_fixed(output_line, HALF_BANDS[band][0], 2u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, ", ");
                mmgr_line_fixed(output_line, HALF_BANDS[band][1], 2u, 0u, EMBED_FALSE);
                mmgr_line_put(output_line, "): ");
                mmgr_line_decimal(output_line, (unsigned long long)rows.count, 1u);
                mmgr_line_put(output_line, " passes, the turn over 2 atan(3) sign(delta), 10/50/90: ");
                mmgr_line_put(output_line, text);
                mmgr_line_put(output_line, "; the sign of delta's ");
                mmgr_line_fixed(output_line, (100.0 * (double)positive) / (double)rows.count, 1u, 0u, EMBED_FALSE);
                mmgr_line_ch(output_line, '%');
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
        }
        platform_cell_released(rows.values, platform_place_g_program_owner);
    }
}

/**
 * @brief Cells base to base + count - 1 on one fine lattice each, listed with the F' of the device.
 *
 * @param[in] binary The device program [BORROWS].
 * @param[in] base   The first cell.
 * @param[in] count  The cells.
 * @param[in] rate   The points a zero.
 * @return           0 where every host check passes, else 1.
 * @note The check: the twist and swell of the device, F'/F at each point, against the own differences of w on the
 *       fine lattice.
 * @note The flag: the step of Newton places the nearest source from each point of the uniform coarse lattice at the
 *       rate. That step is t* = t - F/F', and it reads that point alone. It is exact for a single pole. The code flags
 * a coarse step where a source placed from either end falls inside it, with |Im t*| under reach / theta'. That is a
 * pulse that can pass the clock.
 * @note The run reads the misses in flagged steps, and the share of steps flagged.
 */
static int main_twist(const char *binary, embed_i64 base, embed_i64 count, double rate)
{
    TuringConstants constants;
    turing_constants(&constants);
    static TwistTally tally;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tally, .bytes = EMBED_SIZEOF(tally), .val = 0);
    twist_tally_begun(&tally);
    embed_i64 failed = 0;
    ZetaTwister lot;
    twister_seed(&lot, 20261003u);
    for (embed_i64 nu = base; nu < (base + count); nu += 1)
    {
        failed += twist_cell(binary, &constants, nu, rate, &lot, &tally);
    }
    twist_tally_whole(&tally);
    doubles_sort(&tally.diffs);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(
            output_line,
            "  the device's F'/F against the fine lattice's differences, |difference| / theta', 50/90/99/max: ");
        platform_line_out_ended();
    }
    static const double DIFF_PLACES[4] = {0.5, 0.9, 0.99, 1.0};
    for (int at = 0; at < 4; at += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (at > 0) ? " " : "");
        mmgr_line_fixed(output_line, tally.diffs.values[quantile_at(DIFF_PLACES[at], tally.diffs.count)], 5u, 0u,
                        EMBED_FALSE);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, "flag", 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "steps flagged", 14u);
        mmgr_line_put(output_line, " ");
        mmgr_line_put_right(output_line, "misses caught", 16u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const double step_total = (double)((tally.steps > 1) ? tally.steps : 1);
    const double miss_total = (double)((tally.misses > 1) ? tally.misses : 1);
    for (int rule = 0; rule < TWIST_RULE_COUNT; rule += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put_columns(output_line, TWIST_RULES[rule], 16u);
        mmgr_line_put(output_line, " ");
        mmgr_line_fixed(output_line, (100.0 * (double)tally.flagged[rule]) / step_total, 2u, 13u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, " ");
        {
            char linea_piece[24u];
            VerbaLinea linea_piece_line = mmgr_line_over(linea_piece, EMBED_SIZEOF(linea_piece));
            const embed_i64 linea_value = (embed_i64)((long long)tally.caught[rule]);
            mmgr_line_decimal_signed(&linea_piece_line, linea_value);
            (void)mmgr_line_finish(&linea_piece_line);
            mmgr_line_put_right(output_line, linea_piece, 9u);
        }
        mmgr_line_put(output_line, " (");
        mmgr_line_fixed(output_line, (100.0 * (double)tally.caught[rule]) / miss_total, 1u, 5u, EMBED_FALSE);
        mmgr_line_ch(output_line, '%');
        mmgr_line_put(output_line, ")");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    static const char *const COURSE_LABELS[2] = {"every point", "the misses' dips"};
    Doubles *const course_sets[2] = {&tally.courses, &tally.miss_courses};
    for (int set = 0; set < 2; set += 1)
    {
        Doubles *const values = course_sets[set];
        doubles_sort(values);
        char text[128];
        deciles_text(values, 1u, 0u, text, EMBED_SIZEOF(text));
        embed_word past = 0u;
        for (embed_word at = 0u; at < values->count; at += 1u)
        {
            past += (values->values[at] > 60.0) ? 1u : 0u;
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the course off the tangent, |atan(swell / drag)| in degrees, ");
            mmgr_line_put(output_line, COURSE_LABELS[set]);
            mmgr_line_put(output_line, ", 10/50/90: ");
            mmgr_line_put(output_line, text);
            mmgr_line_put(output_line, "; past 60: ");
            mmgr_line_fixed(output_line, (100.0 * (double)past) / (double)((values->count > 0u) ? values->count : 1u),
                            1u, 0u, EMBED_FALSE);
            mmgr_line_ch(output_line, '%');
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  the flagged steps by count: ");
        platform_line_out_ended();
    }
    for (int rule = 0; rule < TWIST_RULE_COUNT; rule += 1)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (rule > 0) ? ", " : "");
        mmgr_line_put(output_line, TWIST_RULES[rule]);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal_signed(output_line, (long long)tally.flagged[rule]);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    coupling_row("every point", &tally.coupling, rate);
    coupling_row("the misses, farthest from 1", &tally.miss_coupling, rate);
    shape_rows("the misses", &tally.figures);
    shape_rows("windows by lot", &tally.lots);
    slip_rows(&tally);
    half_rows(&tally);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  misses ");
        mmgr_line_decimal_signed(output_line, (long long)tally.misses);
        mmgr_line_put(output_line, " over ");
        mmgr_line_decimal_signed(output_line, (long long)tally.steps);
        mmgr_line_put(output_line, " coarse steps; ");
        mmgr_line_decimal_signed(output_line, (long long)failed);
        mmgr_line_put(output_line, " host checks failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(tally.diffs.values, platform_place_g_program_owner);
    platform_cell_released(tally.courses.values, platform_place_g_program_owner);
    platform_cell_released(tally.miss_courses.values, platform_place_g_program_owner);
    platform_cell_released(tally.coupling.values, platform_place_g_program_owner);
    platform_cell_released(tally.miss_coupling.values, platform_place_g_program_owner);
    shapes_free(&tally.figures);
    shapes_free(&tally.lots);
    platform_cell_released(tally.halves, platform_place_g_program_owner);
    platform_cell_released(tally.slips, platform_place_g_program_owner);
    return (failed == 0) ? 0 : 1;
}

/* ---------------------------------------------------------------- the entry */

/** @brief An argument as a whole number, as int() of Python reads it. */
static embed_i64 whole_of(const char *text)
{
    return (embed_i64)(long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = text, .end = EMBED_NULL);
}

/** @brief A mode that takes a base, a count of cells and a rate. */
typedef int (*RatedMode)(const char *binary, embed_i64 base, embed_i64 count, double rate);

/**
 * @brief Runs the mode that the arguments name.
 *
 * @param[in] argc The count of arguments.
 * @param[in] argv The arguments [BORROWS].
 * @return         0 where every host check passes, else 1, or 2 on a usage error.
 */
int program_main(int argc, char **argv)
{
    if (argc < 2)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line,
                          "usage: exact_zeta_miss_map <binary> [first] [last] [coarse] [fine] [folder]\n       "
                          "exact_zeta_miss_map <binary> e <base> <cells> <heights> <rate> [folder]\n       "
                          "exact_zeta_miss_map <binary> carrier <base> <cells> <rate> [folder]\n       "
                          "exact_zeta_miss_map <binary> ripple|pulse|source|primes|twist <base> <cells> <rate>");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    const char *const binary = argv[1];
    const char *const mode = (argc > 2) ? argv[2] : "";
    static const char *const RATED[5] = {"twist", "primes", "source", "pulse", "ripple"};
    static const RatedMode RUNS[5] = {main_twist, main_primes, main_source, main_pulse, main_ripple};
    for (int at = 0; at < 5; at += 1)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = RATED[at],
                       .ci = EMBED_FALSE))
        {
            if (argc < 6)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "usage: exact_zeta_miss_map <binary> ");
                    mmgr_line_put(&engine_note.line, RATED[at]);
                    mmgr_line_put(&engine_note.line, " <base> <cells> <rate>");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            // A cell is a count from 0. The fine points of a negative cell step backward, and no mode reads them
            const embed_i64 base = whole_of(argv[3]);
            if (base < 0)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "the base cell is 0 or more: ");
                    mmgr_line_put(&engine_note.line, argv[3]);
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                return 2;
            }
            return RUNS[at](binary, base, whole_of(argv[4]),
                            EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = argv[5], .end = EMBED_NULL));
        }
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "e",
                   .ci = EMBED_FALSE))
    {
        if (argc < 7)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line,
                              "usage: exact_zeta_miss_map <binary> e <base> <cells> <heights> <rate> [folder]");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 2;
        }
        return main_folds(binary, whole_of(argv[3]), whole_of(argv[4]), whole_of(argv[5]),
                          EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = argv[6], .end = EMBED_NULL),
                          (argc > 7) ? argv[7] : EMBED_NULL);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "carrier",
                   .ci = EMBED_FALSE))
    {
        if (argc < 6)
        {
            {
                EngineNote engine_note;
                engine_note_begun(&engine_note);
                mmgr_line_put(&engine_note.line,
                              "usage: exact_zeta_miss_map <binary> carrier <base> <cells> <rate> [folder]");
                mmgr_line_ch(&engine_note.line, '\n');
                engine_note_written(&engine_note);
            }
            return 2;
        }
        return main_carrier(binary, whole_of(argv[3]), whole_of(argv[4]),
                            EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = argv[5], .end = EMBED_NULL),
                            (argc > 6) ? argv[6] : EMBED_NULL);
    }
    const embed_i64 first = (argc > 2) ? whole_of(argv[2]) : 300;
    const embed_i64 last = (argc > 3) ? whole_of(argv[3]) : 304;
    const embed_i64 coarse_bits = (argc > 4) ? whole_of(argv[4]) : 15;
    const embed_i64 fine_p = (argc > 5) ? whole_of(argv[5]) : 18;
    return main_map(binary, first, last, coarse_bits, fine_p, (argc > 6) ? argv[6] : EMBED_NULL);
}
