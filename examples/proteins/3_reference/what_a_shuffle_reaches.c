// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-3-001
//
// The favored part of a structure with the pairs of phi and psi taken away.
//
//   Usage:  examples/proteins/build_proteins.sh what_a_shuffle_reaches
//
// A reference is what the data reaches with one property of it gone. Two references are here.
//
// A shuffle of psi against phi keeps both lists of angles, and it loses only which psi was with which phi. The favored
// parts of the plane are diagonal ridges and no rectangle. A phi from a helix with a psi from a sheet falls between
// them. The pairs are thus the secondary structure, and the fall of the favored part shows it.
//
// Angles from an even draw keep nothing. That is the part of the plane that the favored regions cover.
//
// One contour is for every residue here, the general one. A shuffle has already taken the class of the residue away.
#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../ramachandran_rules.h"

#define SHUFFLE_TURN 360.0
#define SHUFFLE_HALF_TURN 180.0

typedef struct
{
    double live;
    double shuffled;
    double even;
} ShuffleParts;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// the percentage of `inside` in `count`
static double shuffle_part(unsigned int inside, unsigned int count)
{
    return (100.0 * (double)inside) / (double)count;
}

static int shuffle_favored(const Rules *rules, double phi, double psi)
{
    return rules_value(rules, RULES_GENERAL, phi, psi) >= rules_contours[RULES_GENERAL].favored;
}

// The three favored parts of the residues. The shuffle and the draw both take the generator on from where it is
static ShuffleParts shuffle_parts(const Rules *rules, const ProteinResidue *residues, unsigned int count,
                                  unsigned int *order, ZetaTwister *twister)
{
    unsigned int live = 0u;
    unsigned int shuffled = 0u;
    unsigned int even = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        order[at] = at;
        live += shuffle_favored(rules, residues[at].phi, residues[at].psi) ? 1u : 0u;
    }
    for (unsigned int at = count; at > 1u; at -= 1u)
    {
        const unsigned int other = twister_below(twister, at);
        const unsigned int held = order[at - 1u];
        order[at - 1u] = order[other];
        order[other] = held;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        shuffled += shuffle_favored(rules, residues[at].phi, residues[order[at]].psi) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double phi = (twister_random(twister) * SHUFFLE_TURN) - SHUFFLE_HALF_TURN;
        const double psi = (twister_random(twister) * SHUFFLE_TURN) - SHUFFLE_HALF_TURN;
        even += shuffle_favored(rules, phi, psi) ? 1u : 0u;
    }
    return (ShuffleParts){shuffle_part(live, count), shuffle_part(shuffled, count), shuffle_part(even, count)};
}

static void shuffle_model_put(VerbaLinea *line, const char *code, const Rules *rules, ZetaTwister *twister)
{
    ProteinText model;
    if (!protein_model_read(line, code, &model))
    {
        return;
    }
    const unsigned long long room = (unsigned long long)model.atoms + 1ULL;
    // the residues and the order go back at the end of this call: the temporary tier
    ProteinResidue *const residues = (ProteinResidue *)platform_cell_taken(room * EMBED_SIZEOF(ProteinResidue),
                                                                           PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const order =
        (unsigned int *)platform_cell_taken(room * EMBED_SIZEOF(unsigned int), PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    const long long found = ((residues != EMBED_NULL) && (order != EMBED_NULL))
                                ? protein_residues(model.text, model.size, PROTEIN_PLACE, residues)
                                : -1LL;
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, code, 9u);
    if (found <= 0LL)
    {
        mmgr_line_put(line, (found < 0LL) ? "the pool has no room for the residues\n" : "no scorable residues\n");
    }
    else
    {
        // Explicit cast of a count above 0
        const unsigned int count = (unsigned int)found;
        const ShuffleParts parts = shuffle_parts(rules, residues, count, order, twister);
        const double apart = parts.live - parts.shuffled;
        protein_count_put(line, count, 9u);
        protein_number_put(line, parts.live, 2u, 12u);
        protein_number_put(line, parts.shuffled, 2u, 12u);
        protein_number_put(line, parts.even, 2u, 12u);
        mmgr_line_put(line, (apart >= 0.0) ? "+" : "");
        mmgr_line_fixed(line, apart, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    platform_cell_released(order, PROTEIN_PLACE);
    platform_cell_released(residues, PROTEIN_PLACE);
    protein_text_released(&model);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    Rules rules;
    ZetaTwister twister;
    if (!rules_read(line, &rules))
    {
        return 1;
    }
    twister_seed(&twister, PROTEIN_SEED_DRAW);
    mmgr_line_put(line, "  Favored fraction against the general contour, read three ways.\n"
                        "  live: the pairing as deposited.  shuffled: psi permuted against phi.\n"
                        "  uniform: phi and psi drawn flat on the plane.\n\n"
                        "  code     residues live fav %  shuffled %  uniform %   live minus shuffle\n");
    for (unsigned int at = 0u; at < PROTEIN_NAMED; at += 1u)
    {
        shuffle_model_put(line, protein_named[at], &rules, &twister);
    }
    mmgr_line_put(line, "\n  The live to shuffle gap is the favored fraction that rests on the pairing, which\n"
                        "  is the secondary structure. The uniform column is how much the bare plane gives.\n");
    rules_released(&rules);
    return 0;
}
