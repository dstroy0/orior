// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// game_distribution.c: sums of fractions over one common whole, and their entropy
#include "game_distribution.h"
#include "base/arith/arith.h"
#include "compute/instrument/exact_rational/exact_rational.h"

static int game_exact(OriorExactStatus status)
{
    return status == ORIOR_EXACT_OK;
}

void game_distribution_begun(GameDistribution *distribution)
{
    for (unsigned int outcome = 0u; outcome < (unsigned int)GAME_OUTCOMES; outcome += 1u)
    {
        orior_exact_zero(&distribution->shares[outcome]);
    }
    orior_exact_from_i64(1LL, &distribution->whole);
}

void game_distribution_certain(GameOutcome outcome, GameDistribution *distribution)
{
    game_distribution_begun(distribution);
    orior_exact_from_i64(1LL, &distribution->shares[outcome]);
}

int game_distribution_added(GameDistribution *sum, const GameDistribution *part, unsigned int weight)
{
    OriorExactInteger common;
    OriorExactInteger sum_by;
    OriorExactInteger part_by;
    OriorExactInteger scaled;
    // both go over the least common multiple of the two wholes
    int ok = game_exact(orior_exact_gcd(&sum->whole, &part->whole, &common)) &&
             game_exact(orior_exact_divide_exact(&part->whole, &common, &sum_by)) &&
             game_exact(orior_exact_divide_exact(&sum->whole, &common, &part_by));
    orior_exact_from_i64((embed_i64)weight, &common);
    ok = ok && game_exact(orior_exact_multiply(&part_by, &common, &part_by)) &&
         game_exact(orior_exact_multiply(&sum->whole, &sum_by, &sum->whole));
    for (unsigned int outcome = 0u; ok && (outcome < (unsigned int)GAME_OUTCOMES); outcome += 1u)
    {
        ok = game_exact(orior_exact_multiply(&sum->shares[outcome], &sum_by, &sum->shares[outcome])) &&
             game_exact(orior_exact_multiply(&part->shares[outcome], &part_by, &scaled)) &&
             game_exact(orior_exact_add(&sum->shares[outcome], &scaled, &sum->shares[outcome]));
    }
    return ok;
}

int game_distribution_ended(GameDistribution *sum, unsigned int weights)
{
    OriorExactInteger common;
    orior_exact_from_i64((embed_i64)weights, &common);
    int ok = (weights != 0u) && game_exact(orior_exact_multiply(&sum->whole, &common, &sum->whole));
    common = sum->whole;
    for (unsigned int outcome = 0u; ok && (outcome < (unsigned int)GAME_OUTCOMES); outcome += 1u)
    {
        ok = game_exact(orior_exact_gcd(&common, &sum->shares[outcome], &common));
    }
    for (unsigned int outcome = 0u; ok && (outcome < (unsigned int)GAME_OUTCOMES); outcome += 1u)
    {
        ok = game_exact(orior_exact_divide_exact(&sum->shares[outcome], &common, &sum->shares[outcome]));
    }
    return ok && game_exact(orior_exact_divide_exact(&sum->whole, &common, &sum->whole));
}

// twice the wins and the draws, which is twice the score times the whole
static void game_distribution_score(const GameDistribution *distribution, OriorExactInteger *score)
{
    *score = distribution->shares[GAME_WIN];
    (void)orior_exact_shift_left(score, 1u);
    (void)orior_exact_add(score, &distribution->shares[GAME_DRAW], score);
}

int game_distribution_order(const GameDistribution *left, const GameDistribution *right)
{
    OriorExactInteger one;
    OriorExactInteger other;
    game_distribution_score(left, &one);
    game_distribution_score(right, &other);
    // a sum of the search is far below half of the width, and a product of two of them fits
    (void)orior_exact_multiply(&one, &right->whole, &one);
    (void)orior_exact_multiply(&other, &left->whole, &other);
    return orior_exact_compare(&one, &other);
}

double game_distribution_share(const GameDistribution *distribution, GameOutcome outcome)
{
    return exact_ratio_value(&distribution->shares[outcome], &distribution->whole);
}

double game_distribution_gap(const GameDistribution *left, const GameDistribution *right)
{
    double gap = 0.0;
    for (unsigned int outcome = 0u; outcome < GAME_RESOLVED; outcome += 1u)
    {
        // Explicit casts of a number below the count of the outcomes
        gap = arith_max(gap, arith_abs(game_distribution_share(left, (GameOutcome)outcome) -
                                       game_distribution_share(right, (GameOutcome)outcome)));
    }
    return gap;
}

double game_distribution_entropy(const GameDistribution *distribution, unsigned int over)
{
    OriorExactInteger mass;
    double bits = 0.0;
    orior_exact_zero(&mass);
    for (unsigned int outcome = 0u; outcome < over; outcome += 1u)
    {
        (void)orior_exact_add(&mass, &distribution->shares[outcome], &mass);
    }
    if (mass.sign == 0)
    {
        return GAME_NO_ENTROPY;
    }
    for (unsigned int outcome = 0u; outcome < over; outcome += 1u)
    {
        const double share = exact_ratio_value(&distribution->shares[outcome], &mass);
        bits -= (share > 0.0) ? (share * arith_log2(share)) : 0.0;
    }
    return bits;
}

static void game_entropy_put(VerbaLinea *line, const char *label, double bits)
{
    mmgr_line_put(line, label);
    if (bits == GAME_NO_ENTROPY)
    {
        mmgr_line_put(line, "  n/a ");
        return;
    }
    mmgr_line_fixed(line, bits, 4u, 0u, EMBED_FALSE);
}

void game_distribution_put(VerbaLinea *line, const char *label, const GameDistribution *distribution)
{
    static const char *const names[GAME_OUTCOMES] = {" win=", " draw=", " loss=", " unres="};
    mmgr_line_put_columns(line, label, 22u);
    for (unsigned int outcome = 0u; outcome < (unsigned int)GAME_OUTCOMES; outcome += 1u)
    {
        mmgr_line_put(line, names[outcome]);
        // Explicit cast of a number below the count of the outcomes
        mmgr_line_fixed(line, game_distribution_share(distribution, (GameOutcome)outcome), 6u, 0u, EMBED_FALSE);
    }
    game_entropy_put(line, "  H_res=", game_distribution_entropy(distribution, GAME_RESOLVED));
    game_entropy_put(line, "  H_all=", game_distribution_entropy(distribution, (unsigned int)GAME_OUTCOMES));
}
