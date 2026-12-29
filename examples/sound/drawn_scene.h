// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// drawn_scene.h: a signal with a known true form, from a seed. The noise examples of sound and of art add a noise to it
// and take it off again.
//
// The draws are those of random.Random of Python
#ifndef DRAWN_SCENE_H
#define DRAWN_SCENE_H
#include "../0_experimental/exact_zeta/zeta_shuffle.h"

// the most cycles that a scene has
#define DRAWN_SCENE_CYCLES 256u

// `period` times `cycles` values whose sum over each phase is 0. Half of the values of a phase are draws from 1 to
// `swing`. The other half are the same with the other sign, all of them in a random order. The mean of each phase is
// thus 0, and a method that takes off the means does not change the scene
void drawn_scene(unsigned int period, unsigned int cycles, unsigned int swing, embed_u32 seed, int *values);

// the values in a drawn order, for the null of a period (phase_energy.h)
void drawn_scene_shuffled(const int *values, unsigned int count, unsigned int seed, int *shuffled);

// the values in an order that a generator goes on to draw
void drawn_scene_turned(ZetaTwister *twister, int *values, unsigned int count);

#endif
