// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CHM-4-001
//
// A measure from counts reads the formula of a molecule and nothing of its structure.
//
//   Usage:  examples/chemistry/build_chemistry.sh a_histogram_cannot_see_structure
//
// The collision entropy comes from the counts of the symbols alone. A text and its own shuffle have the same value, to
// the last bit. No entropy of that kind tells an arrangement from another one of the same symbols.
//
// A molecule shows that well. Its atoms as counts are its formula, and two isomers have one formula. Ethanol and
// dimethyl ether thus have one value here. The octet reads the arrangement in the sift stage, and it closes for both of
// them too. Only a length or an angle tells one isomer from the other, and those are measurements.
#include "compute/instrument/symbol_entropy/symbol_entropy.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../molecule_bonds.h"

#define HISTOGRAM_MOLECULES 5u
#define HISTOGRAM_DRAWS 8u
#define HISTOGRAM_ETHANOL 3u
#define HISTOGRAM_ETHER 4u

static const Molecule s_molecules[HISTOGRAM_MOLECULES] = {
    {.name = "water", .atom_count = 3u, .atoms = {MOLECULE_O, MOLECULE_H, MOLECULE_H}},
    {.name = "methane", .atom_count = 5u, .atoms = {MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H}},
    {.name = "benzene",
     .atom_count = 12u,
     .atoms = {MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_C, MOLECULE_H, MOLECULE_H,
               MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H}},
    {.name = "ethanol",
     .atom_count = 9u,
     .atoms = {MOLECULE_C, MOLECULE_C, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_O,
               MOLECULE_H}},
    {.name = "dimethyl ether",
     .atom_count = 9u,
     .atoms = {MOLECULE_C, MOLECULE_C, MOLECULE_O, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H, MOLECULE_H,
               MOLECULE_H}},
};

// each molecule is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static SymbolCollision histogram_read(const unsigned char *atoms, unsigned int count)
{
    unsigned int counts[MOLECULE_ELEMENTS] = {0u};
    SymbolCollision collision = {0};
    for (unsigned int atom = 0u; atom < count; atom += 1u)
    {
        counts[atoms[atom]] += 1u;
    }
    (void)symbol_collision(counts, MOLECULE_ELEMENTS, &collision);
    return collision;
}

static double histogram_apart(double one, double other)
{
    return (one > other) ? (one - other) : (other - one);
}

static void histogram_number_put(VerbaLinea *line, double number, unsigned int columns)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_fixed(&words, number, 3u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

// The row of one molecule. The answer is the largest distance of a shuffle from it
static double histogram_row_put(VerbaLinea *line, const Molecule *molecule)
{
    const SymbolCollision real = histogram_read(molecule->atoms, molecule->atom_count);
    double most = 0.0;
    for (unsigned int draw = 0u; draw < HISTOGRAM_DRAWS; draw += 1u)
    {
        unsigned char atoms[MOLECULE_ATOMS];
        for (unsigned int atom = 0u; atom < MOLECULE_ATOMS; atom += 1u)
        {
            atoms[atom] = molecule->atoms[atom];
        }
        zeta_permuted(atoms, molecule->atom_count, MOLECULE_SEED + draw);
        const double apart = histogram_apart(histogram_read(atoms, molecule->atom_count).bits, real.bits);
        most = (apart > most) ? apart : most;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, molecule->name, 17u);
    histogram_number_put(line, real.bits, 9u);
    histogram_number_put(line, real.cut, 15u);
    mmgr_line_exponent(line, most, 3u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
    return most;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    double worst = 0.0;
    mmgr_line_put(line, "  Collision entropy reads the atom counts alone. It is permutation invariant: a\n"
                        "  molecule and any rearrangement of its atoms carry the same value, exactly.\n\n"
                        "  molecule         H2 bits  eff. alphabet  real minus shuffle, worst of 8\n");
    for (unsigned int at = 0u; at < HISTOGRAM_MOLECULES; at += 1u)
    {
        const double apart = histogram_row_put(line, &s_molecules[at]);
        worst = (apart > worst) ? apart : worst;
    }
    const double ethanol =
        histogram_read(s_molecules[HISTOGRAM_ETHANOL].atoms, s_molecules[HISTOGRAM_ETHANOL].atom_count).bits;
    const double ether =
        histogram_read(s_molecules[HISTOGRAM_ETHER].atoms, s_molecules[HISTOGRAM_ETHER].atom_count).bits;
    const int ok = (worst == 0.0) && (ethanol == ether);
    mmgr_line_put(line, "\n  the departure from a shuffle is zero to machine precision on every molecule, worst ");
    mmgr_line_exponent(line, worst, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ".\n  the two isomers read identically: ethanol ");
    mmgr_line_fixed(line, ethanol, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", dimethyl ether ");
    mmgr_line_fixed(line, ether, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", difference ");
    mmgr_line_exponent(line, histogram_apart(ethanol, ether), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ".\n  So the histogram reads the formula. Arrangement is the sift's to read, and\n"
                        "  which isomer a formula becomes is a geometry question the bond-length oracle answers.\n");
    mmgr_line_put(line, ok ? "\n  the measure is blind to arrangement, as predicted.\n"
                           : "\n  a departure was not zero; the invariance did not hold.\n");
    return ok ? 0 : 1;
}
