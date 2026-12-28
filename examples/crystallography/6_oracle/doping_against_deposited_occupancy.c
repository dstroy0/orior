// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-6-002
//
// The shared sites that incidence finds, against the occupancy column that it never reads.
//
//   Usage:  examples/crystallography/build_crystallography.sh doping_against_deposited_occupancy [entries]
//
// Stage four finds two elements at one position and does not open _atom_site_occupancy. That column is another
// measurement by the same people: how much of each element is there. It gives a prediction to test. Two elements that
// share one site must each be below 1, and the sum of their occupancies must be about 1.
//
// A shared position with a sum over 1 has two readings. The incidence is wrong, or the deposit is not consistent. The
// count alone does not say which, and only the deposit does. COD 1011256 has Si and Al at the same three fractions,
// both at full occupancy. That is sixteen atoms on eight places. Older deposits have a disordered site in that form.
//
// The other half is a site below full occupancy with one element alone. Its atom is not there in some of the cells, and
// nothing takes its place. That is a vacancy and no dopant, and the report counts those too.
//
// The sum has a tolerance, and it is that of the deposit. An occupancy is a rounded measurement, and 0.999 is a full
// site at the precision of its source. The sum itself is exact.
#include "../shared_sites.h"

#define OCCUPANCY_ENTRIES 18u
// the places of the scale of the occupancies, and how far from a full site a sum can be: 0.02
#define OCCUPANCY_PLACES 15u
#define OCCUPANCY_FULL 1000000000000000LL
#define OCCUPANCY_SLACK 20000000000000LL
#define OCCUPANCY_ELEMENT_BYTES 22u
#define OCCUPANCY_TEXT_BYTES 44u

typedef struct
{
    unsigned int entries;
    unsigned int shared;
    unsigned int agreed;
    unsigned int part_vacant;
    unsigned int impossible;
    unsigned int full;
    unsigned int no_column;
    unsigned int vacancies;
    unsigned int skipped;
    unsigned int listed;
} OccupancyTally;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

// The row of the deposit with a member of a place
static const CrystalRow *occupancy_row(const SharedSites *shared, unsigned int place, unsigned int member)
{
    const unsigned int point = shared->order[shared->places[place].first + member];
    return &shared->deposit.rows[shared->sites.row_of[point]];
}

// The sum of the occupancies at a place, and how many of them are below 1. 1, or 0 where one of them is no number
static int occupancy_sum(const SharedSites *shared, unsigned int place, long long *total, unsigned int *under)
{
    *total = 0LL;
    *under = 0u;
    for (unsigned int member = 0u; member < shared->places[place].count; member += 1u)
    {
        const CrystalText *const text = &occupancy_row(shared, place, member)->occupancy;
        ExactDecimal value;
        long long units = 0LL;
        if ((text->text == EMBED_NULL) ||
            (exact_decimal_read(text->text, text->length, &value) != EXACT_DECIMAL_READ) ||
            !exact_decimal_at(&value, OCCUPANCY_PLACES, &units))
        {
            return 0;
        }
        *total += units;
        *under += (units < OCCUPANCY_FULL) ? 1u : 0u;
    }
    return 1;
}

// the occupancies at a place as the deposit has them, cut to the width of the column
static void occupancy_texts_put(VerbaLinea *line, const SharedSites *shared, unsigned int place)
{
    unsigned int left = OCCUPANCY_TEXT_BYTES;
    for (unsigned int member = 0u; member < shared->places[place].count; member += 1u)
    {
        const CrystalText *const text = &occupancy_row(shared, place, member)->occupancy;
        const unsigned int between = (member == 0u) ? 0u : ((left < 2u) ? left : 2u);
        mmgr_line_put_n(line, "  ", between);
        left -= between;
        const unsigned int bytes = (text->length < left) ? text->length : left;
        mmgr_line_put_n(line, text->text, bytes);
        left -= bytes;
    }
}

static int occupancy_place(VerbaLinea *line, const char *name, const SharedSites *shared, unsigned int place,
                           OccupancyTally *tally)
{
    unsigned int elements[SHARED_ELEMENTS];
    SharedKey key;
    long long total = 0LL;
    unsigned int under = 0u;
    const unsigned int count = shared_elements(shared, place, elements);
    const int sums = occupancy_sum(shared, place, &total, &under);
    if (count < 2u)
    {
        tally->vacancies += (sums && (under != 0u)) ? 1u : 0u;
        return 1;
    }
    tally->shared += 1u;
    if (!sums)
    {
        tally->no_column += 1u;
        return 1;
    }
    if (!shared_key(&shared->deposit, elements, count, &key))
    {
        return 0;
    }
    const long long apart = total - OCCUPANCY_FULL;
    if ((apart <= OCCUPANCY_SLACK) && (apart >= -OCCUPANCY_SLACK))
    {
        tally->agreed += 1u;
    }
    else if (apart < 0LL)
    {
        tally->part_vacant += 1u;
    }
    else
    {
        tally->impossible += 1u;
        mmgr_line_put(line, "  OVER  ");
        mmgr_line_put_columns(line, name, 13u);
        shared_key_put(line, &key, OCCUPANCY_ELEMENT_BYTES, OCCUPANCY_ELEMENT_BYTES);
        mmgr_line_put(line, " sum exceeds a full site\n");
    }
    tally->full += (under == 0u) ? 1u : 0u;
    if (tally->listed < OCCUPANCY_ENTRIES)
    {
        tally->listed += 1u;
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, name, 13u);
        mmgr_line_put_columns(line, "yes", 10u);
        shared_key_put(line, &key, OCCUPANCY_ELEMENT_BYTES, OCCUPANCY_ELEMENT_BYTES);
        mmgr_line_ch(line, ' ');
        occupancy_texts_put(line, shared, place);
        mmgr_line_ch(line, '\n');
    }
    return 1;
}

static void occupancy_count_put(VerbaLinea *line, const char *label, unsigned int count)
{
    mmgr_line_put(line, label);
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_ch(line, '\n');
}

static void occupancy_put(VerbaLinea *line, const OccupancyTally *tally, unsigned long long started)
{
    const unsigned int checked = tally->agreed + tally->part_vacant + tally->impossible;
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, tally->entries, 1u);
    mmgr_line_put(line, " entries, ");
    mmgr_line_fixed(line, cod_seconds(started), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "s\n");
    if (tally->skipped != 0u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_decimal(line, tally->skipped, 1u);
        mmgr_line_put(line, " sites skipped for a coordinate that is not plain decimal text\n");
    }
    occupancy_count_put(line, "\n  shared positions found by incidence      ", tally->shared);
    occupancy_count_put(line, "  of those, no occupancy column published  ", tally->no_column);
    occupancy_count_put(line, "  of those, checkable against the column   ", checked);
    occupancy_count_put(line, "\n  sum to a full site, pure substitution     ", tally->agreed);
    occupancy_count_put(line, "  sum under a full site, substitution over a partly vacant site  ", tally->part_vacant);
    occupancy_count_put(line, "  sum over a full site, more atoms than the site holds           ", tally->impossible);
    if (checked != 0u)
    {
        mmgr_line_put(line, "\n  physically consistent                     ");
        mmgr_line_decimal(line, checked - tally->impossible, 1u);
        mmgr_line_put(line, " of ");
        mmgr_line_decimal(line, checked, 1u);
        mmgr_line_put(line, "  (");
        mmgr_line_fixed(line, (100.0 * (double)(checked - tally->impossible)) / (double)checked, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "%)\n");
    }
    occupancy_count_put(line, "  shared positions where every element is published at full occupancy  ", tally->full);
    mmgr_line_put(line, "     A deposit claiming two elements are both entirely present at one position\n"
                        "     contradicts either this reading or itself, and the count alone does not say\n"
                        "     which. It is a flag to open instead of a verdict. Every one inspected in this\n"
                        "     corpus has been the deposit: COD 1011256, from 1933, writes\n"
                        "     `Si1 Si4+ 8 d 0.25 0.25 0.875 1.` and `Al1 Al3+ 8 d 0.25 0.25 0.875 1.`,\n"
                        "     identical coordinates and Wyckoff character, both at full occupancy, which is\n"
                        "     sixteen atoms on eight places. It is how an older deposit describes a\n"
                        "     disordered site: name both partners, do not normalize.\n"
                        "\n  single element positions under full occupancy, which are vacancies and not\n");
    occupancy_count_put(line, "  doping, and which stage four correctly does not report   ", tally->vacancies);
    mmgr_line_put(line, "\n  the incidence reading never opened the occupancy column. Where the two agree,\n"
                        "  two independent fields of the same deposit are saying the same thing.\n\n");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const unsigned long long started = platform_clock_ns();
    const unsigned int limit = cod_limit(argc, argv, 0u);
    CodCache cache;
    OccupancyTally tally = {0};
    int ok = 1;
    if (!cod_listed(line, &cache))
    {
        return 1;
    }
    mmgr_line_put(line, "\n  Doping found by incidence, checked against the occupancy column it never read.\n\n"
                        "  entry        shared    elements               published occupancies\n");
    for (unsigned int at = 0u; (at < cache.count) && ((limit == 0u) || (at < limit)) && ok; at += 1u)
    {
        SharedSites shared;
        if (shared_read(line, cache.names[at].name, &shared))
        {
            tally.skipped += shared.sites.skipped;
            tally.entries += (shared.sites.count != 0u) ? 1u : 0u;
            for (unsigned int place = 0u; (place < shared.place_count) && ok; place += 1u)
            {
                ok = occupancy_place(line, cache.names[at].name, &shared, place, &tally);
            }
            shared_released(&shared);
        }
    }
    cod_released(&cache);
    if (!ok)
    {
        mmgr_line_put(line, "  the names of the elements at one place pass the room of a key\n");
        return 1;
    }
    occupancy_put(line, &tally, started);
    return 0;
}
