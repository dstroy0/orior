// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: CRY-4-002
//
// Substitution in a crystal from incidence alone, with no occupancy.
//
//   Usage:  examples/crystallography/build_crystallography.sh doping_from_shared_sites [entries]
//
// A dopant that takes the place of another atom is two elements at one crystallographic position. The deposit has the
// same three fractions two times (shared_sites.h). The occupancy column of the deposit is the answer key, and it
// belongs to stage six. This stage does not open it.
//
// No edge and no angle is in this reading. Most of the minerals with dopants are in cells with no right angles. A
// reading that needs right angles would leave those out.
//
// The period of a cell does not change with a dopant, as the cell repeats whatever is in it. This measure and that of
// the period read two different things from the same points.
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../shared_sites.h"

// the most shared places of all of the deposits
#define DOPING_KEYS 65536u
// the entries, the substitutions and the wide sites to list, and the substitutions of one entry
#define DOPING_ENTRIES 20u
#define DOPING_PAIRS 15u
#define DOPING_WIDEST 8u
#define DOPING_IN_ENTRY 4u
// the fewest elements of a wide site, and the bytes of its names to show
#define DOPING_WIDE 4u
#define DOPING_WIDE_BYTES 58u
#define DOPING_COLUMNS 28u

typedef struct
{
    unsigned int read;
    unsigned int unreadable;
    unsigned int doped;
    unsigned int skipped;
    unsigned int key_count;
    // how many places have each count of elements, and how many deposits have each count of substitutions
    unsigned int by_elements[SHARED_ELEMENTS + 1u];
    unsigned int by_kinds[SHARED_ELEMENTS + 1u];
} DopingTally;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return COD_POOL;
}

// The keys of the shared places of one entry after those of the others. 1, or 0 where the table has no room
static int doping_keys(const SharedSites *shared, unsigned int entry, SharedKey *keys, DopingTally *tally)
{
    for (unsigned int place = 0u; place < shared->place_count; place += 1u)
    {
        unsigned int elements[SHARED_ELEMENTS];
        const unsigned int count = shared_elements(shared, place, elements);
        if (count >= 2u)
        {
            SharedKey *const key = &keys[tally->key_count];
            if ((tally->key_count == DOPING_KEYS) || !shared_key(&shared->deposit, elements, count, key))
            {
                return 0;
            }
            key->first = tally->key_count;
            key->entry = entry;
            tally->by_elements[count] += 1u;
            tally->key_count += 1u;
        }
    }
    return 1;
}

// One entry into the tally, with its row among the first ones. 1, or 0 where the table has no room
static int doping_entry(VerbaLinea *line, const char *name, unsigned int entry, const SharedSites *shared,
                        SharedKey *keys, DopingTally *tally)
{
    const unsigned int before = tally->key_count;
    unsigned int kinds = 0u;
    tally->skipped += shared->sites.skipped;
    if (shared->sites.count == 0u)
    {
        tally->unreadable += 1u;
        return 1;
    }
    tally->read += 1u;
    if (!doping_keys(shared, entry, keys, tally))
    {
        return 0;
    }
    const unsigned int count = tally->key_count - before;
    if (count == 0u)
    {
        return 1;
    }
    const int listed = tally->doped < DOPING_ENTRIES;
    tally->doped += 1u;
    if (listed)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, name, 13u);
        cod_number_put(line, shared->deposit.row_count, 8u);
        cod_number_put(line, count, 10u);
    }
    // a key keeps its number, and a sort of the keys of one entry thus loses nothing
    shared_sorted(&keys[before], count, &keys[DOPING_KEYS]);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const SharedKey *const key = &keys[before + at];
        if ((at == 0u) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = key[-1].text, .other = key->text, .bytes = SHARED_TEXT) != 0))
        {
            if (listed && (kinds < DOPING_IN_ENTRY))
            {
                mmgr_line_put(line, (kinds != 0u) ? "  " : "");
                shared_key_put(line, key, SHARED_TEXT, 0u);
            }
            kinds += 1u;
        }
    }
    tally->by_kinds[(kinds < SHARED_ELEMENTS) ? kinds : SHARED_ELEMENTS] += 1u;
    mmgr_line_put(line, listed ? "\n" : "");
    return 1;
}

static int doping_wide_order(const void *left, const void *right)
{
    const SharedKey *const one = (const SharedKey *)left;
    const SharedKey *const other = (const SharedKey *)right;
    if (one->elements != other->elements)
    {
        return (one->elements > other->elements) ? -1 : 1;
    }
    return (one->first < other->first) ? -1 : ((one->first > other->first) ? 1 : 0);
}

// The widest sites of all, the first of equal ones first, into `widest`. The answer is their count
static unsigned int doping_widest(SharedKey *keys, unsigned int count, SharedKey widest[DOPING_WIDEST])
{
    unsigned int found = 0u;
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(SharedKey),
                     .scratch = &keys[DOPING_KEYS], .count = count, .order = doping_wide_order);
    while ((found < DOPING_WIDEST) && (found < count) && (keys[found].elements >= DOPING_WIDE))
    {
        widest[found] = keys[found];
        found += 1u;
    }
    return found;
}

// The letters of a name with the first one large and the others small: Fe2+, Fe+2, FE and Fe all give Fe. A name with
// no letters stays
static void doping_bare(const char *name, embed_word length, char bare[CRYSTAL_ELEMENT])
{
    unsigned int put = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bare, .bytes = CRYSTAL_ELEMENT, .val = 0u);
    for (embed_word at = 0u; at < length; at += 1u)
    {
        // Explicit cast of a byte of the name
        const embed_u8 byte = (embed_u8)name[at];
        if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_ALPHA, .byte = byte))
        {
            bare[put] = (char)((put == 0u) ? EMBED_CALL(ascii.upper, AsciiCfg, .byte = byte)
                                           : EMBED_CALL(ascii.lower, AsciiCfg, .byte = byte));
            put += 1u;
        }
    }
    if (put == 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bare, .src = name, .bytes = length);
    }
}

static int doping_bare_order(const void *left, const void *right)
{
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right, .bytes = CRYSTAL_ELEMENT);
}

// A key with the charge and the case of its names gone. The answer is how many different names it then has
static unsigned int doping_folded(SharedKey *key)
{
    char names[SHARED_ELEMENTS][CRYSTAL_ELEMENT];
    char spare[SHARED_ELEMENTS][CRYSTAL_ELEMENT];
    const char between[2] = {SHARED_BETWEEN, '\0'};
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key->text, .cap = SHARED_TEXT);
    unsigned int count = 0u;
    unsigned int kept = 0u;
    for (embed_word at = 0u; at < length;)
    {
        const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &key->text[at], .cap = length - at,
                                          .other = between, .other_cap = 2u);
        doping_bare(&key->text[at], run, names[count]);
        count += 1u;
        at += run + 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = names, .bytes = CRYSTAL_ELEMENT, .scratch = spare, .count = count,
                     .order = doping_bare_order);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key->text, .bytes = SHARED_TEXT, .val = 0u);
    // the names with no charge are no longer than those before, and the room of the key is thus enough
    VerbaLinea words = mmgr_line_over(key->text, SHARED_TEXT);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((at == 0u) || (doping_bare_order(names[at - 1u], names[at]) != 0))
        {
            if (kept != 0u)
            {
                mmgr_line_ch(&words, SHARED_BETWEEN);
            }
            mmgr_line_put(&words, names[at]);
            kept += 1u;
        }
    }
    (void)mmgr_line_finish(&words);
    return kept;
}

static void doping_pairs_put(VerbaLinea *line, const SharedKey *keys, unsigned int count)
{
    for (unsigned int at = 0u; (at < count) && (at < DOPING_PAIRS); at += 1u)
    {
        mmgr_line_put(line, "     ");
        shared_key_put(line, &keys[at], SHARED_TEXT, DOPING_COLUMNS);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, keys[at].count, 1u);
        mmgr_line_ch(line, '\n');
    }
}

static void doping_counts_put(VerbaLinea *line, const unsigned int *counts, const char *what, const char *of)
{
    for (unsigned int at = 0u; at <= SHARED_ELEMENTS; at += 1u)
    {
        if (counts[at] != 0u)
        {
            mmgr_line_put(line, "     ");
            cod_number_put(line, at, 3u);
            mmgr_line_put(line, what);
            mmgr_line_decimal(line, counts[at], 1u);
            mmgr_line_put(line, of);
        }
    }
}

static void doping_totals_put(VerbaLinea *line, const DopingTally *tally, unsigned long long started)
{
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, tally->read, 1u);
    mmgr_line_put(line, " entries read, ");
    mmgr_line_decimal(line, tally->unreadable, 1u);
    mmgr_line_put(line, " with no atom site loop, ");
    mmgr_line_fixed(line, cod_seconds(started), 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "s\n");
    if (tally->skipped != 0u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_decimal(line, tally->skipped, 1u);
        mmgr_line_put(line, " sites skipped for a coordinate that is not plain decimal text\n");
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, tally->doped, 1u);
    mmgr_line_put(line, " entries carry at least one shared site\n  ");
    mmgr_line_decimal(line, tally->key_count, 1u);
    mmgr_line_put(line, " shared sites in total\n");
    if (tally->read != 0u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_fixed(line, (100.0 * (double)tally->doped) / (double)tally->read, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "% of readable entries are doped by this measure\n");
    }
}

static void doping_put(VerbaLinea *line, const CodCache *cache, SharedKey *keys, const DopingTally *tally,
                       unsigned long long started)
{
    SharedKey widest[DOPING_WIDEST];
    const unsigned int wide = doping_widest(keys, tally->key_count, widest);
    const unsigned int count = shared_tallied(keys, tally->key_count, &keys[DOPING_KEYS]);
    unsigned int folded = 0u;
    doping_totals_put(line, tally, started);
    mmgr_line_put(line, "\n  the substitutions found, as the deposits wrote them, usual first\n");
    doping_pairs_put(line, keys, count);
    // One element has more than one name over the deposits, such as Fe2+, Fe+2 and FE. This puts them together for the
    // reader. It is not the measurement, as two names for one element are a judgement of chemistry
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        SharedKey key = keys[at];
        if (doping_folded(&key) > 1u)
        {
            keys[folded] = key;
            folded += 1u;
        }
    }
    folded = shared_tallied(keys, folded, &keys[DOPING_KEYS]);
    mmgr_line_put(line, "\n  the same substitutions with charge and case folded together, which is a\n"
                        "  reading convenience and not the measurement\n");
    doping_pairs_put(line, keys, folded);
    mmgr_line_put(line, "\n  how many elements share one position\n");
    doping_counts_put(line, tally->by_elements, " elements   ", " positions\n");
    mmgr_line_put(line, "     two is ordinary. The tail is not noise: a rare earth site takes\n"
                        "     whichever lanthanides were available when the crystal grew, and a spinel\n"
                        "     will hold the majority of the first transition row at once.\n");
    mmgr_line_put(line, (wide != 0u) ? "\n  the widest sites found\n" : "");
    for (unsigned int at = 0u; at < wide; at += 1u)
    {
        mmgr_line_put(line, "     ");
        mmgr_line_put_columns(line, cache->names[widest[at].entry].name, 13u);
        cod_number_put(line, widest[at].elements, 4u);
        shared_key_put(line, &widest[at], DOPING_WIDE_BYTES, 0u);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  distinct substitution types in one deposit\n");
    doping_counts_put(line, tally->by_kinds, " distinct   ", " entries\n");
    mmgr_line_put(line, "     two at once is a coupled substitution. A lattice swapping ions of unequal\n"
                        "     charge has to balance it somewhere else, and the plagioclase series is the\n"
                        "     standard case: Al for Si on one site against Ca for Na on another.\n"
                        "\n  no occupancy was read. Stage six checks these against the published column.\n\n");
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const unsigned long long started = platform_clock_ns();
    const unsigned int limit = cod_limit(argc, argv, 0u);
    CodCache cache;
    DopingTally tally = {0};
    int ok = 1;
    if (!cod_listed(line, &cache))
    {
        return 1;
    }
    // The keys with the room of a sort after them. The program keeps them to its end: the persistent tier
    SharedKey *const keys = (SharedKey *)platform_cell_taken(2ULL * DOPING_KEYS * EMBED_SIZEOF(SharedKey), COD_PLACE,
                                                             PLATFORM_TIER_PERSISTENT);
    ok = keys != EMBED_NULL;
    mmgr_line_put(line, "\n  Substitutional doping read off incidence, with no occupancy column consulted.\n\n"
                        "  entry        sites   shared    elements sharing a site\n");
    for (unsigned int at = 0u; (at < cache.count) && ((limit == 0u) || (at < limit)) && ok; at += 1u)
    {
        SharedSites shared;
        if (shared_read(line, cache.names[at].name, &shared))
        {
            ok = doping_entry(line, cache.names[at].name, at, &shared, keys, &tally);
            shared_released(&shared);
        }
    }
    if (ok)
    {
        doping_put(line, &cache, keys, &tally, started);
    }
    else
    {
        mmgr_line_put(line, "  the table has no room for the shared sites of these deposits\n");
    }
    platform_cell_released(keys, COD_PLACE);
    cod_released(&cache);
    return ok ? 0 : 1;
}
