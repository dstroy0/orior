// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-4-001
//
// Every residue of a structure against the published rules, with no answer key.
//
//   Usage:  examples/proteins/build_proteins.sh outlier_rate_from_the_rules
//
// The published outlier rate of a deposit is not in this program. This stage says what the instrument gives, and stage
// six says if that is right.
//
// Two torsions put a residue on the plane of phi and psi, and the contours say what part of a clean reference is there
// (ramachandran_rules.h). A place above the favored cutoff is a common one. A place above the allowed cutoff is rare.
// Below it the reference has almost nothing, and the residue is an outlier.
//
// The rules came from refined models of folded proteins. Such a model must thus be almost all in the favored regions.
#include "../ramachandran_rules.h"

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

static void rate_model_put(VerbaLinea *line, const char *code, const Rules *rules)
{
    ProteinText model;
    unsigned int favored = 0u;
    unsigned int outliers = 0u;
    if (!protein_model_read(line, code, &model))
    {
        return;
    }
    // the residues go back at the end of this call: the temporary tier
    ProteinResidue *const residues =
        (ProteinResidue *)platform_cell_taken(((unsigned long long)model.atoms + 1ULL) * EMBED_SIZEOF(ProteinResidue),
                                              PROTEIN_PLACE, PLATFORM_TIER_TEMPORARY);
    const long long count =
        (residues != EMBED_NULL) ? protein_residues(model.text, model.size, PROTEIN_PLACE, residues) : -1LL;
    for (long long at = 0LL; at < count; at += 1LL)
    {
        const RulesScore score = rules_scored(rules, &residues[at]);
        favored += score.favored ? 1u : 0u;
        outliers += score.outlier ? 1u : 0u;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, code, 9u);
    if (count > 0LL)
    {
        // Explicit cast of a count above 0
        const unsigned int scored = (unsigned int)count;
        protein_count_put(line, scored, 9u);
        protein_count_put(line, favored, 10u);
        protein_count_put(line, scored - favored - outliers, 10u);
        protein_count_put(line, outliers, 10u);
        mmgr_line_fixed(line, (100.0 * (double)favored) / (double)scored, 2u, 6u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    else
    {
        mmgr_line_put(line, (count < 0LL) ? "the pool has no room for the residues\n" : "no scorable residues\n");
    }
    platform_cell_released(residues, PROTEIN_PLACE);
    protein_text_released(&model);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    Rules rules;
    if (!rules_read(line, &rules))
    {
        return 1;
    }
    mmgr_line_put(line, "  The rules are the Richardson Top8000 contours. A residue is scored against the\n"
                        "  contour for its class, at the MolProbity cutoffs:\n\n");
    for (unsigned int contour = 0u; contour < RULES_CONTOURS; contour += 1u)
    {
        mmgr_line_put(line, "      ");
        mmgr_line_put_columns(line, rules_contours[contour].name, 9u);
        mmgr_line_put(line, " favored >= ");
        mmgr_line_put_columns(line, rules_contours[contour].favored_text, 8u);
        mmgr_line_put(line, " allowed >= ");
        mmgr_line_put(line, rules_contours[contour].allowed_text);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  Predicted: a deposited model sits almost entirely in the favored regions.\n\n"
                        "  code     scored   favored   allowed   outlier   favored %\n");
    for (unsigned int at = 0u; at < PROTEIN_NAMED; at += 1u)
    {
        rate_model_put(line, protein_named[at], &rules);
    }
    mmgr_line_put(line, "\n  The favored fraction is the reading. Whether it is the right one is stage six.\n");
    rules_released(&rules);
    return 0;
}
