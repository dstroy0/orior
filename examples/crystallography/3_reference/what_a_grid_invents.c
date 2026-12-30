// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-3-001
//
// What a cell reaches with its arrangement taken away, on the exact points and on the grid.
//
//   Usage:  examples/crystallography/build_crystallography.sh what_a_grid_invents [how many entries]
//
// A reference is the most that the data reaches with one property of it gone. Two properties go here, one at a time.
// Points at drawn places keep every element and lose every position. A shuffle of the elements keeps every position and
// loses which element is where.
//
// The exact reading gives 0 for the drawn places, as two of them are never equal and no tolerance makes them so. The
// shuffle gives 0 for most cells too, as a plane has its whole arrangement in one comparison. The grid gives neither.
// A cell has two or three elements, and a shuffle of them agrees in about one of three by counting alone. Half of what
// the grid reads is thus a number that a shuffle also reaches.
#include "compute/instrument/crystal_grid/crystal_grid.h"
#include "compute/instrument/exact_rational/exact_rational.h"
#include "compute/instrument/pcg64/pcg64.h"
#include "memoria_operor/memoria_operor.h"

#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "../cod_cache.h"

#define INVENTS_ENTRIES 20u
#define INVENTS_SEED 0x51F7u
#define INVENTS_PAST 6u
// The places of the scale that the drawn coordinates have, and the bits of a draw that a coordinate here keeps
#define INVENTS_PLACES 1024u
#define INVENTS_KEPT_BITS 62u
#define INVENTS_WORD_BITS 32u

typedef struct
{
    double live;
    double scattered;
    double shuffled;
} InventsGrid;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

// A draw below `bound` as CPython makes it: words of the generator as the limbs, the lowest first, until the number is
// below the bound. The answer is its highest INVENTS_KEPT_BITS bits
static long long invents_below(ZetaTwister *twister, const OriorExactInteger *bound)
{
    const unsigned int bits = exact_integer_bits(bound);
    OriorExactInteger draw;
    do
    {
        orior_exact_zero(&draw);
        for (unsigned int from = 0u; from < bits; from += INVENTS_WORD_BITS)
        {
            const unsigned int left = bits - from;
            const embed_u32 word = twister_word(twister);
            draw.limb[from / INVENTS_WORD_BITS] =
                (left < INVENTS_WORD_BITS) ? (word >> (INVENTS_WORD_BITS - left)) : word;
        }
        draw.sign = (exact_integer_bits(&draw) != 0u) ? 1 : 0;
    } while (orior_exact_compare(&draw, bound) >= 0);
    long long kept = 0LL;
    for (unsigned int at = 0u; (at < INVENTS_KEPT_BITS) && (at < bits); at += 1u)
    {
        const unsigned int bit = bits - 1u - at;
        kept = (kept * 2LL) + (long long)((draw.limb[bit / INVENTS_WORD_BITS] >> (bit % INVENTS_WORD_BITS)) & 1u);
    }
    return kept;
}

// The same elements at drawn places over the same extent. A place is a whole number of 10^-1024 angstroms, and the
// points keep the highest bits of it
static void invents_scattered(const CrystalPoints *tiled, ZetaTwister *twister, ExactPoint *points)
{
    OriorExactInteger bounds[COD_AXES];
    OriorExactInteger one;
    orior_exact_from_i64(1LL, &one);
    for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
    {
        long long low = tiled->points[0].along[axis];
        long long high = low;
        for (unsigned int at = 1u; at < tiled->count; at += 1u)
        {
            const long long along = tiled->points[at].along[axis];
            low = (along < low) ? along : low;
            high = (along > high) ? along : high;
        }
        orior_exact_from_i64(high - low, &bounds[axis]);
        (void)orior_exact_scale_by_ten(&bounds[axis], INVENTS_PLACES - tiled->scale);
        (void)orior_exact_add(&bounds[axis], &one, &bounds[axis]);
    }
    for (unsigned int at = 0u; at < tiled->count; at += 1u)
    {
        points[at].value = tiled->points[at].value;
        for (unsigned int axis = 0u; axis < COD_AXES; axis += 1u)
        {
            points[at].along[axis] = invents_below(twister, &bounds[axis]);
        }
    }
}

// the same places with the elements in a drawn order
static void invents_reassigned(const CrystalPoints *tiled, ZetaTwister *twister, ExactPoint *points)
{
    for (unsigned int at = 0u; at < tiled->count; at += 1u)
    {
        points[at] = tiled->points[at];
    }
    for (unsigned int at = tiled->count; at > 1u; at -= 1u)
    {
        const unsigned int other = twister_below(twister, at);
        const unsigned int held = points[at - 1u].value;
        points[at - 1u].value = points[other].value;
        points[other].value = held;
    }
}

// the highest agreement of the grid along a, over the lags up to two edges
static double invents_peak(const CrystalGrid *grid)
{
    // Explicit cast of a count of voxels
    const unsigned int past = (unsigned int)((grid->edges[0] / CRYSTAL_VOXEL) * 2.0) + INVENTS_PAST;
    const unsigned int reach = (past < (grid->shape[0] - 1u)) ? past : (grid->shape[0] - 1u);
    double peak = 0.0;
    for (unsigned int lag = 1u; lag < ((reach > 2u) ? reach : 2u); lag += 1u)
    {
        const double agreement = crystal_grid_agreement(grid, 0u, lag);
        peak = (agreement > peak) ? agreement : peak;
    }
    return peak;
}

static int invents_number_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the elements of the taken voxels in their order, at drawn voxels, with no voxel two times
static unsigned int invents_grid_drawn(const CrystalGrid *grid, const CrystalVoxel *live, unsigned int count,
                                       unsigned int *places, CrystalVoxel *voxels)
{
    Pcg64 draw;
    unsigned int put = 0u;
    pcg64_seeded(&draw, INVENTS_SEED);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // Explicit cast: a grid has fewer voxels than a count can say
        places[at] = pcg64_to(&draw, (embed_u32)(grid->size - 1ULL));
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = places, .bytes = EMBED_SIZEOF(unsigned int),
                     .scratch = &places[count], .count = count, .order = invents_number_order);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((at == 0u) || (places[at] != places[at - 1u]))
        {
            voxels[put] = (CrystalVoxel){.at = places[at], .code = live[put].code};
            put += 1u;
        }
    }
    return put;
}

// The three readings of the grid. 1, or 0 where the cell does not fit, and -1 where the pool has no room
static int invents_grid(const CrystalDeposit *deposit, InventsGrid *found)
{
    CrystalGrid grid;
    const CrystalAnswer answer = crystal_grid_made(deposit, COD_PLACE, &grid);
    if (answer != CRYSTAL_READ)
    {
        return (answer == CRYSTAL_NO_ROOM) ? -1 : 0;
    }
    const unsigned int count = grid.taken_count;
    // the voxels and the places go back at the end of this call: the temporary tier
    CrystalVoxel *const live = (CrystalVoxel *)platform_cell_taken(2ULL * count * EMBED_SIZEOF(CrystalVoxel), COD_PLACE,
                                                                   PLATFORM_TIER_TEMPORARY);
    unsigned int *const places = (unsigned int *)platform_cell_taken(2ULL * count * EMBED_SIZEOF(unsigned int),
                                                                     COD_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (live != EMBED_NULL) && (places != EMBED_NULL);
    if (ok)
    {
        CrystalVoxel *const other = &live[count];
        Pcg64 draw;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = live, .src = grid.taken,
                   .bytes = (embed_word)count * EMBED_SIZEOF(CrystalVoxel));
        found->live = invents_peak(&grid);
        crystal_grid_filled(&grid, other, invents_grid_drawn(&grid, live, count, places, other));
        found->scattered = invents_peak(&grid);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            places[at] = live[at].code;
        }
        pcg64_seeded(&draw, INVENTS_SEED);
        pcg64_shuffled(&draw, places, count);
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            // Explicit cast of a code of one byte
            other[at] = (CrystalVoxel){.at = live[at].at, .code = (unsigned char)places[at]};
        }
        crystal_grid_filled(&grid, other, count);
        found->shuffled = invents_peak(&grid);
    }
    platform_cell_released(places, COD_PLACE);
    platform_cell_released(live, COD_PLACE);
    crystal_grid_released(&grid);
    return ok ? 1 : -1;
}

typedef struct
{
    unsigned int read;
    unsigned int scattered_most;
    unsigned int grids;
    double grid_scattered;
} InventsTally;

// The row of one entry. 1, or 0 where the pool has no room
static int invents_entry_put(VerbaLinea *line, const char *name, const CrystalDeposit *deposit,
                             const CrystalPoints *tiled, ZetaTwister *twister, InventsTally *tally)
{
    ExactPeriod live;
    ExactPeriod scattered;
    ExactPeriod shuffled;
    InventsGrid grid;
    // the points of a reference go back at the end of this call: the temporary tier
    ExactPoint *const points = (ExactPoint *)platform_cell_taken(
        (unsigned long long)tiled->count * EMBED_SIZEOF(ExactPoint), COD_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (points != EMBED_NULL) && exact_period(tiled->points, tiled->count, 0u, COD_PLACE, &live);
    if (ok)
    {
        invents_scattered(tiled, twister, points);
        ok = exact_period(points, tiled->count, 0u, COD_PLACE, &scattered);
    }
    if (ok)
    {
        invents_reassigned(tiled, twister, points);
        ok = exact_period(points, tiled->count, 0u, COD_PLACE, &shuffled);
    }
    platform_cell_released(points, COD_PLACE);
    const int gridded = ok ? invents_grid(deposit, &grid) : -1;
    if (gridded < 0)
    {
        return 0;
    }
    tally->read += 1u;
    tally->scattered_most = (scattered.best > tally->scattered_most) ? scattered.best : tally->scattered_most;
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 13u);
    cod_number_put(line, (live.planes >= EXACT_PERIOD_PLANES) ? live.planes : 0u, 8u);
    cod_number_put(line, live.best, 7u);
    cod_number_put(line, scattered.best, 9u);
    cod_number_put(line, shuffled.best, 10u);
    if (gridded == 0)
    {
        mmgr_line_put(line, "cap errored on the cell\n");
        return 1;
    }
    tally->grids += 1u;
    tally->grid_scattered += grid.scattered;
    mmgr_line_fixed(line, grid.live, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "      ");
    mmgr_line_fixed(line, grid.scattered, 3u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "      ");
    mmgr_line_fixed(line, grid.shuffled, 3u, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
    return 1;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const unsigned int limit = cod_limit(argc, argv, INVENTS_ENTRIES);
    CodCache cache;
    InventsTally tally = {0};
    ZetaTwister twister;
    int ok = 1;
    if (!cod_listed(line, &cache))
    {
        return 1;
    }
    twister_seed(&twister, INVENTS_SEED);
    mmgr_line_put(line, "\n  Agreement reached with the arrangement deleted, per entry. Exact counts are\n"
                        "  planes that match; grid shares are the fraction of occupied voxels that match.\n\n"
                        "  entry        planes  exact: live scatter shuffle grid: live scatter shuffle\n");
    for (unsigned int at = 0u; (at < cache.count) && (tally.read < limit) && ok; at += 1u)
    {
        CrystalDeposit deposit;
        CrystalPoints tiled = {0};
        const char *const name = cache.names[at].name;
        if ((cod_deposit(line, name, &deposit) == CRYSTAL_READ) &&
            (cod_points(line, name, &deposit, &tiled) == CRYSTAL_READ))
        {
            ok = invents_entry_put(line, name, &deposit, &tiled, &twister, &tally);
        }
        platform_cell_released(tiled.points, COD_PLACE);
        crystal_deposit_released(&deposit);
        platform_line_out_ended();
    }
    cod_released(&cache);
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for the differences of a deposit\n");
        return 1;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, tally.read, 1u);
    mmgr_line_put(line, " entries read\n  exact, scattered points: the max any lag reached anywhere was ");
    mmgr_line_decimal(line, tally.scattered_most, 1u);
    mmgr_line_ch(line, '\n');
    if (tally.grids != 0u)
    {
        mmgr_line_put(line, "  grid, scattered points: mean best agreement ");
        mmgr_line_fixed(line, tally.grid_scattered / (double)tally.grids, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " over ");
        mmgr_line_decimal(line, tally.grids, 1u);
        mmgr_line_put(line, " entries\n  that share is the floor the grid puts under every reading taken on it\n");
    }
    mmgr_line_ch(line, '\n');
    return 0;
}
