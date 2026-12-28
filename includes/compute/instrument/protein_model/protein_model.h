// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_model.h: a deposited model of a protein from its PDB file, in the readings that keep different parts of it.
//
// The atoms alone are a cloud of points, and the order of the chain is not in it. The steps between alpha carbons keep
// the order, but an alpha carbon stands for a whole residue and a step is no bond. The walk goes from nitrogen to alpha
// carbon to carbon as the chain grew, and each step of it is a real bond.
//
// A walk ends where the next atom is not the one that the backbone has next, or where the chain changes. No bond then
// goes over a gap of the model. An atom with a second place counts one time, at its first place.
//
// The two torsions of a residue have its fold and nothing of where the molecule is. Each of them is the angle of two
// numbers, and those come from the whole thousandths of an angstrom that the file has
#ifndef PROTEIN_MODEL_H
#define PROTEIN_MODEL_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

#define PROTEIN_AXES 3u
// the atoms of the backbone of one residue: N, CA and C
#define PROTEIN_BACKBONE 3u
// The longest bond of a backbone in angstroms. A longer step is a gap of the model
#define PROTEIN_BOND_MOST 2.2
// the shortest and the longest step between two alpha carbons that are next to each other
#define PROTEIN_STEP_LEAST 3.4
#define PROTEIN_STEP_MOST 4.4
// the room for the name of a residue with its terminator
#define PROTEIN_NAME 4u

// a position in angstroms, or a step between two
typedef struct
{
    double along[PROTEIN_AXES];
} ProteinPoint;

// `count` points from `first` on with no gap. `phase` is the place of the first bond among the three of a residue
typedef struct
{
    unsigned int first;
    unsigned int count;
    unsigned int phase;
} ProteinRun;

// Points in runs. Each array has room for every atom of the file, and one run more
typedef struct
{
    ProteinPoint *points;
    ProteinRun *runs;
    unsigned int point_count;
    unsigned int run_count;
} ProteinRuns;

// A residue with one before it and one after it. It has its name, the name of the next, and its torsions in degrees
// above -180 and up to 180. `cis` is 1 where the peptide bond into it is
typedef struct
{
    char name[PROTEIN_NAME];
    char next[PROTEIN_NAME];
    double phi;
    double psi;
    int cis;
} ProteinResidue;

// how many atoms the file has. Each reading below needs room for as many
unsigned int protein_atom_count(const char *text, unsigned long long size);

// the position of every atom in the order of the file
unsigned int protein_atoms(const char *text, unsigned long long size, ProteinPoint *points);

// the walk along the backbone in runs of at least `least` atoms
void protein_walk(const char *text, unsigned long long size, unsigned int least, ProteinRuns *walk);

// the alpha carbons in runs of at least `least`, with a new run for each chain
void protein_alphas(const char *text, unsigned long long size, unsigned int least, ProteinRuns *alphas);

// The bonds of a walk. A bond that is too long cuts its run, and a piece of a cut run has at least `least` bonds
void protein_bonds(const ProteinRuns *walk, unsigned int least, ProteinRuns *bonds);

// the steps between the alpha carbons of each run, without those that are too short or too long
void protein_steps(const ProteinRuns *alphas, ProteinRuns *steps);

double protein_length(const ProteinPoint *step);

// The residues in the order of the file, chain by chain. `residues` has room for every atom. The cells of the call are
// of the owner at `place` and go back before it ends. The answer is the count, or -1 where the pool cannot meet them
long long protein_residues(const char *text, unsigned long long size, unsigned int place, ProteinResidue *residues);

EMBED_END_DECLS
#endif
