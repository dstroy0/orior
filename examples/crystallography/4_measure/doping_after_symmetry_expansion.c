// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-4-003
//
// The shared sites of the whole cell and not of its smallest part, by the family of the mineral.
//
//   Usage:  examples/crystallography/build_crystallography.sh doping_after_symmetry_expansion [entries]
//
// A deposit has the smallest part of a cell and the operations that make the others (crystal_symmetry.h). The other
// program of this stage reads that part alone, and this one reads the cell.
//
// The count of shared places goes up by much, and almost all of that is arithmetic. A new place is mostly a copy of one
// that the smallest part has already. The number to look at is the last one: the entries with a shared place only
// after the operations. Such an entry can be a real solid solution that the smallest part does not show. It can also be
// a deposit with an anion and a cation in one orbit, and that is a fault of the deposit.
//
// The count goes with the size of the corpus, and a report of it needs that size beside it. A site marked `dum` has no
// position, and the reader leaves it out. With it, an oxygen of no known place would come to the origin on top of a
// metal.
//
// The family is the word that an entry came under in a search, from families.tsv beside the deposits. It says where the
// entry came from and nothing of its chemistry. An entry with no row there goes under `unrecorded`.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/crystal_symmetry/crystal_symmetry.h"
#include "memoria_operor/memoria_operor.h"

#include "../shared_sites.h"

#define EXPANSION_FAMILIES_FILE COD_FOLDER "/families.tsv"
// The most places of one entry. The report has the count of the entries that this holds back
#define EXPANSION_PLACES 200000u
#define EXPANSION_FAMILIES 256u
#define EXPANSION_FAMILY 32u
#define EXPANSION_FAMILY_SHOWN 16u

// a row of families.tsv
typedef struct
{
    char name[COD_NAME];
    char family[EXPANSION_FAMILY];
    unsigned int row;
} ExpansionKnown;

typedef struct
{
    char family[EXPANSION_FAMILY];
    unsigned int entries;
    unsigned int doped;
    unsigned int before;
    unsigned int after;
    unsigned int operations;
    unsigned int first;
} ExpansionFamily;

typedef struct
{
    ExpansionFamily families[EXPANSION_FAMILIES];
    unsigned int family_count;
    unsigned int read;
    unsigned int with_operations;
    unsigned int refused;
    unsigned int held_back;
    unsigned int skipped;
    unsigned int before;
    unsigned int after;
    unsigned int newly;
} ExpansionTally;

// the cells of the places of one entry, which every entry uses in turn
typedef struct
{
    ExactPoint *points;
    unsigned int *order;
    CrystalPlace *places;
} ExpansionRoom;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

static int expansion_known_order(const void *left, const void *right)
{
    const ExpansionKnown *const one = (const ExpansionKnown *)left;
    const ExpansionKnown *const other = (const ExpansionKnown *)right;
    const embed_iword order =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = COD_NAME);
    return (order != 0) ? ((order < 0) ? -1 : 1) : ((one->row < other->row) ? -1 : ((one->row > other->row) ? 1 : 0));
}

// a part of a line up to a tab, cut to the room and with zeros after it
static embed_word expansion_part(const char *text, embed_word length, char *part, embed_word room)
{
    const embed_word run = (length == 0u) ? 0u
                                          : EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = length,
                                                       .other = "\t\r", .other_cap = 3u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = part, .bytes = room, .val = 0u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = part, .src = text, .bytes = (run < room) ? run : (room - 1u));
    return run;
}

// The rows of families.tsv in the order of their entries. With no `known` the call counts them
static unsigned int expansion_rows(const char *text, unsigned long long size, ExpansionKnown *known)
{
    unsigned int count = 0u;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        // Explicit casts of a run inside the file
        const embed_word line = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at],
                                           .cap = (embed_word)(size - at), .other = "\n", .other_cap = 2u);
        ExpansionKnown row = {.row = count};
        const embed_word name = expansion_part(&text[at], line, row.name, COD_NAME);
        if ((text[at] != '#') && (name != 0u) && (name < line))
        {
            (void)expansion_part(&text[at + name + 1u], line - name - 1u, row.family, EXPANSION_FAMILY);
            if (known != EMBED_NULL)
            {
                known[count] = row;
            }
            count += 1u;
        }
        at += (unsigned long long)line + 1ULL;
    }
    return count;
}

// The known families in a cell that the caller gives back, or EMBED_NULL where the file is not there
static ExpansionKnown *expansion_known(unsigned int *count)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(EXPANSION_FAMILIES_FILE, &size);
    ExpansionKnown *known = EMBED_NULL;
    *count = 0u;
    if (bytes == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // Explicit casts of the bytes of the file to its text
    const unsigned int rows = expansion_rows((const char *)bytes, size, EMBED_NULL);
    // the program keeps the families over all of its entries: the persistent tier
    known = (rows != 0u) ? (ExpansionKnown *)platform_cell_taken(2ULL * rows * EMBED_SIZEOF(ExpansionKnown), COD_PLACE,
                                                                 PLATFORM_TIER_PERSISTENT)
                         : EMBED_NULL;
    if (known != EMBED_NULL)
    {
        *count = expansion_rows((const char *)bytes, size, known);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = known, .bytes = EMBED_SIZEOF(ExpansionKnown),
                         .scratch = &known[rows], .count = rows, .order = expansion_known_order);
    }
    platform_file_unmapped(bytes, size);
    return known;
}

// the family of an entry from the first of its rows
static const char *expansion_family_of(const ExpansionKnown *known, unsigned int count, const char *name)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const embed_iword order =
            EMBED_CALL(memor.cmp, MemoriaCfg, .src = known[middle].name, .other = name, .bytes = COD_NAME);
        low = (order < 0) ? (middle + 1u) : low;
        high = (order < 0) ? high : middle;
    }
    const int found = (low < count) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = known[low].name, .other = name,
                                                   .bytes = COD_NAME) == 0);
    return found ? known[low].family : "unrecorded";
}

// The row of a family, a new one where it has none. EMBED_NULL where the table has no room
static ExpansionFamily *expansion_row(ExpansionTally *tally, const char *family)
{
    for (unsigned int at = 0u; at < tally->family_count; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = tally->families[at].family, .cap = EXPANSION_FAMILY,
                       .other = family, .other_cap = EXPANSION_FAMILY))
        {
            return &tally->families[at];
        }
    }
    if (tally->family_count == EXPANSION_FAMILIES)
    {
        return EMBED_NULL;
    }
    ExpansionFamily *const row = &tally->families[tally->family_count];
    *row = (ExpansionFamily){.first = tally->family_count};
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = family, .dst = row->family, .cap = EXPANSION_FAMILY);
    tally->family_count += 1u;
    return row;
}

// One entry into the tally. 1, or 0 where a table or the pool has no room
static int expansion_entry(const char *family, const SharedSites *shared, const ExpansionRoom *room,
                           ExpansionTally *tally)
{
    CrystalOperation operations[CRYSTAL_OPERATIONS];
    tally->skipped += shared->sites.skipped;
    if (shared->sites.count == 0u)
    {
        return 1;
    }
    ExpansionFamily *const row = expansion_row(tally, family);
    if (row == EMBED_NULL)
    {
        return 0;
    }
    tally->read += 1u;
    row->entries += 1u;
    const unsigned int count = crystal_operations(&shared->deposit, operations);
    if ((count == 0u) || (shared->sites.scale > CRYSTAL_SYMMETRY_PLACES))
    {
        // a refusal and not a rounded copy, and the entry is out of the totals
        tally->refused += 1u;
        return 1;
    }
    tally->with_operations += (count > 1u) ? 1u : 0u;
    row->operations += count;
    const unsigned int before = shared_count(shared->sites.points, shared->order, shared->places, shared->place_count);
    row->before += before;
    tally->before += before;
    const unsigned long long placements = (unsigned long long)shared->sites.count * count;
    if (placements > EXPANSION_PLACES)
    {
        tally->held_back += 1u;
        return 1;
    }
    (void)crystal_expanded(&shared->sites, operations, count, room->points);
    // Explicit cast of a count up to EXPANSION_PLACES
    const unsigned int places =
        crystal_places(room->points, (unsigned int)placements, COD_PLACE, room->order, room->places);
    if (places == 0u)
    {
        return 0;
    }
    const unsigned int after = shared_count(room->points, room->order, room->places, places);
    row->after += after;
    tally->after += after;
    row->doped += (after != 0u) ? 1u : 0u;
    tally->newly += ((before == 0u) && (after != 0u)) ? 1u : 0u;
    return 1;
}

static int expansion_family_order(const void *left, const void *right)
{
    const ExpansionFamily *const one = (const ExpansionFamily *)left;
    const ExpansionFamily *const other = (const ExpansionFamily *)right;
    if (one->after != other->after)
    {
        return (one->after > other->after) ? -1 : 1;
    }
    return (one->first < other->first) ? -1 : ((one->first > other->first) ? 1 : 0);
}

static void expansion_families_put(VerbaLinea *line, ExpansionTally *tally)
{
    ExpansionFamily spare[EXPANSION_FAMILIES];
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = tally->families, .bytes = EMBED_SIZEOF(ExpansionFamily),
                     .scratch = spare, .count = tally->family_count, .order = expansion_family_order);
    mmgr_line_put(line, "  family           entries   doped    asymmetric  whole cell  mean ops\n");
    for (unsigned int at = 0u; at < tally->family_count; at += 1u)
    {
        ExpansionFamily *const row = &tally->families[at];
        row->family[EXPANSION_FAMILY_SHOWN] = '\0';
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, row->family, 17u);
        cod_number_put(line, row->entries, 10u);
        cod_number_put(line, row->doped, 9u);
        cod_number_put(line, row->before, 12u);
        cod_number_put(line, row->after, 12u);
        mmgr_line_fixed(line, (double)row->operations / (double)row->entries, 0u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

static void expansion_count_put(VerbaLinea *line, const char *label, unsigned int count)
{
    mmgr_line_put(line, label);
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_ch(line, '\n');
}

static void expansion_put(VerbaLinea *line, ExpansionTally *tally, unsigned long long started)
{
    expansion_families_put(line, tally);
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, tally->read, 1u);
    mmgr_line_put(line, " entries read, ");
    mmgr_line_fixed(line, cod_seconds(started), 0u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "s\n");
    expansion_count_put(line, "  publishing operations                    ", tally->with_operations);
    mmgr_line_put(line, "  errored, a denominator not dividing ");
    mmgr_line_decimal(line, CRYSTAL_UNITS, 1u);
    expansion_count_put(line, "   ", tally->refused);
    mmgr_line_put(line, "  deferred, over ");
    mmgr_line_decimal(line, EXPANSION_PLACES, 1u);
    expansion_count_put(line, " placements        ", tally->held_back);
    if (tally->skipped != 0u)
    {
        expansion_count_put(line, "  sites skipped, coordinate not plain decimal text   ", tally->skipped);
    }
    expansion_count_put(line, "\n  shared positions, asymmetric unit only   ", tally->before);
    expansion_count_put(line, "  shared positions, whole cell             ", tally->after);
    if (tally->before != 0u)
    {
        mmgr_line_put(line, "  ratio                                    ");
        mmgr_line_fixed(line, (double)tally->after / (double)tally->before, 2u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "x\n");
    }
    expansion_count_put(line, "\n  entries with no shared site before expansion that have one after   ", tally->newly);
    mmgr_line_put(line, "     This is the number that makes expansion a detection and not a count.\n"
                        "     Nearly every position the expansion adds is a symmetry copy of a site the\n"
                        "     asymmetric reading already found, and the few that are not are the whole\n"
                        "     reason to run it. See the header for the two in this corpus: one ordinary\n"
                        "     Ta for W solid solution, and one deposit putting an anion and a cation in\n"
                        "     the same orbit at a sum of one and a half atoms on a site that holds one.\n\n");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const unsigned long long started = platform_clock_ns();
    const unsigned int limit = cod_limit(argc, argv, 0u);
    // the tally has the rows of every family, and the program has one of it
    static ExpansionTally s_tally;
    CodCache cache;
    unsigned int known_count = 0u;
    if (!cod_listed(line, &cache))
    {
        return 1;
    }
    ExpansionKnown *const known = expansion_known(&known_count);
    // every entry uses these cells in turn: the persistent tier
    const ExpansionRoom room = {
        .points = (ExactPoint *)platform_cell_taken((unsigned long long)EXPANSION_PLACES * EMBED_SIZEOF(ExactPoint),
                                                    COD_PLACE, PLATFORM_TIER_PERSISTENT),
        .order = (unsigned int *)platform_cell_taken((unsigned long long)EXPANSION_PLACES * EMBED_SIZEOF(unsigned int),
                                                     COD_PLACE, PLATFORM_TIER_PERSISTENT),
        .places = (CrystalPlace *)platform_cell_taken((unsigned long long)EXPANSION_PLACES * EMBED_SIZEOF(CrystalPlace),
                                                      COD_PLACE, PLATFORM_TIER_PERSISTENT)};
    int ok = (room.points != EMBED_NULL) && (room.order != EMBED_NULL) && (room.places != EMBED_NULL);
    mmgr_line_put(line, "\n  Doping in the whole cell, by mineral family. Operations applied exactly.\n\n");
    for (unsigned int at = 0u; (at < cache.count) && ((limit == 0u) || (at < limit)) && ok; at += 1u)
    {
        SharedSites shared;
        if (shared_read(line, cache.names[at].name, &shared))
        {
            ok = expansion_entry(expansion_family_of(known, known_count, cache.names[at].name), &shared, &room,
                                 &s_tally);
            shared_released(&shared);
        }
    }
    if (ok)
    {
        expansion_put(line, &s_tally, started);
    }
    else
    {
        mmgr_line_put(line, "  the pool or the table of the families has no room for these deposits\n");
    }
    platform_cell_released(room.places, COD_PLACE);
    platform_cell_released(room.order, COD_PLACE);
    platform_cell_released(room.points, COD_PLACE);
    platform_cell_released(known, COD_PLACE);
    cod_released(&cache);
    return ok ? 0 : 1;
}
