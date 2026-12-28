// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-6-001
//
// The period of a cell against its published edge, over as many crystals as the archive gives.
//
//   Usage:  examples/crystallography/build_crystallography.sh proof_positive_control [how many names]
//
// A negative control cannot show that an instrument works. A process with no memory shows only that the instrument
// invents no structure. A crystal is a positive one. The deposit has the edge of its cell, and somebody else measured
// that number and published it.
//
// The names are in cod_minerals.txt, and the first deposits of each name that read go in. Each of them gives up to
// three answers, one for each axis. The points are exact, and a period is the published edge or it is not. A period
// close to the edge is a miss.
//
// The deposits come from the Crystallography Open Database, https://www.crystallography.net/cod/, by
// utils/maint/data/fetch/fetch_cod_minerals.py. It names the two papers that the database asks for. The program itself
// asks nothing of the archive.
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../cod_cache.h"

#define CONTROL_NAMES_FILE "examples/crystallography/cod_minerals.txt"
#define CONTROL_NAMES 256u
// the deposits of one name that go in, and the most of all of them
#define CONTROL_OF_NAME 3u
#define CONTROL_DEPOSITS (CONTROL_NAMES * CONTROL_OF_NAME)
// what is before the number of a deposit in the answer of a search
#define CONTROL_FILE "\"file\":\""
#define CONTROL_MISSES 20u
#define CONTROL_SEEN 65536u

typedef struct
{
    char mineral[COD_NAME];
    char deposit[COD_NAME];
    long long published;
    long long recovered;
    unsigned int axis;
    unsigned int scale;
    unsigned int agrees;
} ControlRow;

// The numbers of the deposits of the searches so far, in the order that they came, and the rows of the report
typedef struct
{
    CodName *seen;
    unsigned int seen_count;
    ControlRow *rows;
    unsigned int row_count;
    unsigned int structures;
    unsigned int unsearched;
} ControlTally;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

// 1 where a number is a new one, and it is then among the seen
static int control_new(ControlTally *tally, const CodName *name)
{
    for (unsigned int at = 0u; at < tally->seen_count; at += 1u)
    {
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &tally->seen[at], .other = name, .bytes = COD_NAME) == 0)
        {
            return 0;
        }
    }
    if (tally->seen_count < CONTROL_SEEN)
    {
        tally->seen[tally->seen_count] = *name;
        tally->seen_count += 1u;
    }
    return 1;
}

static void control_row_put(VerbaLinea *line, const ControlRow *row)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, row->mineral, 17u);
    mmgr_line_put_columns(line, row->deposit, 12u);
    mmgr_line_put_columns(line, cod_axis_names[row->axis], 6u);
    cod_angstroms_put(line, row->published, row->scale, row->scale, 15u);
    cod_angstroms_put(line, row->recovered, row->scale, row->scale, 15u);
    mmgr_line_put_columns(line, (row->published == row->recovered) ? "yes" : "NO", 7u);
    mmgr_line_decimal(line, row->agrees, 1u);
    mmgr_line_ch(line, '\n');
}

// The axes of one deposit into the rows. The answer is how many there are, or -1 where the pool has no room
static int control_measured(VerbaLinea *line, const char *mineral, const CodName *name, ControlTally *tally)
{
    CrystalDeposit deposit;
    CrystalPoints tiled = {0};
    int found = 0;
    if ((cod_deposit(line, name->name, &deposit) == CRYSTAL_READ) &&
        (cod_points(line, name->name, &deposit, &tiled) == CRYSTAL_READ))
    {
        for (unsigned int axis = 0u; (axis < COD_AXES) && (found >= 0); axis += 1u)
        {
            ExactPeriod period;
            if (!exact_period(tiled.points, tiled.count, axis, COD_PLACE, &period))
            {
                found = -1;
            }
            else if (period.found)
            {
                ControlRow *const row = &tally->rows[tally->row_count];
                *row = (ControlRow){.published = tiled.edges[axis],
                                    .recovered = period.period,
                                    .axis = axis,
                                    .scale = tiled.scale,
                                    .agrees = period.agrees};
                (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = mineral, .dst = row->mineral, .cap = COD_NAME);
                (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = name->name, .dst = row->deposit, .cap = COD_NAME);
                control_row_put(line, row);
                tally->row_count += 1u;
                found += 1;
            }
        }
    }
    platform_cell_released(tiled.points, COD_PLACE);
    crystal_deposit_released(&deposit);
    return found;
}

// The deposits of the search of one name, until enough of them read. 1, or 0 where the pool has no room
static int control_searched(VerbaLinea *line, const char *mineral, ControlTally *tally)
{
    char path[COD_PATH];
    unsigned long long size = 0ULL;
    VerbaLinea words = mmgr_line_over(path, COD_PATH);
    mmgr_line_put(&words, COD_FOLDER "/search_");
    mmgr_line_put(&words, mineral);
    mmgr_line_put(&words, ".json");
    (void)mmgr_line_finish(&words);
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    if (bytes == EMBED_NULL)
    {
        tally->unsearched += 1u;
        return 1;
    }
    // Explicit cast of the bytes of the file to its text
    const char *const text = (const char *)bytes;
    unsigned int kept = 0u;
    unsigned long long at = 0ULL;
    int ok = 1;
    while ((kept < CONTROL_OF_NAME) && (at < size) && ok)
    {
        const char *const found =
            EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &text[at], .cap = (embed_word)(size - at),
                       .other = CONTROL_FILE, .other_cap = EMBED_SIZEOF(CONTROL_FILE));
        if (found == EMBED_NULL)
        {
            break;
        }
        CodName name = {{0}};
        // Explicit cast of a distance inside the file
        at = (unsigned long long)(found - text) + EMBED_SIZEOF(CONTROL_FILE) - 1ULL;
        const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text[at],
                                             .cap = (embed_word)(size - at), .other = "0123456789", .other_cap = 11u);
        if ((digits != 0u) && (digits < COD_NAME))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name.name, .src = &text[at], .bytes = digits);
            const int axes = control_new(tally, &name) ? control_measured(line, mineral, &name, tally) : 0;
            ok = axes >= 0;
            kept += (axes > 0) ? 1u : 0u;
        }
    }
    tally->structures += kept;
    platform_file_unmapped(bytes, size);
    return ok;
}

static void control_misses_put(VerbaLinea *line, const ControlTally *tally, unsigned int same)
{
    unsigned int put = 0u;
    if (same == tally->row_count)
    {
        mmgr_line_put(line, "\n  no axis differed from its published edge\n");
        return;
    }
    mmgr_line_put(line, "\n  not equal to the published edge\n");
    for (unsigned int at = 0u; (at < tally->row_count) && (put < CONTROL_MISSES); at += 1u)
    {
        const ControlRow *const row = &tally->rows[at];
        if (row->published != row->recovered)
        {
            mmgr_line_put(line, "    ");
            mmgr_line_put_columns(line, row->mineral, 17u);
            mmgr_line_put_columns(line, row->deposit, 12u);
            mmgr_line_put_columns(line, cod_axis_names[row->axis], 5u);
            mmgr_line_put(line, " published ");
            cod_angstroms_put(line, row->published, row->scale, row->scale, 16u);
            mmgr_line_put(line, " read ");
            cod_angstroms_put(line, row->recovered, row->scale, row->scale, 0u);
            mmgr_line_ch(line, '\n');
            put += 1u;
        }
    }
}

static void control_put(VerbaLinea *line, const ControlTally *tally, unsigned int names)
{
    unsigned int same = 0u;
    for (unsigned int at = 0u; at < tally->row_count; at += 1u)
    {
        same += (tally->rows[at].published == tally->rows[at].recovered) ? 1u : 0u;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, tally->row_count, 1u);
    mmgr_line_put(line, " axes measured over ");
    mmgr_line_decimal(line, tally->structures, 1u);
    mmgr_line_put(line, " structures from ");
    mmgr_line_decimal(line, names, 1u);
    mmgr_line_put(line, " names\n  ");
    mmgr_line_decimal(line, same, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, tally->row_count, 1u);
    mmgr_line_put(line, " equal the published edge exactly, which is ");
    mmgr_line_fixed(line, (100.0 * (double)same) / (double)tally->row_count, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line,
                  " percent\n  every coordinate carried as an integer at the scale of its deposit, nothing rounded\n");
    if (tally->unsearched != 0u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_decimal(line, tally->unsearched, 1u);
        mmgr_line_put(line, " of the names have no search in " COD_FOLDER ", and none of their deposits is here\n");
    }
    control_misses_put(line, tally, same);
}

// Each name of the list in turn. The answer is how many there are, or -1 where the pool has no room
static int control_names(VerbaLinea *line, unsigned int limit, ControlTally *tally)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(CONTROL_NAMES_FILE, &size);
    int names = 0;
    if (bytes == EMBED_NULL)
    {
        return 0;
    }
    // Explicit cast of the bytes of the file to its text
    const char *const text = (const char *)bytes;
    unsigned long long at = 0ULL;
    while ((at < size) && (names >= 0) && ((limit == 0u) || ((unsigned int)names < limit)) &&
           ((unsigned int)names < CONTROL_NAMES))
    {
        char mineral[COD_NAME] = {0};
        const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at],
                                          .cap = (embed_word)(size - at), .other = "\r\n", .other_cap = 3u);
        if ((run != 0u) && (run < COD_NAME))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = mineral, .src = &text[at], .bytes = run);
            names = control_searched(line, mineral, tally) ? (names + 1) : -1;
        }
        at += (unsigned long long)run + 1ULL;
    }
    platform_file_unmapped(bytes, size);
    return names;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    ControlTally tally = {0};
    // both tables stay to the end of the program: the persistent tier
    tally.seen = (CodName *)platform_cell_taken((unsigned long long)CONTROL_SEEN * EMBED_SIZEOF(CodName), COD_PLACE,
                                                PLATFORM_TIER_PERSISTENT);
    tally.rows =
        (ControlRow *)platform_cell_taken((unsigned long long)CONTROL_DEPOSITS * COD_AXES * EMBED_SIZEOF(ControlRow),
                                          COD_PLACE, PLATFORM_TIER_PERSISTENT);
    int names = -1;
    if ((tally.seen != EMBED_NULL) && (tally.rows != EMBED_NULL))
    {
        mmgr_line_put(line, "  Predicted before measuring: the recovered period equals the published edge, on\n"
                            "  every axis of every structure, with nothing told to the detector.\n\n"
                            "  mineral          cod id      axis  published      recovered      same   agreement\n");
        names = control_names(line, cod_limit(argc, argv, 0u), &tally);
    }
    if (names < 0)
    {
        mmgr_line_put(line, "  the pool has no room for the differences of a deposit\n");
    }
    else if (tally.row_count == 0u)
    {
        mmgr_line_put(line, "\n  nothing measured. Run utils/test/harness.py corpora fetch cod_minerals.\n");
    }
    else
    {
        // Explicit cast of a count at or above 0
        control_put(line, &tally, (unsigned int)names);
    }
    const int ok = (names > 0) && (tally.row_count != 0u);
    platform_cell_released(tally.rows, COD_PLACE);
    platform_cell_released(tally.seen, COD_PLACE);
    return ok ? 0 : 1;
}
