// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_families.h: rows of numbers into groups by their distances, and the count of the groups that the rows have.
//
// The groups come from Lloyd's method from several drawn starts, each start far from the ones before it (k-means++).
// The call keeps the start with the least sum of squares.
//
// The count comes from the gap statistic of Tibshirani, Walther and Hastie (2001). It compares the sum of squares with
// that of drawn rows. Those come from an even draw over the box of the data, in the axes of the data itself. A count is
// the answer where one group more does not make that gap larger by more than its deviation
#ifndef PROTEIN_FAMILIES_H
#define PROTEIN_FAMILIES_H
#include "compute/instrument/pcg64/pcg64.h"
#include "platform/platform.h"

#define FAMILIES_MOST 16u

// `rows` rows of `width` numbers. The groups of the last call are in `labels`, and their sum of squares in `spread`.
// `room` is the start of the one cell of all of them. `centers` and `next` have room for FAMILIES_MOST rows, and
// `nearest` and `best` for a number and a label of each row
typedef struct
{
    const double *values;
    unsigned int rows;
    unsigned int width;
    unsigned int *labels;
    unsigned int *best;
    double *centers;
    double *next;
    double *nearest;
    double *squares;
    double spread;
    double *room;
} FamiliesData;

// The rows into `count` groups from one seed
void families_grouped(FamiliesData *data, unsigned int count, embed_u32 seed);

// The gap of one count and its deviation
typedef struct
{
    double gap;
    double deviation;
} FamiliesGap;

// The count of groups of the rows, from 1 to `most`, with the gap of each count at its number in `gaps`. The labels are
// those of that count. `draw` gives the rows of the reference. 0 where the pool at `place` cannot meet a cell
unsigned int families_counted(FamiliesData *data, unsigned int most, Pcg64 *draw, unsigned int place,
                              FamiliesGap gaps[FAMILIES_MOST + 1u]);

// The cells of a data set of `rows` rows, one cell that families_released gives back. 1, or 0 where the pool has no
// room
int families_taken(FamiliesData *data, const double *values, unsigned int rows, unsigned int width, unsigned int place);
void families_released(FamiliesData *data, unsigned int place);

#endif
