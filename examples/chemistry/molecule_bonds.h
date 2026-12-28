// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// molecule_bonds.h: a molecule as its atoms and its bonds, and the octet of each atom.
//
// An atom closes where the shared pairs on it equal the valence of its element. Both are whole numbers, and the test
// is an equality with no tolerance. A molecule closes where all of its atoms do.
//
// That is a necessary condition. A structure that does not close is no molecule of closed shells. One that closes can
// still be another molecule than the one in question, as ethanol and dimethyl ether both close.
//
// The valences are those of general chemistry, for a neutral atom with a closed shell
#ifndef MOLECULE_BONDS_H
#define MOLECULE_BONDS_H
#include "platform/platform.h"

// the most atoms of a molecule here
#define MOLECULE_ATOMS 16u
// the seed of the first drawn order. Each later one is one higher
#define MOLECULE_SEED 0x51F7u

typedef enum
{
    MOLECULE_C,
    MOLECULE_H,
    MOLECULE_HE,
    MOLECULE_N,
    MOLECULE_O,
    MOLECULE_ELEMENTS
} MoleculeElement;

// The valence of each element, by its number above
extern const unsigned int molecule_valences[MOLECULE_ELEMENTS];

// Two atoms by their numbers, and the pairs that they share: 1 for a single bond, 2 for a double one, 3 for a triple
typedef struct
{
    unsigned char one;
    unsigned char other;
    unsigned char order;
} MoleculeBond;

typedef struct
{
    const char *name;
    unsigned int atom_count;
    unsigned int bond_count;
    unsigned char atoms[MOLECULE_ATOMS];
    MoleculeBond bonds[MOLECULE_ATOMS];
} Molecule;

// 1 where every one of `atoms` closes on the bonds of the molecule. They can be the atoms of the molecule in another
// order
int molecule_closes(const Molecule *molecule, const unsigned char atoms[MOLECULE_ATOMS]);

// The part of `draws` orders of the atoms over the same bonds that closes
double molecule_shuffled_part(const Molecule *molecule, unsigned int draws);

#endif
