// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-2-001
//
// Two partitions of one cell, and what each of them decides before any measurement.
//
//   Usage:  examples/crystallography/build_crystallography.sh what_a_grid_costs [how many entries]
//
// A partition is the scale that a reading has its points at. The grid sets a voxel of a quarter of an angstrom and at
// most 320 of them along a side. The first bound is the smallest difference that the reading can hold. The second one
// refuses a large cell, as a dense grid grows with the cube of its side.
//
// The exact partition has neither. Its points are whole numbers at the scale of the deposit, and only the taken places
// are there.
//
// The scale of the exact reading goes over a sweep too. A scale with more places multiplies every coordinate by one
// power of ten, and no equality and no order changes. The only question for a scale is thus if it holds the digits of
// the deposit. One product adds the places of a fraction to those of an edge, and that sum is about eleven.
#include "compute/instrument/crystal_grid/crystal_grid.h"

#include "../cod_cache.h"

#define COSTS_ENTRIES 60u
#define COSTS_SCALES 7u
// the lags past two periods that a sweep of the grid reads
#define COSTS_PAST 6u
#define COSTS_REACH_LEAST 4u

// The first scale is below what a deposit has, and it must refuse the entry and not round it
static const unsigned int s_scales[COSTS_SCALES] = {4u, 8u, 16u, 64u, 256u, 1024u, 4096u};

typedef struct
{
    unsigned int axes;
    unsigned int inside;
    unsigned int landed;
    unsigned int refused;
    double total;
    double worst;
} CostsGrid;

typedef struct
{
    unsigned int axes;
    unsigned int wrong;
    unsigned int refused;
} CostsScale;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

static void costs_grid_read(VerbaLinea *line, const char *name, const CrystalDeposit *deposit, CostsGrid *costs)
{
    CrystalGrid grid;
    if (deposit->row_count < 2u)
    {
        return;
    }
    const CrystalAnswer answer = crystal_grid_made(deposit, COD_PLACE, &grid);
    if (answer != CRYSTAL_READ)
    {
        if (answer == CRYSTAL_NO_ROOM)
        {
            mmgr_line_put(line, "  ");
            mmgr_line_put(line, name);
            mmgr_line_put(line, ": the grid has no room in the pool\n");
        }
        costs->refused += 1u;
        return;
    }
    unsigned int found = 0u;
    for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
    {
        // Explicit cast of a count of voxels
        const unsigned int past = (unsigned int)((grid.edges[axis] / CRYSTAL_VOXEL) * 2.0) + COSTS_PAST;
        const unsigned int reach = (past < (grid.shape[axis] - 1u)) ? past : (grid.shape[axis] - 1u);
        unsigned int lag = 0u;
        double fraction = 0.0;
        if ((reach >= COSTS_REACH_LEAST) && crystal_grid_period(&grid, axis, reach, &lag, &fraction))
        {
            const double recovered = ((double)lag + fraction) * CRYSTAL_VOXEL;
            const double apart = recovered - grid.edges[axis];
            const double error = (apart < 0.0) ? -apart : apart;
            found += 1u;
            costs->total += error;
            costs->worst = (error > costs->worst) ? error : costs->worst;
            costs->inside += (error <= CRYSTAL_VOXEL) ? 1u : 0u;
            costs->landed += (error == 0.0) ? 1u : 0u;
        }
    }
    costs->axes += found;
    costs->refused += (found == 0u) ? 1u : 0u;
    crystal_grid_released(&grid);
}

// One entry read exactly, and its axes counted at each scale that holds its digits. 1, or 0 where the pool has no room
static int costs_scales_read(VerbaLinea *line, const char *name, const CrystalDeposit *deposit,
                             CostsScale scales[COSTS_SCALES])
{
    CrystalPoints tiled;
    const CrystalAnswer answer = cod_points(line, name, deposit, &tiled);
    unsigned int axes = 0u;
    unsigned int wrong = 0u;
    int ok = 1;
    for (unsigned int axis = 0u; (axis < COD_AXES) && (answer == CRYSTAL_READ) && ok; axis += 1u)
    {
        ExactPeriod period;
        ok = exact_period(tiled.points, tiled.count, axis, COD_PLACE, &period);
        axes += period.found ? 1u : 0u;
        wrong += (period.found && (period.period != tiled.edges[axis])) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < COSTS_SCALES; at += 1u)
    {
        const int holds = tiled.scale <= s_scales[at];
        scales[at].refused += holds ? 0u : 1u;
        scales[at].axes += holds ? axes : 0u;
        scales[at].wrong += holds ? wrong : 0u;
    }
    platform_cell_released(tiled.points, COD_PLACE);
    return ok;
}

static void costs_grid_put(VerbaLinea *line, const CostsGrid *costs)
{
    mmgr_line_put(line, "\n  THE VOXEL. What the reading can tell apart, set at 0.25 angstroms here.\n\n");
    if (costs->axes != 0u)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_decimal(line, costs->axes, 1u);
        mmgr_line_put(line, " axes, ");
        mmgr_line_decimal(line, costs->inside, 1u);
        mmgr_line_put(line, " inside one voxel, mean absolute error ");
        mmgr_line_fixed(line, costs->total / (double)costs->axes, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, ", worst ");
        mmgr_line_fixed(line, costs->worst, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "\n    ");
        mmgr_line_decimal(line, costs->landed, 1u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal(line, costs->axes, 1u);
        mmgr_line_put(line, " land on the published edge exactly\n");
    }
    mmgr_line_put(line, "    ");
    mmgr_line_decimal(line, costs->refused, 1u);
    mmgr_line_put(line, " entries the 320 voxel cap errored outright\n");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const unsigned int limit = cod_limit(argc, argv, COSTS_ENTRIES);
    CodCache cache;
    CostsGrid costs = {0};
    CostsScale scales[COSTS_SCALES] = {{0}};
    unsigned int held = 0u;
    int ok = 1;
    if (!cod_listed(line, &cache))
    {
        return 1;
    }
    for (unsigned int at = 0u; (at < cache.count) && (held < limit) && ok; at += 1u)
    {
        CrystalDeposit deposit;
        ExactDecimal parameters[CRYSTAL_PARAMETERS];
        const char *const name = cache.names[at].name;
        if ((cod_deposit(line, name, &deposit) == CRYSTAL_READ) &&
            (crystal_cell(&deposit, parameters) == CRYSTAL_READ) && crystal_right_angled(parameters))
        {
            held += 1u;
            costs_grid_read(line, name, &deposit, &costs);
            ok = costs_scales_read(line, name, &deposit, scales);
        }
        crystal_deposit_released(&deposit);
    }
    cod_released(&cache);
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for the differences of a deposit\n");
        return 1;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, held, 1u);
    mmgr_line_put(line, " right angled entries from the cache\n");
    costs_grid_put(line, &costs);
    mmgr_line_put(line, "\n  THE SCALE. What an exact reading is carried at, swept.\n\n"
                        "      digits    axes   wrong errored\n");
    for (unsigned int at = 0u; at < COSTS_SCALES; at += 1u)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_decimal_columns(line, s_scales[at], 8u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_columns(line, scales[at].axes, 7u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal_columns(line, scales[at].wrong, 7u);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, scales[at].refused, 1u);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  A scale too small raises and is counted under errored. It never rounds. No\n"
                        "  row above is a quiet loss. The voxel had no such column: it rounded every site.\n\n");
    return 0;
}
