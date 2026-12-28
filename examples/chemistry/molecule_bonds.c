// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// molecule_bonds.c: the pairs on each atom, and the drawn orders of the atoms
#include "molecule_bonds.h"

#include "../0_experimental/exact_zeta/zeta_shuffle.h"

const unsigned int molecule_valences[MOLECULE_ELEMENTS] = {4u, 1u, 0u, 3u, 2u};

int molecule_closes(const Molecule *molecule, const unsigned char atoms[MOLECULE_ATOMS])
{
    unsigned int pairs[MOLECULE_ATOMS] = {0u};
    int closes = 1;
    for (unsigned int bond = 0u; bond < molecule->bond_count; bond += 1u)
    {
        pairs[molecule->bonds[bond].one] += molecule->bonds[bond].order;
        pairs[molecule->bonds[bond].other] += molecule->bonds[bond].order;
    }
    for (unsigned int atom = 0u; atom < molecule->atom_count; atom += 1u)
    {
        closes = closes && (pairs[atom] == molecule_valences[atoms[atom]]);
    }
    return closes;
}

double molecule_shuffled_part(const Molecule *molecule, unsigned int draws)
{
    unsigned int closed = 0u;
    for (unsigned int draw = 0u; draw < draws; draw += 1u)
    {
        unsigned char atoms[MOLECULE_ATOMS];
        for (unsigned int atom = 0u; atom < MOLECULE_ATOMS; atom += 1u)
        {
            atoms[atom] = molecule->atoms[atom];
        }
        zeta_permuted(atoms, molecule->atom_count, MOLECULE_SEED + draw);
        closed += molecule_closes(molecule, atoms) ? 1u : 0u;
    }
    return (double)closed / (double)draws;
}
