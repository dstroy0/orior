// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_periodic.h: the reader of periodic interference, row 36 of the catalog. Its term is the profile of one period p
// along the rows or along the columns. The profile is the same in each frame and in each line across the axis. The
// term renders as a depth along its axis, and the depth's strip and restore take it out and put it back.
//
// The instrument period (includes/compute/period) reads p. It counts the pairs of equal samples at each lag of each
// axis of the lattice of frames, rows and columns. A null shuffles each line along one axis and counts again. p is the
// least lag whose peak clears the strongest peak of every shuffle. With 19 shuffles, a field with no period clears the
// band at 1 chance in 20 at most, the Monte Carlo test of Hope (1968) at 5 percent
#ifndef NOISE_PERIODIC_H
#define NOISE_PERIODIC_H

#include "../../../base/error_frame/error_frame.h"
#include "noise_catalog.h"

EMBED_BEGIN_DECLS

// the place of periodic interference in the catalog
#define NOISE_PERIODIC_ROW 36u

// the shuffles of the null of period: the least count that tests at 1 chance in 20
#define NOISE_PERIODIC_DRAWS 19ULL

// The period of the field along the rows and along the columns. `periods[0]` takes the period of the rows and
// `periods[1]` that of the columns, each 0 where no peak clears the null. The call takes the cells of period at the
// field's count, then the field's lanes where the body reads them. 1, or 0 for an empty field or where a pool cannot
// meet a cell
int noise_periods_read(const NoiseField *field, unsigned long long periods[2], EngineError *error);

// The profile of one period along `axis`, the rows or the columns. At each phase, it holds the rounded mean of every
// sample at that phase along the axis, over every frame. The profile departs from 0, the form that the
// sieve prices. `profile` holds `period` values. Its sums take a temporary cell of the owner at `place`. 1, or 0 for
// an empty field, an axis of neither kind, a period of 0 or past the axis, or a pool that cannot meet the cell
int noise_profile_read(const NoiseField *field, unsigned int axis, unsigned long long period, unsigned short *profile,
                       unsigned int place);

// The profile as a depth along `axis`: in each frame, the value at each index is the profile at that index modulo the
// period. `values` holds frames times the length of the axis, as a depth of noise_term_stripped holds them
void noise_profile_depth(const NoiseField *field, unsigned int axis, unsigned long long period,
                         const unsigned short *profile, unsigned short *values);

EMBED_END_DECLS

#endif
