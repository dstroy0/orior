// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_grid.c: the tiles that fit, the voxel of each site, and the lags of the grid over its taken voxels alone
#include "crystal_grid.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

// the voxels of the longest side, and the tiles along an axis
#define GRID_SIDE_MOST 320.0
#define GRID_TILES_LEAST 3
#define GRID_TILES_MOST 6
#define GRID_SHAPE_LEAST 8u
// the codes of the elements go from 1 to this one
#define GRID_CODES 255u
#define GRID_REACH_LEAST 4u

// the shortest whole number from a half: the even one, as Python rounds
static unsigned int grid_rounded(double value)
{
    // Explicit casts of a count of voxels
    const unsigned int whole = (unsigned int)value;
    const double rest = value - (double)whole;
    return whole + (((rest > 0.5) || ((rest == 0.5) && ((whole % 2u) != 0u))) ? 1u : 0u);
}

// how many tiles of the cell go along each axis, or 0 where the fewest of them do not fit
static int grid_tiles(const double edges[EXACT_PERIOD_AXES])
{
    double widest = (edges[1] > edges[0]) ? edges[1] : edges[0];
    widest = (edges[2] > widest) ? edges[2] : widest;
    // Explicit cast of a count of tiles
    const int room = (int)((GRID_SIDE_MOST * CRYSTAL_VOXEL) / widest);
    return (room < GRID_TILES_LEAST) ? 0 : ((room > GRID_TILES_MOST) ? GRID_TILES_MOST : room);
}

// the code of each element, from 1 up in the order of the sites
static void grid_codes(const unsigned int *elements, unsigned int count, unsigned char codes[CRYSTAL_ELEMENTS])
{
    unsigned int made = 0u;
    for (unsigned int element = 0u; element < CRYSTAL_ELEMENTS; element += 1u)
    {
        codes[element] = 0u;
    }
    for (unsigned int site = 0u; site < count; site += 1u)
    {
        if (codes[elements[site]] == 0u)
        {
            // Explicit cast of a code up to GRID_CODES
            codes[elements[site]] = (unsigned char)((made % GRID_CODES) + 1u);
            made += 1u;
        }
    }
}

// The voxel of one coordinate, with the tile before the edge, as the grid has it
static unsigned int grid_along(double fraction, int tile, double edge, unsigned int shape)
{
    // Explicit cast: the fraction of a voxel goes, and that is the loss of the grid
    const long long voxel = (long long)(((fraction + (double)tile) * edge) / CRYSTAL_VOXEL);
    const long long rest = voxel % (long long)shape;
    return (unsigned int)((rest < 0LL) ? (rest + (long long)shape) : rest);
}

// the voxels with something, in the order of their places
static unsigned int grid_taken(const CrystalGrid *grid, CrystalVoxel *taken)
{
    unsigned int count = 0u;
    unsigned long long at = 0ULL;
    while (at < grid->size)
    {
        // Explicit cast of a run inside the grid
        at += EMBED_CALL(memor.run, MemoriaCfg, .src = &grid->codes[at], .bytes = (embed_word)(grid->size - at),
                         .val = 0u);
        if (at < grid->size)
        {
            if (taken != EMBED_NULL)
            {
                // Explicit cast: a grid has fewer voxels than a count can say
                taken[count] = (CrystalVoxel){.at = (unsigned int)at, .code = grid->codes[at]};
            }
            count += 1u;
            at += 1ULL;
        }
    }
    return count;
}

// the sites of the deposit in the grid. A site on a taken voxel goes over the one there
static void grid_sites(CrystalGrid *grid, const double (*fractions)[EXACT_PERIOD_AXES], const unsigned int *elements,
                       const unsigned char *codes, unsigned int count, int tiles)
{
    for (int cell = 0; cell < (tiles * tiles * tiles); cell += 1)
    {
        for (unsigned int site = 0u; site < count; site += 1u)
        {
            const unsigned int a =
                grid_along(fractions[site][0], cell / (tiles * tiles), grid->edges[0], grid->shape[0]);
            const unsigned int b =
                grid_along(fractions[site][1], (cell / tiles) % tiles, grid->edges[1], grid->shape[1]);
            const unsigned int c = grid_along(fractions[site][2], cell % tiles, grid->edges[2], grid->shape[2]);
            const unsigned long long at = (((unsigned long long)a * grid->shape[1]) + b) * grid->shape[2] + c;
            grid->codes[at] = codes[elements[site]];
        }
    }
}

// The fractions of the sites that read, and the elements of them. The answer is their count
static unsigned int grid_fractions(const CrystalDeposit *deposit, double (*fractions)[EXACT_PERIOD_AXES],
                                   unsigned int *elements)
{
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < deposit->row_count; row += 1u)
    {
        int reads = 1;
        for (unsigned int axis = 0u; (axis < EXACT_PERIOD_AXES) && reads; axis += 1u)
        {
            ExactDecimal value;
            const CrystalText *const text = &deposit->rows[row].along[axis];
            reads = exact_decimal_read(text->text, text->length, &value) == EXACT_DECIMAL_READ;
            fractions[count][axis] = reads ? exact_decimal_value(&value) : 0.0;
        }
        elements[count] = deposit->rows[row].element;
        count += reads ? 1u : 0u;
    }
    return count;
}

CrystalAnswer crystal_grid_made(const CrystalDeposit *deposit, unsigned int place, CrystalGrid *grid)
{
    ExactDecimal parameters[CRYSTAL_PARAMETERS];
    *grid = (CrystalGrid){.place = place};
    const CrystalAnswer cell = crystal_cell(deposit, parameters);
    if (cell != CRYSTAL_READ)
    {
        return cell;
    }
    for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
    {
        grid->edges[axis] = exact_decimal_value(&parameters[axis]);
        if (grid->edges[axis] <= 0.0)
        {
            return CRYSTAL_ABSENT;
        }
    }
    const int tiles = grid_tiles(grid->edges);
    if (!crystal_right_angled(parameters) || (tiles == 0) || (deposit->row_count == 0u))
    {
        return CRYSTAL_ABSENT;
    }
    grid->size = 1ULL;
    for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
    {
        grid->shape[axis] = grid_rounded(((double)tiles * grid->edges[axis]) / CRYSTAL_VOXEL);
        grid->size *= grid->shape[axis];
        if (grid->shape[axis] < GRID_SHAPE_LEAST)
        {
            return CRYSTAL_ABSENT;
        }
    }
    // The caller keeps the codes and the taken voxels past this call: the persistent tier
    grid->codes = (unsigned char *)platform_cell_cleared(grid->size, 1ULL, place, PLATFORM_TIER_PERSISTENT);
    // the fractions and the elements go back at the end of this call: the temporary tier
    double (*const fractions)[EXACT_PERIOD_AXES] = (double (*)[EXACT_PERIOD_AXES])platform_cell_taken(
        (unsigned long long)deposit->row_count * EXACT_PERIOD_AXES * EMBED_SIZEOF(double), place,
        PLATFORM_TIER_TEMPORARY);
    unsigned int *const elements = (unsigned int *)platform_cell_taken(
        (unsigned long long)deposit->row_count * EMBED_SIZEOF(unsigned int), place, PLATFORM_TIER_TEMPORARY);
    int ok = (grid->codes != EMBED_NULL) && (fractions != EMBED_NULL) && (elements != EMBED_NULL);
    unsigned int sites = 0u;
    if (ok)
    {
        unsigned char codes[CRYSTAL_ELEMENTS];
        sites = grid_fractions(deposit, fractions, elements);
        grid_codes(elements, sites, codes);
        grid_sites(grid, (const double (*)[EXACT_PERIOD_AXES])fractions, elements, codes, sites, tiles);
        grid->taken_count = grid_taken(grid, EMBED_NULL);
        grid->taken = (CrystalVoxel *)platform_cell_taken(((unsigned long long)grid->taken_count + 1ULL) *
                                                              EMBED_SIZEOF(CrystalVoxel),
                                                          place, PLATFORM_TIER_PERSISTENT);
        ok = grid->taken != EMBED_NULL;
    }
    platform_cell_released(elements, place);
    platform_cell_released(fractions, place);
    if (!ok || (sites == 0u))
    {
        crystal_grid_released(grid);
        return ok ? CRYSTAL_ABSENT : CRYSTAL_NO_ROOM;
    }
    (void)grid_taken(grid, grid->taken);
    return CRYSTAL_READ;
}

void crystal_grid_released(CrystalGrid *grid)
{
    platform_cell_released(grid->taken, grid->place);
    platform_cell_released(grid->codes, grid->place);
    *grid = (CrystalGrid){.place = grid->place};
}

void crystal_grid_filled(CrystalGrid *grid, const CrystalVoxel *voxels, unsigned int count)
{
    for (unsigned int at = 0u; at < grid->taken_count; at += 1u)
    {
        grid->codes[grid->taken[at].at] = 0u;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        grid->taken[at] = voxels[at];
        grid->codes[voxels[at].at] = voxels[at].code;
    }
    grid->taken_count = count;
}

double crystal_grid_agreement(const CrystalGrid *grid, unsigned int axis, unsigned int lag)
{
    if (lag >= grid->shape[axis])
    {
        return 0.0;
    }
    const unsigned int stride = (axis == 0u) ? (grid->shape[1] * grid->shape[2]) : ((axis == 1u) ? grid->shape[2] : 1u);
    unsigned int tried = 0u;
    unsigned int same = 0u;
    for (unsigned int at = 0u; at < grid->taken_count; at += 1u)
    {
        const CrystalVoxel *const voxel = &grid->taken[at];
        const unsigned int along = (voxel->at / stride) % grid->shape[axis];
        if ((along + lag) < grid->shape[axis])
        {
            tried += 1u;
            same += (grid->codes[voxel->at + (lag * stride)] == voxel->code) ? 1u : 0u;
        }
    }
    return (tried == 0u) ? 0.0 : ((double)same / (double)tried);
}

int crystal_grid_period(const CrystalGrid *grid, unsigned int axis, unsigned int reach, unsigned int *lag,
                        double *fraction)
{
    double agreements[CRYSTAL_GRID_REACH + 2u];
    const unsigned int least = (reach < GRID_REACH_LEAST) ? GRID_REACH_LEAST : reach;
    const unsigned int most = (least > CRYSTAL_GRID_REACH) ? CRYSTAL_GRID_REACH : least;
    double best = 0.0;
    *lag = 0u;
    for (unsigned int at = 1u; at <= (most + 1u); at += 1u)
    {
        agreements[at] = crystal_grid_agreement(grid, axis, at);
    }
    agreements[0] = 0.0;
    for (unsigned int period = 2u; period <= (most / 2u); period += 1u)
    {
        double outside = 0.0;
        unsigned int count = 0u;
        for (unsigned int at = 1u; at <= most; at += 1u)
        {
            outside += ((at % period) != 0u) ? agreements[at] : 0.0;
            count += ((at % period) != 0u) ? 1u : 0u;
        }
        const double margin = ((agreements[period] + agreements[2u * period]) / 2.0) - (outside / (double)count);
        // Only a margin above 0 is a period, and the first of equal ones is it
        if (margin > best)
        {
            best = margin;
            *lag = period;
        }
    }
    if (*lag == 0u)
    {
        return 0;
    }
    const double above = agreements[*lag + 1u];
    const double below = agreements[*lag - 1u];
    const double beside = (above >= below) ? above : below;
    const double sum = agreements[*lag] + beside;
    const double share = (sum > 0.0) ? (beside / sum) : 0.0;
    *fraction = (above >= below) ? share : -share;
    return 1;
}
