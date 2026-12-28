// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// standard_particles.h: the confirmed particles of the Standard Model as exact integers, with no mass.
//
// Electric charge comes in thirds of the charge of the electron. In thirds, an up quark has 2, a down quark -1 and an
// electron -3. The baryon number is in thirds too, and a quark has 1. The spin is twice its value. Every quantum number
// is thus an integer, and two of them are equal or they are not.
//
// A mass would need a tolerance, and these examples have none. An antiparticle has the numbers of its particle with the
// opposite sign, and it has no row here.
//
// Source: the Review of Particle Physics of the Particle Data Group, for the particles. The numbers are the exact ones
// that the Standard Model gives, and no measurement is in them
#ifndef STANDARD_PARTICLES_H
#define STANDARD_PARTICLES_H
#include "platform/platform.h"

#define PARTICLE_COUNT 18u
#define PARTICLE_GENERATIONS 3u

typedef enum
{
    PARTICLE_QUARK,
    PARTICLE_LEPTON,
    PARTICLE_GAUGE,
    PARTICLE_SCALAR
} ParticleKind;

// The generation is 0 for a boson, which has none. The colors are the states of color charge, 3 for a quark and 8 for
// the gluon
typedef struct
{
    const char *symbol;
    ParticleKind kind;
    int charge_thirds;
    int doubled_spin;
    unsigned int generation;
    int colors;
    int baryon_thirds;
    int lepton_number;
} Particle;

extern const Particle standard_particles[PARTICLE_COUNT];

// the particle of a symbol, or EMBED_NULL where none has it
const Particle *particle_of(const char *symbol);

// 1 where two particles have the same numbers and kind, with the generation left out
int particle_same(const Particle *one, const Particle *other);

// the charge in whole units with its sign, "+1" or "-1/3"
void particle_charge_put(VerbaLinea *line, int charge_thirds);

#endif
