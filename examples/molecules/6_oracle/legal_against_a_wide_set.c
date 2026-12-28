// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: MOL-6-001
//
// If the atoms of a formula can make one molecule, by whole numbers, over a wide set of real compounds.
//
//   Usage:  examples/molecules/build_molecules.sh legal_against_a_wide_set
//
// The three conditions are in molecule_formula.h. They are necessary and not sufficient. A real molecule must meet
// them, and that is the positive control. Four made formulae must not meet them, each for a reason of its own, and that
// is the negative one.
//
// The wide set is the formulae of the first ten thousand compounds of PubChem, by
// utils/maint/data/fetch/fetch_pubchem_formulae.py. An ion has an electron more or less than this reading has, and it
// does not count. A formula with an element that has no row in the table does not count either. The report has the
// count of both.
//
// The valences are those of the main group, the same numbers that the shells give.
#include "cellularum_laboro/cellularum_laboro.h"

#include "../molecule_formula.h"

#define ORACLE_VALENCES 15u
#define ORACLE_LEGAL 7u
#define ORACLE_ILLEGAL 4u

// the bonds of an element by its atomic number
typedef struct
{
    unsigned int number;
    unsigned int bonds;
} OracleValence;

typedef struct
{
    const char *formula;
    FormulaAnswer wanted;
} OracleWrong;

static const OracleValence s_valences[ORACLE_VALENCES] = {
    {1u, 1u},  {5u, 3u},  {6u, 4u},  {7u, 3u},  {8u, 2u},  {9u, 1u},  {14u, 4u}, {15u, 3u},
    {16u, 2u}, {17u, 1u}, {33u, 3u}, {34u, 2u}, {35u, 1u}, {52u, 2u}, {53u, 1u},
};

static const char *const s_reasons[FORMULA_ANSWERS] = {
    "legal", "no atoms", "single atom", "odd valence sum", "an atom over-connected", "too few bonds to connect"};

static const char *const s_legal[ORACLE_LEGAL] = {"H2O", "CH4", "NH3", "CO2", "C2H6O", "C6H6", "C8H10N4O2"};
static const OracleWrong s_illegal[ORACLE_ILLEGAL] = {
    {"CH5", FORMULA_ODD}, {"CH2", FORMULA_OVER}, {"C", FORMULA_SINGLE}, {"H3", FORMULA_ODD}};

// each formula is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// The answer for a neutral formula. 1, or 0 where it has an element with no row in the table
static int oracle_answer(const Formula *formula, FormulaAnswer *answer)
{
    FormulaSum sum = {0};
    unsigned int atoms = 0u;
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        atoms += formula->counts[number];
    }
    for (unsigned int row = 0u; row < ORACLE_VALENCES; row += 1u)
    {
        formula_added(&sum, formula->counts[s_valences[row].number], s_valences[row].bonds);
    }
    *answer = formula_joined(&sum);
    return !formula->other && (sum.atoms == atoms);
}

static FormulaAnswer oracle_control(const char *text)
{
    Formula formula;
    FormulaAnswer answer = FORMULA_NO_ATOMS;
    formula_read(text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR),
                 &formula);
    (void)oracle_answer(&formula, &answer);
    return answer;
}

// 1 where every real formula passes and every made one has the reason that it must have
static int oracle_controls_put(VerbaLinea *line)
{
    int passed = 1;
    mmgr_line_put(line, "\n  CONTROLS.\n\n");
    for (unsigned int at = 0u; at < ORACLE_LEGAL; at += 1u)
    {
        const FormulaAnswer answer = oracle_control(s_legal[at]);
        passed = passed && (answer == FORMULA_LEGAL);
        mmgr_line_put(line, "    legal   ");
        mmgr_line_put_columns(line, s_legal[at], 13u);
        if (answer == FORMULA_LEGAL)
        {
            mmgr_line_put(line, "pass\n");
        }
        else
        {
            mmgr_line_put(line, "FAIL (");
            mmgr_line_put(line, s_reasons[answer]);
            mmgr_line_put(line, ")\n");
        }
    }
    for (unsigned int at = 0u; at < ORACLE_ILLEGAL; at += 1u)
    {
        const FormulaAnswer answer = oracle_control(s_illegal[at].formula);
        const int caught = answer == s_illegal[at].wanted;
        passed = passed && caught;
        mmgr_line_put(line, "    illegal ");
        mmgr_line_put_columns(line, s_illegal[at].formula, 12u);
        mmgr_line_put(line, " errored for ");
        mmgr_line_put_columns(line, s_reasons[answer], 24u);
        mmgr_line_put(line, caught ? " as wanted" : " NOT AS WANTED, wanted ");
        mmgr_line_put(line, caught ? "" : s_reasons[s_illegal[at].wanted]);
        mmgr_line_ch(line, '\n');
    }
    return passed;
}

static void oracle_wide_put(VerbaLinea *line)
{
    unsigned long long size = 0ULL;
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    const char *field = EMBED_NULL;
    unsigned int read = 0u;
    unsigned int charged = 0u;
    unsigned int other = 0u;
    unsigned int legal = 0u;
    FormulaTally illegal = {0};
    const unsigned char *const bytes = platform_file_mapped(FORMULA_WIDE_SET, &size);
    if (bytes == EMBED_NULL)
    {
        mmgr_line_put(line, "\n  no wide set at " FORMULA_WIDE_SET
                            "\n  run utils/maint/data/fetch/fetch_pubchem_formulae.py\n");
        return;
    }
    // Explicit cast of the bytes of the file to its text
    while (formula_next((const char *)bytes, size, &at, &field, &length))
    {
        Formula formula;
        FormulaAnswer answer = FORMULA_NO_ATOMS;
        formula_read(field, length, &formula);
        const int known = oracle_answer(&formula, &answer);
        read += 1u;
        charged += formula.charged ? 1u : 0u;
        other += (!formula.charged && !known) ? 1u : 0u;
        legal += (!formula.charged && known && (answer == FORMULA_LEGAL)) ? 1u : 0u;
        if (!formula.charged && known && (answer != FORMULA_LEGAL))
        {
            formula_tallied(&illegal, answer);
        }
    }
    platform_file_unmapped(bytes, size);
    const unsigned int covered = read - charged - other;
    mmgr_line_put(line, "\n  THE WIDE SET. ");
    mmgr_line_decimal(line, read, 1u);
    mmgr_line_put(line, " formulae read from PubChem.\n\n    set aside: ");
    mmgr_line_decimal(line, charged, 1u);
    mmgr_line_put(line, " charged (ions), ");
    mmgr_line_decimal(line, other, 1u);
    mmgr_line_put(line, " with an element not in the table\n    neutral and covered: ");
    mmgr_line_decimal(line, covered, 1u);
    mmgr_line_ch(line, '\n');
    if (covered != 0u)
    {
        mmgr_line_put(line, "    of those, ");
        mmgr_line_decimal(line, legal, 1u);
        mmgr_line_put(line, " pass the valence conditions, ");
        mmgr_line_decimal(line, covered - legal, 1u);
        mmgr_line_put(line, " errored\n");
    }
    formula_tally_put(line, &illegal, "      errored, ", s_reasons, 24u);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    const int passed = oracle_controls_put(line);
    oracle_wide_put(line);
    mmgr_line_put(line, "\n  the conditions are a necessary condition read in integers: a real molecule meets them,\n"
                        "  the crafted illegal formulae do not, and the failures are decomposed as well as counted.\n"
                        "  an error for too few bonds is a formula whose atoms cannot form one connected molecule;\n"
                        "  inspected, these are net-neutral salts, an organic cation and a separate counter-ion\n"
                        "  written as one formula, not one covalent molecule and right to error.\n\n");
    return passed ? 0 : 1;
}
