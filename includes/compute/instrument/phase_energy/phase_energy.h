// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// phase_energy.h: the period of a line of whole numbers, from the energy in the means of its phases.
//
// The phase of a place is its remainder by a period. A pattern that comes back at that period puts the means of the
// phases far apart. The energy between them, over the energy inside them, each by its own count of free values, is the
// ratio of an analysis of variance. It is near one where a period explains nothing. A multiple of the true period has
// more phases for the same energy, and its ratio is thus lower.
//
// The best of many periods is always something, also on a line with no pattern. The null is the same numbers in drawn
// orders, and a period counts only where its ratio is above the highest one of them.
//
// Every ratio is exact. The sum of the sizes of all values must stay below PHASE_ENERGY_TOTAL, as the square of it goes
// into 64 bits (phase_energy_fits)
#ifndef PHASE_ENERGY_H
#define PHASE_ENERGY_H
#include "../exact_rational/exact_rational.h"

EMBED_BEGIN_DECLS

// the fewest values that a period comes from
#define PHASE_ENERGY_VALUES 4u
// what the sizes of the values of a line stay below together
#define PHASE_ENERGY_TOTAL (1ULL << 31u)

// The best period of a line with its ratio. `found` is 0 where no period has a ratio
typedef struct
{
    int found;
    unsigned int period;
    ExactRational ratio;
} PhasePeriod;

// The lowest and the highest ratio that the drawn orders came to, and how many of them had one
typedef struct
{
    unsigned int drawn;
    ExactRational low;
    ExactRational high;
} PhaseBand;

// the values in the order that a generator draws from a seed
typedef void (*PhaseShuffle)(const int *values, unsigned int count, unsigned int seed, int *shuffled);

// 1 where the values are below that total
int phase_energy_fits(const int *values, unsigned int count);

// The energy between the means of the phases. It is the sum of the squared distances of the means from the mean of all,
// each times the count of its phase. The period is from 1 to the count
ExactRational phase_energy_between(const int *values, unsigned int count, unsigned int period);

// The ratio at a period. 0 where the period is below 2 or not below the count, or where the phases explain all of the
// energy. A line that repeats with no noise has no ratio at its period
int phase_energy_ratio(const int *values, unsigned int count, unsigned int period, ExactRational *ratio);

// the period from 2 to `reach` with the highest ratio, and the first one of two that are equal
void phase_energy_period(const int *values, unsigned int count, unsigned int reach, PhasePeriod *best);

// The band of `draws` orders with the seeds from `seed` up. The ratio of an order is that of its own best period.
// `room` has a place for each value
void phase_energy_band(const int *values, unsigned int count, unsigned int reach, unsigned int draws, unsigned int seed,
                       PhaseShuffle shuffled, int *room, PhaseBand *band);

EMBED_END_DECLS
#endif
