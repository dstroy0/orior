// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-4-001
//
// The period of a cell with no sweep for it, and how many candidates there were.
//
//   Usage:  examples/crystallography/build_crystallography.sh period_from_the_difference_set [entries]
//
// No published edge is in this program. This stage says what the instrument gives, and stage six says if that is right.
//
// A sweep goes over the lags from one to a limit, and the limit is a claim about the answer. Here each difference
// between two planes is a candidate, and that set is complete (exact_period.h). The report has the size of the set, as
// a sweep would have to guess a limit for it.
//
// The last column is the best agreement of a candidate that is no multiple of the answer. It says if the answer was a
// clear one.
#include "../cod_cache.h"

#define PERIOD_ENTRIES 25u
#define PERIOD_PLACES 8u

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

static void period_axis_put(VerbaLinea *line, const char *name, const char *axis, const ExactPeriod *period,
                            unsigned int scale)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, name, 13u);
    mmgr_line_put_columns(line, axis, 6u);
    cod_number_put(line, period->planes, 8u);
    cod_number_put(line, period->candidates, 12u);
    cod_angstroms_put(line, period->period, scale, PERIOD_PLACES, 17u);
    cod_number_put(line, period->agrees, 8u);
    mmgr_line_decimal(line, period->next, 1u);
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const unsigned int limit = cod_limit(argc, argv, PERIOD_ENTRIES);
    const unsigned long long started = platform_clock_ns();
    CodCache cache;
    unsigned int read = 0u;
    unsigned int axes = 0u;
    unsigned int clear = 0u;
    int ok = 1;
    if (!cod_listed(line, &cache))
    {
        return 1;
    }
    mmgr_line_put(line, "\n  What the measure returns, with no published edge anywhere in it.\n\n"
                        "  entry        axis  planes  candidates  period           agrees  next best\n");
    for (unsigned int at = 0u; (at < cache.count) && (read < limit) && ok; at += 1u)
    {
        CrystalDeposit deposit;
        CrystalPoints tiled = {0};
        const char *const name = cache.names[at].name;
        const int reads = (cod_deposit(line, name, &deposit) == CRYSTAL_READ) &&
                          (cod_points(line, name, &deposit, &tiled) == CRYSTAL_READ);
        read += reads ? 1u : 0u;
        for (unsigned int axis = 0u; (axis < COD_AXES) && reads && ok; axis += 1u)
        {
            ExactPeriod period;
            ok = exact_period(tiled.points, tiled.count, axis, COD_PLACE, &period);
            if (period.found)
            {
                axes += 1u;
                clear += (period.agrees > period.next) ? 1u : 0u;
                period_axis_put(line, name, cod_axis_names[axis], &period, tiled.scale);
            }
        }
        platform_cell_released(tiled.points, COD_PLACE);
        crystal_deposit_released(&deposit);
    }
    cod_released(&cache);
    if (!ok)
    {
        mmgr_line_put(line, "  the pool has no room for the differences of a deposit\n");
        return 1;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, read, 1u);
    mmgr_line_put(line, " entries, ");
    mmgr_line_decimal(line, axes, 1u);
    mmgr_line_put(line, " axes, ");
    mmgr_line_fixed(line, cod_seconds(started), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "s\n  ");
    mmgr_line_decimal(line, clear, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, axes, 1u);
    mmgr_line_put(line, " axes beat every candidate that is not a multiple of the answer\n"
                        "  no lag was swept and no ceiling was set. The candidate column is the whole\n"
                        "  set of differences the arrangement contains\n\n");
    return 0;
}
