// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-4-002
//
// A field in the shape of an atom, and its valence from only what is there and what is not.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh atom_valence_by_presence
//
// The core is at the center of a field of n by n cells, and bands go out from it. A band is the cells at one squared
// distance from the core, and that distance is an exact integer. An object writes a magnitude into each cell. A 0 is
// nothing, and any other magnitude is something. The outermost band with something in it is the valence.
//
// No step divides, and none compares an energy. A band is full or it is not. The null is every band that a shuffle of
// the same magnitudes ever filled, over many shuffles. A full band outside the null is a real one.
//
// The positive control is an atom with a full core and one full outer shell. The negative control is the same count of
// cells at drawn places. Two routes read each full band, and they must agree.
#include "platform/platform.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"

#define VALENCE_SIZE 5
#define VALENCE_CELLS 25u
#define VALENCE_DRAWS 64u
#define VALENCE_SEED 0xA70Eu
// what changes the seed for the null of the atom, and for that of its control
#define VALENCE_ATOM_NULL 0x11u
#define VALENCE_CONTROL_NULL 0x22u
// the core, and the outer shell of the positive control
#define VALENCE_CORE 0u
#define VALENCE_SHELL 3u

// The cells of each band as one bit for each, the core first
typedef struct
{
    unsigned int cells[VALENCE_CELLS];
    unsigned int count;
} ValenceBands;

// each field is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static unsigned int valence_count(unsigned int field)
{
    unsigned int count = 0u;
    for (unsigned int left = field; left != 0u; left &= left - 1u)
    {
        count += 1u;
    }
    return count;
}

// the highest bit of a field, or -1 for a field of none
static int valence_highest(unsigned int field)
{
    int highest = -1;
    for (unsigned int left = field; left != 0u; left >>= 1u)
    {
        highest += 1;
    }
    return highest;
}

// The squared distance of a cell from the core. Each coordinate doubles, and the center is then exact for every size
static unsigned int valence_distance(unsigned int cell)
{
    // Explicit casts of a cell below VALENCE_CELLS and of a sum of squares
    const int down = (2 * ((int)cell / VALENCE_SIZE)) - (VALENCE_SIZE - 1);
    const int across = (2 * ((int)cell % VALENCE_SIZE)) - (VALENCE_SIZE - 1);
    return (unsigned int)((down * down) + (across * across));
}

static void valence_banded(ValenceBands *bands)
{
    const unsigned int most = 2u * (VALENCE_SIZE - 1u) * (VALENCE_SIZE - 1u);
    bands->count = 0u;
    for (unsigned int distance = 0u; distance <= most; distance += 1u)
    {
        unsigned int cells = 0u;
        for (unsigned int cell = 0u; cell < VALENCE_CELLS; cell += 1u)
        {
            cells |= (valence_distance(cell) == distance) ? (1u << cell) : 0u;
        }
        if (cells != 0u)
        {
            bands->cells[bands->count] = cells;
            bands->count += 1u;
        }
    }
}

static unsigned int valence_occupancy(const unsigned char magnitudes[VALENCE_CELLS])
{
    unsigned int cells = 0u;
    for (unsigned int cell = 0u; cell < VALENCE_CELLS; cell += 1u)
    {
        cells |= (magnitudes[cell] != 0u) ? (1u << cell) : 0u;
    }
    return cells;
}

// a bit for each band with something in it
static unsigned int valence_occupied(unsigned int cells, const ValenceBands *bands)
{
    unsigned int field = 0u;
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        field |= ((cells & bands->cells[band]) != 0u) ? (1u << band) : 0u;
    }
    return field;
}

// A bit for each full band, as no cell of it is empty
static unsigned int valence_full(unsigned int cells, const ValenceBands *bands)
{
    unsigned int field = 0u;
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        field |= ((bands->cells[band] & ~cells) == 0u) ? (1u << band) : 0u;
    }
    return field;
}

// The other route: the count of the cells with something equals the size of the band
static unsigned int valence_full_counted(unsigned int cells, const ValenceBands *bands)
{
    unsigned int field = 0u;
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        field |= (valence_count(cells & bands->cells[band]) == valence_count(bands->cells[band])) ? (1u << band) : 0u;
    }
    return field;
}

// every band that a shuffle of the magnitudes fills, over all of the shuffles
static unsigned int valence_null(const unsigned char magnitudes[VALENCE_CELLS], const ValenceBands *bands,
                                 unsigned int seed)
{
    unsigned int filled = 0u;
    for (unsigned int draw = 0u; draw < VALENCE_DRAWS; draw += 1u)
    {
        unsigned char drawn[VALENCE_CELLS];
        for (unsigned int cell = 0u; cell < VALENCE_CELLS; cell += 1u)
        {
            drawn[cell] = magnitudes[cell];
        }
        zeta_permuted(drawn, VALENCE_CELLS, seed + draw);
        filled |= valence_full(valence_occupancy(drawn), bands);
    }
    return filled;
}

// `count` cells with something, each at a drawn place and no two at one, as random.sample of CPython draws them
static void valence_scattered(unsigned int count, unsigned char magnitudes[VALENCE_CELLS])
{
    ZetaTwister twister;
    twister_seed(&twister, VALENCE_SEED);
    for (unsigned int cell = 0u; cell < VALENCE_CELLS; cell += 1u)
    {
        magnitudes[cell] = 0u;
    }
    for (unsigned int put = 0u; put < count; put += 1u)
    {
        unsigned int cell = twister_below(&twister, VALENCE_CELLS);
        while (magnitudes[cell] != 0u)
        {
            cell = twister_below(&twister, VALENCE_CELLS);
        }
        magnitudes[cell] = 1u;
    }
}

// a field in binary, with 0b before it
static void valence_field_put(VerbaLinea *line, unsigned int field)
{
    mmgr_line_put(line, "0b");
    for (int bit = (field != 0u) ? valence_highest(field) : 0; bit >= 0; bit -= 1)
    {
        mmgr_line_ch(line, (((field >> bit) & 1u) != 0u) ? '1' : '0');
    }
}

static void valence_shape_put(VerbaLinea *line, const ValenceBands *bands)
{
    mmgr_line_put(line, "  the atom read by presence: nothing falsy, something truthy, valence measured\n  a ");
    mmgr_line_decimal(line, VALENCE_SIZE, 1u);
    mmgr_line_ch(line, 'x');
    mmgr_line_decimal(line, VALENCE_SIZE, 1u);
    mmgr_line_put(line, " field, ");
    mmgr_line_decimal(line, bands->count, 1u);
    mmgr_line_put(line, " bands by squared radial magnitude, core first\n  band sizes (core to edge): [");
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        mmgr_line_put(line, (band != 0u) ? ", " : "");
        mmgr_line_decimal(line, valence_count(bands->cells[band]), 1u);
    }
    mmgr_line_put(line, "]\n\n");
}

// The control at drawn places. 1 where none of its bands is outside the null
static int valence_control_put(VerbaLinea *line, const ValenceBands *bands, unsigned int planted)
{
    unsigned char noise[VALENCE_CELLS];
    valence_scattered(planted, noise);
    const unsigned int filled = valence_null(noise, bands, VALENCE_SEED ^ VALENCE_CONTROL_NULL);
    const unsigned int survived = valence_full(valence_occupancy(noise), bands) & ~filled;
    mmgr_line_put(line, "  negative control: the same ");
    mmgr_line_decimal(line, planted, 1u);
    mmgr_line_put(line, " something scattered at random\n    full shells the object holds that no shuffle reached: ");
    mmgr_line_decimal(line, valence_count(survived), 1u);
    mmgr_line_put(line, "\n\n");
    return survived == 0u;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    ValenceBands bands;
    unsigned char magnitudes[VALENCE_CELLS];
    valence_banded(&bands);
    valence_shape_put(line, &bands);
    for (unsigned int cell = 0u; cell < VALENCE_CELLS; cell += 1u)
    {
        const unsigned int bit = 1u << cell;
        // the magnitude of a band is one more than its place
        magnitudes[cell] = ((bands.cells[VALENCE_CORE] & bit) != 0u)    ? (VALENCE_CORE + 1u)
                           : ((bands.cells[VALENCE_SHELL] & bit) != 0u) ? (VALENCE_SHELL + 1u)
                                                                        : 0u;
    }
    const unsigned int cells = valence_occupancy(magnitudes);
    const unsigned int planted = valence_count(cells);
    const unsigned int occupied = valence_occupied(cells, &bands);
    const unsigned int full = valence_full(cells, &bands);
    const int same = full == valence_full_counted(cells, &bands);
    const int valence = valence_highest(occupied);
    mmgr_line_put(line, "  planted atom: full core (band ");
    mmgr_line_decimal(line, VALENCE_CORE, 1u);
    mmgr_line_put(line, ") and one full outer shell (band ");
    mmgr_line_decimal(line, VALENCE_SHELL, 1u);
    mmgr_line_put(line, ")\n    something in ");
    mmgr_line_decimal(line, planted, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, VALENCE_CELLS, 1u);
    mmgr_line_put(line, " cells\n    occupied bands (presence per shell): ");
    valence_field_put(line, occupied);
    mmgr_line_put(line, "\n    two routes read the full bands identically: ");
    mmgr_line_put(line, same ? "True" : "False");
    mmgr_line_put(line, "\n    valence, the outermost band holding something: band ");
    mmgr_line_decimal_signed(line, valence);

    const unsigned int filled = valence_null(magnitudes, &bands, VALENCE_SEED ^ VALENCE_ATOM_NULL);
    const unsigned int survived = full & ~filled;
    const int survivor = valence_highest(survived);
    mmgr_line_put(line, "\n\n  draw the null: ");
    mmgr_line_decimal(line, VALENCE_DRAWS, 1u);
    mmgr_line_put(line, " shuffles of the same magnitudes, the full shells chance can fill\n"
                        "    full bands a shuffle ever filled: ");
    valence_field_put(line, filled);
    mmgr_line_put(line, "\n    full bands the object holds that no shuffle reached: ");
    valence_field_put(line, survived);
    mmgr_line_put(line, " (");
    mmgr_line_decimal(line, valence_count(survived), 1u);
    mmgr_line_put(line, ")\n    the surviving shell is the valence: band ");
    mmgr_line_decimal_signed(line, survivor);
    mmgr_line_put(line, "\n\n");

    const int clean = valence_control_put(line, &bands, planted);
    const int verdict = same && clean && (valence == (int)VALENCE_SHELL) && (survivor == (int)VALENCE_SHELL);
    mmgr_line_put(line, "  reading: the valence is the outermost band that holds something, measured from the\n"
                        "  presence pattern. the planted shell survives the drawn null; scattered something does\n"
                        "  not. presence and a popcount, no ratio and no band crossing. verdict: ");
    mmgr_line_put(line, verdict ? "True\n" : "False\n");
    return verdict ? 0 : 1;
}
