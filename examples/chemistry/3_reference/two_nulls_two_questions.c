// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CHM-3-001
//
// Two references for a molecule, each without another property. The reference fixes the question for the octet.
//
//   Usage:  examples/chemistry/build_chemistry.sh two_nulls_two_questions
//
// The first reference keeps the bonds and the count of each element, and it draws which element is on which site. The
// octet then closes only where each element is on a site with its valence. The real molecule closes, and most of the
// drawn orders do not.
//
// The second one keeps the count of bonds on each atom, and it draws which atoms they join. Every such drawing closes,
// as the octet counts only the bonds of an atom. Some of the drawings join an atom to itself, and those
// are no molecules.
//
// The two answers together are the result. The octet says which element is where. It says nothing of which atoms have a
// bond with each other, and it thus cannot tell one isomer from another.
#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../molecule_bonds.h"

#define NULLS_MOLECULES 5u
#define NULLS_DRAWS 400u
// the most ends of bonds in a molecule here: benzene has 30
#define NULLS_ENDS 32u

static const Molecule s_molecules[NULLS_MOLECULES] = {
    {"water", 3u, 2u, {MOLECULE_O, MOLECULE_H, MOLECULE_H}, {{0u, 1u, 1u}, {0u, 2u, 1u}}},
    {"methane",
     5u,
     4u,
     {MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H},
     {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}, {0u, 4u, 1u}}},
    {"ammonia", 4u, 3u, {MOLECULE_N, MOLECULE_H, MOLECULE_H, MOLECULE_H}, {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}}},
    {"ethanol",
     9u,
     8u,
     {MOLECULE_C, MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_O, MOLECULE_H},
     {{0u, 1u, 1u}, {0u, 2u, 1u}, {0u, 3u, 1u}, {0u, 4u, 1u}, {1u, 5u, 1u}, {1u, 6u, 1u}, {1u, 7u, 1u}, {7u, 8u, 1u}}},
    {"benzene",
     12u,
     12u,
     {MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H,
      MOLECULE_H, MOLECULE_H, MOLECULE_H},
     {{0u, 1u, 2u},
      {1u, 2u, 1u},
      {2u, 3u, 2u},
      {3u, 4u, 1u},
      {4u, 5u, 2u},
      {5u, 0u, 1u},
      {0u, 6u, 1u},
      {1u, 7u, 1u},
      {2u, 8u, 1u},
      {3u, 9u, 1u},
      {4u, 10u, 1u},
      {5u, 11u, 1u}}},
};

// the parts of the second reference that close, and that join an atom to itself
typedef struct
{
    double closed;
    double own;
} NullsDrawn;

// each molecule is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// The second reference: the ends of the bonds in a drawn order, joined two at a time
static NullsDrawn nulls_joined(const Molecule *molecule)
{
    unsigned char ends[NULLS_ENDS];
    unsigned int count = 0u;
    unsigned int closed = 0u;
    unsigned int own = 0u;
    for (unsigned int atom = 0u; atom < molecule->atom_count; atom += 1u)
    {
        for (unsigned int end = 0u; end < molecule_valences[molecule->atoms[atom]]; end += 1u)
        {
            // Explicit cast of an atom below MOLECULE_ATOMS
            ends[count] = (unsigned char)atom;
            count += 1u;
        }
    }
    for (unsigned int draw = 0u; draw < NULLS_DRAWS; draw += 1u)
    {
        unsigned char drawn[NULLS_ENDS];
        unsigned int pairs[MOLECULE_ATOMS] = {0u};
        int closes = 1;
        int to_itself = 0;
        for (unsigned int end = 0u; end < count; end += 1u)
        {
            drawn[end] = ends[end];
        }
        zeta_permuted(drawn, count, MOLECULE_SEED + draw);
        for (unsigned int end = 0u; (end + 1u) < count; end += 2u)
        {
            pairs[drawn[end]] += 1u;
            pairs[drawn[end + 1u]] += 1u;
            to_itself = to_itself || (drawn[end] == drawn[end + 1u]);
        }
        for (unsigned int atom = 0u; atom < molecule->atom_count; atom += 1u)
        {
            closes = closes && (pairs[atom] == molecule_valences[molecule->atoms[atom]]);
        }
        closed += closes ? 1u : 0u;
        own += to_itself ? 1u : 0u;
    }
    return (NullsDrawn){(double)closed / (double)NULLS_DRAWS, (double)own / (double)NULLS_DRAWS};
}

static void nulls_part_put(VerbaLinea *line, double part, unsigned int columns)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_fixed(&words, part, 3u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    unsigned int departs = 0u;
    unsigned int holds = 0u;
    mmgr_line_put(line, "  Two nulls, two questions. Null one deletes the element-to-site match; null two deletes\n"
                        "  the connectivity and holds every degree at its valence.\n\n"
                        "  molecule     null 1 octet pass-rate null 2 octet pass-rate null 2 self-bonded\n");
    for (unsigned int at = 0u; at < NULLS_MOLECULES; at += 1u)
    {
        const Molecule *const molecule = &s_molecules[at];
        const double shuffled = molecule_shuffled_part(molecule, NULLS_DRAWS);
        const NullsDrawn drawn = nulls_joined(molecule);
        departs += (molecule_closes(molecule, molecule->atoms) && (shuffled < 1.0)) ? 1u : 0u;
        holds += (drawn.closed == 1.0) ? 1u : 0u;
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, molecule->name, 13u);
        nulls_part_put(line, shuffled, 23u);
        nulls_part_put(line, drawn.closed, 23u);
        nulls_part_put(line, drawn.own, 0u);
        mmgr_line_ch(line, '\n');
    }
    const int ok = (departs == NULLS_MOLECULES) && (holds == NULLS_MOLECULES);
    mmgr_line_put(line, "\n  null one: the real molecule closes and departs from the shuffle in ");
    mmgr_line_decimal(line, departs, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, NULLS_MOLECULES, 1u);
    mmgr_line_put(line, ". Which\n  element sits where carries information.\n"
                        "  null two: the octet closes on every degree-preserving rewire in ");
    mmgr_line_decimal(line, holds, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, NULLS_MOLECULES, 1u);
    mmgr_line_put(line, ". It carries\n"
                        "  none about which atoms are joined. The self-bonded column counts rewires that are not\n"
                        "  molecules and pass the octet anyway.\n");
    mmgr_line_put(line, ok ? "\n  both nulls read as predicted.\n"
                           : "\n  a null did not read as predicted; see the rows above.\n");
    return ok ? 0 : 1;
}
