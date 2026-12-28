// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// ramachandran_rules.c: the lines of the contours, the cell of an angle, and the class of a residue
#include "ramachandran_rules.h"
#include "base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"

#define RULES_HALF_TURN 180.0
#define RULES_CELL_DEGREES 2.0

// the classes in the order of rules_contours
typedef enum
{
    RULES_CLASS_GENERAL,
    RULES_CLASS_GLYCINE,
    RULES_CLASS_CIS_PROLINE,
    RULES_CLASS_TRANS_PROLINE,
    RULES_CLASS_BEFORE_PROLINE,
    RULES_CLASS_ILE_VAL
} RulesClass;

const RulesContour rules_contours[RULES_CONTOURS] = {
    {"general", "rama8000-general-noGPIVpreP.data", "0.02", "0.0005", 0.02, 0.0005},
    {"glycine", "rama8000-gly-sym.data", "0.02", "0.0005", 0.02, 0.0005},
    {"cispro", "rama8000-cispro.data", "0.02", "0.0020", 0.02, 0.0020},
    {"transpro", "rama8000-transpro.data", "0.02", "0.0020", 0.02, 0.0020},
    {"prepro", "rama8000-prepro-noGP.data", "0.02", "0.0020", 0.02, 0.0020},
    {"ileval", "rama8000-ileval-nopreP.data", "0.02", "0.0005", 0.02, 0.0005},
};

// the cell of the grid that an angle in degrees falls in
static unsigned int rules_cell(double degrees)
{
    // Explicit casts of a cell: an angle here is from -180 to 180 degrees, and 180 is in the first cell
    const long long cell = (long long)arith_floor((degrees + RULES_HALF_TURN) / RULES_CELL_DEGREES);
    return (unsigned int)(cell % (long long)RULES_CELLS);
}

// The rows of one contour: two centers and a percentile on each line that is no comment
static void rules_rows(const ProteinText *file, double grid[RULES_CELLS][RULES_CELLS])
{
    unsigned long long at = 0ULL;
    while (at < file->size)
    {
        const char *const line = &file->text[at];
        // Explicit cast of a run inside the file
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line,
                                             .cap = (embed_word)(file->size - at), .other = "\n", .other_cap = 2u);
        const char *after = line;
        if ((length != 0u) && (line[0] != '#'))
        {
            const double phi = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = line, .end = &after);
            const char *const second = after;
            const double psi = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = second, .end = &after);
            const char *const third = after;
            const double value = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = third, .end = &after);
            if ((second != line) && (third != second) && (after != third))
            {
                grid[rules_cell(phi)][rules_cell(psi)] = value;
            }
        }
        at += (unsigned long long)length + 1ULL;
    }
}

int rules_read(VerbaLinea *line, Rules *rules)
{
    // the program keeps the grids to its end: the persistent tier
    rules->grids = (double (*)[RULES_CELLS][RULES_CELLS])platform_cell_cleared(
        (unsigned long long)RULES_CONTOURS * RULES_CELLS * RULES_CELLS, EMBED_SIZEOF(double), PROTEIN_PLACE,
        PLATFORM_TIER_PERSISTENT);
    int ok = rules->grids != EMBED_NULL;
    for (unsigned int contour = 0u; (contour < RULES_CONTOURS) && ok; contour += 1u)
    {
        char path[PROTEIN_PATH];
        ProteinText file;
        VerbaLinea words = mmgr_line_over(path, PROTEIN_PATH);
        mmgr_line_put(&words, PROTEIN_RULES "/");
        mmgr_line_put(&words, rules_contours[contour].file);
        (void)mmgr_line_finish(&words);
        ok = protein_text_read(path, &file);
        if (ok)
        {
            rules_rows(&file, rules->grids[contour]);
            protein_text_released(&file);
        }
        else
        {
            mmgr_line_put(line, "  no contour at ");
            mmgr_line_put(line, path);
            mmgr_line_put(line, ". " PROTEIN_FETCH);
        }
    }
    if (!ok)
    {
        rules_released(rules);
    }
    return ok;
}

void rules_released(Rules *rules)
{
    platform_cell_released(rules->grids, PROTEIN_PLACE);
    *rules = (Rules){0};
}

double rules_value(const Rules *rules, unsigned int contour, double phi, double psi)
{
    return rules->grids[contour][rules_cell(phi)][rules_cell(psi)];
}

static int rules_named(const char *name, const char *wanted)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PROTEIN_NAME, .other = wanted,
                      .other_cap = PROTEIN_NAME)
               ? 1
               : 0;
}

static RulesClass rules_class(const ProteinResidue *residue)
{
    if (rules_named(residue->name, "GLY"))
    {
        return RULES_CLASS_GLYCINE;
    }
    if (rules_named(residue->name, "PRO"))
    {
        return residue->cis ? RULES_CLASS_CIS_PROLINE : RULES_CLASS_TRANS_PROLINE;
    }
    if (rules_named(residue->next, "PRO"))
    {
        return RULES_CLASS_BEFORE_PROLINE;
    }
    return (rules_named(residue->name, "ILE") || rules_named(residue->name, "VAL")) ? RULES_CLASS_ILE_VAL
                                                                                    : RULES_CLASS_GENERAL;
}

RulesScore rules_scored(const Rules *rules, const ProteinResidue *residue)
{
    // Explicit cast of a class to its place among the contours
    const unsigned int contour = (unsigned int)rules_class(residue);
    const double value = rules_value(rules, contour, residue->phi, residue->psi);
    return (RulesScore){.contour = contour,
                        .value = value,
                        .favored = value >= rules_contours[contour].favored,
                        .outlier = value < rules_contours[contour].allowed};
}
