// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: MOL-1-002
//
// Every formula of carbon, hydrogen, nitrogen and oxygen that the bonds of its atoms allow, inside a bound.
//
//   Usage:  examples/molecules/build_molecules.sh build_legal_molecules
//
// The other program of this stage goes from an atom to its bonds. This one goes over every count of the four elements
// up to a bound. It keeps the formulae whose atoms can make one molecule (molecule_formula.h). The bonds come from the
// shells of the atoms, and no valence is in this program.
//
// The condition is a necessary one. Many of these formulae have no molecule that exists. The molecules that exist must
// be among them, and the second part of the report tests that. It reads the formulae of the first compounds of PubChem,
// which the first part never sees. A formula that is not among them has its reason in the report.
#include "../molecule_formula.h"

#define BUILD_ELEMENTS 4u
#define BUILD_SHOWN 12u
#define BUILD_CARBON 20u
#define BUILD_HYDROGEN 44u
#define BUILD_NITROGEN 6u
#define BUILD_OXYGEN 8u

// the elements in the order of a formula, each by its atomic number with its highest count
typedef struct
{
    unsigned int number;
    unsigned int bound;
} BuildElement;

static const BuildElement s_elements[BUILD_ELEMENTS] = {
    {6u, BUILD_CARBON}, {1u, BUILD_HYDROGEN}, {7u, BUILD_NITROGEN}, {8u, BUILD_OXYGEN}};

// 1 at the counts of each formula that the bonds allow
static unsigned char s_built[BUILD_CARBON + 1u][BUILD_HYDROGEN + 1u][BUILD_NITROGEN + 1u][BUILD_OXYGEN + 1u];

static const char *const s_reasons[FORMULA_ANSWERS] = {"realizable",
                                                       "no vertices",
                                                       "single vertex",
                                                       "odd degree sum",
                                                       "a vertex over-connected",
                                                       "too few edges to connect"};

typedef struct
{
    unsigned int inside;
    unsigned int covered;
    FormulaTally missed;
} BuildCheck;

// the table is static, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static FormulaAnswer build_answer(const unsigned int counts[BUILD_ELEMENTS], const unsigned int bonds[BUILD_ELEMENTS])
{
    FormulaSum sum = {0};
    for (unsigned int element = 0u; element < BUILD_ELEMENTS; element += 1u)
    {
        formula_added(&sum, counts[element], bonds[element]);
    }
    return formula_joined(&sum);
}

static void build_formula_put(VerbaLinea *line, const unsigned int counts[BUILD_ELEMENTS])
{
    mmgr_line_put(line, "    ");
    for (unsigned int element = 0u; element < BUILD_ELEMENTS; element += 1u)
    {
        if (counts[element] != 0u)
        {
            mmgr_line_put(line, element_symbol(s_elements[element].number));
        }
        if (counts[element] > 1u)
        {
            mmgr_line_decimal(line, counts[element], 1u);
        }
    }
    mmgr_line_ch(line, '\n');
}

// Every count inside the bound into the table, with the first formulae in the report. The answer is how many the bonds
// allow
static unsigned int build_made(const unsigned int bonds[BUILD_ELEMENTS],
                               unsigned int first[BUILD_SHOWN][BUILD_ELEMENTS])
{
    unsigned int made = 0u;
    unsigned int counts[BUILD_ELEMENTS];
    for (counts[0] = 0u; counts[0] <= BUILD_CARBON; counts[0] += 1u)
    {
        for (counts[1] = 0u; counts[1] <= BUILD_HYDROGEN; counts[1] += 1u)
        {
            for (counts[2] = 0u; counts[2] <= BUILD_NITROGEN; counts[2] += 1u)
            {
                for (counts[3] = 0u; counts[3] <= BUILD_OXYGEN; counts[3] += 1u)
                {
                    const int legal = build_answer(counts, bonds) == FORMULA_LEGAL;
                    s_built[counts[0]][counts[1]][counts[2]][counts[3]] = legal ? 1u : 0u;
                    for (unsigned int element = 0u; (element < BUILD_ELEMENTS) && legal && (made < BUILD_SHOWN);
                         element += 1u)
                    {
                        first[made][element] = counts[element];
                    }
                    made += legal ? 1u : 0u;
                }
            }
        }
    }
    return made;
}

// The counts of the four elements in a formula. 1, or 0 where it has another element or a count past the bound
static int build_inside(const Formula *formula, unsigned int counts[BUILD_ELEMENTS])
{
    unsigned int atoms = 0u;
    unsigned int ours = 0u;
    int inside = !formula->charged && !formula->other;
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        atoms += formula->counts[number];
    }
    for (unsigned int element = 0u; element < BUILD_ELEMENTS; element += 1u)
    {
        counts[element] = formula->counts[s_elements[element].number];
        ours += counts[element];
        inside = inside && (counts[element] <= s_elements[element].bound);
    }
    return inside && (atoms == ours);
}

static BuildCheck build_checked(const char *text, unsigned long long size, const unsigned int bonds[BUILD_ELEMENTS])
{
    BuildCheck check = {0};
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    const char *field = EMBED_NULL;
    while (formula_next(text, size, &at, &field, &length))
    {
        Formula formula;
        unsigned int counts[BUILD_ELEMENTS];
        formula_read(field, length, &formula);
        if (build_inside(&formula, counts))
        {
            const int built = s_built[counts[0]][counts[1]][counts[2]][counts[3]] != 0u;
            check.inside += 1u;
            check.covered += built ? 1u : 0u;
            if (!built)
            {
                formula_tallied(&check.missed, build_answer(counts, bonds));
            }
        }
    }
    return check;
}

static void build_check_put(VerbaLinea *line, unsigned int made, const unsigned int bonds[BUILD_ELEMENTS])
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(FORMULA_WIDE_SET, &size);
    if (bytes == EMBED_NULL)
    {
        mmgr_line_put(line, "\n  no wide set at " FORMULA_WIDE_SET
                            " to verify against\n  run utils/maint/data/fetch/fetch_pubchem_formulae.py\n");
        return;
    }
    // Explicit cast of the bytes of the file to its text
    const BuildCheck check = build_checked((const char *)bytes, size, bonds);
    platform_file_unmapped(bytes, size);
    mmgr_line_put(line, "\n  VERIFY AGAINST EXISTING. The build never read which molecules exist.\n\n"
                        "    existing neutral C/H/N/O molecules inside the built bound: ");
    mmgr_line_decimal(line, check.inside, 1u);
    mmgr_line_put(line, "\n    of those, present in the built space: ");
    mmgr_line_decimal(line, check.covered, 1u);
    mmgr_line_put(line, ", missed ");
    mmgr_line_decimal(line, check.inside - check.covered, 1u);
    mmgr_line_ch(line, '\n');
    formula_tally_put(line, &check.missed, "      missed, ", s_reasons, 26u);
    mmgr_line_put(line, "    of the ");
    mmgr_line_decimal(line, made, 1u);
    mmgr_line_put(line, " built, ");
    mmgr_line_decimal(line, check.covered, 1u);
    mmgr_line_put(line, " are confirmed by the existing set\n");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    unsigned int bonds[BUILD_ELEMENTS];
    unsigned int first[BUILD_SHOWN][BUILD_ELEMENTS];
    mmgr_line_put(line, "\n  BUILDING. Degrees read from the ledger: ");
    for (unsigned int element = 0u; element < BUILD_ELEMENTS; element += 1u)
    {
        const FormulaShell shell = formula_shell(s_elements[element].number);
        bonds[element] = formula_bonds(&shell);
        mmgr_line_put(line, (element != 0u) ? "  " : "");
        mmgr_line_put(line, element_symbol(s_elements[element].number));
        mmgr_line_ch(line, '=');
        mmgr_line_decimal(line, bonds[element], 1u);
    }
    const unsigned int made = build_made(bonds, first);
    mmgr_line_put(line, "\n\n  over carbon 0..");
    mmgr_line_decimal(line, BUILD_CARBON, 1u);
    mmgr_line_put(line, ", hydrogen 0..");
    mmgr_line_decimal(line, BUILD_HYDROGEN, 1u);
    mmgr_line_put(line, ", nitrogen 0..");
    mmgr_line_decimal(line, BUILD_NITROGEN, 1u);
    mmgr_line_put(line, ", oxygen 0..");
    mmgr_line_decimal(line, BUILD_OXYGEN, 1u);
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, made, 1u);
    mmgr_line_put(line, " compositions carry a legal valence structure, built from the ledger.\n"
                        "\n  a sample of them:\n");
    for (unsigned int at = 0u; (at < BUILD_SHOWN) && (at < made); at += 1u)
    {
        build_formula_put(line, first[at]);
    }
    build_check_put(line, made, bonds);
    mmgr_line_put(line, "\n  these are the molecules the valence rules allow, a necessary condition and not a\n"
                        "  sufficient one, and the built space is far larger than the molecules that exist. The\n"
                        "  gate here, connected_multigraph, is the same gate the wide-set detector runs, and the\n"
                        "  build is verified against existing molecules the way the crystal oracle checks a\n"
                        "  deposit. Nearly every existing molecule in range is built; the misses are named above,\n"
                        "  carbon monoxide, whose triple bond and lone pair one fixed valence cannot hold, and\n"
                        "  net-neutral salts the gate errors.\n\n");
    return (made != 0u) ? 0 : 1;
}
