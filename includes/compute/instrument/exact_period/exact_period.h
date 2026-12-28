// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_period.h: the period of a set of exact points along one axis, from every difference between two of its planes.
//
// A plane is all of the points at one coordinate of the axis. Two planes are the same where they have the same values
// at the same places of the other axes. The value must be in it: the two parts of a rocksalt cell interleave, and their
// places alone repeat at half of the edge.
//
// Every difference between two planes is a candidate. A period that agrees with anything is one of them, and the set
// is thus complete. No lag is swept and no lag has a limit. The agreement at a lag is the count of the pairs of equal
// planes that are that far apart.
//
// Points with period P agree with themselves at 2P too, and the tallest lag alone can be a multiple of the period. The
// score of a candidate is thus the mean over it and its double. A candidate whose double is no difference has no score
#ifndef EXACT_PERIOD_H
#define EXACT_PERIOD_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

#define EXACT_PERIOD_AXES 3u
// the fewest planes that a period comes from
#define EXACT_PERIOD_PLANES 3u

// A place at one scale, and the number of what is there
typedef struct
{
    long long along[EXACT_PERIOD_AXES];
    unsigned int value;
} ExactPoint;

// `found` is 0 where the points have fewer than EXACT_PERIOD_PLANES planes, or no candidate with a score. `best` is the
// highest agreement of any lag, and `next` the highest of a lag that is no multiple of the period
typedef struct
{
    int found;
    long long period;
    unsigned int agrees;
    unsigned int planes;
    unsigned int candidates;
    unsigned int best;
    unsigned int next;
} ExactPeriod;

// The period of `count` points along `axis`. The cells of the call are of the owner at `place`, and all of them go back
// before the call ends. 1, or 0 where the pool cannot meet them
int exact_period(const ExactPoint *points, unsigned int count, unsigned int axis, unsigned int place,
                 ExactPeriod *period);

EMBED_END_DECLS
#endif
