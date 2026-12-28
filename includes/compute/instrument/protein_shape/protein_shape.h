// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_shape.h: a run of a backbone as its lengths and its turns, and the way back to its points.
//
// The first three points of a run fix where it is. Each later one has three terms against the three before it. They are
// the length of its bond, the angle of the bond with the one before, and the torsion about that one. The terms do not
// change where the whole run moves or turns.
//
// The way back puts one point on the three before it, by Parsons et al. (2005), J Comput Chem, doi:10.1002/jcc.20237.
// An error in one point goes on into every later one, and the distance from the model shows it
#ifndef PROTEIN_SHAPE_H
#define PROTEIN_SHAPE_H
#include "../protein_model/protein_model.h"

EMBED_BEGIN_DECLS

// the points that fix where a run is, and the fewest that have a torsion
#define PROTEIN_SEED 3u
#define PROTEIN_SHAPE_LEAST 4u

// The terms of one point against those before it, the angle and the torsion in radians. The torsion has the sign of
// IUPAC. The terms that the first three points do not have are 0
typedef struct
{
    double length;
    double angle;
    double torsion;
} ProteinTerms;

void protein_terms(const ProteinPoint *points, unsigned int count, ProteinTerms *terms);

// The points from the terms and the first three of `points`, into `built`
void protein_built(const ProteinPoint *points, const ProteinTerms *terms, unsigned int count, ProteinPoint *built);

// `moved` onto `target` in place, by the motion with the least sum of squares. It never turns a run into its mirror
// image
void protein_superposed(ProteinPoint *moved, const ProteinPoint *target, unsigned int count);

// The center of the cell of a grid that an angle in radians falls in. The cells start at -180 degrees and are
// `degrees` wide
double protein_angle_binned(double radians, double degrees);

EMBED_END_DECLS
#endif
