// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// round.c: the conferences of a round, gathered in one read of the run. Each admission of the round reads its
// conference from them and from the accounts of the round. It reads no record of the whole run. The round drops them
// before it ends
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "overseer_internal.h"

_Static_assert(OVERSEER_NAME_MAX_LEN <= (QRY_GATHERED_MAX_LEN + 1u),
               "a name of a conference must fit the name of a QryGathered");

// The conferences of the round, sorted by name, and their count. `at` of each is 1 while the round holds it, and 0
// where its admissions read the run. Then the bytes of each from the run before the round, at its offset
static QryGathered *s_round_table;
static unsigned int s_round_count;
static unsigned char *s_round_bytes;

// the conference whose text s_conference holds, s_round_count where it holds none, and the bytes of that text
static unsigned int s_round_current;
static unsigned long long s_round_size;

// the place of the conference `name` in s_round_table, s_round_count where the round does not hold it
static unsigned int overseer_round_found(const char *name)
{
    if (s_round_count == 0u)
    {
        return 0u;
    }
    QryGathered key;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key.name, .bytes = sizeof(key.name), .val = 0);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = name, .cap = sizeof(key.name), .dst = key.name);
    unsigned int low = 0u;
    unsigned int high = s_round_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_round_table[middle].name, .other = key.name,
                       .bytes = sizeof(key.name)) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    const int found = (low < s_round_count) && (s_round_table[low].at != 0u) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_round_table[low].name, .other = key.name,
                                  .bytes = sizeof(key.name)) == 0);
    return found ? low : s_round_count;
}

void overseer_round_left(void)
{
    // the accounts of the round that s_conference holds are in no other place. Its admissions then read the run
    if ((s_round_current < s_round_count) && (s_round_size != s_round_table[s_round_current].size))
    {
        s_round_table[s_round_current].at = 0u;
    }
    s_round_current = s_round_count;
    s_round_size = 0ULL;
}

// the text of the conference at `place` of s_round_table, put into s_conference where it does not hold it
static void overseer_round_loaded(unsigned int place)
{
    if (s_round_current == place)
    {
        return;
    }
    overseer_round_left();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_conference, .src = s_round_bytes + s_round_table[place].offset,
               .bytes = (size_t)s_round_table[place].size);
    s_round_current = place;
    s_round_size = s_round_table[place].size;
}

const unsigned char *overseer_round_conference(const char *name, unsigned long long *size)
{
    const unsigned int place = overseer_round_found(name);
    if (place == s_round_count)
    {
        overseer_round_left();
        return NULL;
    }
    overseer_round_loaded(place);
    *size = s_round_size;
    return s_conference;
}

void overseer_round_appended(const char *name, const char *account, unsigned long long length)
{
    const unsigned int place = overseer_round_found(name);
    if (place == s_round_count)
    {
        return;
    }
    overseer_round_loaded(place);
    // a conference past the room of s_conference is one that the run does not gather either
    if (length > (OVERSEER_CONFERENCE_BYTES - s_round_size))
    {
        s_round_table[place].at = 0u;
        s_round_current = s_round_count;
        s_round_size = 0ULL;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_conference + s_round_size, .src = account, .bytes = (size_t)length);
    s_round_size += length;
}

int overseer_conference_kept(const char *identity)
{
    char name[OVERSEER_NAME_MAX_LEN];
    overseer_conference_named(identity, name);
    return overseer_round_found(name) != s_round_count;
}

int overseer_conferences_gathered(const char *identities, size_t stride, unsigned int count)
{
    overseer_conferences_dropped();
    unsigned int named = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        named += (identities[(size_t)at * stride] != '\0') ? 1u : 0u;
    }
    if (named == 0u)
    {
        return 1;
    }
    // The table of the conferences and the room of its sort, both of the count of names. The round drops them before
    // it ends, and they go on the temporary tier
    QryGathered *const table = (QryGathered *)platform_cell_taken(
        2ULL * named * sizeof(QryGathered), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (table == NULL)
    {
        return 0;
    }
    unsigned int filled = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const identity = &identities[(size_t)at * stride];
        if (identity[0] == '\0')
        {
            continue;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &table[filled], .bytes = sizeof(table[filled]), .val = 0);
        overseer_conference_named(identity, table[filled].name);
        filled += 1u;
    }
    unsigned long long to = 0ULL;
    const unsigned long long sum = qry_member_named_counted(table, table + named, named, &to);
    // the bytes of each conference from the run before the round, one cell at their sum. The round drops it before it
    // ends, and it goes on the temporary tier
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(
        (sum != 0ULL) ? sum : 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (bytes == NULL)
    {
        platform_cell_released(table, platform_place_g_program_owner);
        return 0;
    }
    unsigned long long offset = 0ULL;
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        table[at].offset = offset;
        offset += table[at].size;
    }
    qry_member_named_filled(table, named, to, bytes);
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        // The round keeps no conference of a name twice in it, as the accounts of one question go to the conference of
        // the other.
        // Nor is a conference past the room of s_conference, which the run does not gather either
        const int twice =
            ((at > 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = table[at - 1u].name, .other = table[at].name,
                                      .bytes = sizeof(table[at].name)) == 0)) ||
            (((at + 1u) < named) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = table[at + 1u].name,
                                                .other = table[at].name, .bytes = sizeof(table[at].name)) == 0));
        table[at].at =
            (!twice && (table[at].filled == table[at].size) && (table[at].size <= OVERSEER_CONFERENCE_BYTES)) ? 1u : 0u;
    }
    s_round_table = table;
    s_round_count = named;
    s_round_bytes = bytes;
    s_round_current = named;
    s_round_size = 0ULL;
    return 1;
}

void overseer_conferences_dropped(void)
{
    if (s_round_table != NULL)
    {
        platform_cell_released(s_round_bytes, platform_place_g_program_owner);
        platform_cell_released(s_round_table, platform_place_g_program_owner);
    }
    s_round_table = NULL;
    s_round_count = 0u;
    s_round_bytes = NULL;
    s_round_current = 0u;
    s_round_size = 0ULL;
}
