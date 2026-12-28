// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_grid.h: a published cell on a grid of voxels, and the agreement of the grid with itself at a lag.
//
// The grid rounds, and crystal_points does not. A voxel is a quarter of an angstrom, and no deposit asks for that. The
// longest side is 320 voxels, as a dense grid grows with the cube of its side. A cell that does not fit has no grid.
// The examples of a partition and of a reference compare this reading with the exact one.
//
// An edge is no whole count of voxels. The tiles then land on two lags in turn, and the share of the agreement at the
// second one is the fraction between them
#ifndef CRYSTAL_GRID_H
#define CRYSTAL_GRID_H
#include "../crystal_deposit/crystal_deposit.h"

EMBED_BEGIN_DECLS

// the side of a voxel in angstroms
#define CRYSTAL_VOXEL 0.25

// A voxel with something in it: its place in the grid, and the code of the element there
typedef struct
{
    unsigned int at;
    unsigned char code;
} CrystalVoxel;

// The codes of the voxels with 0 for an empty one, the last axis fastest, and the voxels with something in the order of
// their places. Both are cells of the owner at `place`, and crystal_grid_released gives them back
typedef struct
{
    unsigned char *codes;
    unsigned int shape[EXACT_PERIOD_AXES];
    unsigned long long size;
    CrystalVoxel *taken;
    unsigned int taken_count;
    double edges[EXACT_PERIOD_AXES];
    unsigned int place;
} CrystalGrid;

// The grid of a deposit. CRYSTAL_ABSENT where it has no right angled cell or no sites, or where its cell does not fit
CrystalAnswer crystal_grid_made(const CrystalDeposit *deposit, unsigned int place, CrystalGrid *grid);
void crystal_grid_released(CrystalGrid *grid);

// Other voxels into the grid, no more of them than it had. They are in the order of their places
void crystal_grid_filled(CrystalGrid *grid, const CrystalVoxel *voxels, unsigned int count);

// The share of the voxels with something whose neighbor `lag` along an axis has the same code. A voxel whose neighbor
// is past the grid does not count
double crystal_grid_agreement(const CrystalGrid *grid, unsigned int axis, unsigned int lag);

// The lag of a period along an axis with its fraction, from the lags up to `reach`. The score of a lag is the mean over
// it and its double, less the mean over every lag that is no multiple of it. 1, or 0 where nothing agreed
#define CRYSTAL_GRID_REACH 1024u
int crystal_grid_period(const CrystalGrid *grid, unsigned int axis, unsigned int reach, unsigned int *lag,
                        double *fraction);

EMBED_END_DECLS
#endif
