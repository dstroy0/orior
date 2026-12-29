// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_rows.h: four noises and the method that takes each of them off. A row is what the sweep prints of one noise
// (noise_removed_to_the_bit.c).
//
// Each method puts the places that must agree into a group, takes the value of the group, and calls the rest noise. The
// four differ only in the group. The first is one phase of a period, and the second is that phase with other values in
// it. The third is the places with the same neighbors on both sides, and the fourth is a window
#ifndef NOISE_ROWS_H
#define NOISE_ROWS_H
#include "compute/instrument/phase_background/phase_background.h"
#include "platform/platform.h"

#include "drawn_scene.h"

#define NOISE_SEED 0x50D1u
#define NOISE_PLACE platform_place_g_program_owner
#define NOISE_TEXT 192u
#define NOISE_FLOORS 2u
#define NOISE_STEPS 4u

// how much of a noise a method removes at each value of a parameter. A `steps` of 0 is no sweep
typedef struct
{
    const char *label;
    unsigned int steps;
    unsigned int parameters[NOISE_STEPS];
    ExactRational shares[NOISE_STEPS];
} NoiseFloor;

// The share that the right method removes, that of a wrong one, and the checks. `agree` is 1 where two routes give one
// answer, and `splits` is 1 where a wrong route gives another one
typedef struct
{
    const char *name;
    const char *reference;
    const char *routes[2];
    const char *wrong_reference;
    ExactRational removed;
    ExactRational wrong;
    ExactRational floor;
    int untouched;
    int agree;
    int splits;
    char null[NOISE_TEXT];
    NoiseFloor floors[NOISE_FLOORS];
} NoiseRow;

void noise_hum(NoiseRow *row);
// 0 where the pool has no room for the work of the exact period
int noise_impulse(NoiseRow *row);
void noise_motif(NoiseRow *row);
void noise_outlier(NoiseRow *row);

// a share as a percentage with two decimals
void noise_share_put(VerbaLinea *line, const ExactRational *share);

// a value of either sign to `decimals` digits
void noise_value_put(VerbaLinea *line, const ExactRational *value, unsigned int decimals);

// the median of the window of `radius` around a place, cut at the two ends of the line. Without the value at the place
// itself where `alone` is 0. An even count gives the lower one of the two in the middle
int noise_window_median(const int *values, unsigned int count, unsigned int at, unsigned int radius, int alone);

// the share of a noise that a method removes, where it gives a whole number for each place
ExactRational noise_whole_share(const int *noisy, const int *cleaned, const int *clean, unsigned int count);

// `wanted` places below `count` with no place twice, as random.Random.sample of Python draws them
void noise_places(ZetaTwister *twister, unsigned int count, unsigned int wanted, unsigned int *places);

// a drawn byte that is not the true value of its place
int noise_byte(ZetaTwister *twister, int clean);

#endif
