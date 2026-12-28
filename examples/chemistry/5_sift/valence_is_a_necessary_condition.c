// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CHM-5-001
//
// Valence is a necessary condition of a molecule, and a shuffle of the same atoms loses it.
//
//   Usage:  examples/chemistry/build_chemistry.sh valence_is_a_necessary_condition
//
// The octet of an atom is a condition on each atom of an arrangement (molecule_bonds.h), and a real molecule meets all
// of them at once. An arrangement that does not meet them is no molecule of closed shells. One that does can still be
// another molecule.
//
// Two routes read it, and they can disagree. The octet of each atom is the strong one. The weak one asks only if the
// valences have a sum of two times the bonds. It passes an arrangement of the atoms of hydrogen peroxide that the
// octet does not, and the report has that case.
//
// The null keeps the bonds and the count of each element, and it draws which element is on which site. Most of those
// orders do not close.
#include "../molecule_bonds.h"

#define VALENCE_MOLECULES 8u
#define VALENCE_WRONG 2u
#define VALENCE_DRAWS 400u

static const Molecule s_molecules[VALENCE_MOLECULES] = {
    {"water", 3u, 2u, {MOLECULE_O, MOLECULE_H, MOLECULE_H}, {{0u, 1u, 1u}, {0u, 2u, 1u}}},
    {"methane",
     5u,
     4u,
     {MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H},
     {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}, {0u, 4u, 1u}}},
    {"ammonia", 4u, 3u, {MOLECULE_N, MOLECULE_H, MOLECULE_H, MOLECULE_H}, {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}}},
    {"carbon dioxide", 3u, 2u, {MOLECULE_C, MOLECULE_O, MOLECULE_O}, {{0u, 1u, 2u}, {0u, 2u, 2u}}},
    {"ethane",
     8u,
     7u,
     {MOLECULE_C, MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H},
     {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}, {0u, 4u, 1u}, {1u, 5u, 1u}, {1u, 6u, 1u}, {1u, 7u, 1u}}},
    {"ethene",
     6u,
     5u,
     {MOLECULE_C, MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H},
     {{0u, 1u, 2u}, {0u, 2u, 1u}, {0u, 3u, 1u}, {1u, 4u, 1u}, {1u, 5u, 1u}}},
    {"ethyne", 4u, 3u, {MOLECULE_C, MOLECULE_C, MOLECULE_H, MOLECULE_H}, {{0u, 1u, 3u}, {0u, 2u, 1u}, {1u, 3u, 1u}}},
    {"hydrogen peroxide",
     4u,
     3u,
     {MOLECULE_O, MOLECULE_O, MOLECULE_H, MOLECULE_H},
     {{0u, 1u, 1u}, {0u, 2u, 1u}, {1u, 3u, 1u}}},
};

// Two arrangements that must not close: a carbon has no five bonds, and helium has none at all
static const Molecule s_wrong[VALENCE_WRONG] = {
    {"carbon with five hydrogens",
     6u,
     5u,
     {MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H},
     {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}, {0u, 4u, 1u}, {0u, 5u, 1u}}},
    {"bonded helium", 2u, 1u, {MOLECULE_HE, MOLECULE_HE}, {{0u, 1u, 1u}}},
};

// The atoms and the count of bonds of peroxide, with both hydrogens on one oxygen
static const Molecule s_peroxide = {"mis-wired peroxide",
                                    4u,
                                    3u,
                                    {MOLECULE_O, MOLECULE_O, MOLECULE_H, MOLECULE_H},
                                    {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}}};

// each molecule is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// 1 where the valences of the atoms have a sum of two times the shared pairs
static int valence_sums(const Molecule *molecule)
{
    unsigned int valences = 0u;
    unsigned int pairs = 0u;
    for (unsigned int atom = 0u; atom < molecule->atom_count; atom += 1u)
    {
        valences += molecule_valences[molecule->atoms[atom]];
    }
    for (unsigned int bond = 0u; bond < molecule->bond_count; bond += 1u)
    {
        pairs += molecule->bonds[bond].order;
    }
    return valences == (2u * pairs);
}

// The rows of the real molecules. The answer is how many of them close, with the lowest and the highest part of the
// shuffles that do
static unsigned int valence_molecules_put(VerbaLinea *line, double *lowest, double *highest)
{
    unsigned int closed = 0u;
    *lowest = 1.0;
    *highest = 0.0;
    for (unsigned int at = 0u; at < VALENCE_MOLECULES; at += 1u)
    {
        const Molecule *const molecule = &s_molecules[at];
        const int closes = molecule_closes(molecule, molecule->atoms);
        const double part = molecule_shuffled_part(molecule, VALENCE_DRAWS);
        char cell[16];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, molecule->atom_count, 1u);
        (void)mmgr_line_finish(&words);
        closed += closes ? 1u : 0u;
        *lowest = (part < *lowest) ? part : *lowest;
        *highest = (part > *highest) ? part : *highest;
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, molecule->name, 21u);
        mmgr_line_put_columns(line, cell, 8u);
        mmgr_line_put_columns(line, closes ? "closes" : "open", 10u);
        mmgr_line_put_columns(line, valence_sums(molecule) ? "holds" : "breaks", 10u);
        mmgr_line_fixed(line, part, 3u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    return closed;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    double lowest = 0.0;
    double highest = 0.0;
    unsigned int refused = 0u;
    mmgr_line_put(line, "  The octet is a necessary condition on every atom at once. A real molecule meets it,\n"
                        "  a shuffle of the same atoms across the same bonds usually does not.\n\n"
                        "  molecule             atoms   octet     handshake null pass-rate over 400 shuffles\n");
    const unsigned int closed = valence_molecules_put(line, &lowest, &highest);
    mmgr_line_put(line, "\n  positive control: ");
    mmgr_line_decimal(line, closed, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, VALENCE_MOLECULES, 1u);
    mmgr_line_put(line, " real molecules close every atom, and each sits above its\n  own null band of ");
    mmgr_line_fixed(line, lowest, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " to ");
    mmgr_line_fixed(line, highest, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ". The real assignment is the departure from the shuffle.\n\n"
                        "  negative control: arrangements the octet must error, or the pass above proves only\n"
                        "  that the check is wired to say yes.\n");
    for (unsigned int at = 0u; at < VALENCE_WRONG; at += 1u)
    {
        const int closes = molecule_closes(&s_wrong[at], s_wrong[at].atoms);
        refused += closes ? 0u : 1u;
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, s_wrong[at].name, 28u);
        mmgr_line_put(line, closes ? " octet closes\n" : " octet errored\n");
    }
    const int strong = molecule_closes(&s_peroxide, s_peroxide.atoms);
    const int weak = valence_sums(&s_peroxide);
    const int ok = (closed == VALENCE_MOLECULES) && (refused == VALENCE_WRONG) && (strong != weak);
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, refused, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, VALENCE_WRONG, 1u);
    mmgr_line_put(line, " errored.\n\n  two routes, displayed able to disagree:\n    ");
    mmgr_line_put_columns(line, s_peroxide.name, 28u);
    mmgr_line_put(line, strong ? " octet closes" : " octet errored");
    mmgr_line_put(line, weak ? ", handshake holds\n" : ", handshake breaks\n");
    mmgr_line_put(line, (strong != weak) ? "  the routes disagree here. Neither is the other twice.\n"
                                         : "  the routes agree here. Neither is the other twice.\n");
    mmgr_line_put(line, ok ? "\n  every control passed.\n" : "\n  a control did not hold; read the rows above.\n");
    return ok ? 0 : 1;
}
