// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file exact_zeta_riemann_siegel_internal.h
 * @brief What the files of Riemann-Siegel share: its bounds, its records, and the calls that one file makes
 *        into another (exact_zeta_riemann_siegel.c).
 */
#ifndef EXACT_ZETA_RIEMANN_SIEGEL_INTERNAL_H
#define EXACT_ZETA_RIEMANN_SIEGEL_INTERNAL_H
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/platform/platform.h"
#include "embed_types.h"
#include "zeta_gram_walk.h"
#include "zeta_riemann_siegel.h"
#include "zeta_shuffle.h"
#include "zeta_theta.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/** @brief The verdict of Z at one point u: its sign, and the reach of its last term there. */
typedef struct
{
    int sign;  /**< The sign, 0 where none. */
    int reach; /**< The reach. */
} RiemannVerdict;

/**
 * @brief The sign of Z at each point u, the reach of its last term there, and the cost of those verdicts.
 *
 * @note The verdicts grow with the points across the run and last until riemann_ended: the movable tier.
 */
typedef struct
{
    int remainder;          /**< 1 to keep R, 0 to leave it out. */
    GramSearch points;      /**< The points, sorted once a round and merged into their order. */
    PlatformArray verdicts; /**< The RiemannVerdict of each point, by the index of the point. */
    embed_u64 asked;        /**< How many values of Z the sweeps asked for. */
    embed_i32 deepest;      /**< The most places at a settled point. */
    embed_i64 widest;       /**< The most terms of the main sum at a settled point. */
} Riemann;

// The calls that one of the exact_zeta_riemann_siegel files makes into another. The file that defines each one
// describes it
const char *truth(embed_i64 value);
void *siegel_memory(void *block);
embed_i64 now_ms(void);
int holds(const DecimalPair *low, const DecimalPair *high, const char *published);
embed_word sign_changes(const int *row, embed_word count, embed_i64 *changes);
int main_report(const char *height_text, int bits);
void times_over(const OriorExactInteger *left, const OriorExactInteger *right, const OriorExactInteger *divisor,
                OriorExactInteger *result);
void floor_bits(const OriorExactInteger *value, embed_i64 bits, OriorExactInteger *result);
int cell_sign_of(embed_i64 nu);
void signed_text(const OriorExactInteger *value, embed_i32 places, char *text, embed_word capacity);
void corner(const OriorExactInteger *x, const OriorExactInteger *y, OriorExactInteger *result);
void curve_term(embed_i64 k, const OriorExactInteger *num, const OriorExactInteger *den, embed_i32 digits,
                const OriorExactInteger *inv_root, const OriorExactInteger *unit, const OriorExactInteger *big_x,
                const OriorExactInteger *scale, int sign, OriorExactInteger *result);
void inverse_root(const OriorExactInteger *scale, const OriorExactInteger *unit, const OriorExactInteger *big_x,
                  OriorExactInteger *result);
void point_of(embed_i64 nu, const DecimalPair *p, OriorExactInteger *unit, OriorExactInteger *big_x);
embed_word factored(embed_i64 n, embed_i64 primes[64], embed_i64 powers[64]);
int is_prime(embed_i64 n);
void turned(const OriorExactInteger left[2], const OriorExactInteger right[2], const OriorExactInteger *scale,
            OriorExactInteger result[2]);
void theta_x(embed_i64 nu, const OriorExactInteger *j, embed_i64 depth, embed_i32 work, OriorExactInteger *result);
void dyadic_pair(embed_i64 j, embed_i32 depth, DecimalPair *p);
void theta_floor(const DecimalPair *t, embed_i64 n_sum, embed_i32 work, OriorExactInteger *result);
void ceiling(const ZetaRational *value, const OriorExactInteger *scale, OriorExactInteger *result);
int omitted_main(embed_i64 first, embed_i64 last, embed_i64 cut, embed_i64 terms, embed_i32 digits, embed_i64 m);
int set_main(embed_i64 first, embed_i64 last, embed_i64 cut, embed_i32 places, embed_i64 points);
void magnitudes(embed_i64 k, embed_i32 work, ZetaRational bounds[3]);
void budgets(embed_i64 nu, embed_i32 work, OriorExactInteger bounds[3], OriorExactInteger *rho);

#endif
