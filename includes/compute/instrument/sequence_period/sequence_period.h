// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sequence_period.h: the period of a line of numbers, from its correlation with itself at every lag up to a bound.
//
// A line with a period P agrees with itself at 2P and 3P as well. The score of a period is thus the mean over all of
// its multiples. The mean over the other lags comes off it. A bound of L gives periods up to L/2.
//
// This gives a number for a line with no period too. A line from an irrational turn agrees with itself at the
// denominator of a good fraction of that turn. A wider bound then gives another answer, and a true period does not
// change
#ifndef SEQUENCE_PERIOD_H
#define SEQUENCE_PERIOD_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// the usual bound of the lags, and the highest one that a call takes
#define SEQUENCE_PERIOD_LAGS 16u
#define SEQUENCE_PERIOD_LAGS_MOST 256u

// The period of `count` values with its score, from the lags up to `longest`. 1, or 0 where the values do not change,
// where they are fewer than four times the bound, or where the bound is past the highest one
int sequence_period(const double *values, unsigned int count, unsigned int longest, unsigned int *period,
                    double *score);

EMBED_END_DECLS
#endif
