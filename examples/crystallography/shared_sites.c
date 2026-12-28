// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// shared_sites.c: the cells of the sites of one deposit, and the keys of the elements that share a place
#include "shared_sites.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

int shared_read(VerbaLinea *line, const char *name, SharedSites *shared)
{
    *shared = (SharedSites){0};
    if (cod_deposit(line, name, &shared->deposit) != CRYSTAL_READ)
    {
        return 0;
    }
    const unsigned long long rows = (unsigned long long)shared->deposit.row_count + 1ULL;
    // the caller keeps the sites and their places past this call: the persistent tier
    shared->sites.points =
        (ExactPoint *)platform_cell_taken(rows * EMBED_SIZEOF(ExactPoint), COD_PLACE, PLATFORM_TIER_PERSISTENT);
    shared->sites.row_of =
        (unsigned int *)platform_cell_taken(rows * EMBED_SIZEOF(unsigned int), COD_PLACE, PLATFORM_TIER_PERSISTENT);
    shared->order =
        (unsigned int *)platform_cell_taken(rows * EMBED_SIZEOF(unsigned int), COD_PLACE, PLATFORM_TIER_PERSISTENT);
    shared->places =
        (CrystalPlace *)platform_cell_taken(rows * EMBED_SIZEOF(CrystalPlace), COD_PLACE, PLATFORM_TIER_PERSISTENT);
    const int room = (shared->sites.points != EMBED_NULL) && (shared->sites.row_of != EMBED_NULL) &&
                     (shared->order != EMBED_NULL) && (shared->places != EMBED_NULL);
    const CrystalAnswer answer = room ? crystal_sites(&shared->deposit, &shared->sites) : CRYSTAL_NO_ROOM;
    if ((answer == CRYSTAL_READ) && (shared->sites.count != 0u))
    {
        shared->place_count =
            crystal_places(shared->sites.points, shared->sites.count, COD_PLACE, shared->order, shared->places);
    }
    if ((answer != CRYSTAL_READ) || ((shared->sites.count != 0u) && (shared->place_count == 0u)))
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, name);
        mmgr_line_put(line, (answer == CRYSTAL_WIDE) ? ": a number of the deposit passes 63 bits\n"
                                                     : ": the sites have no room in the pool\n");
        shared_released(shared);
        return 0;
    }
    return 1;
}

void shared_released(SharedSites *shared)
{
    platform_cell_released(shared->places, COD_PLACE);
    platform_cell_released(shared->order, COD_PLACE);
    platform_cell_released(shared->sites.row_of, COD_PLACE);
    platform_cell_released(shared->sites.points, COD_PLACE);
    crystal_deposit_released(&shared->deposit);
    *shared = (SharedSites){0};
}

unsigned int shared_elements(const SharedSites *shared, unsigned int place, unsigned int elements[SHARED_ELEMENTS])
{
    return crystal_place_values(shared->sites.points, shared->order, &shared->places[place], elements, SHARED_ELEMENTS);
}

unsigned int shared_count(const ExactPoint *points, const unsigned int *order, const CrystalPlace *places,
                          unsigned int count)
{
    unsigned int shared = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int values[2];
        shared += (crystal_place_values(points, order, &places[at], values, 2u) == 2u) ? 1u : 0u;
    }
    return shared;
}

int shared_key(const CrystalDeposit *deposit, const unsigned int *elements, unsigned int count, SharedKey *key)
{
    *key = (SharedKey){.count = 1u, .elements = count};
    VerbaLinea words = mmgr_line_over(key->text, SHARED_TEXT);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (at != 0u)
        {
            mmgr_line_ch(&words, SHARED_BETWEEN);
        }
        mmgr_line_put(&words, deposit->elements[elements[at]]);
    }
    const int whole = mmgr_line_ok(&words) ? 1 : 0;
    (void)mmgr_line_finish(&words);
    return whole;
}

static int shared_first_order(const SharedKey *one, const SharedKey *other)
{
    return (one->first < other->first) ? -1 : ((one->first > other->first) ? 1 : 0);
}

static int shared_text_order(const void *left, const void *right)
{
    const SharedKey *const one = (const SharedKey *)left;
    const SharedKey *const other = (const SharedKey *)right;
    const embed_iword order =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->text, .other = other->text, .bytes = SHARED_TEXT);
    return (order != 0) ? ((order < 0) ? -1 : 1) : shared_first_order(one, other);
}

static int shared_count_order(const void *left, const void *right)
{
    const SharedKey *const one = (const SharedKey *)left;
    const SharedKey *const other = (const SharedKey *)right;
    if (one->count != other->count)
    {
        return (one->count > other->count) ? -1 : 1;
    }
    return shared_first_order(one, other);
}

void shared_sorted(SharedKey *keys, unsigned int count, SharedKey *spare)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(SharedKey), .scratch = spare,
                     .count = count, .order = shared_text_order);
}

unsigned int shared_tallied(SharedKey *keys, unsigned int count, SharedKey *spare)
{
    unsigned int kept = 0u;
    shared_sorted(keys, count, spare);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int same = (kept != 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = keys[kept - 1u].text,
                                                     .other = keys[at].text, .bytes = SHARED_TEXT) == 0);
        if (same)
        {
            keys[kept - 1u].count += keys[at].count;
        }
        else
        {
            keys[kept] = keys[at];
            kept += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(SharedKey), .scratch = spare,
                     .count = kept, .order = shared_count_order);
    return kept;
}

void shared_key_put(VerbaLinea *line, const SharedKey *key, unsigned int most, unsigned int columns)
{
    char cell[SHARED_TEXT] = {0};
    embed_word at = 0u;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = key->text, .cap = SHARED_TEXT);
    const embed_word kept = (length < most) ? length : most;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cell, .src = key->text, .bytes = kept);
    while (at < kept)
    {
        const char between[2] = {SHARED_BETWEEN, '\0'};
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &cell[at], .cap = kept - at, .other = between,
                         .other_cap = 2u);
        if (at < kept)
        {
            cell[at] = '/';
        }
    }
    mmgr_line_put_columns(line, cell, columns);
}
