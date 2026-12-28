// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// dimension_count.h: how many dimensions a set has, from one line through it.
//
// A curve that takes one bit of each axis in turn gives bit k to axis k modulo n. A step of 2 to the k along the line
// then crosses a bit of that one axis. The roughness at that step belongs to it. There are n magnitudes, and they are
// only at the powers of two. The count that groups the steps into the most even groups is the answer
#ifndef DIMENSION_COUNT_H
#define DIMENSION_COUNT_H
#include "../pcg64/pcg64.h"

EMBED_BEGIN_DECLS

// the steps, 1 to 2 to the 15, and the fewest that a count comes from
#define DIMENSION_COUNT_STEPS 16u
#define DIMENSION_COUNT_STEPS_LEAST 8u
// the counts to try, from 2 to 6
#define DIMENSION_COUNT_FIRST 2u
#define DIMENSION_COUNT_CANDIDATES 5u

// the mean absolute difference at each power of two that the line is longer than, and the count of them
unsigned int dimension_count_roughness(const double *line, unsigned int count, double marks[DIMENSION_COUNT_STEPS]);

// a count, and its score in deviations above drawn orders of the same marks
typedef struct
{
    double score;
    unsigned int count;
} DimensionCountScore;

// The counts by their scores, the best one first, and how many have a score. The straight part of the marks comes off
// first. It is 0 where there are too few marks
unsigned int dimension_count_scored(const double *marks, unsigned int mark_count, Pcg64 *draw,
                                    DimensionCountScore scores[DIMENSION_COUNT_CANDIDATES]);

EMBED_END_DECLS
#endif
