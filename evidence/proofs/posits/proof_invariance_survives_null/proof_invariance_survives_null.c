// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PRF-x-012
//
// An exact invariant of a field stays after a drawn null, and a band that is no invariant does not
// (theory/workbooks/orior/exact_inspection_and_the_cloud_clock.md).
//
//   Usage:  evidence/proofs/posits/proof_invariance_survives_null/proof_invariance_survives_null.sh
//
// A partition puts the cells of a field of atoms into bands. A band is an exact invariant where all of its cells hold
// one value, and that is one bit for each band. The null is every band that a shuffle of the same values made
// invariant, over many shuffles. The bands of the object outside the null are its real invariants. No ratio and no
// threshold is in this.
//
// The null must keep two faults out. In the first, a band is invariant only by accident. A shuffle also makes it
// invariant, and the null takes it out. The core is one cell, and each order of the values makes it invariant. In the
// second, a null with too many draws takes out a real invariant. A shell of many cells with one value must thus stay
// after 128 draws.
//
// Two routes read the bands. The first one tests each cell against the first cell of its band. The second one tests the
// count of the most frequent value against the size of the band. They must agree.
#include "platform/platform.h"

#include "../../../../examples/0_experimental/exact_zeta/zeta_shuffle.h"

#define SURVIVAL_SIZE 5u
#define SURVIVAL_CELLS (SURVIVAL_SIZE * SURVIVAL_SIZE)
#define SURVIVAL_CORE 0u
#define SURVIVAL_SHELL 3u
#define SURVIVAL_DRAWS 128u
#define SURVIVAL_SEED 0x1A70u

// the one value of the shell, that of the core, and the value below the first of the others
#define SURVIVAL_SHELL_VALUE 7u
#define SURVIVAL_CORE_VALUE 3u
#define SURVIVAL_OTHER_VALUE 10u

// The cells of each band in the order of the field, with the core first
typedef struct
{
    unsigned int cells[SURVIVAL_CELLS][SURVIVAL_CELLS];
    unsigned int sizes[SURVIVAL_CELLS];
    unsigned int count;
} SurvivalBands;

// the field is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

// the square of the distance of a cell from the center
static unsigned int survival_distance(unsigned int cell)
{
    // Explicit casts of a place below SURVIVAL_SIZE
    const int middle = (int)(SURVIVAL_SIZE / 2u);
    const int down = (int)(cell / SURVIVAL_SIZE) - middle;
    const int across = (int)(cell % SURVIVAL_SIZE) - middle;
    // Explicit cast of a sum of two squares
    return (unsigned int)((down * down) + (across * across));
}

static void survival_banded(SurvivalBands *bands)
{
    const unsigned int most = survival_distance(0u);
    bands->count = 0u;
    for (unsigned int distance = 0u; distance <= most; distance += 1u)
    {
        unsigned int size = 0u;
        for (unsigned int cell = 0u; cell < SURVIVAL_CELLS; cell += 1u)
        {
            if (survival_distance(cell) == distance)
            {
                bands->cells[bands->count][size] = cell;
                size += 1u;
            }
        }
        bands->sizes[bands->count] = size;
        bands->count += (size != 0u) ? 1u : 0u;
    }
}

// One value in the whole shell, one in the core, and a different one in each other cell
static void survival_field(const SurvivalBands *bands, unsigned char values[SURVIVAL_CELLS])
{
    unsigned char other = SURVIVAL_OTHER_VALUE;
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        for (unsigned int at = 0u; at < bands->sizes[band]; at += 1u)
        {
            unsigned char value = (band == SURVIVAL_SHELL) ? SURVIVAL_SHELL_VALUE : SURVIVAL_CORE_VALUE;
            if ((band != SURVIVAL_SHELL) && (band != SURVIVAL_CORE))
            {
                other += 1u;
                value = other;
            }
            values[bands->cells[band][at]] = value;
        }
    }
}

// a bit for each band whose every cell holds the value of its first cell
static unsigned int survival_invariant(const unsigned char *values, const SurvivalBands *bands)
{
    unsigned int field = 0u;
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        int one = 1;
        for (unsigned int at = 1u; at < bands->sizes[band]; at += 1u)
        {
            one = one && (values[bands->cells[band][at]] == values[bands->cells[band][0]]);
        }
        field |= one ? (1u << band) : 0u;
    }
    return field;
}

// The other route: a bit for each band whose most frequent value is in all of its cells
static unsigned int survival_agreed(const unsigned char *values, const SurvivalBands *bands)
{
    unsigned int field = 0u;
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        unsigned int most = 0u;
        for (unsigned int at = 0u; at < bands->sizes[band]; at += 1u)
        {
            unsigned int held = 0u;
            for (unsigned int other = 0u; other < bands->sizes[band]; other += 1u)
            {
                held += (values[bands->cells[band][other]] == values[bands->cells[band][at]]) ? 1u : 0u;
            }
            most = (held > most) ? held : most;
        }
        field |= (most == bands->sizes[band]) ? (1u << band) : 0u;
    }
    return field;
}

// every band that a shuffle of the values makes invariant, over all of the draws
static unsigned int survival_null(const unsigned char *values, const SurvivalBands *bands)
{
    unsigned int reached = 0u;
    for (unsigned int draw = 0u; draw < SURVIVAL_DRAWS; draw += 1u)
    {
        unsigned char drawn[SURVIVAL_CELLS];
        for (unsigned int cell = 0u; cell < SURVIVAL_CELLS; cell += 1u)
        {
            drawn[cell] = values[cell];
        }
        zeta_permuted(drawn, SURVIVAL_CELLS, SURVIVAL_SEED + draw);
        reached |= survival_invariant(drawn, bands);
    }
    return reached;
}

static unsigned int survival_count(unsigned int field)
{
    unsigned int count = 0u;
    for (unsigned int left = field; left != 0u; left &= left - 1u)
    {
        count += 1u;
    }
    return count;
}

// the bands of a field as binary digits, from the top one that is 1
static void survival_field_put(VerbaLinea *line, const char *label, unsigned int field)
{
    unsigned int top = 0u;
    while ((field >> top) > 1u)
    {
        top += 1u;
    }
    mmgr_line_put(line, label);
    mmgr_line_put(line, "0b");
    for (unsigned int digit = top + 1u; digit > 0u; digit -= 1u)
    {
        mmgr_line_ch(line, (((field >> (digit - 1u)) & 1u) != 0u) ? '1' : '0');
    }
    mmgr_line_ch(line, '\n');
}

static void survival_answer_put(VerbaLinea *line, const char *label, int answer, const char *after)
{
    mmgr_line_put(line, label);
    mmgr_line_put(line, answer ? "True" : "False");
    mmgr_line_put(line, after);
}

static void survival_shape_put(VerbaLinea *line, const SurvivalBands *bands)
{
    mmgr_line_put(line, "  a ");
    mmgr_line_decimal(line, SURVIVAL_SIZE, 1u);
    mmgr_line_ch(line, 'x');
    mmgr_line_decimal(line, SURVIVAL_SIZE, 1u);
    mmgr_line_put(line, " atom field, ");
    mmgr_line_decimal(line, bands->count, 1u);
    mmgr_line_put(line, " radial bands, sizes [");
    for (unsigned int band = 0u; band < bands->count; band += 1u)
    {
        mmgr_line_put(line, (band != 0u) ? ", " : "");
        mmgr_line_decimal(line, bands->sizes[band], 1u);
    }
    mmgr_line_put(line, "]\n\n");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    SurvivalBands bands;
    unsigned char values[SURVIVAL_CELLS] = {0u};
    survival_banded(&bands);
    survival_field(&bands, values);
    const unsigned int held = survival_invariant(values, &bands);
    const int agreed = held == survival_agreed(values, &bands);
    const unsigned int reached = survival_null(values, &bands);
    const unsigned int stays = held & ~reached;
    const unsigned int core = 1u << SURVIVAL_CORE;
    const unsigned int shell = 1u << SURVIVAL_SHELL;
    const int only = stays == shell;

    mmgr_line_put(line, "  posit: an exact invariant band survives the drawn null; a non-invariant does not\n");
    survival_shape_put(line, &bands);
    survival_field_put(line, "  invariant bands in the object (every member one value): ", held);
    survival_answer_put(line, "  two routes read the invariant bands identically: ", agreed, "\n\n");
    mmgr_line_put(line, "  draw the null: the union over ");
    mmgr_line_decimal(line, SURVIVAL_DRAWS, 1u);
    mmgr_line_put(line, " shuffles of the same magnitudes\n");
    survival_field_put(line, "  bands any shuffle made invariant: ", reached);
    survival_field_put(line, "  bands the object holds that no shuffle reached: ", stays);
    survival_answer_put(line,
                        "\n  fault one, a false invariant surviving by accident:\n"
                        "    the size-one core is invariant in the object: ",
                        (held & core) != 0u, "\n");
    survival_answer_put(line, "    every shuffle also makes it invariant (in the union): ", (reached & core) != 0u,
                        "\n");
    survival_answer_put(line, "    so the core does not survive: ", (stays & core) == 0u, " (excluded)\n\n");
    mmgr_line_put(line, "  fault two, a real invariant erased by a null drawn too hard:\n    the uniform shell (band ");
    mmgr_line_decimal(line, SURVIVAL_SHELL, 1u);
    mmgr_line_put(line, ") survives ");
    mmgr_line_decimal(line, SURVIVAL_DRAWS, 1u);
    survival_answer_put(line, " draws: ", (stays & shell) != 0u, " (excluded)\n\n");
    survival_answer_put(line, "  the only band that survives is the real uniform shell: ", only, " (");
    mmgr_line_decimal(line, survival_count(stays), 1u);
    const int ok = agreed && only;
    mmgr_line_put(line,
                  " surviving)\n  read without a ratio or a threshold, in exact bits. any fault admitted refutes the\n"
                  "  posit: ");
    mmgr_line_put(line, ok ? "holds\n" : "refuted\n");
    return ok ? 0 : 1;
}
