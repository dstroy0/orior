// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-1-002
//
// The Bohr orbit of one electron as exact fractions. The same orbit comes back each time, with no digit rounded.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh an_orbit_as_exact_rationals [Z | symbol ...]
//
// One electron is on a nucleus of charge Z. Bohr gives it an angular momentum of n times hbar, with n a whole number.
// Its orbit then has a radius of n^2/Z in Bohr radii and an energy of -Z^2/n^2 in Rydbergs. Both are one integer over
// another. The orbits n and n + 1 are (2n + 1)/Z apart, and they never meet. A float loses that gap for a large n.
//
// No measured constant is in these numbers. The size of an orbit in meters needs the Rydberg constant, and that is a
// measurement for the oracle stage. The ratio of two lines of one series needs none, as the constant cancels.
#include "compute/instrument/exact_rational/exact_rational.h"
#include "platform/platform.h"

#include "../element_sequence.h"

#define ORBIT_SHELLS 6
#define ORBIT_LINES 4u
// the lower orbit of the Balmer series, and the upper orbit of its first line
#define ORBIT_BALMER 2
#define ORBIT_BALMER_FIRST 3
#define ORBIT_CHARGES 5u

static const char *const s_line_names[ORBIT_LINES] = {"H-alpha", "H-beta", "H-gamma", "H-delta"};

// the charges where the command line names none: hydrogen, helium, lithium, iron and uranium
static const unsigned int s_charges[ORBIT_CHARGES] = {1u, 2u, 3u, 26u, 92u};

// each fraction is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void orbit_put(VerbaLinea *line, const ExactRational *value, unsigned int columns)
{
    char cell[ELEMENT_CELL];
    VerbaLinea words = mmgr_line_over(cell, ELEMENT_CELL);
    exact_rational_put(&words, value);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

static ExactRational orbit_radius(long long principal, long long charge)
{
    return exact_rational(principal * principal, charge);
}

static ExactRational orbit_energy(long long principal, long long charge)
{
    return exact_rational(-charge * charge, principal * principal);
}

// The energy of the photon of a fall in Rydbergs: Z^2 (1/lower^2 - 1/upper^2)
static ExactRational orbit_fall(long long lower, long long upper, long long charge)
{
    const ExactRational below = orbit_energy(lower, charge);
    const ExactRational above = orbit_energy(upper, charge);
    ExactRational fall = above;
    // the width of the exact integer is far past these numbers
    (void)exact_rational_difference(&above, &below, &fall);
    return fall;
}

static void orbit_hydrogen_put(VerbaLinea *line)
{
    mmgr_line_put(line, "\n  HYDROGEN ORBITS. Radius in Bohr radii, energy in Rydbergs, angular momentum in hbar.\n\n"
                        "    n    L (hbar)   radius       energy         gap to n+1\n");
    for (int principal = 1; principal <= ORBIT_SHELLS; principal += 1)
    {
        const ExactRational radius = orbit_radius(principal, 1);
        const ExactRational next = orbit_radius((long long)principal + 1, 1);
        const ExactRational energy = orbit_energy(principal, 1);
        ExactRational gap = next;
        (void)exact_rational_difference(&next, &radius, &gap);
        mmgr_line_put(line, "    ");
        // Explicit cast of a number above 0
        element_number_put(line, (unsigned int)principal, 5u);
        element_number_put(line, (unsigned int)principal, 11u);
        orbit_put(line, &radius, 13u);
        orbit_put(line, &energy, 15u);
        exact_rational_put(line, &gap);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n    the gap is (2n+1)/Z exactly. No two orbits ever fall on one radius.\n");
}

static void orbit_ground_put(VerbaLinea *line, unsigned int number)
{
    const ExactRational radius = orbit_radius(1, number);
    const ExactRational energy = orbit_energy(1, number);
    mmgr_line_put(line, "    ");
    mmgr_line_put_columns(line, element_symbol(number), 3u);
    mmgr_line_put(line, " Z=");
    element_number_put(line, number, 3u);
    mmgr_line_put(line, " ground orbit  radius ");
    orbit_put(line, &radius, 10u);
    mmgr_line_put(line, "  energy ");
    exact_rational_put(line, &energy);
    mmgr_line_ch(line, '\n');
}

static void orbit_balmer_put(VerbaLinea *line)
{
    const ExactRational first = orbit_fall(ORBIT_BALMER, ORBIT_BALMER_FIRST, 1);
    mmgr_line_put(line, "\n  BALMER SERIES. Wavelength ratios to H-alpha, exact and constant-free (Z cancels).\n\n"
                        "    line     upper n      ratio      decimal\n");
    for (unsigned int at = 0u; at < ORBIT_LINES; at += 1u)
    {
        const unsigned int upper = ORBIT_BALMER_FIRST + at;
        const ExactRational energy = orbit_fall(ORBIT_BALMER, upper, 1);
        // The wavelength is the inverse of the energy, and the ratio of two of them turns over
        ExactRational ratio = energy;
        (void)exact_rational_quotient(&first, &energy, &ratio);
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, s_line_names[at], 9u);
        element_number_put(line, upper, 13u);
        orbit_put(line, &ratio, 11u);
        mmgr_line_fixed(line, exact_rational_value(&ratio), 5u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line,
                  "\n    these ratios carry no Rydberg and no meter; a measured ratio meets them at the oracle.\n");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int numbers[ELEMENT_COUNT];
    const unsigned int named = element_words(argc, argv, numbers, ELEMENT_COUNT);
    const unsigned int count = (named != 0u) ? named : ORBIT_CHARGES;
    mmgr_line_put(line, "\n  The Bohr orbit is an exact rational: radius n^2/Z, energy -Z^2/n^2. The quantum\n"
                        "  number is an integer. The trajectory reproduces with no rounding and no drift.\n");
    orbit_hydrogen_put(line);
    mmgr_line_put(line, "\n  ONE ELECTRON ON A HEAVIER NUCLEUS. Radius falls as 1/Z, energy deepens as Z^2.\n\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        orbit_ground_put(line, (named != 0u) ? numbers[at] : s_charges[at]);
    }
    orbit_balmer_put(line);
    mmgr_line_ch(line, '\n');
    return 0;
}
