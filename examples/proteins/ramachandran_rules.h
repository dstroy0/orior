// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRO-x-005
//
// ramachandran_rules.h: the published rules for the two torsions of a residue, and the score of a residue by them.
//
// The rules are the Top8000 percentile contours of the Richardson laboratory, the same grids that MolProbity and the
// wwPDB score a deposit with. They say what part of a large clean reference is at each place of the plane of phi and
// psi. Source: https://github.com/rlabduke/reference_data, CC BY 4.0.
//
// A protein needs a tolerance, as a torsion is an irrational number that the deposit never had. The tolerance here is
// the grid of two degrees, and the laboratory chose it. The cutoffs are those of MolProbity. Each program that uses
// them prints them
#ifndef RAMACHANDRAN_RULES_H
#define RAMACHANDRAN_RULES_H
#include "protein_files.h"

// the cells of the grid along each axis, and the contours, one for each class of residue
#define RULES_CELLS 180u
#define RULES_CONTOURS 6u
#define RULES_GENERAL 0u

// a class of residue with the file of its contour, and its two cutoffs as MolProbity has them and as numbers
typedef struct
{
    const char *name;
    const char *file;
    const char *favored_text;
    const char *allowed_text;
    double favored;
    double allowed;
} RulesContour;

extern const RulesContour rules_contours[RULES_CONTOURS];

// The percentile at each cell of each contour, by phi and then by psi. It is a cell of the program, which
// rules_released gives back
typedef struct
{
    double (*grids)[RULES_CELLS][RULES_CELLS];
} Rules;

typedef struct
{
    unsigned int contour;
    double value;
    int favored;
    int outlier;
} RulesScore;

// The contours from build/rama. 1, or 0 with a line for the reader
int rules_read(VerbaLinea *line, Rules *rules);
void rules_released(Rules *rules);

// the percentile of a contour at two angles in degrees
double rules_value(const Rules *rules, unsigned int contour, double phi, double psi);

// a residue by the contour of its class, from its own name, the next one, and its peptide bond
RulesScore rules_scored(const Rules *rules, const ProteinResidue *residue);

#endif
