// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// cod_cache.c: the walk of the folder, one pass to count and one to keep, and the columns of a report
#include "cod_cache.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define COD_SUFFIX ".cif"
#define COD_SUFFIX_BYTES 4u
#define COD_CELL 32u

const char *const cod_axis_names[COD_AXES] = {"a", "b", "c"};

// a walk of the folder, with no names on the pass that counts
typedef struct
{
    CodName *names;
    unsigned int most;
    unsigned int count;
} CodWalk;

static void cod_entry(void *context, const char *name, int folder)
{
    CodWalk *const walk = (CodWalk *)context;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((folder != 0) || (length <= COD_SUFFIX_BYTES) || ((length - COD_SUFFIX_BYTES) >= COD_NAME) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = &name[length - COD_SUFFIX_BYTES], .cap = COD_SUFFIX_BYTES + 1u,
                    .other = COD_SUFFIX, .other_cap = COD_SUFFIX_BYTES + 1u))
    {
        return;
    }
    if ((walk->names != EMBED_NULL) && (walk->count < walk->most))
    {
        walk->names[walk->count] = (CodName){{0}};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = walk->names[walk->count].name, .src = name,
                   .bytes = length - COD_SUFFIX_BYTES);
    }
    walk->count += 1u;
}

static int cod_name_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = COD_NAME);
}

int cod_listed(VerbaLinea *line, CodCache *cache)
{
    CodWalk walk = {0};
    *cache = (CodCache){0};
    if (!platform_folder_listed(COD_FOLDER, cod_entry, &walk) || (walk.count == 0u))
    {
        mmgr_line_put(line, "\n  nothing cached under " COD_FOLDER
                            ". Run utils/test/harness.py corpora fetch cod_minerals.\n\n");
        return 0;
    }
    // the program keeps the names to its end: the persistent tier
    CodName *const names = (CodName *)platform_cell_taken((unsigned long long)walk.count * EMBED_SIZEOF(CodName),
                                                          COD_PLACE, PLATFORM_TIER_PERSISTENT);
    CodName *const spare = (CodName *)platform_cell_taken((unsigned long long)walk.count * EMBED_SIZEOF(CodName),
                                                          COD_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (names != EMBED_NULL) && (spare != EMBED_NULL);
    if (ok)
    {
        walk = (CodWalk){.names = names, .most = walk.count};
        (void)platform_folder_listed(COD_FOLDER, cod_entry, &walk);
        *cache = (CodCache){.names = names, .count = (walk.count < walk.most) ? walk.count : walk.most};
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = names, .bytes = EMBED_SIZEOF(CodName), .scratch = spare,
                         .count = cache->count, .order = cod_name_order);
    }
    else
    {
        mmgr_line_put(line, "  the pool has no room for the names of the deposits\n");
        platform_cell_released(names, COD_PLACE);
    }
    platform_cell_released(spare, COD_PLACE);
    return ok;
}

void cod_released(CodCache *cache)
{
    platform_cell_released(cache->names, COD_PLACE);
    *cache = (CodCache){0};
}

static void cod_refused(VerbaLinea *line, const char *name, const char *why)
{
    mmgr_line_put(line, "  ");
    mmgr_line_put(line, name);
    mmgr_line_put(line, why);
}

CrystalAnswer cod_deposit(VerbaLinea *line, const char *name, CrystalDeposit *deposit)
{
    char path[COD_PATH];
    VerbaLinea words = mmgr_line_over(path, COD_PATH);
    mmgr_line_put(&words, COD_FOLDER "/");
    mmgr_line_put(&words, name);
    mmgr_line_put(&words, COD_SUFFIX);
    (void)mmgr_line_finish(&words);
    const CrystalAnswer answer = crystal_deposit_read(path, COD_PLACE, deposit);
    if (answer == CRYSTAL_NO_ROOM)
    {
        cod_refused(line, name, ": the deposit has no room in the pool or in the table of the elements\n");
    }
    return (answer == CRYSTAL_READ) ? CRYSTAL_READ : CRYSTAL_ABSENT;
}

CrystalAnswer cod_points(VerbaLinea *line, const char *name, const CrystalDeposit *deposit, CrystalPoints *tiled)
{
    const unsigned long long room = (unsigned long long)deposit->row_count * COD_TILES * COD_TILES * COD_TILES;
    *tiled = (CrystalPoints){.tiles = COD_TILES};
    // the caller keeps the points past this call: the persistent tier
    tiled->points =
        ((room != 0ULL) && (room <= 0xFFFFFFFFULL))
            ? (ExactPoint *)platform_cell_taken(room * EMBED_SIZEOF(ExactPoint), COD_PLACE, PLATFORM_TIER_PERSISTENT)
            : EMBED_NULL;
    if ((room != 0ULL) && (tiled->points == EMBED_NULL))
    {
        cod_refused(line, name, ": the points have no room in the pool\n");
        return CRYSTAL_ABSENT;
    }
    const CrystalAnswer answer = crystal_points(deposit, tiled);
    if (answer == CRYSTAL_WIDE)
    {
        cod_refused(line, name, ": a number of the deposit passes 63 bits\n");
    }
    return answer;
}

unsigned int cod_limit(int argc, char **argv, unsigned int other)
{
    // Explicit cast of a count of deposits
    return (argc > 1) ? (unsigned int)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = argv[1], .end = EMBED_NULL)
                      : other;
}

void cod_angstroms_put(VerbaLinea *line, long long units, unsigned int scale, unsigned int places, unsigned int columns)
{
    char cell[COD_CELL];
    VerbaLinea words = mmgr_line_over(cell, COD_CELL);
    // Explicit cast of a size at or above 0
    const unsigned long long size = (unsigned long long)((units < 0LL) ? -units : units);
    const unsigned long long whole = (unsigned long long)exact_decimal_ten(scale);
    unsigned int kept = (places < scale) ? places : scale;
    unsigned long long part = (size % whole) / (unsigned long long)exact_decimal_ten(scale - kept);
    while ((kept != 0u) && ((part % 10ULL) == 0ULL))
    {
        part /= 10ULL;
        kept -= 1u;
    }
    mmgr_line_put(&words, (units < 0LL) ? "-" : "");
    mmgr_line_decimal(&words, size / whole, 1u);
    if (kept != 0u)
    {
        mmgr_line_ch(&words, '.');
        mmgr_line_decimal(&words, part, kept);
    }
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

void cod_number_put(VerbaLinea *line, unsigned long long number, unsigned int columns)
{
    char cell[COD_CELL];
    VerbaLinea words = mmgr_line_over(cell, COD_CELL);
    mmgr_line_decimal(&words, number, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

double cod_seconds(unsigned long long started)
{
    return (double)(platform_clock_ns() - started) / 1e9;
}
