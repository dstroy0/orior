// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-2-001
//
// The electrons of an atom at each quantum number that a reading can keep, and what each reading puts together.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh what_a_quantum_number_costs [Z | symbol ...]
//
// The partition of an atom is the set of quantum numbers that a reading keeps. With all four, each electron is a state
// of its own. Without the spin, the two electrons of an orbital fall into one cell. Without the magnetic number a
// subshell does, and then a shell. With none, the whole atom is one cell.
//
// The fullest cell of each partition is the capacity that Pauli allows: 1, 2, 2(2l + 1) and 2n^2. Nothing here puts
// those numbers in. They come out of the count, as the ideal order fills one subshell before it opens the next.
//
// Only the full partition keeps every electron of every element apart.
#include "platform/platform.h"

#include "../element_sequence.h"

#define COSTS_LEVELS 5u
#define COSTS_DETAIL 6u

typedef struct
{
    unsigned int retained;
    const char *name;
    const char *marks;
} CostsLevel;

// the finest partition first. Each keeps the first numbers of a state: principal, azimuthal, magnetic, spin
static const CostsLevel s_levels[COSTS_LEVELS] = {
    {4u, "spin-orbital", "every electron apart"},
    {3u, "orbital", "spins folded together"},
    {2u, "subshell", "one subshell"},
    {1u, "shell", "one shell"},
    {0u, "atom", "the whole atom"},
};

// one element of each block where the command line names none: H, C, Fe, Nd, U and Og
static const unsigned int s_detail[COSTS_DETAIL] = {1u, 6u, 26u, 60u, 92u, 118u};

// each atom is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static int costs_together(const ElementElectron *one, const ElementElectron *other, unsigned int retained)
{
    return ((retained < 1u) || (one->principal == other->principal)) &&
           ((retained < 2u) || (one->azimuthal == other->azimuthal)) &&
           ((retained < 3u) || (one->magnetic == other->magnetic)) &&
           ((retained < 4u) || (one->doubled_spin == other->doubled_spin));
}

// The cells that the electrons fall into, and the electrons of the fullest one
static unsigned int costs_cells(const ElementElectron *electrons, unsigned int count, unsigned int retained,
                                unsigned int *fullest)
{
    unsigned int cells = 0u;
    *fullest = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int before = 0u;
        for (unsigned int other = 0u; other < at; other += 1u)
        {
            before += costs_together(&electrons[at], &electrons[other], retained) ? 1u : 0u;
        }
        // the last electron of a cell sees all of the others
        cells += (before == 0u) ? 1u : 0u;
        *fullest = (before >= *fullest) ? (before + 1u) : *fullest;
    }
    return cells;
}

static void costs_element_put(VerbaLinea *line, unsigned int number)
{
    ElementElectron electrons[ELEMENT_COUNT];
    const unsigned int count = element_electrons(number, electrons);
    mmgr_line_put(line, "\n  ");
    mmgr_line_put_columns(line, element_symbol(number), 3u);
    mmgr_line_put(line, " Z=");
    mmgr_line_decimal(line, number, 1u);
    mmgr_line_ch(line, '\n');
    for (unsigned int at = 0u; at < COSTS_LEVELS; at += 1u)
    {
        unsigned int fullest = 0u;
        const unsigned int cells = costs_cells(electrons, count, s_levels[at].retained, &fullest);
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, s_levels[at].name, 12u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_columns(line, cells, 3u);
        mmgr_line_put(line, " cell(s), fullest holds ");
        mmgr_line_decimal_columns(line, fullest, 2u);
        mmgr_line_put(line, ", folded ");
        mmgr_line_decimal_columns(line, count - cells, 3u);
        mmgr_line_ch(line, '\n');
    }
}

static void costs_level_put(VerbaLinea *line, const CostsLevel *level)
{
    ElementElectron electrons[ELEMENT_COUNT];
    unsigned int distinct = 0u;
    unsigned int capacity = 0u;
    unsigned int whole = 0u;
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        unsigned int fullest = 0u;
        const unsigned int count = element_electrons(number, electrons);
        const unsigned int cells = costs_cells(electrons, count, level->retained, &fullest);
        distinct += cells;
        capacity = (fullest > capacity) ? fullest : capacity;
        whole += (cells == count) ? 1u : 0u;
    }
    mmgr_line_put(line, "    ");
    mmgr_line_put_columns(line, level->name, 13u);
    mmgr_line_put_columns(line, level->marks, 22u);
    mmgr_line_ch(line, ' ');
    mmgr_line_decimal_columns(line, distinct, 9u);
    mmgr_line_ch(line, ' ');
    mmgr_line_decimal_columns(line, capacity, 9u);
    mmgr_line_ch(line, ' ');
    mmgr_line_decimal_columns(line, whole, 5u);
    mmgr_line_ch(line, '/');
    mmgr_line_decimal(line, ELEMENT_COUNT, 1u);
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int numbers[ELEMENT_COUNT];
    const unsigned int named = element_words(argc, argv, numbers, ELEMENT_COUNT);
    const unsigned int count = (named != 0u) ? named : COSTS_DETAIL;
    mmgr_line_put(line, "\n  The partition of an atom is which quantum numbers the reading retains. Retain all four\n"
                        "  and every electron is apart. Drop them one at a time and the accumulation folds.\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        costs_element_put(line, (named != 0u) ? numbers[at] : s_detail[at]);
    }
    mmgr_line_put(line, "\n  THE SWEEP. Every element read at each partition.\n\n"
                        "    partition    tells apart             distinct  capacity    exact\n");
    for (unsigned int at = 0u; at < COSTS_LEVELS; at += 1u)
    {
        costs_level_put(line, &s_levels[at]);
    }
    mmgr_line_put(line, "\n  distinct is the states retained summed over the table; the accumulation is ");
    mmgr_line_decimal(line, (ELEMENT_COUNT * (ELEMENT_COUNT + 1u)) / 2u, 1u);
    mmgr_line_put(line, " electrons.\n"
                        "  capacity is the fullest one cell ever gets, and it is the Pauli number at that level:\n"
                        "  one per spin-orbital, two per orbital, 14 at the f subshell, 32 at the n=4 shell.\n"
                        "  exact is how many of the ");
    mmgr_line_decimal(line, ELEMENT_COUNT, 1u);
    mmgr_line_put(line, " elements retain every electron distinct, and only the full\n"
                        "  partition does. Every coarser one folds an accumulation of fermions into fewer states.\n\n");
    return 0;
}
