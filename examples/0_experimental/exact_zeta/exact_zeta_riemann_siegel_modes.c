// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file exact_zeta_riemann_siegel_modes.c
 * @brief The modes sphere, motion and triangle of Riemann-Siegel, and its entry.
 *
 * @note exact_zeta_riemann_siegel.c holds the report and the modes omitted and set.
 */
#include "exact_zeta_riemann_siegel_internal.h"

/* ---------------------------------------------------------------- the ball */

/**
 * @brief theta'(t) = Re psi(1/4 + it/2) / 2 - ln(pi) / 2 at the digits, by one route.
 *
 * @param[in]  t      The point [BORROWS].
 * @param[in]  digits The places.
 * @param[in]  shift  The shift.
 * @param[in]  terms  The Bernoulli terms.
 * @param[out] result The value [BORROWS].
 * @note psi comes from the series of Stirling at w = 1/4 + it/2 + shift, less 1 / (1/4 + it/2 + k) for each k below
 *       the shift. With w = (a + ib) / d, Re w^(-2j) = Re (a - ib)^(2j) d^(2j) / (a^2 + b^2)^(2j).
 */
static void theta_prime_route(const DecimalPair *t, embed_i32 digits, embed_i64 shift, embed_i64 terms,
                              OriorExactInteger *result)
{
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger unit;
    z_ten_to(t->places, &unit);
    OriorExactInteger a;
    OriorExactInteger b;
    OriorExactInteger d;
    z_mul_small(&unit, 1 + (4 * shift), &a);
    z_mul_small(&t->numerator, 2, &b);
    z_mul_small(&unit, 4, &d);
    OriorExactInteger size;
    OriorExactInteger product;
    z_mul(&a, &a, &size);
    z_mul(&b, &b, &product);
    z_add(&size, &product, &size);
    OriorExactInteger psi;
    OriorExactInteger log_d;
    zeta_ln_big(&size, digits, &psi);
    zeta_ln_big(&d, digits, &log_d);
    z_mul_small(&log_d, 2, &log_d);
    z_sub(&psi, &log_d, &psi);
    OriorExactInteger two;
    z_set(&two, 2);
    z_floor_div(&psi, &two, &psi);
    z_mul(&scale, &d, &product);
    z_mul(&product, &a, &product);
    OriorExactInteger under;
    z_mul_small(&size, 2, &under);
    z_floor_div(&product, &under, &product);
    z_sub(&psi, &product, &psi);
    OriorExactInteger square_re;
    OriorExactInteger square_im;
    z_mul(&a, &a, &square_re);
    z_mul(&b, &b, &product);
    z_sub(&square_re, &product, &square_re);
    z_mul(&a, &b, &square_im);
    z_mul_small(&square_im, -2, &square_im);
    OriorExactInteger re = square_re;
    OriorExactInteger im = square_im;
    OriorExactInteger d_square;
    OriorExactInteger size_square;
    z_mul(&d, &d, &d_square);
    z_mul(&size, &size, &size_square);
    OriorExactInteger d_power = d_square;
    OriorExactInteger size_power = size_square;
    OriorExactInteger factorial;
    z_set(&factorial, 1);
    for (embed_i64 j = 1; j <= terms; j += 1)
    {
        ZetaRational bernoulli;
        zeta_bernoulli(j, &bernoulli);
        OriorExactInteger term;
        z_mul(&scale, &bernoulli.top, &term);
        z_mul(&term, &factorial, &term);
        z_mul(&term, &re, &term);
        z_mul(&term, &d_power, &term);
        z_mul(&bernoulli.under, &size_power, &under);
        z_floor_div(&term, &under, &term);
        z_sub(&psi, &term, &psi);
        OriorExactInteger next_re;
        OriorExactInteger next_im;
        z_mul(&re, &square_re, &next_re);
        z_mul(&im, &square_im, &product);
        z_sub(&next_re, &product, &next_re);
        z_mul(&re, &square_im, &next_im);
        z_mul(&im, &square_re, &product);
        z_add(&next_im, &product, &next_im);
        re = next_re;
        im = next_im;
        z_mul(&d_power, &d_square, &d_power);
        z_mul(&size_power, &size_square, &size_power);
        z_mul_small(&factorial, (2 * j) * ((2 * j) + 1), &factorial);
    }
    OriorExactInteger t_square;
    z_mul(&t->numerator, &t->numerator, &t_square);
    z_mul_small(&t_square, 4, &t_square);
    for (embed_i64 k = 0; k < shift; k += 1)
    {
        OriorExactInteger c;
        z_mul_small(&unit, 1 + (4 * k), &c);
        OriorExactInteger top;
        z_mul(&scale, &c, &top);
        z_mul_small(&top, 4, &top);
        z_mul(&top, &unit, &top);
        z_mul(&c, &c, &under);
        z_add(&under, &t_square, &under);
        z_floor_div(&top, &under, &top);
        z_sub(&psi, &top, &psi);
    }
    OriorExactInteger pi_log;
    theta_ln_pi(digits, &pi_log);
    z_sub(&psi, &pi_log, &psi);
    z_floor_div(&psi, &two, result);
}

/**
 * @brief theta'(t) at the digits by the routes at N and 2N. N doubles until they agree with the guard dropped.
 *
 * @param[in]  t      The point [BORROWS].
 * @param[in]  digits The places.
 * @param[out] result The second route [BORROWS].
 */
static void theta_prime_at(const DecimalPair *t, embed_i32 digits, OriorExactInteger *result)
{
    embed_i64 n_sum = 1;
    OriorExactInteger one;
    theta_prime_route(t, digits, 1, 1, &one);
    theta_prime_route(t, digits, 2, 2, result);
    for (;;)
    {
        OriorExactInteger first;
        OriorExactInteger second;
        rs_toward_zero(&one, &first);
        rs_toward_zero(result, &second);
        if (orior_exact_equal(&first, &second))
        {
            return;
        }
        n_sum *= 2;
        theta_prime_route(t, digits, n_sum, n_sum, &one);
        theta_prime_route(t, digits, 2 * n_sum, 2 * n_sum, result);
    }
}

/** @brief The ball at one point x = nu + p. */
typedef struct
{
    OriorExactInteger radius;    /**< |z|^2. */
    OriorExactInteger d;         /**< D, the curves that R through C_cut leaves out. */
    OriorExactInteger e;         /**< E = S - R. */
    OriorExactInteger z;         /**< Z = S + R. */
    OriorExactInteger momentum;  /**< L = sum (theta' - ln n) / n. */
    OriorExactInteger energy;    /**< sum (theta' - ln n)^2 / 2n. */
    OriorExactInteger arrival;   /**< The spin of the last wave. */
    OriorExactInteger shadow[2]; /**< The sum of the waves. */
} Ball;

/**
 * @brief The ball at x = nu + p, at the digits + ZETA_GUARD.
 *
 * @param[in]  nu     The cell.
 * @param[in]  p      The delta [BORROWS].
 * @param[in]  cut    The last curve.
 * @param[in]  digits The places.
 * @param[out] ball   The ball [BORROWS].
 * @note D is the curves C_k(1 - 2p) x^(-k - 1/2) for k to cut + 3, with the sign that D = S + R - Z takes. E = S - R
 *       and Z = S + R come from Riemann-Siegel.
 */
static void ball_at(embed_i64 nu, const DecimalPair *p, embed_i64 cut, embed_i32 digits, Ball *ball)
{
    const embed_i32 work = digits + ZETA_GUARD;
    OriorExactInteger scale;
    z_ten_to(work, &scale);
    DecimalPair t;
    rs_time_at(nu, p, work, &t);
    OriorExactInteger theta;
    (void)rs_theta_at(&t, work, &theta);
    OriorExactInteger cosine;
    OriorExactInteger sine;
    zeta_cos_sin(&theta, work, &cosine, &sine);
    ZetaPoint point;
    pair_small(5, 1, &point.sigma);
    point.t = t;
    orior_exact_zero(&ball->radius);
    orior_exact_zero(&ball->shadow[0]);
    orior_exact_zero(&ball->shadow[1]);
    // The powers read pi, ln 2 and ln n at the work places from one walk, which ends with the loop
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, work);
    for (embed_i64 n = 1; n <= nu; n += 1)
    {
        OriorExactInteger wave[4];
        zeta_power_walked(&walk, n, &point, wave);
        OriorExactInteger first;
        OriorExactInteger second;
        OriorExactInteger re;
        OriorExactInteger im;
        z_mul(&cosine, &wave[0], &first);
        z_mul(&sine, &wave[1], &second);
        z_sub(&first, &second, &re);
        z_floor_div(&re, &scale, &re);
        z_mul(&sine, &wave[0], &first);
        z_mul(&cosine, &wave[1], &second);
        z_add(&first, &second, &im);
        z_floor_div(&im, &scale, &im);
        z_mul(&re, &re, &first);
        z_mul(&im, &im, &second);
        z_add(&ball->radius, &first, &ball->radius);
        z_add(&ball->radius, &second, &ball->radius);
        z_add(&ball->shadow[0], &re, &ball->shadow[0]);
        z_add(&ball->shadow[1], &im, &ball->shadow[1]);
    }
    zeta_power_walk_ended(&walk);
    z_floor_div(&ball->radius, &scale, &ball->radius);
    OriorExactInteger s;
    OriorExactInteger r;
    rs_cut_at(nu, p, digits, cut, &s, &r);
    OriorExactInteger unit;
    OriorExactInteger big_x;
    point_of(nu, p, &unit, &big_x);
    OriorExactInteger inv_root;
    inverse_root(&scale, &unit, &big_x, &inv_root);
    OriorExactInteger num;
    z_mul_small(&p->numerator, 2, &num);
    z_sub(&unit, &num, &num);
    orior_exact_zero(&ball->d);
    for (embed_i64 k = cut + 1; k < (cut + 4); k += 1)
    {
        OriorExactInteger term;
        curve_term(k, &num, &unit, digits, &inv_root, &unit, &big_x, &scale, 1, &term);
        z_add(&ball->d, &term, &ball->d);
    }
    z_mul_small(&ball->d, -cell_sign_of(nu), &ball->d);
    OriorExactInteger turn;
    theta_prime_at(&t, work, &turn);
    orior_exact_zero(&ball->momentum);
    orior_exact_zero(&ball->energy);
    for (embed_i64 n = 1; n <= nu; n += 1)
    {
        OriorExactInteger log;
        zeta_ln(n, work, &log);
        OriorExactInteger spin;
        z_sub(&turn, &log, &spin);
        OriorExactInteger under;
        z_set(&under, n);
        OriorExactInteger part;
        z_floor_div(&spin, &under, &part);
        z_add(&ball->momentum, &part, &ball->momentum);
        z_mul(&spin, &spin, &part);
        z_mul_small(&scale, 2 * n, &under);
        z_floor_div(&part, &under, &part);
        z_add(&ball->energy, &part, &ball->energy);
        ball->arrival = spin;
    }
    OriorExactInteger guard;
    z_ten_to(ZETA_GUARD, &guard);
    z_sub(&s, &r, &ball->e);
    z_mul(&ball->e, &guard, &ball->e);
    z_add(&s, &r, &ball->z);
    z_mul(&ball->z, &guard, &ball->z);
}

/**
 * @brief Makes a folder, where it does not exist.
 *
 * @param[in] path The path [BORROWS].
 */
static void make_folder(const char *path)
{
    (void)platform_folder_made(path);
}

/**
 * @brief The main of the sphere mode: the ball over cells first to last on 2^m parts, its trace in build/sphere.
 *
 * @param[in] first  The first cell.
 * @param[in] last   The last cell.
 * @param[in] cut    The last curve.
 * @param[in] m      The bits of the parts.
 * @param[in] digits The places.
 * @return           The exit code.
 * @note The main sum's waves are one point on a sphere. Each wave z_n = e^(i theta) n^-s on the line is one complex
 *       coordinate of radius n^(-1/2), and turns at theta'(t) - ln n.
 * @note Over a cell the point (z_1, ..., z_nu) keeps |z|^2 = H_nu, the harmonic number, and moves on a torus inside
 *       that sphere. Z = 2 Re sum z_n + R is its shadow on the diagonal.
 */
static int sphere_main(embed_i64 first, embed_i64 last, embed_i64 cut, embed_i64 m, embed_i32 digits)
{
    PlatformFile *const out = platform_file_output();
    const embed_i32 work = digits + ZETA_GUARD;
    OriorExactInteger scale;
    z_ten_to(work, &scale);
    const embed_i64 steps = (embed_i64)1 << m;
    make_folder("build");
    make_folder("build/sphere");
    char path[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&buffer_line, "build/sphere/ball_");
        mmgr_line_decimal_signed(&buffer_line, (long long)first);
        mmgr_line_put(&buffer_line, "_");
        mmgr_line_decimal_signed(&buffer_line, (long long)last);
        mmgr_line_put(&buffer_line, "_cut_");
        mmgr_line_decimal_signed(&buffer_line, (long long)cut);
        mmgr_line_put(&buffer_line, ".tsv");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const trace = platform_file_open(path, "w");
    if (trace == EMBED_NULL)
    {
        zeta_stop("cannot write the trace");
    }
    platform_file_text_put("x\tradius_squared_less_h\tD\tE\tZ\tL\tenergy\tW_re\tW_im\n", trace);
    Ball *const rows = (Ball *)siegel_memory(platform_cell_taken(
        ((embed_word)steps + 1u) * EMBED_SIZEOF(Ball), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    int *const flags = (int *)siegel_memory(platform_cell_taken(
        (((embed_word)steps * 2u) + 2u) * EMBED_SIZEOF(int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        const embed_i64 begun = now_ms();
        OriorExactInteger harmonic;
        orior_exact_zero(&harmonic);
        for (embed_i64 n = 1; n <= nu; n += 1)
        {
            OriorExactInteger under;
            OriorExactInteger part;
            z_set(&under, n);
            z_floor_div(&scale, &under, &part);
            z_add(&harmonic, &part, &harmonic);
        }
        OriorExactInteger gap;
        orior_exact_zero(&gap);
        for (embed_i64 j = 0; j <= steps; j += 1)
        {
            DecimalPair p;
            // m is small, and fits the places.
            dyadic_pair(j, (embed_i32)m, &p);
            ball_at(nu, &p, cut, digits, &rows[j]);
            DecimalPair x;
            dyadic_pair((nu * steps) + j, (embed_i32)m, &x);
            char text[512];
            pair_text(&x, (embed_i32)m, text, EMBED_SIZEOF(text));
            platform_file_text_put(text, trace);
            OriorExactInteger less;
            z_sub(&rows[j].radius, &harmonic, &less);
            const OriorExactInteger *const values[8] = {
                &less,           &rows[j].d,         &rows[j].e,        &rows[j].z, &rows[j].momentum,
                &rows[j].energy, &rows[j].shadow[0], &rows[j].shadow[1]};
            for (int at = 0; at < 8; at += 1)
            {
                signed_text(values[at], work, text, EMBED_SIZEOF(text));
                {
                    mmgr_line_put(platform_file_line(trace), "\t");
                    mmgr_line_put(platform_file_line(trace), text);
                }
            }
            platform_file_text_put("\n", trace);
            OriorExactInteger size;
            z_abs(&less, &size);
            gap = (z_cmp(&size, &gap) > 0) ? size : gap;
        }
        embed_word flips[3];
        for (int which = 0; which < 3; which += 1)
        {
            for (embed_i64 j = 0; j <= steps; j += 1)
            {
                const OriorExactInteger *const value =
                    (which == 0) ? &rows[j].d : ((which == 1) ? &rows[j].e : &rows[j].z);
                flags[j] = value->sign > 0;
            }
            flips[which] = sign_changes(flags, (embed_word)steps + 1u, EMBED_NULL);
        }
        for (embed_i64 j = 0; j <= (2 * steps); j += 1)
        {
            DecimalPair p;
            dyadic_pair(j, (embed_i32)(m + 1), &p);
            OriorExactInteger s;
            OriorExactInteger r;
            rs_cut_at(nu, &p, digits, cut, &s, &r);
            OriorExactInteger z_value;
            z_add(&s, &r, &z_value);
            flags[j] = z_value.sign > 0;
        }
        const embed_word z_finer = sign_changes(flags, ((embed_word)steps * 2u) + 1u, EMBED_NULL);
        OriorExactInteger drop;
        z_ten_to(work - 12, &drop);
        OriorExactInteger reads[4];
        z_floor_div(&rows[0].momentum, &drop, &reads[0]);
        z_floor_div(&rows[steps].momentum, &drop, &reads[1]);
        z_floor_div(&rows[0].energy, &drop, &reads[2]);
        z_floor_div(&rows[steps].energy, &drop, &reads[3]);
        char texts[5][256];
        for (int at = 0; at < 4; at += 1)
        {
            signed_text(&reads[at], 12, texts[at], EMBED_SIZEOF(texts[at]));
        }
        signed_text(&rows[0].arrival, work, texts[4], EMBED_SIZEOF(texts[4]));
        char gap_text[256];
        z_text(&gap, gap_text, EMBED_SIZEOF(gap_text));
        {
            mmgr_line_put(platform_file_line(out), "  cell ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
            mmgr_line_put(platform_file_line(out), "  |z|^2 - H within ");
            mmgr_line_put(platform_file_line(out), gap_text);
            mmgr_line_put(platform_file_line(out), " units of 10^-");
            mmgr_line_decimal_signed(platform_file_line(out), (int)work);
            mmgr_line_put(platform_file_line(out), "  sign changes of D ");
            mmgr_line_decimal(platform_file_line(out), (unsigned long long)flips[0], 1u);
            mmgr_line_put(platform_file_line(out), ", E ");
            mmgr_line_decimal(platform_file_line(out), (unsigned long long)flips[1], 1u);
            mmgr_line_put(platform_file_line(out), ", Z ");
            mmgr_line_decimal(platform_file_line(out), (unsigned long long)flips[2], 1u);
            mmgr_line_put(platform_file_line(out), " (Z on 2^");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(m + 1));
            mmgr_line_put(platform_file_line(out), " parts ");
            mmgr_line_decimal(platform_file_line(out), (unsigned long long)z_finer, 1u);
            mmgr_line_put(platform_file_line(out), ")  L ");
            mmgr_line_put(platform_file_line(out), texts[0]);
            mmgr_line_put(platform_file_line(out), " to ");
            mmgr_line_put(platform_file_line(out), texts[1]);
            mmgr_line_put(platform_file_line(out), "  energy ");
            mmgr_line_put(platform_file_line(out), texts[2]);
            mmgr_line_put(platform_file_line(out), " to ");
            mmgr_line_put(platform_file_line(out), texts[3]);
            mmgr_line_put(platform_file_line(out), "  wave ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
            mmgr_line_put(platform_file_line(out), " arrives turning at ");
            mmgr_line_put(platform_file_line(out), texts[4]);
            mmgr_line_put(platform_file_line(out), "  ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(now_ms() - begun));
            mmgr_line_put(platform_file_line(out), " ms\n");
        }
        platform_file_flush(out);
    }
    platform_file_close(trace);
    platform_cell_released(rows, platform_place_g_program_owner);
    platform_cell_released(flags, platform_place_g_program_owner);
    {
        mmgr_line_put(platform_file_line(out), "  the trace: ");
        mmgr_line_put(platform_file_line(out), path);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    return 0;
}

/* ---------------------------------------------------------------- the motion of the ball against its permutations */

/** @brief The seed of the drawn orders, as the shuffles of the tree name it. */
#define SHUFFLE_SEED 0x51F7u

/** @brief Each ball at one point of a cell. */
typedef struct
{
    OriorExactInteger t;        /**< t at the work. */
    OriorExactInteger theta;    /**< theta at the work. */
    OriorExactInteger e;        /**< The budget on M. */
    OriorExactInteger e_d;      /**< The budget on M'. */
    OriorExactInteger rate_sum; /**< The sum over n of (theta' - ln n)^2 / n. */
    OriorExactInteger *m;       /**< M of each ball [OWNS]. */
    OriorExactInteger *d;       /**< The part of M' of the waves of each ball [OWNS]. */
} MotionPoint;

/** @brief What the walk over one cell shares. */
typedef struct
{
    embed_i64 nu;                   /**< The cell. */
    embed_i32 digits;               /**< The places. */
    embed_word ball_count;          /**< How many balls. */
    OriorExactInteger (**balls)[2]; /**< The constant turn of each wave, per ball [BORROWS]. */
    const OriorExactInteger *logs;  /**< ln n at the work [BORROWS]. */
    OriorExactInteger bounds[3];    /**< B1, B2 and R1. */
    OriorExactInteger rho;          /**< The bound of Gabcke. */
    OriorExactInteger scale;        /**< The scale of the work. */
    embed_i64 bits;                 /**< The bits of the grid. */
    embed_i64 deepest;              /**< How many more bits a walk may halve. */
    embed_u64 asked;                /**< How many points the walk asked for. */
    embed_i64 *zeros;               /**< The zeros of M of each ball [OWNS]. */
    embed_i64 *open;                /**< The intervals left open, per ball [OWNS]. */
    embed_i64 truth[2];             /**< The zeros of Z itself, and the intervals that rho leaves open. */
} MotionCell;

/**
 * @brief The constant turn of each wave under one null, as unit pairs at the scale, with wave 1 unturned.
 *
 * @param[in]  heads  The direction of each wave at the start of the cell [BORROWS].
 * @param[in]  nu     How many waves.
 * @param[in]  locked 1 to permute the primes and carry them by factors, 0 to permute 2 to nu freely.
 * @param[in]  seed   The seed of the draw.
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] turns  The turns [BORROWS]. nu of them.
 * @note A wave sent to the direction of another turns by that direction times the conjugate of its own. A draw that
 *       moves no seat is the identity, and the code draws again at the seed 2^16 on.
 */
static void null_turns(const OriorExactInteger (*heads)[2], embed_i64 nu, int locked, embed_u32 seed,
                       const OriorExactInteger *scale, OriorExactInteger (*turns)[2])
{
    embed_i64 *const seats = (embed_i64 *)siegel_memory(platform_cell_taken(
        ((embed_word)nu + 1u) * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word count = 0u;
    for (embed_i64 n = 2; n <= nu; n += 1)
    {
        if (!locked || is_prime(n))
        {
            seats[count] = n;
            count += 1u;
        }
    }
    unsigned char *const order = (unsigned char *)siegel_memory(
        platform_cell_taken(count + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (;;)
    {
        for (embed_word at = 0u; at < count; at += 1u)
        {
            // The seats number fewer than 256 for the cells of this report.
            order[at] = (unsigned char)at;
        }
        zeta_permuted(order, count, seed);
        int identity = 1;
        for (embed_word at = 0u; at < count; at += 1u)
        {
            identity = identity && (order[at] == at);
        }
        if ((count <= 1u) || !identity)
        {
            break;
        }
        seed += 1u << 16;
    }
    OriorExactInteger(*const sent)[2] = (OriorExactInteger(*)[2])siegel_memory(
        platform_cell_cleared((embed_word)nu + 1u, EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner,
                              PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const embed_i64 n = seats[at];
        const embed_i64 m = seats[order[at]];
        OriorExactInteger conjugate[2];
        conjugate[0] = heads[n - 1][0];
        z_neg(&heads[n - 1][1], &conjugate[1]);
        turned(heads[m - 1], conjugate, scale, sent[n]);
    }
    turns[0][0] = *scale;
    orior_exact_zero(&turns[0][1]);
    for (embed_i64 n = 2; n <= nu; n += 1)
    {
        OriorExactInteger turn[2];
        turn[0] = *scale;
        orior_exact_zero(&turn[1]);
        embed_i64 primes[64];
        embed_i64 powers[64];
        embed_word factor_count = 1u;
        primes[0] = n;
        powers[0] = 1;
        if (locked)
        {
            factor_count = factored(n, primes, powers);
        }
        for (embed_word at = 0u; at < factor_count; at += 1u)
        {
            for (embed_i64 repeat = 0; repeat < powers[at]; repeat += 1)
            {
                turned(turn, sent[primes[at]], scale, turn);
            }
        }
        turns[n - 1][0] = turn[0];
        turns[n - 1][1] = turn[1];
    }
    platform_cell_released(sent, platform_place_g_program_owner);
    platform_cell_released(order, platform_place_g_program_owner);
    platform_cell_released(seats, platform_place_g_program_owner);
}

/**
 * @brief C(row, column) for a small column, zero where the column passes the row.
 *
 * @param[in]  row    The row.
 * @param[in]  column The column.
 * @param[out] result The value [BORROWS].
 */
static void binomial_small(embed_i64 row, embed_i64 column, OriorExactInteger *result)
{
    if (column > row)
    {
        orior_exact_zero(result);
        return;
    }
    z_set(result, 1);
    for (embed_i64 at = 0; at < column; at += 1)
    {
        z_mul_small(result, row - at, result);
        OriorExactInteger under;
        z_set(&under, at + 1);
        z_div_exact(result, &under, result);
    }
}

/**
 * @brief Upper bounds on |C_k|, |C_k'| and |C_k''| over -1 <= z <= 1.
 *
 * @param[in]  k      The index of the curve.
 * @param[in]  work   The places.
 * @param[out] bounds The three bounds [BORROWS].
 * @note Each is the sum of the sizes of the Taylor coefficients times 1, i and i (i - 1), each read at the work.
 *       The code raises it by the count of the terms in units.
 */
void magnitudes(embed_i64 k, embed_i32 work, ZetaRational bounds[3])
{
    const embed_i64 count = 96;
    OriorExactInteger scale;
    z_ten_to(work, &scale);
    // The coefficients last for this call alone: the temporary tier
    ZetaRow gamma;
    rs_gamma_made(k, count, work, &gamma, PLATFORM_TIER_TEMPORARY);
    const ZetaRow *const g = &gamma;
    for (embed_i64 m = 0; m < 3; m += 1)
    {
        OriorExactInteger total;
        orior_exact_zero(&total);
        for (embed_i64 i = 0; i < count; i += 1)
        {
            OriorExactInteger value;
            z_abs(&g->values[i], &value);
            OriorExactInteger choose;
            binomial_small(i, m, &choose);
            z_mul(&value, &choose, &value);
            z_mul_small(&value, (m == 2) ? 2 : 1, &value);
            z_add(&total, &value, &total);
        }
        OriorExactInteger extra;
        z_set(&extra, count + 1);
        z_add(&total, &extra, &total);
        rational_make(&total, &scale, &bounds[m]);
    }
    row_free(&gamma);
}

/**
 * @brief The bounds of the cell, whole units at the work, shared by each ball.
 *
 * @param[in]  nu     The cell.
 * @param[in]  work   The places.
 * @param[out] bounds B1 on |M'|, B2 on |M''|, and R1 on the derivative of the two terms of R [BORROWS].
 * @param[out] rho    The bound of Gabcke on what R through C_1 leaves out [BORROWS].
 * @note M = 2 Re sum z_n + R, and R = (-1)^(nu-1) sum over k <= 1 of C_k(z) x^(-k-1/2). Here z = 1 - 2(x - nu) and
 *       x = sqrt(t / 2pi). The bound rho is |R| <= 0.053 t^(-5/4) for t >= 200 (Gabcke; Hiary, (1.4)), at the least
 *       t of the cell.
 * @note Each wave is a vector of length n^(-1/2) that turns at theta' - ln n. It is at most ln((nu + 1) / n) +
 *       1 / t^2 in size over the cell, and theta'' is at most 1 / t. |dx/dt| = 1 / (4pi x), and
 *       |d^2x/dt^2| = 1 / (16pi^2 x^3). Each bound is a sum of magnitudes, with each factor raised where read.
 */
void budgets(embed_i64 nu, embed_i32 work, OriorExactInteger bounds[3], OriorExactInteger *rho)
{
    OriorExactInteger scale;
    z_ten_to(work, &scale);
    ZetaRational pi_low;
    rational_small(314159, 100000, &pi_low);
    ZetaRational t_low;
    ZetaRational value;
    rational_small(2 * nu * nu, 1, &value);
    rational_mul(&value, &pi_low, &t_low);
    ZetaRational one;
    rational_small(1, 1, &one);
    ZetaRational t_square;
    rational_mul(&t_low, &t_low, &t_square);
    ZetaRational inverse_square;
    rational_div(&one, &t_square, &inverse_square);
    ZetaRational inverse_t;
    rational_div(&one, &t_low, &inverse_t);
    OriorExactInteger root_nu;
    OriorExactInteger nu_value;
    z_set(&nu_value, nu);
    z_isqrt(&nu_value, &root_nu);
    ZetaRational root;
    OriorExactInteger unit_one;
    z_set(&unit_one, 1);
    rational_make(&unit_one, &root_nu, &root);
    OriorExactInteger log_top;
    zeta_ln(nu + 1, work, &log_top);
    ZetaRational spin_sum;
    ZetaRational square_sum;
    rational_small(0, 1, &spin_sum);
    rational_small(0, 1, &square_sum);
    for (embed_i64 n = 1; n <= nu; n += 1)
    {
        OriorExactInteger log;
        zeta_ln(n, work, &log);
        OriorExactInteger top;
        z_sub(&log_top, &log, &top);
        OriorExactInteger two;
        z_set(&two, 2);
        z_add(&top, &two, &top);
        ZetaRational spin;
        rational_make(&top, &scale, &spin);
        rational_add(&spin, &inverse_square, &spin);
        OriorExactInteger square;
        z_mul(&scale, &scale, &square);
        OriorExactInteger under;
        z_set(&under, n);
        z_floor_div(&square, &under, &square);
        z_isqrt(&square, &top);
        z_add(&top, &two, &top);
        ZetaRational size;
        rational_make(&top, &scale, &size);
        ZetaRational part;
        rational_mul(&size, &spin, &part);
        rational_add(&spin_sum, &part, &spin_sum);
        rational_mul(&spin, &spin, &part);
        rational_add(&part, &inverse_t, &part);
        rational_mul(&size, &part, &part);
        rational_add(&square_sum, &part, &square_sum);
    }
    ZetaRational speed;
    ZetaRational pull;
    ZetaRational four;
    rational_small(4 * nu, 1, &four);
    rational_mul(&four, &pi_low, &speed);
    rational_div(&one, &speed, &speed);
    ZetaRational sixteen;
    rational_small(16 * nu * nu * nu, 1, &sixteen);
    rational_mul(&sixteen, &pi_low, &pull);
    rational_mul(&pull, &pi_low, &pull);
    rational_div(&one, &pull, &pull);
    ZetaRational first;
    ZetaRational second;
    rational_small(0, 1, &first);
    rational_small(0, 1, &second);
    ZetaRational nu_rational;
    rational_small(nu, 1, &nu_rational);
    for (embed_i64 k = 0; k < 2; k += 1)
    {
        ZetaRational level[3];
        magnitudes(k, work, level);
        ZetaRational fall = root;
        for (embed_i64 at = 0; at < k; at += 1)
        {
            rational_div(&fall, &nu_rational, &fall);
        }
        ZetaRational half;
        rational_small((2 * k) + 1, 2, &half);
        ZetaRational part;
        ZetaRational term;
        rational_small(2, 1, &term);
        rational_mul(&term, &level[1], &term);
        rational_mul(&half, &level[0], &part);
        rational_div(&part, &nu_rational, &part);
        rational_add(&term, &part, &term);
        rational_mul(&term, &fall, &term);
        rational_add(&first, &term, &first);
        rational_small(4, 1, &term);
        rational_mul(&term, &level[2], &term);
        rational_small(4, 1, &part);
        rational_mul(&part, &half, &part);
        rational_mul(&part, &level[1], &part);
        rational_div(&part, &nu_rational, &part);
        rational_add(&term, &part, &term);
        ZetaRational half_next;
        rational_add(&half, &one, &half_next);
        rational_mul(&half, &half_next, &part);
        rational_mul(&part, &level[0], &part);
        rational_div(&part, &nu_rational, &part);
        rational_div(&part, &nu_rational, &part);
        rational_add(&term, &part, &term);
        rational_mul(&term, &fall, &term);
        rational_add(&second, &term, &second);
    }
    ZetaRational r_one;
    rational_mul(&first, &speed, &r_one);
    ZetaRational r_two;
    rational_mul(&second, &speed, &r_two);
    rational_mul(&r_two, &speed, &r_two);
    ZetaRational part;
    rational_mul(&first, &pull, &part);
    rational_add(&r_two, &part, &r_two);
    ZetaRational b_one;
    ZetaRational two;
    rational_small(2, 1, &two);
    rational_mul(&two, &spin_sum, &b_one);
    rational_add(&b_one, &r_one, &b_one);
    ZetaRational b_two;
    rational_mul(&two, &square_sum, &b_two);
    rational_add(&b_two, &r_two, &b_two);
    OriorExactInteger whole;
    z_floor_div(&t_low.top, &t_low.under, &whole);
    OriorExactInteger quarter;
    z_isqrt(&whole, &quarter);
    z_isqrt(&quarter, &quarter);
    ZetaRational bound;
    OriorExactInteger top;
    z_set(&top, 53);
    OriorExactInteger bottom;
    z_mul(&whole, &quarter, &bottom);
    z_mul_small(&bottom, 1000, &bottom);
    rational_make(&top, &bottom, &bound);
    ceiling(&b_one, &scale, &bounds[0]);
    ceiling(&b_two, &scale, &bounds[1]);
    ceiling(&r_one, &scale, &bounds[2]);
    ceiling(&bound, &scale, rho);
}

/**
 * @brief Each ball at x = nu + j / 2^depth, at the digits + ZETA_GUARD.
 *
 * @param[in,out] cell  The cell [BORROWS].
 * @param[in]     j     The numerator.
 * @param[in]     depth The bits of the denominator.
 * @param[out]    point The balls [BORROWS]. The caller frees them with motion_point_free.
 * @note Each ball holds t, theta, and M = 2 Re W + R through C_1. It holds the part of M' of the waves,
 *       -2 Im sum (theta' - ln n) z_n. It holds the budgets of the point: E on M and E' on M'.
 * @note E sums magnitudes. The floors of each wave give at most 20 t + 1000 units a wave, twice over for 2 Re. Those
 *       are the floors of its logarithm, power, cosine and sine, and the turn. The rotation of the frame gives at most
 *       the floor of theta times |W| <= nu, twice. The two terms of R read at the digits give 4 10^ZETA_GUARD units.
 */
static void motion_point(MotionCell *cell, const OriorExactInteger *j, embed_i64 depth, MotionPoint *point)
{
    cell->asked += 1u;
    const embed_i64 nu = cell->nu;
    const embed_i32 work = cell->digits + ZETA_GUARD;
    const OriorExactInteger *const scale = &cell->scale;
    DecimalPair p;
    OriorExactInteger five;
    z_set(&five, 1);
    for (embed_i64 at = 0; at < depth; at += 1)
    {
        z_mul_small(&five, 5, &five);
    }
    OriorExactInteger value;
    z_mul(j, &five, &value);
    // The depth of a bisection is small, and fits the places.
    pair_make(&value, (embed_i32)depth, &p);
    DecimalPair t;
    rs_time_at(nu, &p, work, &t);
    const embed_i64 n_sum = rs_theta_at(&t, work, &point->theta);
    point->t = t.numerator;
    OriorExactInteger cosine;
    OriorExactInteger sine;
    zeta_cos_sin(&point->theta, work, &cosine, &sine);
    ZetaPoint at_point;
    pair_small(5, 1, &at_point.sigma);
    at_point.t = t;
    OriorExactInteger(*const waves)[2] = (OriorExactInteger(*)[2])siegel_memory(platform_cell_taken(
        (embed_word)nu * EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    // The cell holds ln n at the work places. The walk gives pi and ln 2 there, and holds no logs
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, work);
    for (embed_i64 n = 1; n <= nu; n += 1)
    {
        OriorExactInteger wave[4];
        zeta_power_of_log(&walk, &cell->logs[n - 1], &at_point, wave);
        OriorExactInteger first;
        OriorExactInteger second;
        z_mul(&cosine, &wave[0], &first);
        z_mul(&sine, &wave[1], &second);
        z_sub(&first, &second, &waves[n - 1][0]);
        z_floor_div(&waves[n - 1][0], scale, &waves[n - 1][0]);
        z_mul(&sine, &wave[0], &first);
        z_mul(&cosine, &wave[1], &second);
        z_add(&first, &second, &waves[n - 1][1]);
        z_floor_div(&waves[n - 1][1], scale, &waves[n - 1][1]);
    }
    zeta_power_walk_ended(&walk);
    OriorExactInteger turn;
    theta_prime_at(&t, work, &turn);
    OriorExactInteger *const rates = (OriorExactInteger *)siegel_memory(platform_cell_taken(
        (embed_word)nu * EMBED_SIZEOF(*rates), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    orior_exact_zero(&point->rate_sum);
    for (embed_i64 n = 1; n <= nu; n += 1)
    {
        z_sub(&turn, &cell->logs[n - 1], &rates[n - 1]);
        OriorExactInteger square;
        z_mul(&rates[n - 1], &rates[n - 1], &square);
        OriorExactInteger under;
        z_set(&under, n);
        z_floor_div(&square, &under, &square);
        z_add(&point->rate_sum, &square, &point->rate_sum);
    }
    OriorExactInteger r;
    rs_remainder_at(nu, &p, 1, cell->digits, &r);
    // The point's cells last past this call until motion_point_free. No call below the caller holds that life: the
    // persistent tier
    point->m = (OriorExactInteger *)siegel_memory(platform_cell_taken(
        cell->ball_count * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    point->d = (OriorExactInteger *)siegel_memory(platform_cell_taken(
        cell->ball_count * EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    for (embed_word ball = 0u; ball < cell->ball_count; ball += 1u)
    {
        OriorExactInteger re_sum;
        OriorExactInteger slope;
        orior_exact_zero(&re_sum);
        orior_exact_zero(&slope);
        for (embed_i64 n = 0; n < nu; n += 1)
        {
            OriorExactInteger seen[2];
            turned(cell->balls[ball][n], waves[n], scale, seen);
            z_add(&re_sum, &seen[0], &re_sum);
            OriorExactInteger product;
            z_mul(&rates[n], &seen[1], &product);
            z_add(&slope, &product, &slope);
        }
        z_mul_small(&re_sum, 2, &point->m[ball]);
        z_add(&point->m[ball], &r, &point->m[ball]);
        z_mul_small(&slope, -2, &slope);
        z_floor_div(&slope, scale, &point->d[ball]);
    }
    OriorExactInteger drift;
    theta_floor(&t, n_sum, work, &drift);
    OriorExactInteger whole;
    z_floor_div(&t.numerator, scale, &whole);
    OriorExactInteger extra;
    z_set(&extra, 1);
    z_add(&whole, &extra, &whole);
    z_mul_small(&whole, 20, &point->e);
    z_set(&extra, 1000);
    z_add(&point->e, &extra, &point->e);
    z_mul_small(&point->e, 2 * nu, &point->e);
    OriorExactInteger part;
    z_mul_small(&drift, 2 * nu, &part);
    z_add(&point->e, &part, &point->e);
    z_ten_to(ZETA_GUARD, &part);
    z_mul_small(&part, 4, &part);
    z_add(&point->e, &part, &point->e);
    z_set(&extra, 1);
    z_add(&point->e, &extra, &point->e);
    embed_i64 length = 0;
    for (embed_i64 rest = nu; rest > 0; rest >>= 1)
    {
        length += 1;
    }
    z_mul_small(&point->e, length + 2, &point->e_d);
    z_mul_small(&drift, 2 * nu, &part);
    z_add(&point->e_d, &part, &point->e_d);
    platform_cell_released(rates, platform_place_g_program_owner);
    platform_cell_released(waves, platform_place_g_program_owner);
}

/**
 * @brief Frees the balls of a point.
 *
 * @param[in,out] point The balls [BORROWS].
 */
static void motion_point_free(MotionPoint *point)
{
    platform_cell_released(point->m, platform_place_g_program_owner);
    platform_cell_released(point->d, platform_place_g_program_owner);
}

/** @brief The verdicts of settle: none of the budgets decides, no zero, or one zero. */
enum
{
    SETTLE_OPEN = -1,
    SETTLE_NONE = 0,
    SETTLE_ONE = 1
};

/**
 * @brief Whether ball k's M has no zero between two points, exactly one, or neither, by the budgets.
 *
 * @param[in] left  The left point [BORROWS].
 * @param[in] right The right point [BORROWS].
 * @param[in] k     The ball.
 * @param[in] cell  The cell [BORROWS].
 * @param[in] rho   The bound on |Z - M|, or zero for M itself [BORROWS].
 * @return          SETTLE_NONE, SETTLE_ONE or SETTLE_OPEN.
 * @note With rho, the same for Z itself, and SETTLE_ONE then means at least one.
 */
static int motion_settle(const MotionPoint *left, const MotionPoint *right, embed_word k, const MotionCell *cell,
                         const OriorExactInteger *rho)
{
    const OriorExactInteger *const a = &left->m[k];
    const OriorExactInteger *const b = &right->m[k];
    OriorExactInteger e = (z_cmp(&left->e, &right->e) >= 0) ? left->e : right->e;
    z_add(&e, rho, &e);
    OriorExactInteger reach;
    z_sub(&right->t, &left->t, &reach);
    OriorExactInteger size_a;
    OriorExactInteger size_b;
    z_abs(a, &size_a);
    z_abs(b, &size_b);
    if ((z_cmp(&size_a, &e) <= 0) || (z_cmp(&size_b, &e) <= 0))
    {
        return SETTLE_OPEN;
    }
    OriorExactInteger twice;
    z_mul_small(&e, 2, &twice);
    if ((a->sign > 0) == (b->sign > 0))
    {
        OriorExactInteger room;
        z_add(&size_a, &size_b, &room);
        OriorExactInteger travel;
        times_over(&cell->bounds[0], &reach, &cell->scale, &travel);
        z_sub(&room, &travel, &room);
        return (z_cmp(&room, &twice) > 0) ? SETTLE_NONE : SETTLE_OPEN;
    }
    if (rho->sign != 0)
    {
        return SETTLE_ONE;
    }
    const OriorExactInteger *const da = &left->d[k];
    const OriorExactInteger *const db = &right->d[k];
    OriorExactInteger ed = (z_cmp(&left->e_d, &right->e_d) >= 0) ? left->e_d : right->e_d;
    z_add(&ed, &cell->bounds[2], &ed);
    OriorExactInteger size_da;
    OriorExactInteger size_db;
    z_abs(da, &size_da);
    z_abs(db, &size_db);
    OriorExactInteger room;
    z_add(&size_da, &size_db, &room);
    OriorExactInteger travel;
    times_over(&cell->bounds[1], &reach, &cell->scale, &travel);
    z_sub(&room, &travel, &room);
    OriorExactInteger twice_ed;
    z_mul_small(&ed, 2, &twice_ed);
    const int certain = ((da->sign > 0) == (db->sign > 0)) && (z_cmp(&size_da, &ed) > 0) &&
                        (z_cmp(&size_db, &ed) > 0) && (z_cmp(&room, &twice_ed) > 0);
    return certain ? SETTLE_ONE : SETTLE_OPEN;
}

/**
 * @brief Settles each pending ball on [j, j + 1] / 2^depth, or halves the interval until its budgets decide.
 *
 * @param[in,out] cell    The cell [BORROWS].
 * @param[in]     j       The numerator of the left end.
 * @param[in]     depth   The bits.
 * @param[in]     left    The left point [BORROWS].
 * @param[in]     right   The right point [BORROWS].
 * @param[in]     pending The balls still open [BORROWS].
 * @param[in]     count   How many.
 */
static void motion_walk(MotionCell *cell, const OriorExactInteger *j, embed_i64 depth, const MotionPoint *left,
                        const MotionPoint *right, const embed_word *pending, embed_word count)
{
    embed_word *const unsure = (embed_word *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word unsure_count = 0u;
    OriorExactInteger zero;
    orior_exact_zero(&zero);
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const embed_word k = pending[at];
        const int found = motion_settle(left, right, k, cell, &zero);
        cell->zeros[k] += (found == SETTLE_ONE) ? 1 : 0;
        if (found == SETTLE_OPEN)
        {
            unsure[unsure_count] = k;
            unsure_count += 1u;
        }
        if ((k == 0u) && (found != SETTLE_OPEN))
        {
            const int sure = motion_settle(left, right, 0u, cell, &cell->rho);
            cell->truth[0] += (sure == SETTLE_ONE) ? 1 : 0;
            cell->truth[1] += (sure == SETTLE_OPEN) ? 1 : 0;
        }
    }
    if ((unsure_count > 0u) && (depth < (cell->bits + cell->deepest)))
    {
        OriorExactInteger twice;
        z_mul_small(j, 2, &twice);
        OriorExactInteger odd;
        OriorExactInteger one;
        z_set(&one, 1);
        z_add(&twice, &one, &odd);
        MotionPoint middle_point;
        motion_point(cell, &odd, depth + 1, &middle_point);
        motion_walk(cell, &twice, depth + 1, left, &middle_point, unsure, unsure_count);
        motion_walk(cell, &odd, depth + 1, &middle_point, right, unsure, unsure_count);
        motion_point_free(&middle_point);
    }
    if (depth >= (cell->bits + cell->deepest))
    {
        for (embed_word at = 0u; at < unsure_count; at += 1u)
        {
            cell->open[unsure[at]] += 1;
        }
    }
    platform_cell_released(unsure, platform_place_g_program_owner);
}

/**
 * @brief The certified sign of M at each Gram index, per ball: 0 absent, 1 negative, 2 positive.
 *
 * @note The signs grow across the cells of the run until motion_main gives them back. They take the movable tier,
 *       where an old cell leaves no hole. A new index starts at zero, which is absent.
 */
typedef struct
{
    PlatformArray sign; /**< The signs by index, each an int [OWNS]. */
} GramSigns;

/**
 * @brief Records the sign at a Gram index.
 *
 * @param[in,out] signs The signs [BORROWS].
 * @param[in]     index The index.
 * @param[in]     value 0 or 1.
 */
static void gram_signs_set(GramSigns *signs, embed_i64 index, int value)
{
    // The indices of the Gram points in these cells are positive and small.
    const embed_word at = (embed_word)index;
    if ((at >= (embed_word)signs->sign.count) && (platform_array_counted(&signs->sign, at + 1u) == 0))
    {
        zeta_stop("out of memory");
    }
    const int kept = value + 1;
    if (platform_array_written(&signs->sign, at, &kept) == 0)
    {
        zeta_stop("a Gram sign did not write");
    }
}

/**
 * @brief The sign at a Gram index: 0 absent, 1 negative, 2 positive.
 *
 * @param[in] signs The signs [BORROWS].
 * @param[in] at    The index, below the count of the signs.
 * @return          The sign.
 */
static int gram_signs_at(const GramSigns *signs, embed_word at)
{
    int kept = 0;
    if (platform_array_read(&signs->sign, at, &kept) == 0)
    {
        zeta_stop("a Gram sign did not read");
    }
    return kept;
}

/**
 * @brief The middle of a list, as the value at half its length in ascending order.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 * @return           The middle.
 */
static embed_i64 middle_of(const embed_i64 *values, embed_word count)
{
    embed_i64 *const sorted = (embed_i64 *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sorted, .src = values, .bytes = count * EMBED_SIZEOF(embed_i64));
    for (embed_word at = 1u; at < count; at += 1u)
    {
        const embed_i64 moving = sorted[at];
        embed_word place = at;
        while ((place > 0u) && (moving < sorted[place - 1u]))
        {
            sorted[place] = sorted[place - 1u];
            place -= 1u;
        }
        sorted[place] = moving;
    }
    const embed_i64 result = sorted[count / 2u];
    platform_cell_released(sorted, platform_place_g_program_owner);
    return result;
}

/**
 * @brief The first value of largest size in a list, as max with key abs of Python.
 *
 * @param[in] values The values [BORROWS].
 * @param[in] count  How many.
 * @return           The value.
 */
static embed_i64 largest_of(const embed_i64 *values, embed_word count)
{
    embed_i64 best = values[0];
    for (embed_word at = 1u; at < count; at += 1u)
    {
        const embed_i64 size = (values[at] < 0) ? -values[at] : values[at];
        const embed_i64 best_size = (best < 0) ? -best : best;
        best = (size > best_size) ? values[at] : best;
    }
    return best;
}

/**
 * @brief The main of the motion mode: the ball over cells first to last against its locked and unlocked nulls.
 *
 * @param[in] first  The first cell. Cells start at 6, where t >= 200 and the bound of Gabcke holds.
 * @param[in] last   The last cell.
 * @param[in] bits   The bits of the grid of each cell.
 * @param[in] draws  The draws of each null.
 * @param[in] digits The places.
 * @return           The exit code.
 * @note The identity is the ball as it is. Two nulls keep each mass 1/n, each spin theta' - ln n, the sphere H_nu,
 *       the frame theta and R. They differ only in the directions where the waves start the cell.
 * @note The locked null permutes the directions of the primes among the primes, and carries them to each n by its
 *       factors. The unlocked null permutes the directions of 2 to nu among themselves, with no regard to factors.
 * @note Per cell, the report gives the flips of the frame and the zeros of M of the identity, with their excess over
 *       the flips. It gives the zeros of Z itself that the budgets certify, the excess of the nulls, and the
 *       intervals left open.
 * @note At the end, the excess summed over the cells. Then the share of Gram points where the certified sign of M
 *       agrees with the sign two Gram points on. That is the law of Gram.
 */
static int motion_main(embed_i64 first, embed_i64 last, embed_i64 bits, embed_i64 draws, embed_i32 digits)
{
    PlatformFile *const out = platform_file_output();
    const embed_i32 work = digits + ZETA_GUARD;
    first = (first > 6) ? first : 6;
    const embed_word ball_count = 1u + (2u * (embed_word)draws);
    embed_i64 *const totals = (embed_i64 *)siegel_memory(platform_cell_cleared(
        ball_count, EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    GramSigns *const gram = (GramSigns *)siegel_memory(platform_cell_cleared(
        ball_count, EMBED_SIZEOF(GramSigns), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word ball = 0u; ball < ball_count; ball += 1u)
    {
        platform_array_begun(&gram[ball].sign, EMBED_SIZEOF(int), platform_place_g_program_owner,
                             PLATFORM_TIER_MOVABLE);
    }
    OriorExactInteger big_pi;
    zeta_pi(work, &big_pi);
    // The heads of every cell read pi and ln 2 at the work places from one walk, which holds no logs
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, work);
    for (embed_i64 nu = first; nu <= last; nu += 1)
    {
        const embed_i64 begun = now_ms();
        MotionCell cell;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &cell, .bytes = EMBED_SIZEOF(cell), .val = 0);
        cell.nu = nu;
        cell.digits = digits;
        cell.ball_count = ball_count;
        cell.bits = bits;
        cell.deepest = 12;
        z_ten_to(work, &cell.scale);
        OriorExactInteger *const logs = (OriorExactInteger *)siegel_memory(platform_cell_taken(
            (embed_word)nu * EMBED_SIZEOF(*logs), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_i64 n = 1; n <= nu; n += 1)
        {
            zeta_ln(n, work, &logs[n - 1]);
        }
        cell.logs = logs;
        // The heads: each wave at x = nu, times n^(1/2).
        DecimalPair zero;
        orior_exact_zero(&zero.numerator);
        zero.places = 0;
        DecimalPair t;
        rs_time_at(nu, &zero, work, &t);
        OriorExactInteger theta;
        (void)rs_theta_at(&t, work, &theta);
        OriorExactInteger cosine;
        OriorExactInteger sine;
        zeta_cos_sin(&theta, work, &cosine, &sine);
        ZetaPoint at_point;
        pair_small(5, 1, &at_point.sigma);
        at_point.t = t;
        OriorExactInteger(*const heads)[2] = (OriorExactInteger(*)[2])siegel_memory(
            platform_cell_taken((embed_word)nu * EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner,
                                PLATFORM_TIER_TEMPORARY));
        for (embed_i64 n = 1; n <= nu; n += 1)
        {
            OriorExactInteger wave[4];
            zeta_power_of_log(&walk, &logs[n - 1], &at_point, wave);
            OriorExactInteger first_part;
            OriorExactInteger second_part;
            OriorExactInteger re;
            OriorExactInteger im;
            z_mul(&cosine, &wave[0], &first_part);
            z_mul(&sine, &wave[1], &second_part);
            z_sub(&first_part, &second_part, &re);
            z_floor_div(&re, &cell.scale, &re);
            z_mul(&sine, &wave[0], &first_part);
            z_mul(&cosine, &wave[1], &second_part);
            z_add(&first_part, &second_part, &im);
            z_floor_div(&im, &cell.scale, &im);
            OriorExactInteger square;
            z_mul(&cell.scale, &cell.scale, &square);
            z_mul_small(&square, n, &square);
            OriorExactInteger root;
            z_isqrt(&square, &root);
            times_over(&re, &root, &cell.scale, &heads[n - 1][0]);
            times_over(&im, &root, &cell.scale, &heads[n - 1][1]);
        }
        OriorExactInteger(**const balls)[2] = (OriorExactInteger(**)[2])siegel_memory(
            platform_cell_taken(ball_count * EMBED_SIZEOF(OriorExactInteger(*)[2]), platform_place_g_program_owner,
                                PLATFORM_TIER_TEMPORARY));
        for (embed_word ball = 0u; ball < ball_count; ball += 1u)
        {
            balls[ball] = (OriorExactInteger(*)[2])siegel_memory(
                platform_cell_taken((embed_word)nu * EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner,
                                    PLATFORM_TIER_TEMPORARY));
        }
        for (embed_i64 n = 0; n < nu; n += 1)
        {
            balls[0][n][0] = cell.scale;
            orior_exact_zero(&balls[0][n][1]);
        }
        for (int locked_pass = 0; locked_pass < 2; locked_pass += 1)
        {
            for (embed_i64 k = 0; k < draws; k += 1)
            {
                const embed_word ball = 1u + ((embed_word)locked_pass * (embed_word)draws) + (embed_word)k;
                // The seed of each draw is a small offset from the seed of the shuffles.
                null_turns(heads, nu, locked_pass == 0, SHUFFLE_SEED + (embed_u32)k, &cell.scale, balls[ball]);
            }
        }
        cell.balls = balls;
        budgets(nu, work, cell.bounds, &cell.rho);
        cell.zeros = (embed_i64 *)siegel_memory(platform_cell_cleared(
            ball_count, EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        cell.open = (embed_i64 *)siegel_memory(platform_cell_cleared(
            ball_count, EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        const embed_word grid_count = ((embed_word)1 << bits) + 1u;
        MotionPoint *const grid = (MotionPoint *)siegel_memory(platform_cell_taken(
            grid_count * EMBED_SIZEOF(MotionPoint), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word j = 0u; j < grid_count; j += 1u)
        {
            OriorExactInteger numerator;
            // The grid has 2^bits + 1 points, and j fits a machine integer.
            z_set(&numerator, (embed_i64)j);
            motion_point(&cell, &numerator, bits, &grid[j]);
        }
        embed_word *const all = (embed_word *)siegel_memory(platform_cell_taken(
            ball_count * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word ball = 0u; ball < ball_count; ball += 1u)
        {
            all[ball] = ball;
        }
        for (embed_word j = 0u; (j + 1u) < grid_count; j += 1u)
        {
            OriorExactInteger numerator;
            // j is below the grid count.
            z_set(&numerator, (embed_i64)j);
            motion_walk(&cell, &numerator, bits, &grid[j], &grid[j + 1u], all, ball_count);
        }
        embed_i64 *const index = (embed_i64 *)siegel_memory(platform_cell_taken(
            grid_count * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        for (embed_word j = 0u; j < grid_count; j += 1u)
        {
            OriorExactInteger ratio;
            z_floor_div(&grid[j].theta, &big_pi, &ratio);
            index[j] = z_small(&ratio);
        }
        const embed_i64 flips = index[grid_count - 1u] - index[0];
        for (embed_word j = 0u; (j + 1u) < grid_count; j += 1u)
        {
            for (embed_i64 k = index[j] + 1; k <= index[j + 1u]; k += 1)
            {
                OriorExactInteger low;
                // j is below the grid count.
                z_set(&low, (embed_i64)j);
                embed_i64 depth = bits;
                OriorExactInteger bound;
                z_mul_small(&big_pi, k, &bound);
                while (depth < (bits + 16))
                {
                    z_mul_small(&low, 2, &low);
                    depth += 1;
                    OriorExactInteger probe;
                    OriorExactInteger one;
                    z_set(&one, 1);
                    z_add(&low, &one, &probe);
                    OriorExactInteger angle;
                    theta_x(nu, &probe, depth, work, &angle);
                    if (z_cmp(&angle, &bound) < 0)
                    {
                        low = probe;
                    }
                }
                MotionPoint here;
                motion_point(&cell, &low, depth, &here);
                for (embed_word ball = 0u; ball < ball_count; ball += 1u)
                {
                    OriorExactInteger size;
                    z_abs(&here.m[ball], &size);
                    if (z_cmp(&size, &here.e) > 0)
                    {
                        gram_signs_set(&gram[ball], k, here.m[ball].sign > 0);
                    }
                }
                motion_point_free(&here);
            }
        }
        OriorExactInteger harmonic;
        orior_exact_zero(&harmonic);
        for (embed_i64 n = 1; n <= nu; n += 1)
        {
            OriorExactInteger under;
            OriorExactInteger part;
            z_set(&under, n);
            z_floor_div(&cell.scale, &under, &part);
            z_add(&harmonic, &part, &harmonic);
        }
        OriorExactInteger expected;
        orior_exact_zero(&expected);
        for (embed_word j = 0u; j < grid_count; j += 1u)
        {
            OriorExactInteger value;
            z_mul(&grid[j].rate_sum, &cell.scale, &value);
            z_floor_div(&value, &harmonic, &value);
            z_isqrt(&value, &value);
            // j is below the grid count.
            z_mul_small(&value, 4 * ((nu << bits) + (embed_i64)j), &value);
            floor_bits(&value, bits, &value);
            z_mul_small(&value, ((j == 0u) || ((j + 1u) == grid_count)) ? 1 : 2, &value);
            z_add(&expected, &value, &expected);
        }
        floor_bits(&expected, bits + 1, &expected);
        embed_i64 *const excess = (embed_i64 *)siegel_memory(platform_cell_taken(
            ball_count * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        embed_i64 open_nulls = 0;
        for (embed_word ball = 0u; ball < ball_count; ball += 1u)
        {
            excess[ball] = cell.zeros[ball] - flips;
            totals[ball] += excess[ball];
            open_nulls += (ball > 0u) ? cell.open[ball] : 0;
        }
        const embed_word draw_count = (embed_word)draws;
        char texts[4][256];
        OriorExactInteger read;
        OriorExactInteger drop;
        z_ten_to(work - 1, &drop);
        z_floor_div(&expected, &drop, &read);
        signed_text(&read, 1, texts[0], EMBED_SIZEOF(texts[0]));
        z_ten_to(work - 3, &drop);
        z_floor_div(&cell.bounds[0], &drop, &read);
        signed_text(&read, 3, texts[1], EMBED_SIZEOF(texts[1]));
        z_floor_div(&cell.bounds[1], &drop, &read);
        signed_text(&read, 3, texts[2], EMBED_SIZEOF(texts[2]));
        z_ten_to(work - 9, &drop);
        z_floor_div(&cell.rho, &drop, &read);
        signed_text(&read, 9, texts[3], EMBED_SIZEOF(texts[3]));
        {
            mmgr_line_put(platform_file_line(out), "  cell ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
            mmgr_line_put(platform_file_line(out), "  flips ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)flips);
            mmgr_line_put(platform_file_line(out), "  identity zeros of M ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)cell.zeros[0]);
            mmgr_line_put(platform_file_line(out), ", excess ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)excess[0]);
            mmgr_line_put(platform_file_line(out), ", Z itself at least ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)cell.truth[0]);
            mmgr_line_put(platform_file_line(out), " (");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)cell.truth[1]);
            mmgr_line_put(platform_file_line(out), " left open by rho)  locked excess median ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)middle_of(excess + 1, draw_count));
            mmgr_line_put(platform_file_line(out), " largest ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)largest_of(excess + 1, draw_count));
            mmgr_line_put(platform_file_line(out), "  unlocked excess median ");
            mmgr_line_decimal_signed(platform_file_line(out),
                                     (long long)middle_of(excess + 1 + draw_count, draw_count));
            mmgr_line_put(platform_file_line(out), " largest ");
            mmgr_line_decimal_signed(platform_file_line(out),
                                     (long long)largest_of(excess + 1 + draw_count, draw_count));
            mmgr_line_put(platform_file_line(out), "  unsettled intervals: identity ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)cell.open[0]);
            mmgr_line_put(platform_file_line(out), ", nulls ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)open_nulls);
            mmgr_line_put(platform_file_line(out), "  Rice ");
            mmgr_line_put(platform_file_line(out), texts[0]);
            mmgr_line_put(platform_file_line(out), "  B1 ");
            mmgr_line_put(platform_file_line(out), texts[1]);
            mmgr_line_put(platform_file_line(out), " B2 ");
            mmgr_line_put(platform_file_line(out), texts[2]);
            mmgr_line_put(platform_file_line(out), " rho ");
            mmgr_line_put(platform_file_line(out), texts[3]);
            mmgr_line_put(platform_file_line(out), "  points ");
            mmgr_line_decimal(platform_file_line(out), (unsigned long long)cell.asked, 1u);
            mmgr_line_put(platform_file_line(out), "  ");
            mmgr_line_decimal_signed(platform_file_line(out), (long long)(now_ms() - begun));
            mmgr_line_put(platform_file_line(out), " ms\n");
        }
        platform_file_flush(out);
        platform_cell_released(excess, platform_place_g_program_owner);
        platform_cell_released(index, platform_place_g_program_owner);
        for (embed_word j = 0u; j < grid_count; j += 1u)
        {
            motion_point_free(&grid[j]);
        }
        platform_cell_released(grid, platform_place_g_program_owner);
        platform_cell_released(all, platform_place_g_program_owner);
        for (embed_word ball = 0u; ball < ball_count; ball += 1u)
        {
            platform_cell_released(balls[ball], platform_place_g_program_owner);
        }
        platform_cell_released(balls, platform_place_g_program_owner);
        platform_cell_released(heads, platform_place_g_program_owner);
        platform_cell_released(logs, platform_place_g_program_owner);
        platform_cell_released(cell.zeros, platform_place_g_program_owner);
        platform_cell_released(cell.open, platform_place_g_program_owner);
    }
    zeta_power_walk_ended(&walk);
    embed_i64 *const agree = (embed_i64 *)siegel_memory(platform_cell_cleared(
        ball_count, EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_i64 *const pairs = (embed_i64 *)siegel_memory(platform_cell_cleared(
        ball_count, EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word ball = 0u; ball < ball_count; ball += 1u)
    {
        const GramSigns *const signs = &gram[ball];
        for (embed_word at = 0u; (at + 2u) < (embed_word)signs->sign.count; at += 1u)
        {
            const int here = gram_signs_at(signs, at);
            const int later = gram_signs_at(signs, at + 2u);
            if ((here != 0) && (later != 0))
            {
                pairs[ball] += 1;
                agree[ball] += here == later;
            }
        }
    }
    const embed_word draw_count = (embed_word)draws;
    {
        mmgr_line_put(platform_file_line(out), "  over cells ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)first);
        mmgr_line_put(platform_file_line(out), " to ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)last);
        mmgr_line_put(platform_file_line(out), ": excess of zeros over flips, identity ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)totals[0]);
        mmgr_line_put(platform_file_line(out), ", locked median ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)middle_of(totals + 1, draw_count));
        mmgr_line_put(platform_file_line(out), " largest ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)largest_of(totals + 1, draw_count));
        mmgr_line_put(platform_file_line(out), ", unlocked median ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)middle_of(totals + 1 + draw_count, draw_count));
        mmgr_line_put(platform_file_line(out), " largest ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)largest_of(totals + 1 + draw_count, draw_count));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    {
        mmgr_line_put(platform_file_line(out),
                      "  Gram's law as agreement at lag 2 over the certified signs: identity ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)agree[0]);
        mmgr_line_put(platform_file_line(out), " of ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)pairs[0]);
        mmgr_line_put(platform_file_line(out), ", locked median ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)middle_of(agree + 1, draw_count));
        mmgr_line_put(platform_file_line(out), " of ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)middle_of(pairs + 1, draw_count));
        mmgr_line_put(platform_file_line(out), ", unlocked median ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)middle_of(agree + 1 + draw_count, draw_count));
        mmgr_line_put(platform_file_line(out), " of ");
        mmgr_line_decimal_signed(platform_file_line(out), (long long)middle_of(pairs + 1 + draw_count, draw_count));
        mmgr_line_put(platform_file_line(out), "\n");
    }
    for (embed_word ball = 0u; ball < ball_count; ball += 1u)
    {
        platform_array_ended(&gram[ball].sign);
    }
    platform_cell_released(gram, platform_place_g_program_owner);
    platform_cell_released(agree, platform_place_g_program_owner);
    platform_cell_released(pairs, platform_place_g_program_owner);
    platform_cell_released(totals, platform_place_g_program_owner);
    return 0;
}

/* ---------------------------------------------------------------- the triangle between the two pairs */

/** @brief The device program of the tail coefficient, and its two sources. */
#define TAIL_BUILD "examples/0_experimental/exact_zeta_tail.sh"
#define TAIL_SOURCE "examples/0_experimental/exact_zeta_tail.cu"

/** @brief The bits of the place of a crossing. */
#define SPIKE_BITS 64

/** @brief The C of Euler-Maclaurin at many points at once, one lane a point, on the device. */
typedef struct
{
    char binary[512]; /**< The device program. */
    embed_u64 swept;  /**< How many points the device swept. */
} DeviceTail;

// the newest device program in the folders of the build, of the names that a search seeks
typedef struct
{
    char *binary;              // The path of the newest program so far, 512 bytes [BORROWS].
    unsigned long long newest; // The time of its last write, in microseconds of the calendar.
    const char *tail;          // The end of the name of each folder that holds a program [BORROWS].
    const char *const *names;  // The two names of the program [BORROWS].
} BinarySearch;

// One entry of the folder of the build heard. In a folder whose name ends in the tail, a program of either name can
// be newer than the newest so far. That program becomes the newest
static void binary_heard(void *context, const char *name, int folder)
{
    BinarySearch *const search = (BinarySearch *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const embed_word tail_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = search->tail, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (!folder || (length < tail_length) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name + length - tail_length, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = search->tail, .ci = EMBED_FALSE))
    {
        return;
    }
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        char path[512];
        VerbaLinea path_line = mmgr_line_over(path, EMBED_SIZEOF(path));
        mmgr_line_put(&path_line, "build/");
        mmgr_line_put_max(&path_line, name, 200u);
        mmgr_line_put(&path_line, "/");
        mmgr_line_put(&path_line, search->names[which]);
        (void)mmgr_line_finish(&path_line);
        unsigned long long stamp = 0ULL;
        if (platform_file_modified(path, &stamp) && (stamp > search->newest))
        {
            search->newest = stamp;
            VerbaLinea binary_line = mmgr_line_over(search->binary, 512u);
            mmgr_line_put(&binary_line, path);
            (void)mmgr_line_finish(&binary_line);
        }
    }
}

/**
 * @brief The path of the newest device program newer than its sources, else the one that exact_zeta_tail.sh builds.
 *
 * @param[out] binary The path [BORROWS]. 512 bytes.
 */
static void tail_build(char binary[512])
{
    unsigned long long newest_source = 0ULL;
    unsigned long long stamp = 0ULL;
    if (platform_file_modified(TAIL_BUILD, &stamp))
    {
        newest_source = stamp;
    }
    if (platform_file_modified(TAIL_SOURCE, &stamp) && (stamp > newest_source))
    {
        newest_source = stamp;
    }
    binary[0] = '\0';
    static const char *const names[2] = {"exact_zeta_tail.exe", "exact_zeta_tail"};
    BinarySearch search = {binary, 0ULL, "_exact_zeta_tail", names};
    (void)platform_folder_listed("build", binary_heard, &search);
    const unsigned long long newest = search.newest;
    if ((binary[0] != '\0') && (newest > newest_source))
    {
        return;
    }
    binary[0] = '\0';
    // the build writes its output to a log, and the last line of it names the program
    const char *const build[3] = {"bash", TAIL_BUILD, EMBED_NULL};
    const long built = platform_program_run_in(build, EMBED_NULL, "build/exact_zeta_riemann_siegel_build.txt",
                                               "build/exact_zeta_riemann_siegel_build_errors.txt", 0);
    PlatformFile *const made = platform_file_open("build/exact_zeta_riemann_siegel_build.txt", "r");
    if (made == EMBED_NULL)
    {
        zeta_stop("cannot run the build of the device program");
    }
    char line[512];
    while (platform_file_text_read(line, EMBED_SIZEOF(line), made) != EMBED_NULL)
    {
        line[EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "\r\n")] = '\0';
        if (line[0] != '\0')
        {
            VerbaLinea buffer_line = mmgr_line_over(binary, 512u);
            mmgr_line_put(&buffer_line, line);
            (void)mmgr_line_finish(&buffer_line);
        }
    }
    if ((platform_file_close(made) != 0) || (built != 0) || (binary[0] == '\0'))
    {
        zeta_stop("the build of the device program failed");
    }
}

/**
 * @brief The bits of a signed value: the bits of its size, and one for the sign.
 *
 * @param[in] value The value [BORROWS].
 * @return          The bits.
 */
static embed_i64 signed_bits(const OriorExactInteger *value)
{
    return z_bit_length(value) + 1;
}

/**
 * @brief Writes the words of a value modulo 2^bits as hex limbs, least significant first.
 *
 * @param[in] handle The file [BORROWS].
 * @param[in] value  The value [BORROWS].
 * @param[in] bits   The width.
 * @param[in] limbs  How many limbs.
 */
static void put_words(PlatformFile *handle, const OriorExactInteger *value, embed_i64 bits, embed_i64 limbs)
{
    OriorExactInteger modulus;
    z_two_to(bits, &modulus);
    OriorExactInteger word;
    z_mod(value, &modulus, &word);
    for (embed_i64 at = 0; at < limbs; at += 1)
    {
        mmgr_line_put(platform_file_line(handle), (at > 0) ? " " : "");
        mmgr_line_hex(platform_file_line(handle), (unsigned)word.limb[at], 1u);
    }
    platform_file_text_put("\n", handle);
}

/**
 * @brief C at each t, each real and imaginary part at the digits, from the device.
 *
 * @param[in,out] tail   The device [BORROWS].
 * @param[in]     ts     The points [BORROWS].
 * @param[in]     count  How many.
 * @param[in]     n_sum  The cut N.
 * @param[in]     digits The places.
 * @param[out]    values The coefficients, two each [BORROWS].
 * @return               1 where the records of the device equal those of the host.
 * @note The code arranges the records here, and the device builds the program from N and the wrap width W. W is the
 *       bits of a bound on each tau and on the two turns between them. The bound is at the scale S:
 *       |tau_k| <= |B_2k / (2k)!| (|t| + 1)(|t| + 2) ... (|t| + 2k - 1) / N^(2k - 1), with |t| taken up to the power
 *       of two above it. The widths then hold across passes.
 */
static int tail_coefficients(DeviceTail *tail, const DecimalPair *ts, embed_word count, embed_i64 n_sum,
                             embed_i32 digits, OriorExactInteger (*values)[2])
{
    if (tail->binary[0] == '\0')
    {
        tail_build(tail->binary);
    }
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    OriorExactInteger *const big_ts = (OriorExactInteger *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(*big_ts), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger widest_t;
    orior_exact_zero(&widest_t);
    for (embed_word at = 0u; at < count; at += 1u)
    {
        OriorExactInteger under;
        z_ten_to(ts[at].places, &under);
        times_over(&ts[at].numerator, &scale, &under, &big_ts[at]);
        OriorExactInteger size;
        z_abs(&big_ts[at], &size);
        widest_t = (z_cmp(&size, &widest_t) > 0) ? size : widest_t;
    }
    OriorExactInteger top;
    z_floor_div(&widest_t, &scale, &top);
    OriorExactInteger one;
    z_set(&one, 1);
    z_add(&top, &one, &top);
    z_two_to(z_bit_length(&top), &top);
    const embed_i64 top_small = z_small(&top);
    OriorExactInteger *const rho = (OriorExactInteger *)siegel_memory(
        platform_cell_cleared((embed_word)n_sum + 1u, EMBED_SIZEOF(OriorExactInteger), platform_place_g_program_owner,
                              PLATFORM_TIER_TEMPORARY));
    OriorExactInteger n_square;
    z_set(&n_square, n_sum * n_sum);
    for (embed_i64 k = 2; k <= n_sum; k += 1)
    {
        ZetaRational this_one;
        ZetaRational before;
        zeta_bernoulli(k, &this_one);
        zeta_bernoulli(k - 1, &before);
        OriorExactInteger num;
        OriorExactInteger den;
        z_mul(&this_one.top, &before.under, &num);
        z_mul(&this_one.under, &before.top, &den);
        z_mul(&den, &n_square, &den);
        const int sign = num.sign * den.sign;
        z_abs(&num, &num);
        z_abs(&den, &den);
        times_over(&num, &scale, &den, &rho[k - 2]);
        z_mul_small(&rho[k - 2], sign, &rho[k - 2]);
    }
    OriorExactInteger widest;
    orior_exact_zero(&widest);
    for (embed_i64 k = 1; k <= n_sum; k += 1)
    {
        ZetaRational bernoulli;
        zeta_bernoulli(k, &bernoulli);
        OriorExactInteger grown;
        z_set(&grown, 1);
        for (embed_i64 j = 0; j < ((2 * k) - 1); j += 1)
        {
            z_mul_small(&grown, top_small + j + 1, &grown);
        }
        OriorExactInteger bound;
        z_abs(&bernoulli.top, &bound);
        z_mul(&bound, &grown, &bound);
        z_mul(&bound, &scale, &bound);
        OriorExactInteger under = bernoulli.under;
        for (embed_i64 j = 0; j < ((2 * k) - 1); j += 1)
        {
            z_mul_small(&under, n_sum, &under);
        }
        z_floor_div(&bound, &under, &bound);
        z_add(&bound, &one, &bound);
        OriorExactInteger reach;
        z_set(&reach, top_small + (2 * k) + 2);
        z_mul(&reach, &reach, &reach);
        z_mul(&bound, &reach, &bound);
        widest = (z_cmp(&bound, &widest) > 0) ? bound : widest;
    }
    const embed_i64 width = signed_bits(&widest) + 2;
    const embed_word field_count = 3u + (embed_word)(n_sum - 1);
    embed_i64 *const bits = (embed_i64 *)siegel_memory(platform_cell_taken(
        field_count * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_i64 *const offsets = (embed_i64 *)siegel_memory(platform_cell_taken(
        field_count * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger value;
    z_mul(&top, &scale, &value);
    bits[0] = signed_bits(&value);
    bits[1] = z_bit_length(&scale) + 1;
    bits[2] = z_bit_length(&scale) + 1;
    embed_i64 rho_bits = signed_bits(&one);
    for (embed_i64 k = 0; k < (n_sum - 1); k += 1)
    {
        const embed_i64 these = signed_bits(&rho[k]);
        rho_bits = (these > rho_bits) ? these : rho_bits;
    }
    for (embed_word at = 3u; at < field_count; at += 1u)
    {
        bits[at] = rho_bits;
    }
    offsets[0] = 0;
    offsets[1] = 0;
    offsets[2] = bits[1];
    for (embed_word at = 3u; at < field_count; at += 1u)
    {
        offsets[at] = offsets[at - 1u] + bits[at - 1u];
    }
    const embed_i64 point_limbs = (bits[0] + 31) / 32;
    const embed_i64 shared_bits = offsets[field_count - 1u] + bits[field_count - 1u];
    const embed_i64 shared_limbs = (shared_bits + 31) / 32;
    OriorExactInteger shared = scale;
    OriorExactInteger half;
    OriorExactInteger two;
    z_set(&two, 2);
    z_floor_div(&scale, &two, &half);
    OriorExactInteger power;
    z_two_to(offsets[2], &power);
    z_mul(&half, &power, &half);
    z_add(&shared, &half, &shared);
    for (embed_i64 k = 0; k < (n_sum - 1); k += 1)
    {
        OriorExactInteger modulus;
        z_two_to(bits[3 + k], &modulus);
        OriorExactInteger part;
        z_mod(&rho[k], &modulus, &part);
        z_two_to(offsets[3 + k], &power);
        z_mul(&part, &power, &part);
        z_add(&shared, &part, &shared);
    }
    char given[256];
    char taken[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(given, EMBED_SIZEOF(given));
        mmgr_line_put(&buffer_line, "build/tail_in_");
        mmgr_line_decimal_signed(&buffer_line, (long long)n_sum);
        mmgr_line_put(&buffer_line, "_");
        mmgr_line_decimal_signed(&buffer_line, (int)digits);
        mmgr_line_put(&buffer_line, ".txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    {
        VerbaLinea buffer_line = mmgr_line_over(taken, EMBED_SIZEOF(taken));
        mmgr_line_put(&buffer_line, "build/tail_out_");
        mmgr_line_decimal_signed(&buffer_line, (long long)n_sum);
        mmgr_line_put(&buffer_line, "_");
        mmgr_line_decimal_signed(&buffer_line, (int)digits);
        mmgr_line_put(&buffer_line, ".txt");
        (void)mmgr_line_finish(&buffer_line);
    }
    PlatformFile *const input = platform_file_open(given, "wb");
    if (input == EMBED_NULL)
    {
        zeta_stop("cannot write the input of the device");
    }
    {
        mmgr_line_decimal_signed(platform_file_line(input), (long long)n_sum);
        mmgr_line_put(platform_file_line(input), " ");
        mmgr_line_decimal_signed(platform_file_line(input), (long long)width);
        mmgr_line_put(platform_file_line(input), "\nfields ");
        mmgr_line_decimal(platform_file_line(input), (unsigned long long)field_count, 1u);
        mmgr_line_put(platform_file_line(input), "\n");
    }
    for (embed_word at = 0u; at < field_count; at += 1u)
    {
        mmgr_line_decimal_signed(platform_file_line(input), (long long)bits[at]);
        mmgr_line_put(platform_file_line(input), " ");
        mmgr_line_decimal_signed(platform_file_line(input), (long long)offsets[at]);
        mmgr_line_put(platform_file_line(input), "\n");
    }
    {
        mmgr_line_put(platform_file_line(input), "in_limbs ");
        mmgr_line_decimal_signed(platform_file_line(input), (long long)point_limbs);
        mmgr_line_put(platform_file_line(input), " ");
        mmgr_line_decimal_signed(platform_file_line(input), (long long)shared_limbs);
        mmgr_line_put(platform_file_line(input), "\npoints ");
        mmgr_line_decimal(platform_file_line(input), (unsigned long long)count, 1u);
        mmgr_line_put(platform_file_line(input), "\n");
    }
    for (embed_word at = 0u; at < count; at += 1u)
    {
        put_words(input, &big_ts[at], bits[0], point_limbs);
    }
    put_words(input, &shared, shared_bits, shared_limbs);
    platform_file_close(input);
    const char *const run[4] = {tail->binary, given, taken, EMBED_NULL};
    const int status = (int)platform_program_run(run, "build/riemann_siegel_device.txt");
    PlatformFile *const output = platform_file_open(taken, "r");
    if (output == EMBED_NULL)
    {
        zeta_stop("the device wrote no output");
    }
    static char line[262144];
    long long out_limbs = 0;
    long long re_offset = 0;
    long long re_bits = 0;
    long long im_offset = 0;
    long long im_bits = 0;
    PlatformFields scanned;
    if ((platform_file_text_read(line, EMBED_SIZEOF(line), output) == EMBED_NULL) ||
        (!(platform_fields_text(&scanned, line) && platform_field_word(&scanned, EMBED_NULL, 0u) &&
           platform_field_i64(&scanned, &out_limbs))) ||
        (platform_file_text_read(line, EMBED_SIZEOF(line), output) == EMBED_NULL) ||
        (!(platform_fields_text(&scanned, line) && platform_field_word(&scanned, EMBED_NULL, 0u) &&
           platform_field_i64(&scanned, &re_offset) && platform_field_i64(&scanned, &re_bits) &&
           platform_field_i64(&scanned, &im_offset) && platform_field_i64(&scanned, &im_bits))))
    {
        zeta_stop("the device output has no layout");
    }
    for (embed_word at = 0u; at < count; at += 1u)
    {
        if (platform_file_text_read(line, EMBED_SIZEOF(line), output) == EMBED_NULL)
        {
            zeta_stop("the device output is short");
        }
        OriorExactInteger word;
        orior_exact_zero(&word);
        char *cursor = line;
        for (long long limb = 0; (limb < out_limbs) && (limb < (long long)ORIOR_EXACT_LIMBS); limb += 1)
        {
            word.limb[limb] = (embed_u32)(unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = cursor,
                                                                   .end = (const char **)(&cursor), .base = 16);
        }
        word.sign = 0;
        for (long long limb = 0; limb < out_limbs; limb += 1)
        {
            if (word.limb[limb] != 0u)
            {
                word.sign = 1;
                break;
            }
        }
        const long long places[2][2] = {{re_offset, re_bits}, {im_offset, im_bits}};
        for (int part = 0; part < 2; part += 1)
        {
            OriorExactInteger shifted;
            floor_bits(&word, places[part][0], &shifted);
            OriorExactInteger modulus;
            z_two_to(places[part][1], &modulus);
            z_mod(&shifted, &modulus, &values[at][part]);
            OriorExactInteger high;
            z_two_to(places[part][1] - 1, &high);
            if (z_cmp(&values[at][part], &high) >= 0)
            {
                z_sub(&values[at][part], &modulus, &values[at][part]);
            }
        }
    }
    int same = 0;
    if (platform_file_text_read(line, EMBED_SIZEOF(line), output) != EMBED_NULL)
    {
        same = (int)EMBED_CALL(
            cellul.to_long, TransfiguroCfg,
            .src = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ' ')
                       ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                    .byte = ' ') +
                             1
                       : line,
            .end = EMBED_NULL);
    }
    platform_file_close(output);
    tail->swept += count;
    platform_cell_released(big_ts, platform_place_g_program_owner);
    platform_cell_released(rho, platform_place_g_program_owner);
    platform_cell_released(bits, platform_place_g_program_owner);
    platform_cell_released(offsets, platform_place_g_program_owner);
    return same && (status == 0);
}

/** @brief A point of a cell, x = nu + p, at the digits. */
typedef struct
{
    embed_i64 nu;     /**< The cell. */
    DecimalPair p;    /**< The delta. */
    embed_i32 digits; /**< The places. */
} CellKey;

/** @brief S and R, or the value of Euler-Maclaurin, at a key. */
typedef struct
{
    OriorExactInteger first;  /**< S, or the value of Euler-Maclaurin. */
    OriorExactInteger second; /**< R. */
} CachedPair;

/**
 * @brief A table of values by key.
 *
 * @note The keys and the values grow across the rounds of the run and last until cache_ended. They and their order
 *       take the movable tier, and their old cells leave no holes. A round sorts its keys once, finds each in the
 *       order by halves, and merges the new ones into the order.
 */
typedef struct
{
    PlatformArray keys;   /**< Each key a CellKey, in the order that the rounds gave them. */
    PlatformArray values; /**< The CachedPair of each key, by the index of the key. */
    PlatformArray order;  /**< The index of each key, in the order of key_order. */
} CacheTable;

/** @brief A key of a round, and its place in the round. */
typedef struct
{
    const CellKey *key; /**< The key [BORROWS]. */
    embed_word at;      /**< Its place in the round. */
} RoundKey;

/**
 * @brief The order of two keys: by the cell, then by the digits, then by the pair as pair_order reads it.
 *
 * @param[in] left  The first key [BORROWS].
 * @param[in] right The second key [BORROWS].
 * @return          -1, 0 or 1.
 */
static int key_order(const CellKey *left, const CellKey *right)
{
    if (left->nu != right->nu)
    {
        return (left->nu < right->nu) ? -1 : 1;
    }
    if (left->digits != right->digits)
    {
        return (left->digits < right->digits) ? -1 : 1;
    }
    return pair_order(&left->p, &right->p);
}

/** @brief The order of two keys of a round, for memor.sort. */
static int round_key_order(const void *left, const void *right)
{
    return key_order(((const RoundKey *)left)->key, ((const RoundKey *)right)->key);
}

/**
 * @brief An empty table.
 *
 * @param[out] table The table [BORROWS].
 */
static void cache_begun(CacheTable *table)
{
    // The keys, the values and their order grow across the rounds and last until cache_ended: the movable tier
    platform_array_begun(&table->keys, EMBED_SIZEOF(CellKey), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    platform_array_begun(&table->values, EMBED_SIZEOF(CachedPair), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
    platform_array_begun(&table->order, EMBED_SIZEOF(embed_word), platform_place_g_program_owner,
                         PLATFORM_TIER_MOVABLE);
}

/**
 * @brief Gives back the keys, the values and the order of a table.
 *
 * @param[in,out] table The table [BORROWS].
 */
static void cache_ended(CacheTable *table)
{
    platform_array_ended(&table->keys);
    platform_array_ended(&table->values);
    platform_array_ended(&table->order);
}

/**
 * @brief How many keys a table holds.
 *
 * @param[in] table The table [BORROWS].
 * @return          The count.
 */
static embed_word cache_count(const CacheTable *table)
{
    // The keys of the table fit the memory of the machine.
    return (embed_word)table->keys.count;
}

/**
 * @brief The index of the key at a place of the order.
 *
 * @param[in] table The table [BORROWS].
 * @param[in] place The place.
 * @return          The index.
 */
static embed_word cache_order_at(const CacheTable *table, embed_word place)
{
    embed_word index = 0u;
    if (platform_array_read(&table->order, place, &index) == 0)
    {
        zeta_stop("the order of a table did not read");
    }
    return index;
}

/**
 * @brief The first place of the order whose key is not below a key, by halves of the order.
 *
 * @param[in]  table The table [BORROWS].
 * @param[in]  key   The key [BORROWS].
 * @param[out] found The index of the key, or the count of the table where the table lacks it [BORROWS].
 * @return           The place.
 */
static embed_word cache_place(const CacheTable *table, const CellKey *key, embed_word *found)
{
    // The order holds the keys of the table, which fit the memory of the machine.
    const embed_word count = (embed_word)table->order.count;
    embed_word low = 0u;
    embed_word high = count;
    CellKey held;
    while (low < high)
    {
        const embed_word middle = low + ((high - low) / 2u);
        (void)platform_array_read(&table->keys, cache_order_at(table, middle), &held);
        if (key_order(&held, key) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    *found = cache_count(table);
    if (low < count)
    {
        const embed_word index = cache_order_at(table, low);
        (void)platform_array_read(&table->keys, index, &held);
        *found = (key_order(&held, key) == 0) ? index : cache_count(table);
    }
    return low;
}

/**
 * @brief The values at a key that a round put into the table.
 *
 * @param[in]  table The table [BORROWS].
 * @param[in]  key   The key [BORROWS].
 * @param[out] pair  The values [BORROWS].
 */
static void cache_read(const CacheTable *table, const CellKey *key, CachedPair *pair)
{
    embed_word index = 0u;
    (void)cache_place(table, key, &index);
    if ((index >= cache_count(table)) || (platform_array_read(&table->values, index, pair) == 0))
    {
        zeta_stop("a table read a key that no round put into it");
    }
}

/**
 * @brief The distinct keys of a round that a table lacks, in the order of key_order, and their places in the order.
 *
 * @param[in]  table  The table [BORROWS].
 * @param[in]  keys   The keys of the round, repeats allowed [BORROWS].
 * @param[in]  count  How many.
 * @param[out] lacked The keys that the table lacks, count at most [BORROWS].
 * @param[out] places The place in the order of each key that the table lacks [BORROWS].
 * @return            How many keys the table lacks.
 */
static embed_word cache_lacked(const CacheTable *table, const CellKey *keys, embed_word count, CellKey *lacked,
                               embed_word *places)
{
    if (count == 0u)
    {
        return 0u;
    }
    // The keys of the round and their sort last for this call alone: the temporary tier
    RoundKey *const entries = (RoundKey *)siegel_memory(
        platform_cell_taken(count * EMBED_SIZEOF(RoundKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        entries[at].key = &keys[at];
        entries[at].at = at;
    }
    void *const sort_room = siegel_memory(
        platform_cell_taken(count * EMBED_SIZEOF(RoundKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = entries, .bytes = EMBED_SIZEOF(RoundKey), .scratch = sort_room,
                     .count = count, .order = round_key_order);
    platform_cell_released(sort_room, platform_place_g_program_owner);
    embed_word lacked_count = 0u;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        if ((at > 0u) && (key_order(entries[at].key, entries[at - 1u].key) == 0))
        {
            continue;
        }
        embed_word index = 0u;
        const embed_word place = cache_place(table, entries[at].key, &index);
        if (index >= cache_count(table))
        {
            lacked[lacked_count] = *entries[at].key;
            places[lacked_count] = place;
            lacked_count += 1u;
        }
    }
    platform_cell_released(entries, platform_place_g_program_owner);
    return lacked_count;
}

/**
 * @brief Puts a key and its values after the last of a table, outside the order until cache_merged.
 *
 * @param[in,out] table The table [BORROWS].
 * @param[in]     key   The key [BORROWS].
 * @param[in]     pair  The values [BORROWS].
 * @return              The index of the key.
 */
static embed_word cache_appended(CacheTable *table, const CellKey *key, const CachedPair *pair)
{
    if ((platform_array_appended(&table->keys, key) == 0) || (platform_array_appended(&table->values, pair) == 0))
    {
        zeta_stop("out of memory");
    }
    return cache_count(table) - 1u;
}

/**
 * @brief Merges the keys of a round into the order, in one new cell at the count of the two.
 *
 * @param[in,out] table   The table [BORROWS].
 * @param[in]     places  The place in the old order of each key, from cache_lacked [BORROWS].
 * @param[in]     indices The index of each key, from cache_appended [BORROWS].
 * @param[in]     count   How many.
 */
static void cache_merged(CacheTable *table, const embed_word *places, const embed_word *indices, embed_word count)
{
    if (count == 0u)
    {
        return;
    }
    // The order holds the keys of the table, which fit the memory of the machine.
    const embed_word old_count = (embed_word)table->order.count;
    PlatformArray merged;
    platform_array_begun(&merged, EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    if (platform_array_counted(&merged, (unsigned long long)(old_count + count)) == 0)
    {
        zeta_stop("out of memory");
    }
    embed_word from = 0u;
    embed_word to = 0u;
    for (embed_word at = 0u; at <= count; at += 1u)
    {
        const embed_word until = (at < count) ? places[at] : old_count;
        while (from < until)
        {
            const embed_word index = cache_order_at(table, from);
            if (platform_array_written(&merged, to, &index) == 0)
            {
                zeta_stop("the order of a table did not write");
            }
            from += 1u;
            to += 1u;
        }
        if ((at < count) && (platform_array_written(&merged, to, &indices[at]) == 0))
        {
            zeta_stop("the order of a table did not write");
        }
        to += 1u;
    }
    platform_array_ended(&table->order);
    table->order = merged;
}

/**
 * @brief Re e^(i theta) zeta(1/2 + it) at each key of one pass, each at its digits, with C from the device.
 *
 * @param[in,out] tail    The device [BORROWS].
 * @param[in]     keys    The keys that the table lacks, all at one count of digits, from cache_lacked [BORROWS].
 * @param[in]     places  The place in the order of each key, from cache_lacked [BORROWS].
 * @param[in]     count   How many.
 * @param[in,out] em      The table of values [BORROWS].
 * @return                1 where the records of the device equaled those of the host at every sweep.
 * @note The routes at N and 2N are each a head of powers on the host and C N^-s. The device sweeps C for each open
 *       point at once. A point whose two routes read alike with the guard dropped ends its work, and the rest double
 *       N.
 */
static int em_on_device(DeviceTail *tail, const CellKey *keys, const embed_word *places, embed_word count,
                        CacheTable *em)
{
    // The index of each key in the table lasts for this call alone: the temporary tier
    embed_word *const indices = (embed_word *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_i32 digits = keys[0].digits;
    const embed_i32 work = digits + ZETA_GUARD;
    OriorExactInteger scale;
    z_ten_to(work, &scale);
    DecimalPair *const ts = (DecimalPair *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(DecimalPair), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger(*const turns)[2] = (OriorExactInteger(*)[2])siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(OriorExactInteger[2]), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        rs_time_at(keys[at].nu, &keys[at].p, work, &ts[at]);
        OriorExactInteger theta;
        (void)rs_theta_at(&ts[at], work, &theta);
        zeta_cos_sin(&theta, work, &turns[at][0], &turns[at][1]);
    }
    embed_word *open = (embed_word *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word at = 0u; at < count; at += 1u)
    {
        open[at] = at;
    }
    embed_word open_count = count;
    embed_i64 n_sum = 1;
    int same = 1;
    DecimalPair *const asked = (DecimalPair *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(DecimalPair), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger(*const routes[2])[2] = {(OriorExactInteger(*)[2])siegel_memory(platform_cell_taken(
                                                  (count + 1u) * EMBED_SIZEOF(OriorExactInteger[2]),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)),
                                              (OriorExactInteger(*)[2])siegel_memory(platform_cell_taken(
                                                  (count + 1u) * EMBED_SIZEOF(OriorExactInteger[2]),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY))};
    // The powers of every point read pi, ln 2 and ln m at the work places from one walk, which ends with the loop
    ZetaPowerWalk walk;
    zeta_power_walk_begun(&walk, work);
    while (open_count > 0u)
    {
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            asked[at] = ts[open[at]];
        }
        for (int which = 0; which < 2; which += 1)
        {
            same = tail_coefficients(tail, asked, open_count, n_sum << which, work, routes[which]) && same;
        }
        embed_word next = 0u;
        for (embed_word at = 0u; at < open_count; at += 1u)
        {
            const embed_word i = open[at];
            OriorExactInteger reads[2][2];
            for (int which = 0; which < 2; which += 1)
            {
                const embed_i64 n = n_sum << which;
                ZetaPoint point;
                pair_small(5, 1, &point.sigma);
                point.t = ts[i];
                OriorExactInteger re;
                OriorExactInteger im;
                orior_exact_zero(&re);
                orior_exact_zero(&im);
                OriorExactInteger last[4];
                for (embed_i64 m = 1; m <= n; m += 1)
                {
                    zeta_power_walked(&walk, m, &point, last);
                    if (m < n)
                    {
                        z_add(&re, &last[0], &re);
                        z_add(&im, &last[1], &im);
                    }
                }
                const OriorExactInteger *const c = routes[which][at];
                OriorExactInteger first;
                OriorExactInteger second;
                z_mul(&last[0], &c[0], &first);
                z_mul(&last[1], &c[1], &second);
                z_sub(&first, &second, &first);
                z_floor_div(&first, &scale, &first);
                z_add(&re, &first, &reads[which][0]);
                z_mul(&last[0], &c[1], &first);
                z_mul(&last[1], &c[0], &second);
                z_add(&first, &second, &first);
                z_floor_div(&first, &scale, &first);
                z_add(&im, &first, &reads[which][1]);
            }
            OriorExactInteger checks[4];
            rs_toward_zero(&reads[0][0], &checks[0]);
            rs_toward_zero(&reads[1][0], &checks[1]);
            rs_toward_zero(&reads[0][1], &checks[2]);
            rs_toward_zero(&reads[1][1], &checks[3]);
            if (orior_exact_equal(&checks[0], &checks[1]) && orior_exact_equal(&checks[2], &checks[3]))
            {
                OriorExactInteger first;
                OriorExactInteger second;
                z_mul(&turns[i][0], &reads[1][0], &first);
                z_mul(&turns[i][1], &reads[1][1], &second);
                z_sub(&first, &second, &first);
                z_floor_div(&first, &scale, &first);
                CachedPair pair;
                rs_toward_zero(&first, &pair.first);
                orior_exact_zero(&pair.second);
                indices[i] = cache_appended(em, &keys[i], &pair);
                continue;
            }
            open[next] = i;
            next += 1u;
        }
        open_count = next;
        n_sum *= 2;
    }
    zeta_power_walk_ended(&walk);
    platform_cell_released(routes[0], platform_place_g_program_owner);
    platform_cell_released(routes[1], platform_place_g_program_owner);
    platform_cell_released(asked, platform_place_g_program_owner);
    platform_cell_released(open, platform_place_g_program_owner);
    platform_cell_released(turns, platform_place_g_program_owner);
    platform_cell_released(ts, platform_place_g_program_owner);
    cache_merged(em, places, indices, count);
    platform_cell_released(indices, platform_place_g_program_owner);
    return same;
}

/**
 * @brief ln(v / scale) for v >= scale, at the scale, by two routes: by 2 and by 3.
 *
 * @param[in]  v      The value [BORROWS].
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The route by 3 [BORROWS].
 * @note One route is k ln 2 + 2 artanh((v - 2^k) / (v + 2^k)). The other is j ln 3 + 2 artanh((v - 3^j) / (v + 3^j)).
 */
static void ln_at(const OriorExactInteger *v, const OriorExactInteger *scale, OriorExactInteger *result)
{
    OriorExactInteger power;
    z_set(&power, 1);
    embed_i64 j = 0;
    for (;;)
    {
        OriorExactInteger next;
        z_mul_small(&power, 3, &next);
        OriorExactInteger reach;
        z_mul(&next, scale, &reach);
        if (z_cmp(&reach, v) > 0)
        {
            break;
        }
        power = next;
        j += 1;
    }
    OriorExactInteger one;
    OriorExactInteger two;
    z_set(&one, 1);
    z_set(&two, 2);
    OriorExactInteger third;
    zeta_artanh(&one, &two, scale, &third);
    z_mul_small(&third, 2 * j, &third);
    OriorExactInteger base;
    z_mul(&power, scale, &base);
    OriorExactInteger top;
    OriorExactInteger bottom;
    z_sub(v, &base, &top);
    z_add(v, &base, &bottom);
    OriorExactInteger rest;
    zeta_artanh(&top, &bottom, scale, &rest);
    z_mul_small(&rest, 2, &rest);
    z_add(&third, &rest, result);
}

/**
 * @brief g(u) = D0^2 / (sqrt(D0^2 + k^2 u^2) + k |u|) at the scale.
 *
 * @param[in]  d0     D at the crossing [BORROWS].
 * @param[in]  k      |E'| at the crossing [BORROWS].
 * @param[in]  u      The distance from the crossing [BORROWS].
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The value [BORROWS].
 */
static void spike_at(const OriorExactInteger *d0, const OriorExactInteger *k, const OriorExactInteger *u,
                     const OriorExactInteger *scale, OriorExactInteger *result)
{
    OriorExactInteger size;
    z_abs(u, &size);
    OriorExactInteger ku;
    times_over(k, &size, scale, &ku);
    OriorExactInteger square;
    OriorExactInteger part;
    z_mul(d0, d0, &square);
    z_mul(&ku, &ku, &part);
    OriorExactInteger under;
    z_add(&square, &part, &under);
    z_isqrt(&under, &under);
    z_add(&under, &ku, &under);
    if ((d0->sign == 0) && (ku.sign == 0))
    {
        z_set(&part, 1);
        z_add(&under, &part, &under);
    }
    z_floor_div(&square, &under, result);
}

/**
 * @brief The integral of g over u from 0 to L, exactly, written so that nothing cancels.
 *
 * @param[in]  d0     D at the crossing [BORROWS].
 * @param[in]  k      |E'| at the crossing [BORROWS].
 * @param[in]  ell    L [BORROWS].
 * @param[in]  scale  The scale [BORROWS].
 * @param[out] result The value [BORROWS].
 * @note The integral is (L D0^2 / (sqrt(D0^2 + k^2 L^2) + kL) + (D0^2 / k) asinh(kL / |D0|)) / 2, and
 *       asinh(y) = ln(y + sqrt(y^2 + 1)).
 */
static void spike_integral(const OriorExactInteger *d0, const OriorExactInteger *k, const OriorExactInteger *ell,
                           const OriorExactInteger *scale, OriorExactInteger *result)
{
    OriorExactInteger kl;
    times_over(k, ell, scale, &kl);
    OriorExactInteger square;
    OriorExactInteger part;
    z_mul(d0, d0, &square);
    z_mul(&kl, &kl, &part);
    OriorExactInteger under;
    z_add(&square, &part, &under);
    z_isqrt(&under, &under);
    z_add(&under, &kl, &under);
    if ((d0->sign == 0) && (kl.sign == 0))
    {
        z_set(&part, 1);
        z_add(&under, &part, &under);
    }
    z_mul(&under, scale, &under);
    OriorExactInteger first;
    z_mul(ell, &square, &first);
    z_floor_div(&first, &under, &first);
    OriorExactInteger size;
    z_abs(d0, &size);
    if (size.sign == 0)
    {
        z_set(&size, 1);
    }
    OriorExactInteger y;
    times_over(&kl, scale, &size, &y);
    OriorExactInteger root;
    z_mul(&y, &y, &root);
    z_mul(scale, scale, &part);
    z_add(&root, &part, &root);
    z_isqrt(&root, &root);
    z_add(&y, &root, &y);
    OriorExactInteger log;
    ln_at(&y, scale, &log);
    OriorExactInteger second;
    z_mul(&square, &log, &second);
    OriorExactInteger divisor = *k;
    if (divisor.sign == 0)
    {
        z_set(&divisor, 1);
    }
    z_mul(&divisor, scale, &divisor);
    z_floor_div(&second, &divisor, &second);
    z_add(&first, &second, &first);
    OriorExactInteger two;
    z_set(&two, 2);
    z_floor_div(&first, &two, result);
}

/** @brief One crossing of S and R in a cell. */
typedef struct
{
    OriorExactInteger low;   /**< The place over 2^SPIKE_BITS. */
    OriorExactInteger d0;    /**< D there. */
    OriorExactInteger slope; /**< |E'| there. */
} Crossing;

/** @brief The three sides over a cell, from values each asked once. */
typedef struct
{
    DeviceTail *tail;          /**< The device [BORROWS]. */
    embed_i64 cut;             /**< The cut, or -1 for the c_5 of MathWorld. */
    CacheTable *em;            /**< Euler-Maclaurin, shared by the cuts [BORROWS]. */
    CacheTable rs;             /**< S and R. */
    int same;                  /**< Whether the device equaled the host at every sweep. */
    embed_i64 crossed_nu;      /**< The cell of the crossings kept. */
    embed_i32 crossed_digits;  /**< Their digits. */
    Crossing *crossings;       /**< The crossings [OWNS]. */
    embed_word crossing_count; /**< How many. */
} Triangle;

/**
 * @brief S and R at each key of a round that the triangle lacks, each asked once and kept.
 *
 * @param[in,out] triangle The triangle [BORROWS].
 * @param[in]     keys     The keys, repeats allowed [BORROWS].
 * @param[in]     count    How many.
 */
static void triangle_rs_filled(Triangle *triangle, const CellKey *keys, embed_word count)
{
    // The keys that the table lacks, their places and their indices last for this call alone: the temporary tier
    CellKey *const lacked = (CellKey *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(CellKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word *const places = (embed_word *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word *const indices = (embed_word *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_word lacked_count = cache_lacked(&triangle->rs, keys, count, lacked, places);
    CachedPair pair;
    for (embed_word at = 0u; at < lacked_count; at += 1u)
    {
        const CellKey *const key = &lacked[at];
        if (triangle->cut < 0)
        {
            rs_at(key->nu, &key->p, key->digits, &pair.first, &pair.second);
        }
        else
        {
            rs_cut_at(key->nu, &key->p, key->digits, triangle->cut, &pair.first, &pair.second);
        }
        indices[at] = cache_appended(&triangle->rs, key, &pair);
    }
    cache_merged(&triangle->rs, places, indices, lacked_count);
    platform_cell_released(indices, platform_place_g_program_owner);
    platform_cell_released(places, platform_place_g_program_owner);
    platform_cell_released(lacked, platform_place_g_program_owner);
}

/**
 * @brief E = S - R at a key that a round filled.
 *
 * @param[in]  triangle The triangle [BORROWS].
 * @param[in]  key      The key [BORROWS].
 * @param[out] result   E [BORROWS].
 */
static void triangle_e(const Triangle *triangle, const CellKey *key, OriorExactInteger *result)
{
    CachedPair pair;
    cache_read(&triangle->rs, key, &pair);
    z_sub(&pair.first, &pair.second, result);
}

/**
 * @brief Fills Euler-Maclaurin at the keys it lacks, from the device, and S and R at each key.
 *
 * @param[in,out] triangle The triangle [BORROWS].
 * @param[in]     keys     The keys [BORROWS].
 * @param[in]     count    How many.
 */
static void triangle_fill(Triangle *triangle, const CellKey *keys, embed_word count)
{
    // The keys that the table lacks and their places last for this call alone: the temporary tier
    CellKey *const fresh = (CellKey *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(CellKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    embed_word *const places = (embed_word *)siegel_memory(platform_cell_taken(
        (count + 1u) * EMBED_SIZEOF(embed_word), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_word fresh_count = cache_lacked(triangle->em, keys, count, fresh, places);
    if (fresh_count > 0u)
    {
        triangle->same = em_on_device(triangle->tail, fresh, places, fresh_count, triangle->em) && triangle->same;
    }
    platform_cell_released(places, platform_place_g_program_owner);
    platform_cell_released(fresh, platform_place_g_program_owner);
    triangle_rs_filled(triangle, keys, count);
}

/**
 * @brief The key of the point x = nu + j / 2^bits, at the digits.
 *
 * @param[in]  nu     The cell.
 * @param[in]  j      The numerator [BORROWS].
 * @param[in]  bits   The bits of the denominator.
 * @param[in]  digits The places.
 * @param[out] key    The key [BORROWS].
 */
static void dyadic_key(embed_i64 nu, const OriorExactInteger *j, embed_i64 bits, embed_i32 digits, CellKey *key)
{
    OriorExactInteger value = *j;
    for (embed_i64 at = 0; at < bits; at += 1)
    {
        z_mul_small(&value, 5, &value);
    }
    key->nu = nu;
    // The bits of a place are small, and fit the places.
    pair_make(&value, (embed_i32)bits, &key->p);
    key->digits = digits;
}

/**
 * @brief The signs of E at j / 2^m for j = 0 to 2^m, from Riemann-Siegel alone, in one round.
 *
 * @param[in,out] triangle The triangle [BORROWS].
 * @param[in]     nu       The cell.
 * @param[in]     m        The bits.
 * @param[in]     digits   The places.
 * @param[out]    row      The signs [BORROWS].
 */
static void triangle_row(Triangle *triangle, embed_i64 nu, embed_i64 m, embed_i32 digits, int *row)
{
    const embed_word length = ((embed_word)1 << m) + 1u;
    // The keys of the row last for this call alone: the temporary tier
    CellKey *const keys = (CellKey *)siegel_memory(
        platform_cell_taken(length * EMBED_SIZEOF(CellKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_word j = 0u; j < length; j += 1u)
    {
        OriorExactInteger numerator;
        // The row holds 2^m + 1 points, which fit an embed_i64.
        z_set(&numerator, (embed_i64)j);
        dyadic_key(nu, &numerator, m, digits, &keys[j]);
    }
    triangle_rs_filled(triangle, keys, length);
    for (embed_word j = 0u; j < length; j += 1u)
    {
        OriorExactInteger e;
        triangle_e(triangle, &keys[j], &e);
        row[j] = e.sign > 0;
    }
    platform_cell_released(keys, platform_place_g_program_owner);
}

/**
 * @brief Where S and R cross in the cell, each as its place over 2^SPIKE_BITS, D there, and |E'| there.
 *
 * @param[in,out] triangle The triangle [BORROWS].
 * @param[in]     nu       The cell.
 * @param[in]     digits   The places.
 * @note The code reads the sign changes of E on 2^m and 2^(m+1) parts. The count m grows from 8 until the two counts
 *       agree, and the code halves each to 2^-SPIKE_BITS. It reads |E'| from the last bracket, and D at the crossing
 *       from both pairs.
 */
static void triangle_crossings(Triangle *triangle, embed_i64 nu, embed_i32 digits)
{
    if ((triangle->crossings != EMBED_NULL) && (triangle->crossed_nu == nu) && (triangle->crossed_digits == digits))
    {
        return;
    }
    embed_i64 m = 8;
    int *row = (int *)siegel_memory(platform_cell_taken((((embed_word)1 << m) + 1u) * EMBED_SIZEOF(int),
                                                        platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    int *finer = (int *)siegel_memory(platform_cell_taken((((embed_word)2 << m) + 1u) * EMBED_SIZEOF(int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    triangle_row(triangle, nu, m, digits, row);
    triangle_row(triangle, nu, m + 1, digits, finer);
    while (sign_changes(row, ((embed_word)1 << m) + 1u, EMBED_NULL) !=
           sign_changes(finer, ((embed_word)2 << m) + 1u, EMBED_NULL))
    {
        m += 1;
        platform_cell_released(row, platform_place_g_program_owner);
        row = finer;
        finer = (int *)siegel_memory(platform_cell_taken((((embed_word)2 << m) + 1u) * EMBED_SIZEOF(int),
                                                         platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
        triangle_row(triangle, nu, m + 1, digits, finer);
    }
    const embed_word length = ((embed_word)2 << m) + 1u;
    embed_i64 *const changes = (embed_i64 *)siegel_memory(
        platform_cell_taken(length * EMBED_SIZEOF(embed_i64), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    const embed_word count = sign_changes(finer, length, changes);
    platform_cell_released(triangle->crossings, platform_place_g_program_owner);
    // The crossings last past this call in the triangle until its next cell or its end. No call below the caller
    // holds that life: the persistent tier
    triangle->crossings = (Crossing *)siegel_memory(platform_cell_cleared(
        count + 1u, EMBED_SIZEOF(Crossing), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT));
    // The probes of the halvings, two at each crossing, last for this call alone: the temporary tier
    CellKey *const keys = (CellKey *)siegel_memory(platform_cell_taken(
        (2u * count + 1u) * EMBED_SIZEOF(CellKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger one;
    z_set(&one, 1);
    for (embed_word at = 0u; at < count; at += 1u)
    {
        z_set(&triangle->crossings[at].low, changes[at]);
    }
    // Every crossing halves its bracket at one depth in each round, and each round asks for its probes at once.
    for (embed_i64 depth = m + 2; depth <= SPIKE_BITS; depth += 1)
    {
        for (embed_word at = 0u; at < count; at += 1u)
        {
            OriorExactInteger *const low = &triangle->crossings[at].low;
            z_mul_small(low, 2, low);
            OriorExactInteger probe;
            z_add(low, &one, &probe);
            dyadic_key(nu, &probe, depth, digits, &keys[at]);
        }
        triangle_rs_filled(triangle, keys, count);
        for (embed_word at = 0u; at < count; at += 1u)
        {
            OriorExactInteger e;
            triangle_e(triangle, &keys[at], &e);
            if ((e.sign > 0) == finer[changes[at]])
            {
                z_add(&triangle->crossings[at].low, &one, &triangle->crossings[at].low);
            }
        }
    }
    for (embed_word at = 0u; at < count; at += 1u)
    {
        OriorExactInteger probe;
        z_add(&triangle->crossings[at].low, &one, &probe);
        dyadic_key(nu, &probe, SPIKE_BITS, digits, &keys[2u * at]);
        dyadic_key(nu, &triangle->crossings[at].low, SPIKE_BITS, digits, &keys[(2u * at) + 1u]);
    }
    triangle_rs_filled(triangle, keys, 2u * count);
    OriorExactInteger power;
    z_two_to(SPIKE_BITS, &power);
    for (embed_word at = 0u; at < count; at += 1u)
    {
        OriorExactInteger e_high;
        OriorExactInteger e_low;
        triangle_e(triangle, &keys[2u * at], &e_high);
        triangle_e(triangle, &keys[(2u * at) + 1u], &e_low);
        z_sub(&e_high, &e_low, &e_high);
        z_abs(&e_high, &e_high);
        z_mul(&e_high, &power, &triangle->crossings[at].slope);
        keys[at] = keys[(2u * at) + 1u];
    }
    triangle_fill(triangle, keys, count);
    CachedPair pair;
    CachedPair em;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        cache_read(&triangle->rs, &keys[at], &pair);
        cache_read(triangle->em, &keys[at], &em);
        z_add(&pair.first, &pair.second, &triangle->crossings[at].d0);
        z_sub(&triangle->crossings[at].d0, &em.first, &triangle->crossings[at].d0);
    }
    triangle->crossing_count = count;
    triangle->crossed_nu = nu;
    triangle->crossed_digits = digits;
    platform_cell_released(keys, platform_place_g_program_owner);
    platform_cell_released(changes, platform_place_g_program_owner);
    platform_cell_released(row, platform_place_g_program_owner);
    platform_cell_released(finer, platform_place_g_program_owner);
}

/**
 * @brief a, b and delta over p in [0, 1], by the trapezoid on 2^m equal parts, at the digits.
 *
 * @param[in,out] triangle The triangle [BORROWS].
 * @param[in]     nu       The cell.
 * @param[in]     digits   The places.
 * @param[in]     m        The bits of the parts.
 * @param[out]    sides    a, b and delta [BORROWS].
 * @note D = Z_RS - Z_EM and E = S - R at each point. a = int |D| and b = int |E|. The third side is
 *       c = int |(D, E)| = b + delta, with delta = int D^2 / (|(D, E)| + |E|). c - b never cancels.
 * @note Where S and R cross, E is zero. The integrand of delta is then a spike of height |D| and width |D / E'|, far
 *       below any grid. The code holds each spike by its relation, and its integral over the cell is exact. The side
 *       delta is the sum of those integrals and the trapezoid of the rest, f less each g.
 * @note Where D or E changes sign between two points x and y, |D| or |E| has a corner that the trapezoid cuts. Each
 *       such part gives back |x y| / (|x| + |y|). a and b settle as the grid halves.
 */
static void triangle_sides(Triangle *triangle, embed_i64 nu, embed_i32 digits, embed_i64 m, OriorExactInteger sides[3])
{
    OriorExactInteger scale;
    z_ten_to(digits, &scale);
    triangle_crossings(triangle, nu, digits);
    const embed_i64 steps = (embed_i64)1 << m;
    CellKey *const keys = (CellKey *)siegel_memory(platform_cell_taken(
        ((embed_word)steps + 1u) * EMBED_SIZEOF(CellKey), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    for (embed_i64 j = 0; j <= steps; j += 1)
    {
        OriorExactInteger numerator;
        z_set(&numerator, j);
        dyadic_key(nu, &numerator, m, digits, &keys[j]);
    }
    triangle_fill(triangle, keys, (embed_word)steps + 1u);
    OriorExactInteger a;
    OriorExactInteger b;
    OriorExactInteger delta;
    orior_exact_zero(&a);
    orior_exact_zero(&b);
    orior_exact_zero(&delta);
    OriorExactInteger *const ds = (OriorExactInteger *)siegel_memory(platform_cell_taken(
        ((embed_word)steps + 1u) * EMBED_SIZEOF(*ds), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger *const es = (OriorExactInteger *)siegel_memory(platform_cell_taken(
        ((embed_word)steps + 1u) * EMBED_SIZEOF(*es), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY));
    OriorExactInteger spike_unit;
    z_two_to(SPIKE_BITS, &spike_unit);
    CachedPair pair;
    CachedPair em;
    for (embed_i64 j = 0; j <= steps; j += 1)
    {
        cache_read(&triangle->rs, &keys[j], &pair);
        cache_read(triangle->em, &keys[j], &em);
        z_add(&pair.first, &pair.second, &ds[j]);
        z_sub(&ds[j], &em.first, &ds[j]);
        z_sub(&pair.first, &pair.second, &es[j]);
        OriorExactInteger square;
        OriorExactInteger part;
        z_mul(&ds[j], &ds[j], &square);
        z_mul(&es[j], &es[j], &part);
        z_add(&square, &part, &part);
        OriorExactInteger root;
        z_isqrt(&part, &root);
        const embed_i64 weight = ((j == 0) || (j == steps)) ? 1 : 2;
        OriorExactInteger size;
        z_abs(&ds[j], &size);
        z_mul_small(&size, weight, &size);
        z_add(&a, &size, &a);
        z_abs(&es[j], &size);
        OriorExactInteger e_size = size;
        z_mul_small(&size, weight, &size);
        z_add(&b, &size, &b);
        OriorExactInteger spike_sum;
        orior_exact_zero(&spike_sum);
        for (embed_word at = 0u; at < triangle->crossing_count; at += 1u)
        {
            const Crossing *const crossing = &triangle->crossings[at];
            OriorExactInteger u;
            z_two_to(SPIKE_BITS - m, &u);
            z_mul_small(&u, j, &u);
            z_sub(&u, &crossing->low, &u);
            z_mul(&u, &scale, &u);
            floor_bits(&u, SPIKE_BITS, &u);
            OriorExactInteger value;
            spike_at(&crossing->d0, &crossing->slope, &u, &scale, &value);
            z_add(&spike_sum, &value, &spike_sum);
        }
        OriorExactInteger under;
        z_add(&root, &e_size, &under);
        if (under.sign == 0)
        {
            z_set(&under, 1);
        }
        OriorExactInteger value;
        z_floor_div(&square, &under, &value);
        z_sub(&value, &spike_sum, &value);
        z_mul_small(&value, weight, &value);
        z_add(&delta, &value, &delta);
    }
    for (embed_i64 j = 0; j < steps; j += 1)
    {
        OriorExactInteger fixed;
        corner(&ds[j], &ds[j + 1], &fixed);
        z_sub(&a, &fixed, &a);
        corner(&es[j], &es[j + 1], &fixed);
        z_sub(&b, &fixed, &b);
    }
    OriorExactInteger exact;
    orior_exact_zero(&exact);
    for (embed_word at = 0u; at < triangle->crossing_count; at += 1u)
    {
        const Crossing *const crossing = &triangle->crossings[at];
        OriorExactInteger ell;
        z_mul(&crossing->low, &scale, &ell);
        floor_bits(&ell, SPIKE_BITS, &ell);
        OriorExactInteger value;
        spike_integral(&crossing->d0, &crossing->slope, &ell, &scale, &value);
        z_add(&exact, &value, &exact);
        z_sub(&spike_unit, &crossing->low, &ell);
        z_mul(&ell, &scale, &ell);
        floor_bits(&ell, SPIKE_BITS, &ell);
        spike_integral(&crossing->d0, &crossing->slope, &ell, &scale, &value);
        z_add(&exact, &value, &exact);
    }
    OriorExactInteger under;
    z_set(&under, 2 * steps);
    z_floor_div(&a, &under, &sides[0]);
    z_floor_div(&b, &under, &sides[1]);
    z_floor_div(&delta, &under, &sides[2]);
    z_add(&sides[2], &exact, &sides[2]);
    platform_cell_released(ds, platform_place_g_program_owner);
    platform_cell_released(es, platform_place_g_program_owner);
    platform_cell_released(keys, platform_place_g_program_owner);
}

/**
 * @brief kappa = (2b delta + delta^2 - a^2) / a^2, read toward zero at the places.
 *
 * @param[in]  sides  a, b and delta [BORROWS].
 * @param[in]  places The places.
 * @param[out] result kappa [BORROWS].
 * @note cos gamma = -kappa a / 2b. The excess kappa is the shape with the scale a / b taken out. It is zero where |D|
 *       follows |E| across the cell, and positive otherwise.
 */
static void triangle_excess(const OriorExactInteger sides[3], embed_i32 places, OriorExactInteger *result)
{
    OriorExactInteger top;
    OriorExactInteger part;
    z_mul(&sides[1], &sides[2], &top);
    z_mul_small(&top, 2, &top);
    z_mul(&sides[2], &sides[2], &part);
    z_add(&top, &part, &top);
    z_mul(&sides[0], &sides[0], &part);
    z_sub(&top, &part, &top);
    zeta_require(orior_exact_scale_by_ten(&top, (embed_u32)(places + ZETA_GUARD)), "scale");
    if (part.sign == 0)
    {
        z_set(&part, 1);
    }
    z_floor_div(&top, &part, &top);
    rs_toward_zero(&top, result);
}

/**
 * @brief cos gamma = (a^2 - 2b delta - delta^2) / 2ab, read toward zero at the places where it first reads nonzero.
 *
 * @param[in]  sides a, b and delta [BORROWS].
 * @param[out] read  The reading [BORROWS].
 * @return           Its places. A reading of zero doubles them.
 */
static embed_i32 triangle_angle(const OriorExactInteger sides[3], OriorExactInteger *read)
{
    OriorExactInteger numerator;
    OriorExactInteger part;
    z_mul(&sides[0], &sides[0], &numerator);
    z_mul(&sides[1], &sides[2], &part);
    z_mul_small(&part, 2, &part);
    z_sub(&numerator, &part, &numerator);
    z_mul(&sides[2], &sides[2], &part);
    z_sub(&numerator, &part, &numerator);
    OriorExactInteger denominator;
    z_mul(&sides[0], &sides[1], &denominator);
    if (denominator.sign == 0)
    {
        z_set(&denominator, 1);
    }
    else
    {
        z_mul_small(&denominator, 2, &denominator);
    }
    embed_i32 places = 1;
    for (;;)
    {
        OriorExactInteger value = numerator;
        zeta_require(orior_exact_scale_by_ten(&value, (embed_u32)(places + ZETA_GUARD)), "scale");
        z_floor_div(&value, &denominator, &value);
        rs_toward_zero(&value, read);
        if (read->sign != 0)
        {
            return places;
        }
        places *= 2;
    }
}

/**
 * @brief The triangle over [nu, nu + 1].
 *
 * @param[in,out] triangle The triangle [BORROWS].
 * @param[in]     nu       The cell.
 * @param[out]    sides    a, b and delta [BORROWS].
 * @param[out]    kappa    kappa [BORROWS].
 * @param[out]    places   The places of kappa [BORROWS].
 * @param[out]    digits   The digits of the sides [BORROWS].
 * @return                 The bits of the parts, m + 1.
 * @note The verdict holds where a and delta each carry places + ZETA_GUARD digits, and kappa reads nonzero at the
 *       places. The routes at 2^m and 2^(m+1) parts must also agree on it. Each verdict that fails doubles its own
 *       count: the depth, the places, or the parts.
 */
static embed_i64 triangle_cell(Triangle *triangle, embed_i64 nu, OriorExactInteger sides[3], OriorExactInteger *kappa,
                               embed_i32 *places, embed_i32 *digits)
{
    *places = 1;
    embed_i32 depth = ZETA_GUARD;
    embed_i64 m = 1;
    for (;;)
    {
        *digits = *places + ZETA_GUARD + depth;
        OriorExactInteger one[3];
        triangle_sides(triangle, nu, *digits, m, one);
        triangle_sides(triangle, nu, *digits, m + 1, sides);
        OriorExactInteger floor_value;
        z_ten_to(*places + ZETA_GUARD, &floor_value);
        OriorExactInteger a_read;
        OriorExactInteger delta_read;
        z_floor_div(&sides[0], &floor_value, &a_read);
        z_floor_div(&sides[2], &floor_value, &delta_read);
        const int deep = (a_read.sign != 0) && (delta_read.sign != 0);
        OriorExactInteger kappa_one;
        triangle_excess(one, *places, &kappa_one);
        triangle_excess(sides, *places, kappa);
        const int agree = orior_exact_equal(&kappa_one, kappa);
        const int read = kappa->sign != 0;
        if (deep && agree && read)
        {
            return m + 1;
        }
        if (!deep)
        {
            depth *= 2;
        }
        else if (!agree)
        {
            m += 1;
        }
        else
        {
            *places *= 2;
        }
    }
}

/**
 * @brief The main of the triangle mode: the triangle over cells first to last, one line a cell for each cut.
 *
 * @param[in] first The first cell.
 * @param[in] last  The last cell.
 * @param[in] cuts  The cuts [BORROWS]. A cut of -1 is the c_0 to c_5 of MathWorld.
 * @param[in] count How many cuts.
 * @return          The exit code: 0 where the device equaled the host at every sweep.
 * @note Any cut other than -1 is R through C_cut from the exact curves. The cuts share Euler-Maclaurin.
 */
static int triangle_main(embed_i64 first, embed_i64 last, const embed_i64 *cuts, embed_word count)
{
    PlatformFile *const out = platform_file_output();
    DeviceTail tail;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tail, .bytes = EMBED_SIZEOF(tail), .val = 0);
    tail_build(tail.binary);
    {
        mmgr_line_put(platform_file_line(out), "  the triangle between the two pairs, C on the device from ");
        mmgr_line_put(platform_file_line(out), tail.binary);
        mmgr_line_put(platform_file_line(out), "\n");
    }
    platform_file_flush(out);
    CacheTable em;
    cache_begun(&em);
    int same = 1;
    for (embed_word which = 0u; which < count; which += 1u)
    {
        Triangle triangle;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &triangle, .bytes = EMBED_SIZEOF(triangle), .val = 0);
        cache_begun(&triangle.rs);
        triangle.tail = &tail;
        triangle.cut = (cuts[which] < 0) ? -1 : cuts[which];
        triangle.em = &em;
        triangle.same = 1;
        for (embed_i64 nu = first; nu <= last; nu += 1)
        {
            const embed_i64 begun = now_ms();
            OriorExactInteger sides[3];
            OriorExactInteger kappa;
            embed_i32 places = 0;
            embed_i32 digits = 0;
            const embed_i64 parts = triangle_cell(&triangle, nu, sides, &kappa, &places, &digits);
            OriorExactInteger read;
            const embed_i32 at = triangle_angle(sides, &read);
            char texts[6][512];
            signed_text(&sides[0], digits, texts[0], EMBED_SIZEOF(texts[0]));
            signed_text(&sides[1], digits, texts[1], EMBED_SIZEOF(texts[1]));
            signed_text(&sides[2], digits, texts[2], EMBED_SIZEOF(texts[2]));
            signed_text(&kappa, places, texts[3], EMBED_SIZEOF(texts[3]));
            OriorExactInteger ratio = sides[0];
            zeta_require(orior_exact_scale_by_ten(&ratio, 12u), "scale");
            z_floor_div(&ratio, &sides[1], &ratio);
            signed_text(&ratio, 12, texts[4], EMBED_SIZEOF(texts[4]));
            signed_text(&read, at, texts[5], EMBED_SIZEOF(texts[5]));
            const embed_word crossings =
                ((triangle.crossed_nu == nu) && (triangle.crossed_digits == digits)) ? triangle.crossing_count : 0u;
            {
                mmgr_line_put(platform_file_line(out), "  cut ");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)cuts[which]);
                mmgr_line_put(platform_file_line(out), "  cell ");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)nu);
                mmgr_line_put(platform_file_line(out), "  a ");
                mmgr_line_put(platform_file_line(out), texts[0]);
                mmgr_line_put(platform_file_line(out), "  b ");
                mmgr_line_put(platform_file_line(out), texts[1]);
                mmgr_line_put(platform_file_line(out), "  c - b ");
                mmgr_line_put(platform_file_line(out), texts[2]);
                mmgr_line_put(platform_file_line(out), "  kappa ");
                mmgr_line_put(platform_file_line(out), texts[3]);
                mmgr_line_put(platform_file_line(out), "  a/b ");
                mmgr_line_put(platform_file_line(out), texts[4]);
                mmgr_line_put(platform_file_line(out), "  cos gamma ");
                mmgr_line_put(platform_file_line(out), texts[5]);
                mmgr_line_put(platform_file_line(out), "  parts 2^");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)parts);
                mmgr_line_put(platform_file_line(out), "  points ");
                mmgr_line_decimal(platform_file_line(out), (unsigned long long)cache_count(&em), 1u);
                mmgr_line_put(platform_file_line(out), "  crossings ");
                mmgr_line_decimal(platform_file_line(out), (unsigned long long)crossings, 1u);
                mmgr_line_put(platform_file_line(out), "  device equals host ");
                mmgr_line_put(platform_file_line(out), truth(triangle.same));
                mmgr_line_put(platform_file_line(out), "  ");
                mmgr_line_decimal_signed(platform_file_line(out), (long long)(now_ms() - begun));
                mmgr_line_put(platform_file_line(out), " ms\n");
            }
            platform_file_flush(out);
        }
        same = same && triangle.same;
        cache_ended(&triangle.rs);
        platform_cell_released(triangle.crossings, platform_place_g_program_owner);
    }
    cache_ended(&em);
    return same ? 0 : 1;
}

/**
 * @brief An argument as a machine integer, or a default where it is absent.
 *
 * @param[in] argument_count How many arguments.
 * @param[in] arguments      The arguments [BORROWS].
 * @param[in] at             The place of the argument.
 * @param[in] fallback       The default.
 * @return                   The value.
 */
static embed_i64 argument_or(int argument_count, char **arguments, int at, embed_i64 fallback)
{
    return (at < argument_count)
               ? (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[at], .end = EMBED_NULL)
               : fallback;
}

// The pool of the program, the most that the platform places. Its cells of exact integers grow with the count of the
// run, and they pass the 64 MB default
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 31u;
}

/**
 * @brief States the constants of a mode over cells to the last: pi, and ln n for each n to last + 1, at the work
 *        places.
 *
 * @param[in] last   The last cell nu.
 * @param[in] digits The places, without the guard.
 */
static void modes_constants_stated(embed_i64 last, embed_i32 digits)
{
    const ZetaConstantRange range = {digits + ZETA_GUARD, last + 1};
    zeta_constant_ranges_stated(&range, 1u);
}

int program_main(int argument_count, char **arguments)
{
    const char *const mode = (argument_count > 1) ? arguments[1] : "";
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "omitted",
                   .ci = EMBED_FALSE))
    {
        // The places are small, and fit an int.
        modes_constants_stated(argument_or(argument_count, arguments, 3, 1),
                               (embed_i32)argument_or(argument_count, arguments, 6, 24));
        return omitted_main(argument_or(argument_count, arguments, 2, 1), argument_or(argument_count, arguments, 3, 1),
                            argument_or(argument_count, arguments, 4, 1), argument_or(argument_count, arguments, 5, 3),
                            (embed_i32)argument_or(argument_count, arguments, 6, 24),
                            argument_or(argument_count, arguments, 7, 9));
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "set",
                   .ci = EMBED_FALSE))
    {
        // The places are small, and fit an int.
        modes_constants_stated(argument_or(argument_count, arguments, 3, 1),
                               (embed_i32)argument_or(argument_count, arguments, 5, 24));
        return set_main(argument_or(argument_count, arguments, 2, 1), argument_or(argument_count, arguments, 3, 1),
                        argument_or(argument_count, arguments, 4, 1),
                        (embed_i32)argument_or(argument_count, arguments, 5, 24),
                        argument_or(argument_count, arguments, 6, 4));
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "triangle",
                   .ci = EMBED_FALSE))
    {
        embed_i64 cuts[64];
        embed_word count = 0u;
        for (int at = 4; (at < argument_count) && (count < 64u); at += 1)
        {
            cuts[count] =
                (long long)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[at], .end = EMBED_NULL);
            count += 1u;
        }
        if (count == 0u)
        {
            cuts[0] = -1;
            count = 1u;
        }
        return triangle_main(argument_or(argument_count, arguments, 2, 1), argument_or(argument_count, arguments, 3, 1),
                             cuts, count);
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "motion",
                   .ci = EMBED_FALSE))
    {
        // The places are small, and fit an int.
        modes_constants_stated(argument_or(argument_count, arguments, 3, 6),
                               (embed_i32)argument_or(argument_count, arguments, 6, 20));
        return motion_main(argument_or(argument_count, arguments, 2, 6), argument_or(argument_count, arguments, 3, 6),
                           argument_or(argument_count, arguments, 4, 9), argument_or(argument_count, arguments, 5, 16),
                           (embed_i32)argument_or(argument_count, arguments, 6, 20));
    }
    if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = mode, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "sphere",
                   .ci = EMBED_FALSE))
    {
        // The places are small, and fit an int.
        modes_constants_stated(argument_or(argument_count, arguments, 3, 1),
                               (embed_i32)argument_or(argument_count, arguments, 6, 24));
        return sphere_main(argument_or(argument_count, arguments, 2, 1), argument_or(argument_count, arguments, 3, 1),
                           argument_or(argument_count, arguments, 4, 10), argument_or(argument_count, arguments, 5, 8),
                           (embed_i32)argument_or(argument_count, arguments, 6, 24));
    }
    return main_report((argument_count > 1) ? arguments[1] : "285",
                       (argument_count > 2)
                           ? (int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = arguments[2], .end = EMBED_NULL)
                           : 16);
}
