// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// picture_noise.h: the noises of a camera on a stack of frames, and what the mean of each pixel removes of them.
//
// A stack is its frames one after another, and a frame is its pixels row by row. A noise that a camera adds at each
// pixel comes back in every frame. Its period in the stack is thus one frame, and it is in the mean of each pixel.
//
// The draws are those of random.Random of Python
#ifndef PICTURE_NOISE_H
#define PICTURE_NOISE_H
#include "compute/instrument/phase_background/phase_background.h"
#include "compute/instrument/phase_energy/phase_energy.h"
#include "platform/platform.h"

#include "../sound/drawn_scene.h"

// the frames of the examples: their sides, how many, the swing of the scene and that of the pattern
#define PICTURE_SIDE 8u
#define PICTURE_FRAME (PICTURE_SIDE * PICTURE_SIDE)
#define PICTURE_FRAMES 48u
#define PICTURE_VALUES (PICTURE_FRAME * PICTURE_FRAMES)
#define PICTURE_SWING 20u
#define PICTURE_PATTERN 40u
#define PICTURE_SEED 0xF17Au
// the drawn orders of a null, and the first seed of them
#define PICTURE_DRAWS 8u
#define PICTURE_NULL_SEED 0x51F7u

// One value from -`amplitude` to `amplitude` for each pixel, less the mean of all of them, rounded down
void picture_pattern(unsigned int frame, unsigned int amplitude, embed_u32 seed, int *pattern);

// the scene with the pattern in every frame
void picture_stacked(const int *scene, unsigned int count, const int *pattern, unsigned int frame, int *stack);

// The stack with `hits` drawn values from `low` to `high`, each at a drawn place
void picture_impulses(int *stack, unsigned int count, unsigned int hits, int low, int high, embed_u32 seed);

// The stack with a normal draw of spread `sigma` at each value, rounded to a whole number
void picture_normal(const int *stack, unsigned int count, double sigma, embed_u32 seed, int *noisy);

// The values from 0 to 255, for the measurement of the period alone. The removal is on the true values
void picture_bytes(const int *values, unsigned int count, int *bytes);

// What the period of a stack is and what its drawn orders come to. `present` is 1 where the ratio is above all of them
typedef struct
{
    PhasePeriod live;
    PhaseBand band;
    int present;
} PictureDetection;

// the best period of `bytes` up to one frame. `room` has a place for each value
void picture_detected(const int *bytes, unsigned int count, unsigned int frame, int *room, PictureDetection *detection);

// What stays after the mean of each phase of `period` goes. `share` is the share of the noise that went with it, and
// `exact` is 1 where every value is that of `clean`. The means are a cell of the pool, and it goes back before the call
// ends. 1, or 0 where the pool cannot meet it or where a number passed the width
typedef struct
{
    ExactRational share;
    int exact;
} PictureRemoval;
int picture_removed(const int *stack, const int *clean, unsigned int count, unsigned int period,
                    PictureRemoval *removal);

// The two routes of the means of the pixels. `agree` is 1 where they are equal, and `splits` is 1 where the mean over
// one frame too many differs from both. 1, or 0 as picture_removed gives it
int picture_routes(const int *stack, unsigned int count, unsigned int frame, int *agree, int *splits);

// a value of either sign to `decimals` digits, times `scale`
void picture_value_put(VerbaLinea *line, const ExactRational *value, double scale, unsigned int decimals);

// the ratio of a period, or "nan" where it has none
void picture_ratio_put(VerbaLinea *line, int found, const ExactRational *ratio, unsigned int decimals);

#endif
