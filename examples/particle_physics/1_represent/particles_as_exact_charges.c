// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-1-003
//
// The particles of the Standard Model as exact charges, and the structure that shows in those integers.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh particles_as_exact_charges
//
// The particles go in from standard_particles.h, and nothing here derives them. Each question after that is an exact
// sum or an equality. No mass is in it, as a mass needs a tolerance.
//
// The three generations have the same quantum numbers. The up, charm and top quarks are one
// signature three times, as a column of the periodic table is. The charge of a generation is 0, with each quark in its
// three colors. An atom is neutral for that reason. The free particles have a charge that three divides, and the quarks
// do not. No quark is ever alone.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../standard_particles.h"

// the spins that occur, by twice their value
#define CHARGE_SPINS 3u

typedef struct
{
    unsigned int doubled_spin;
    unsigned int count;
} ChargeSpin;

// each table is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// how many particles of a generation have the numbers of `wanted`
static unsigned int charge_alike(const Particle *wanted, unsigned int generation)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
    {
        const Particle *const one = &standard_particles[at];
        count += ((one->generation == generation) && particle_same(one, wanted)) ? 1u : 0u;
    }
    return count;
}

// 1 where each generation has the same signatures as the first
static int charge_generations_put(VerbaLinea *line)
{
    int same = 1;
    mmgr_line_put(line, "\n  THE GENERATIONS RECUR. Each generation's fermions, by exact quantum numbers.\n\n");
    for (unsigned int generation = 1u; generation <= PARTICLE_GENERATIONS; generation += 1u)
    {
        mmgr_line_put(line, "    generation ");
        mmgr_line_decimal(line, generation, 1u);
        mmgr_line_ch(line, ':');
        for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
        {
            const Particle *const one = &standard_particles[at];
            if (one->generation == generation)
            {
                mmgr_line_ch(line, ' ');
                mmgr_line_put(line, one->symbol);
                mmgr_line_ch(line, '(');
                particle_charge_put(line, one->charge_thirds);
                mmgr_line_ch(line, ')');
                same = same && (charge_alike(one, generation) == charge_alike(one, 1u));
            }
        }
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n    the three signature sets are equal: ");
    mmgr_line_put(line, same ? "True" : "False");
    mmgr_line_put(line, ". One structure, seen ");
    mmgr_line_decimal(line, PARTICLE_GENERATIONS, 1u);
    mmgr_line_put(line, " times, and the\n"
                        "    only difference between the generations is a mass this reading never looked at.\n");
    return same;
}

// 1 where the charge of each generation is 0
static int charge_sums_put(VerbaLinea *line)
{
    int zero = 1;
    mmgr_line_put(line, "\n  THE CHARGE SUM VANISHES. Each quark counted in its three colors, summed in thirds.\n\n");
    for (unsigned int generation = 1u; generation <= PARTICLE_GENERATIONS; generation += 1u)
    {
        int sum = 0;
        for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
        {
            const Particle *const one = &standard_particles[at];
            sum += (one->generation == generation) ? (one->charge_thirds * one->colors) : 0;
        }
        zero = zero && (sum == 0);
        mmgr_line_put(line, "    generation ");
        mmgr_line_decimal(line, generation, 1u);
        mmgr_line_put(line, ": sum = ");
        mmgr_line_decimal_signed(line, sum);
        mmgr_line_put(line, " thirds\n");
    }
    mmgr_line_put(line, "\n    every generation sums to zero exactly. That is the anomaly-free condition, and it\n"
                        "    is why the proton and the electron balance and an atom carries no net charge.\n");
    return zero;
}

static void charge_part_put(VerbaLinea *line, const char *label, int whole)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
    {
        count += (((standard_particles[at].charge_thirds % 3) == 0) == whole) ? 1u : 0u;
    }
    mmgr_line_put(line, "    ");
    mmgr_line_put(line, label);
    mmgr_line_put(line, " charge (");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, "):");
    for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
    {
        if (((standard_particles[at].charge_thirds % 3) == 0) == whole)
        {
            mmgr_line_ch(line, ' ');
            mmgr_line_put(line, standard_particles[at].symbol);
        }
    }
    mmgr_line_ch(line, '\n');
}

// 1 where each particle with a part of a charge is a quark
static int charge_quantized_put(VerbaLinea *line)
{
    int quarks = 1;
    mmgr_line_put(line, "\n  CHARGE DIVIDES BY THREE, OR IT DOES NOT. Integer-charge particles run free.\n\n");
    charge_part_put(line, "integer", 1);
    charge_part_put(line, "fractional", 0);
    mmgr_line_put(line, "\n    every fractional particle is a quark, and a quark is never seen alone; the free\n"
                        "    particles carry a charge that divides by three.\n");
    for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
    {
        const Particle *const one = &standard_particles[at];
        quarks = quarks && (((one->charge_thirds % 3) == 0) || (one->kind == PARTICLE_QUARK));
    }
    return quarks;
}

// the least common spin first, and the lower spin where two counts are equal
static int charge_spin_order(const void *left, const void *right)
{
    const ChargeSpin *const one = (const ChargeSpin *)left;
    const ChargeSpin *const other = (const ChargeSpin *)right;
    if (one->count != other->count)
    {
        return (one->count < other->count) ? -1 : 1;
    }
    return (one->doubled_spin < other->doubled_spin) ? -1 : ((one->doubled_spin > other->doubled_spin) ? 1 : 0);
}

static void charge_spins_put(VerbaLinea *line)
{
    ChargeSpin spins[CHARGE_SPINS];
    ChargeSpin spare[CHARGE_SPINS];
    mmgr_line_put(line, "\n  THE SPIN CENSUS. Magnitude is the total minus the count, larger meaning rarer.\n\n");
    for (unsigned int spin = 0u; spin < CHARGE_SPINS; spin += 1u)
    {
        spins[spin] = (ChargeSpin){.doubled_spin = spin};
        for (unsigned int at = 0u; at < PARTICLE_COUNT; at += 1u)
        {
            // Explicit cast: a spin is at or above 0
            spins[spin].count += ((unsigned int)standard_particles[at].doubled_spin == spin) ? 1u : 0u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = spins, .bytes = EMBED_SIZEOF(ChargeSpin), .scratch = spare,
                     .count = CHARGE_SPINS, .order = charge_spin_order);
    for (unsigned int at = 0u; at < CHARGE_SPINS; at += 1u)
    {
        const int half = (spins[at].doubled_spin % 2u) != 0u;
        char cell[4];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, half ? spins[at].doubled_spin : (spins[at].doubled_spin / 2u), 1u);
        mmgr_line_put(&words, half ? "/2" : "");
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "    spin ");
        mmgr_line_put_columns(line, cell, 3u);
        mmgr_line_put(line, " count ");
        words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, spins[at].count, 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put_columns(line, cell, 2u);
        mmgr_line_put(line, "  magnitude ");
        mmgr_line_decimal(line, PARTICLE_COUNT - spins[at].count, 1u);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n    the scalar is rarest. A sift over the particles probes the Higgs first, the one\n"
                        "    the collider found last.\n");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, PARTICLE_COUNT, 1u);
    mmgr_line_put(line, " confirmed particles, read by exact quantum numbers and no mass.\n");
    const int recur = charge_generations_put(line);
    const int neutral = charge_sums_put(line);
    const int confined = charge_quantized_put(line);
    charge_spins_put(line);
    mmgr_line_ch(line, '\n');
    return (recur && neutral && confined) ? 0 : 1;
}
