// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// pcg64.h: the draws of numpy.random.default_rng, from one seed to the same numbers.
//
// The recorded figures of the examples come from those draws. Thus this follows numpy exactly: SeedSequence makes the
// state from the seed, and PCG64 with the XSL-RR output makes the words. The generator is that of O'Neill (2014).
//
// A draw below a bound has two forms in numpy, each on words of 32 bits. Generator.integers and Generator.choice take
// the product of Lemire (2019). Generator.shuffle takes the low bits of a word until they are inside the bound
#ifndef PCG64_H
#define PCG64_H
#include "embed_compiler_directives.h"
#include "embed_types.h"

EMBED_BEGIN_DECLS

// The state and the increment, 128 bits each. A word of 64 bits gives two of 32, and `spare` holds the second
typedef struct
{
    embed_u64 state_high;
    embed_u64 state_low;
    embed_u64 step_high;
    embed_u64 step_low;
    embed_u32 spare;
    int spare_held;
} Pcg64;

// the generator of default_rng(seed)
void pcg64_seeded(Pcg64 *draw, embed_u32 seed);

embed_u64 pcg64_word(Pcg64 *draw);
embed_u32 pcg64_half(Pcg64 *draw);

// a whole number from 0 to `most`, each as likely, as Generator.integers draws it
embed_u32 pcg64_to(Pcg64 *draw, embed_u32 most);

// a number from 0 to below 1, as Generator.random draws it
double pcg64_unit(Pcg64 *draw);

// a number of the normal distribution with mean 0 and deviation 1, as Generator.standard_normal draws it
double pcg64_normal(Pcg64 *draw);

// How many of `count` trials succeed with a chance of `chance` each, as Generator.binomial draws it. A mean up to 30
// goes by inversion. A higher one goes by the method BTPE of Kachitvichyanukul and Schmeiser (1988)
unsigned int pcg64_binomial(Pcg64 *draw, unsigned int count, double chance);

// `count` trials over `width` places with a chance each, as Generator.multinomial draws them. The chances have a sum
// of 1
void pcg64_multinomial(Pcg64 *draw, unsigned int count, const double *chances, unsigned int width,
                       unsigned int *counts);

// the values in a drawn order, as Generator.shuffle and Generator.permutation draw it
void pcg64_shuffled(Pcg64 *draw, unsigned int *values, unsigned int count);

// `size` places of `population`, each one time at most, as Generator.choice(population, size, replace=False) gives
// them. `places` has room for the population and the size together. The answer is where the `size` places start in
// it, or EMBED_NULL where the size is above the population
unsigned int *pcg64_chosen(Pcg64 *draw, unsigned int population, unsigned int size, unsigned int *places);

EMBED_END_DECLS
#endif
