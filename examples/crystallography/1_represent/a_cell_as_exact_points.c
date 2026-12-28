// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-1-001
//
// A published cell as points, with every digit that the deposit has.
//
//   Usage:  examples/crystallography/build_crystallography.sh a_cell_as_exact_points [entry.cif ...]
//
// Each entry comes in two ways. The exact reading has the text of the deposit as whole numbers, and a coordinate is
// thus the published one. The reading on a grid divides by a quarter of an angstrom and drops the rest. The report has
// the distance between the two for each site.
//
// A crystal is where that distance shows, as its answer is a published number. The same step on other data has nothing
// to compare it with.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/exact_rational/exact_rational.h"

#include "../cod_cache.h"

// the sites to list, and the entries to read where the command line names none
#define CELL_SITES 12u
#define CELL_ENTRIES 3u
// the places of a column, the voxel in hundredths, and the places of the scale that the report counts bits at
#define CELL_PLACES 8u
#define CELL_VOXEL 25LL
#define CELL_VOXEL_PLACES 2u
#define CELL_BITS_PLACES 1024u

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

// The bits of the largest coordinate as a whole number of 10^-1024 angstroms
static unsigned int cell_bits(const CrystalPoints *cell)
{
    long long widest = 0LL;
    OriorExactInteger value;
    for (unsigned int at = 0u; at < cell->count; at += 1u)
    {
        for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
        {
            const long long along = cell->points[at].along[axis];
            const long long size = (along < 0LL) ? -along : along;
            widest = (size > widest) ? size : widest;
        }
    }
    orior_exact_from_i64(widest, &value);
    (void)orior_exact_scale_by_ten(&value, CELL_BITS_PLACES - cell->scale);
    return exact_integer_bits(&value);
}

// The coordinate of a site along a on the grid, at the scale of the points. The fraction and the edge are doubles here,
// as they are where the grid comes from. 1, or 0 past the width
static int cell_gridded(const CrystalRow *row, const ExactDecimal *edge, unsigned int scale, long long *units)
{
    ExactDecimal fraction;
    (void)exact_decimal_read(row->along[0].text, row->along[0].length, &fraction);
    // Explicit cast: the fraction of a voxel goes, and that is the loss of the grid
    const long long voxels = (long long)((exact_decimal_value(&fraction) * exact_decimal_value(edge)) / 0.25);
    const ExactDecimal gridded = {.units = voxels * CELL_VOXEL, .places = CELL_VOXEL_PLACES};
    return exact_decimal_at(&gridded, scale, units);
}

static void cell_head_put(VerbaLinea *line, const char *name, const CrystalDeposit *deposit, const CrystalPoints *cell)
{
    mmgr_line_put(line, "\n  ");
    mmgr_line_put(line, name);
    mmgr_line_put(line, "\n    ");
    mmgr_line_decimal(line, cell->count, 1u);
    mmgr_line_put(line, " site(s) in one cell, ");
    mmgr_line_decimal(line, deposit->element_count, 1u);
    mmgr_line_put(line, " element(s):");
    for (unsigned int element = 0u; element < deposit->element_count; element += 1u)
    {
        mmgr_line_ch(line, ' ');
        mmgr_line_put(line, deposit->elements[element]);
    }
    mmgr_line_put(line, "\n    published edges  ");
    for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
    {
        cod_angstroms_put(line, cell->edges[axis], cell->scale, CELL_PLACES, 0u);
        mmgr_line_put(line, (axis < (COD_AXES - 1u)) ? "  " : " angstroms\n");
    }
    mmgr_line_put(line, "    widest coordinate is ");
    mmgr_line_decimal(line, cell_bits(cell), 1u);
    mmgr_line_put(line, " bits, and the whole cell is ");
    mmgr_line_decimal(line, (unsigned long long)COD_AXES * cell->count, 1u);
    mmgr_line_put(line, " integers\n\n         exact            on a 0.25 grid   difference  \n");
}

// The report of one entry at the scale of its points, or of the voxel where that has more places. 1 where it reads
static int cell_entry_put(VerbaLinea *line, const char *path, const char *name)
{
    CrystalDeposit deposit;
    CrystalPoints cell = {.tiles = 1u};
    ExactDecimal parameters[CRYSTAL_PARAMETERS];
    CrystalAnswer answer = crystal_deposit_read(path, COD_PLACE, &deposit);
    if ((answer == CRYSTAL_READ) && (deposit.row_count != 0u))
    {
        // the points go back at the end of this call: the temporary tier
        cell.points = (ExactPoint *)platform_cell_taken(
            (unsigned long long)deposit.row_count * EMBED_SIZEOF(ExactPoint), COD_PLACE, PLATFORM_TIER_TEMPORARY);
        answer = (cell.points != EMBED_NULL) ? crystal_points(&deposit, &cell) : CRYSTAL_NO_ROOM;
    }
    const int reads = (answer == CRYSTAL_READ) && (cell.count != 0u);
    if (!reads)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, name);
        mmgr_line_put(line, (answer == CRYSTAL_WIDE) ? ": a number of the deposit passes 63 bits\n"
                                                     : ": no right angled cell to read\n");
    }
    else
    {
        long long worst = 0LL;
        const unsigned int scale = (cell.scale > CELL_VOXEL_PLACES) ? cell.scale : CELL_VOXEL_PLACES;
        cell_head_put(line, name, &deposit, &cell);
        (void)crystal_cell(&deposit, parameters);
        for (unsigned int at = 0u; at < cell.count; at += 1u)
        {
            const ExactDecimal place = {.units = cell.points[at].along[0], .places = cell.scale};
            long long exact = 0LL;
            long long gridded = 0LL;
            (void)exact_decimal_at(&place, scale, &exact);
            (void)cell_gridded(&deposit.rows[at], &parameters[0], scale, &gridded);
            const long long gap = (exact > gridded) ? (exact - gridded) : (gridded - exact);
            worst = (gap > worst) ? gap : worst;
            if (at < CELL_SITES)
            {
                mmgr_line_put(line, "    ");
                mmgr_line_put_columns(line, deposit.elements[cell.points[at].value], 5u);
                cod_angstroms_put(line, exact, scale, CELL_PLACES, 17u);
                cod_angstroms_put(line, gridded, scale, CELL_PLACES, 17u);
                cod_angstroms_put(line, gap, scale, CELL_PLACES, 12u);
                mmgr_line_ch(line, '\n');
            }
        }
        if (cell.count > CELL_SITES)
        {
            mmgr_line_put(line, "    and ");
            mmgr_line_decimal(line, cell.count - CELL_SITES, 1u);
            mmgr_line_put(line, " more\n");
        }
        mmgr_line_put(line, "\n    worst the grid moved a site along a: ");
        cod_angstroms_put(line, worst, scale, CELL_PLACES, 0u);
        mmgr_line_put(line, " angstroms\n");
    }
    platform_cell_released(cell.points, COD_PLACE);
    crystal_deposit_released(&deposit);
    return reads;
}

// the name of a file with no folder before it
static const char *cell_base(const char *path)
{
    const char *const slash =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    return (slash != EMBED_NULL) ? (slash + 1) : path;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    CodCache cache = {0};
    unsigned int read = 0u;
    if ((argc < 2) && !cod_listed(line, &cache))
    {
        return 1;
    }
    mmgr_line_put(line, "\n  One cell read twice. The exact reading retains the deposited digits. The grid\n"
                        "  reading retains 0.25 angstroms, which nobody who measured the crystal chose.\n");
    for (int at = 1; at < argc; at += 1)
    {
        read += cell_entry_put(line, argv[at], cell_base(argv[at])) ? 1u : 0u;
    }
    for (unsigned int at = 0u; (at < cache.count) && (at < CELL_ENTRIES); at += 1u)
    {
        char path[COD_PATH];
        VerbaLinea words = mmgr_line_over(path, COD_PATH);
        mmgr_line_put(&words, COD_FOLDER "/");
        mmgr_line_put(&words, cache.names[at].name);
        mmgr_line_put(&words, ".cif");
        (void)mmgr_line_finish(&words);
        read += cell_entry_put(line, path, cell_base(path)) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, read, 1u);
    mmgr_line_put(line, " entry(s) read\n\n");
    cod_released(&cache);
    return (read != 0u) ? 0 : 1;
}
