// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// phase_background.h: what a period says about each place of a line of whole numbers, and the share of a noise that it
// removes.
//
// All places with one remainder by the period are a phase, and a phase agrees on a value. The mean of a phase has all
// of a noise that adds the same amount at each of its places. The rest of each value is the signal. A noise that puts
// another value at a few places leaves the most frequent value of the phase as it was.
//
// Each of them has two routes that have no step in common, and the two must agree. The most frequent value and the
// median can differ only where no value has more than half of a phase. That is the floor of this
#ifndef PHASE_BACKGROUND_H
#define PHASE_BACKGROUND_H
#include "../exact_rational/exact_rational.h"

EMBED_BEGIN_DECLS

// The mean of one phase, from its sum over its count. The period is from 1 to the count, and the phase is below it
ExactRational phase_mean(const int *values, unsigned int count, unsigned int period, unsigned int phase);

// The same mean one value at a time: each value moves the mean by its distance over the count so far (Welford, 1962).
// 1, or 0 where a number passes the width of the exact integers
int phase_mean_stepped(const int *values, unsigned int count, unsigned int period, unsigned int phase,
                       ExactRational *mean);

// each of the two for every phase, into the `period` places of `means`
void phase_means(const int *values, unsigned int count, unsigned int period, ExactRational *means);
int phase_means_stepped(const int *values, unsigned int count, unsigned int period, ExactRational *means);

// The most frequent value of each phase, and the lowest one of those with the same count
void phase_majority(const int *values, unsigned int count, unsigned int period, int *picked);

// the median of each phase, and the lower one of the two in the middle of an even count
void phase_median(const int *values, unsigned int count, unsigned int period, int *picked);

// The energy of a noise and the energy that stays after a method, one place after another. `ok` is 0 from the first
// number that passed the width
typedef struct
{
    int ok;
    long long injected;
    ExactRational left;
} PhaseRemoval;

void phase_removal_begun(PhaseRemoval *removal);

// one place: the value with the noise, the value that a method gives for it, and the true one
void phase_removal_put(PhaseRemoval *removal, int noisy, const ExactRational *cleaned, int clean);

// The share of the noise that the method removes. It is 1 where the noise is 0, and below 0 where the method adds more
// than it takes
ExactRational phase_removal_share(const PhaseRemoval *removal);

EMBED_END_DECLS
#endif
